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

## Claude-play sweep
driver: Claude-play sweep (16 Opus agents, one game each)
commit: `62df45c88` (pre-rebase src of the frozen binary `build/scratch/clerics-sweep/mtg`)
seeds: 50001-50016
games: 16
flags: 0 unresolved (50014 REAL and FIXED by the watcher cast order, now `df2ec761c`; 50007 validator-reporting information; 50010/50012 cosmetic). Details under Stage 5 below.

## Stage 5 (2026-12-02)

### Claude-play sweep (16 Opus agents, seeds 50001-50016, `logs/clerics/sweep/`)
Frozen binary `build/scratch/clerics-sweep/mtg` (src at 11:04 UTC), `--reveal 6`, search benchmark d5 b200.
Search avg **5.625**, Claude avg **5.625**: 14 ties, 50015 search faster (T6 vs T7, the agent's bottom), 50014 Claude
faster (T5 vs T6). Flags:
- **50014 (Claude T5, search T6 at d5 b200, d5 b0 AND d8 b0) -- REAL, FIXED.** Not clairvoyance (the search knows the
  draws too). The T5 line needs Auriok Champion cast BEFORE Speaker of the Heavens on T3 so Champion gains on Speaker's
  entry. `GenericProvider::CastOrderRank` gives every creature tier 10, `CastOrderLessRanked` (ManaPayment.cpp) keeps
  plan order on a tie and the search does not permute casts, so Champion-before-Speaker was unfindable at any
  budget. Fix `df2ec761c` (was `a68c6f021` before the rebase): `ClericsProvider::CastOrderRank` puts the enter-lifegain watchers (Soul Warden, Soul's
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

### Leaf tie-break check (2026-12-03, `logs/clerics/s5final/leaf.log`)
`leaf_tiebreak_check --tag clerics` at PLAY settings on the PGO build of src tree 350ca4d6 (HEAD
8a8dbf688): 24,000 games (12,000 paired), both arms in one pooled batch.
**0 changed games of 12,000 paired (0.000%)**, net +0 turns in both halves. The tool's verdict is "no
sign at this sample" and it suggests `--blocks 48`; I did NOT re-run. Zero binds in 12,000 paired games
is a non-binding lever, and the tool's own rule for that case is "the default (ON) is fine: a lever that
never fires costs the deck nothing". A 48-block re-run would cost ~2 h of the box ahead of the mulligan
profile and could at most confirm that a lever which never fires still never fires. Status: default ON,
non-binding on Clerics.

### Discard analysis -- evidence (2026-12-03, `logs/clerics/s5final/discard.log`)
`analyze_deck.py --discard-analysis`: 400 games at d3, the offline searched labeller.
* **1 cleanup-discard decision in 400 games** (hand 8) = 0.0025 sheds/game. Searched labels: the status
  quo and the band rule are both optimal on it (regret 0.0, optimal rate 1.0, the decision was
  multi-optimal). Verdict `STATUS_QUO_OK`.
* No other discard site: no card in the list has a discard cost or effect (checked against
  `cards.json`), so cleanup is the only place the deck ever sheds; the probe covers the whole surface.
* Weighting by the skill's rule (regret x decision rate): even a perfect oracle can buy at most
  0.0025 x (per-decision prize) turns/game -- below anything measurable. This is a doctrine/fidelity
  item (the rollout sheds heuristically every cleanup), not a win-turn item.
* `ClericsProvider` has no `CleanupDiscardCandidates` override, so today the deck uses the GENERIC
  max-MV fallback: it sheds Ancestor's Prophet / Battletide Alchemist (5) first, then Well (4). That is
  the "most expensive = most expendable" shape the doctrine calls backwards for a payoff deck (Prophet
  is a payoff once five Clerics are out).

### Discard BUCKET proposal (AI-authored, 5i; FOR USER REVIEW -- NOT implemented)
Shape per the 2026-08-21 doctrine: quota-first, board netted, return ONE index, routed through
`CleanupDiscardRankingWithOrder`. Behind `MTG_CLERICS_BUCKET_DISCARD` (default ON once approved).

1. **Mana** (quota counts lands on board first; the deck is mono-W, colour coverage = any W source).
   * LANDS: keep until board+hand lands = 5 (Prophet / Alchemist cost 5; Westvale's token and flip each
     cost {5}); at most 2 in hand beyond that. Order inside the bucket (shed first -> last):
     Orzhov Basilica when lands on board < 2 (enters tapped and must bounce a land) / Cavern of Souls
     (its colour pays only Cleric creature spells -- not Heliod, not Well) -> extra Plains ->
     Westvale Abbey once board lands >= 4 (it is the late mana sink, worth more than a Plains then).
   * No dorks/rocks in the list.
2. **Threats** (the catch-all; value rank, shed from the bottom):
   Voice of the Blessed > Heliod, Sun-Crowned (PROMOTED to first when devotion on board >= 3, i.e. it
   is a creature on landing; otherwise after the watchers) > Speaker of the Heavens > the lifegain
   watchers (Soul Warden = Soul's Attendant = Auriok Champion; they are the engine for Voice / Heliod /
   Speaker / Well) > Ancestor's Prophet (PROMOTED above the watchers when Clerics on board + hand >= 5;
   with fewer it is a 1/5 that does nothing) > Battletide Alchemist / Master Apothecary (vanilla bodies
   as modelled -- their prevention is a deferral -- but Clerics, so they feed Prophet) > Fiend Hunter /
   Leonin Relic-Warder / Soltari Visionary / Glowrider / Mother of Runes (vanilla-as-modelled
   Clerics; Glowrider also taxes our own Well).
   Distance-to-playable orders ties: a card castable from board+hand mana sheds after one that is not.
3. **Enablers**: Well of Lost Dreams, kept only after a threat floor of 2 (a Well with no lifegain on
   board draws nothing).
4. No combo-piece bucket: Prophet's 10 life and Speaker's Angels are payoffs on the threat rank, not
   pieces.

Validation once approved: rule-vs-searched labels at the evidence config (zero visible-info regret),
then the suite tiers on the accept flow (non-inferiority). Given 0.0025 sheds/game, expect byte-identity
on nearly every row.

### Mulligan profile -- exhaustive keep table ADOPTED (2026-12-04, `logs/clerics/s5final/mullgen.log`)
`mullgen.sh run decks/Clerics` (recipe `fast`, R=30) on PGO src tree 350ca4d6. The settings screen picked
generation at **d1 b1** (rho 0.9954, fidelity 1.000 >= 0.990, 0.10x the play cost) and recorded **K = 16**
in `Clerics.profile.json`. Generation took 7 h 50 m (11:33-19:23 UTC): 91,902 entries, 99,256 sub-cells,
bottoming_enabled = true.

| gate | arms | delta | seeds better | t |
|---|---|---|---|---|
| keep | static 5.3922 -> exh 5.0317 | **-0.3605 t** | 4/4 (early stop) | -24.0 |
| confounded bottoming | lookahead 5.1318 -> exh 5.1074 | **-0.0244 t** | 16/16 | -8.6 |

**VALIDATION PASSED.** The ground truth was rebaselined in all three tiers. Every changed game was attributed
with `test/keep_adoption_attribution.py`; both replays reproduced their baselines.
* Smoke: 815 changed games (770 different mulligan count, 43 different bottom, 2 order-only). Zero unexplained.
* Regression: 1,293 changed games (1,216 count, 74 bottom, 2 order-only), plus one unexplained game, d3
  s2002 gi11 (win turn 5 on both sides, digest moved). Replayed singly with `MTG_EXHAUSTIVE_BOTTOM=0`, it
  reproduces the table-OFF digest, so it is the bottoming method's residue on later play, not a leak.
* Overnight: 6,339 changed games (5,905 count, 407 bottom, 27 order-only). Zero unexplained. The play rows are
  about 0.3 t faster, for example d5 s4004 5.424 -> 5.132.

Row sizing: Clerics already meets the Hinata floor in every tier (overnight d5 4x500 vs 4x425), so no resize.
Next: the value leaf (`valueleaf.sh run decks/Clerics`), after this lands.

### Value leaf -- ADOPTED by `valueleaf.sh` (2026-12-04, `logs/vlq_clerics/`, `logs/clerics/vleaf/run.log`)
One `valueleaf.sh run decks/Clerics`, 04:32-11:45 UTC on the PGO build of src 902b1c9d (keep table live).
Pipeline per `.claude/skills/value-leaf.md`; every decision is in `logs/vlq_clerics/DECISIONS.txt`.
* **Phase E (shape A/B vs the live no-sidecar play, 8 seeds x 1,000 paired games, cost in units):** all four
  shapes pass the "cheaper and not notably worse" rule -- staged +0.00012 (0.72x), nlesc -0.00013 (0.71x),
  nlfit +0.00012 (0.60x), emul +0.00037 (0.90x). E.5 installed nlfit (cheapest).
* **Trust d5 (held-out):** ON-OFF +0.00038 turns (one-sided 95% bound +0.00099 <= tol 0.0020), 0.73x
  cost -> ACCEPTED, promoted into the staged sidecar's `value_trust_depth`.
* **Phase E.7 play-setting grid (208 jobs x 1,000 games; live = d5 b20):** the script picked `staged_d5b20` --
  the staged shape (learned leaf, trust d5) at the existing d5 / 20 ms, +0.00113 turns (t +2.05, seeds 1/5/2
  better/worse/tied), 0.80x units. **The USER chose `staged_d6b30` instead** (2026-12-04, *"staged_d6b30 sounds
  better of those options"*): the same staged shape played at **d6 / 30 ms, +0.00000 turns at 0.88x units** -- no
  quality cost at all, against the pick's small (t +2.05) loss. Byte-identical / refused: d5b20 (= live), beam
  (not engaging). Trades the rule leaves to the USER (quality better, cost more; all t ~ -0.8, i.e. inside
  noise): d5b30 / d5b40 -0.00025 at 1.12x / 1.21x; nlesc d5b30..d6b40 -0.00025 at 1.08-1.49x; emul
  -0.00025..-0.00038 at 1.8-2.0x. Recommendation: none of the trades.
* E.6 escalation-skip allowance: none (headroom 0.0% < 4%). E.8: skipped (learned shape).
* Shipped as `decks/Clerics/Clerics.value.json` = the E.7 variant `staged_d6b30` (value_play d6 / 30 ms; the
  script's d5b20 install is kept as `logs/vlq_clerics/playset/Clerics.value.staged_d5b20.installed.json`).
  Every clerics / clerics2hg d5 suite row (all three tiers) re-tuned b20 -> b30 so the play rows test what ships.
  It changes play: smoke + regression GT re-accepted for clerics / clerics2hg on the rebased tree.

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

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-12-03)

`verify_deck.py decks/Clerics/Clerics.cod --write-ledger` -> **PASS**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 19 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 983 cards match snapshot (cost/PT/types/keywords); 22 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | PASS | yes | in all 3 suite tiers with GT (clerics) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 6 type(s) wired (emitter + GUI): bounce, creature_type, dig, sacrifice, target, x_value |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/190 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Clerics is regression key `clerics` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
_none_ -- every blocking gate is green or already signed off.

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Mother of Runes: Activated protection NOT modelled -- goldfish-inert deferral, user-approved 2026-10-05. Activating is weakly DOMINATED by not activating on every DEBT axis here: Damage -- nothing deals damage to our creatures (passive opponent; deck has no self-damage; Worldfire is wish-unreachable). Enchant/Equip -- protection from colour C can only HURT us: our C-coloured Auras fall off (SBA 704.5m) and can no longer be cast on / attached to it, including via Bruna's attack trigger ('Aura cards that could enchant it'); colourless Lightning Greaves and colourless Eldrazi Conscription are unaffected. Knocking an Aura into the graveyard so Bruna can return it is never better than leaving it on the battlefield, because Bruna's trigger already attaches ANY NUMBER of battlefield Auras to her at no cost; no Aura in the list has a beneficial ETB (Colossification's ETB TAPS the enchanted creature) or a leaves/dies trigger; and no Aura ever lowers power (Almost Perfect sets base 9/10, above every creature's base). Block -- the opponent never blocks (Indrik Umbra's lure has nothing to force). Targeting -- the opponent never targets; only our own targeting is affected, again harmfully. The activation also costs Mother's tap, i.e. her 1-power attack. Choosing a colour no object of ours has makes it an exact no-op, so 'never activate' loses nothing.
- coverage deferral -- Soul Warden: any_creature_enters_lifegain 1 -- fires for every OTHER creature entering on EITHER side (including the deck's own gift tokens entering under the opponent). Our lifegain is not itself damage, but it is NOT inert either: it is a resource vs our own pain/shock/fetch life costs, and in a deck with a 'whenever you gain life' watcher (Ajani's Pridemate / Voice of the Blessed / Archangel of Thune / Heliod) each trigger is its OWN life-gain event (CR 119.10) routed through the shared GainLife hook -- so it converts straight into board presence.
- coverage deferral -- Fiend Hunter: TWO LINKED TRIGGERS (CR 607.2a) on the Oblivion Ring machinery (etb_exile_nonland_until_leaves), narrowed by etb_exile_until_leaves_types ["Creature"
- coverage deferral -- Master Apothecary: Activated prevention NOT modelled -- PROVISIONAL goldfish-inert deferral (USER sign-off owed; Mother of Runes / Maze of Ith precedent). Activating is weakly DOMINATED by not activating. The only damage this engine ever deals here is OUR combat damage: the passive opponent never attacks, blocks, casts or deals damage, its scheduled spawns are vanilla P/T bodies, and the list has no self-damage (Westvale Abbey PAYS life, which is not damage). So a shield on us or our creatures does nothing, and a shield on the opponent only prevents our own damage: a slower kill, and with Heliod's lifelink grant or Ormendahl's lifelink it also loses the life gain that feeds Voice of the Blessed / Well of Lost Dreams / Heliod / Speaker of the Heavens. The cost (tap an untapped Cleric; no {T} symbol, so a summoning-sick Cleric qualifies) only removes an attacker or one of the Clerics Ancestor's Prophet's tap-five cost or Speaker's {T} needs, and nothing in the list triggers on or rewards a creature becoming tapped. 'Never activate' loses nothing.
- coverage deferral -- Battletide Alchemist: Prevention replacement NOT modelled -- PROVISIONAL goldfish-inert deferral (USER sign-off owed). The 'you may' is our choice. The only damage ever dealt to a player is OUR damage to the opponent (the passive opponent never attacks, casts or deals damage; the list has no self-damage), and preventing it is never better: a slower kill, and lost lifelink gain from Heliod's grant or Ormendahl. Declining every time is exact play; the 3/4 Cleric body is fully modelled.
- coverage deferral -- Leonin Relic-Warder: Same linked-exile machinery as Fiend Hunter (etb_exile_nonland_until_leaves + etb_exile_until_leaves_types ["Artifact","Enchantment"
- coverage deferral -- Soltari Visionary: Shadow: Keyword::Shadow, an INERT evasion tag (the Fear / Landwalk precedent). It restricts blocking only (CR 702.28b); nothing blocks anywhere in this engine, and Visionary never needs to block because the opponent never attacks. Damage trigger NOT modelled -- PROVISIONAL (USER sign-off owed): it can never have a legal target. The opponent only ever controls lands from the 50-list pool (none is an enchantment; Ancient Den and Tree of Tales are artifact lands) and vanilla scheduled spawn creatures, and nothing in this list gives the opponent an enchantment. The trigger would be removed from the stack for lack of a target (CR 603.3d). A deck that gives the opponent an enchantment (e.g. an Enchanted Evening list, where every permanent is one) would need it modelled.
- coverage deferral -- Orzhov Basilica: Karoo bounce land: enters tapped, makes 2 mana ({W}{B}: ONE OF EACH colour per tap, never two of either -- ManaPayment's Karoo bundle), and on ETB returns one of your lands to hand (BounceKarooLand prefers a tapped land so no mana is lost this turn; the returned land must be replayed, the real tempo cost).
- coverage deferral -- Soul's Attendant: any_creature_enters_lifegain 1 -- identical model to Soul Warden; fires for every OTHER creature entering on EITHER side (our casts, our tokens, the opponent's scheduled spawns), and never for itself. The 'you may' is ALWAYS TAKEN (same convention as Suture Priest): the passive opponent has no lifegain-hate, life_self MORE-dominates in the search prune, and every declined trigger would be a lost +1/+1 counter on Ajani's Pridemate / Voice of the Blessed and a lost Archangel of Thune pump -- so declining is provably dominated, not a searched branch. Each Attendant's gain is its OWN life-gain event (CR 119.10) routed through the shared GainLife hook: 4 Attendants + 4 Wardens on one creature entering = 8 separate gains = 8 lifegain triggers, not one gain of 8.
- coverage deferral -- Glowrider: noncreature_spell_tax 1 (the Thalia, Guardian of Thraben param). SYMMETRIC: each permanent with it, under ANY controller, adds {1} generic to every noncreature spell, applied to the raw cost in EffectiveSpellCost before reducers (CR 601.2f), in the executor and the rollout alike. It binds OUR noncreature spells; in Clerics that is only Well of Lost Dreams ({4} -> {5} per Glowrider). Heliod, Sun-Crowned is a creature card off the battlefield (the God devotion clause applies only on the battlefield), so its cast is untaxed. Activated abilities (Westvale Abbey, Heliod's lifelink grant), Well's {X} trigger payment and land plays are not casts and are untaxed. The opponent-facing half is inert (the opponent never casts).
- coverage deferral -- Well of Lost Dreams: lifegain_may_pay_draw: one trigger per Well per life-gain EVENT (CR 119.10), resolved in the shared FireLifegainWatchers from the one GainLife hook, so the executor and the rollout stay in lockstep. The payment is settled AFTER the watcher walk (no permanent moves mid-walk). X is generic and paid with TapForCostDirect(for_creature=false), so Cavern of Souls pays only {C}; Glowrider taxes the Well's CAST ({5}), never the trigger (an ability). Several Wells on one event are folded to one total (identical triggers, nothing between them; CR 119.10 caps each at the amount gained). X IS SEARCHED: a main-phase pin (Plan::mihail_pay_choice, its uint8 slot k = the X budget injected at the k-th Well event of the plan's apply; an unspent budget carries to the next event) fanned at every predicted life-gain group's first event, X = 1..min(mana, gain); a combat pin (Plan::well_combat_pay, the total X over the combat's lifelink events). Unpinned = decline inside the search window; beyond the horizon (a greedy playout plan's PaySpare) it pays the largest X that keeps the rest of the line payable. Drawn cards open the site-10 put-in-hand breakpoint, so they are castable in the same main; cards drawn in combat open the Clerics provider's post-combat main. Human play: x_value kind lifegain_draw (0..min(gained, affordable)). [PARTIAL: an UPKEEP gain (an opponent spawn entering at our untap under Soul Warden) is DECLINED -- no next-upkeep pin yet (disclosed).
- coverage deferral -- Voice of the Blessed: lifegain_self_counters 1 -- the SAME param as Ajani's Pridemate and the Ajani, Strength of the Pride token (identical oracle sentence); fires ONCE PER LIFE-GAIN EVENT via the shared GainLife hook (CR 119.10), so 2 Soul Wardens on one creature entering = 2 counters, not 1. The two counter-threshold clauses are MODELLED (2026-09-08, user: 'it will look wrong in the viewer'): counter_threshold_flying_vigilance 4 / counter_threshold_indestructible 10 are layer-6 keyword grants re-evaluated at the counter chokepoints (RefreshCounterThresholdKeywords, called from AddPlusCounters / AnnihilateCounters) and toggled on the permanent's own Card copy, so Combat.cpp's attack-tap (vigilance: it attacks untapped from the 4th counter), the lethal-damage SBA (indestructible) and the viewer's board labels read the live keyword. Continuously checked (CR 611.3): counters removed (-1/-1 annihilation) drop the keywords again. Outcome-inert vs the passive goldfish opponent (no blockers for flying to beat, no damage or destroy effect for indestructible to stop, nothing that wants Voice tapped for vigilance to matter) but no longer a disclosed partial.
- coverage deferral -- Speaker of the Heavens: The ability rides Sliver Hive's tap_token_* family (Action::Kind::TapForTokenPay, viewer verb taptoken=<source>) with an ALL-ZERO cost "{0}": the {T} is the whole cost, and both payers (the rollout's TapForCostDirect and the executor's TapForCost) return true on it while tapping nothing (pinned by test_speaker_of_the_heavens.cpp). ONE legality predicate, TapTokenSourceLive (SpellEffects.h), is read by the enumeration AND re-checked before anything is paid at both apply sites (rollout and executor), so the worlds agree by construction: untapped; CanTapNow -- summoning sickness applies (CR 302.6), haste would lift it; and the RELATIVE life restriction life >= gamesetup::StartingLife() + tap_token_min_life_above_start (7), never a literal 27 -- a 2HG job (shared team life 30) needs 37, per the 2020-06-23 ruling (CR 602.5b: checked when activating). 'Only as a sorcery' holds by construction (CollectActions runs only in main phases with an empty stack). The token is a 4/4 WHITE Angel with Flying (tap_token_color / tap_token_keywords, passed to CreateToken) and enters summoning sick. Flying is inert (nothing blocks), populated for faithfulness; the colour is LOAD-BEARING: Dragonfire Blade's per-colour equip discount reads it, so equip onto the Angel costs {3} (EquipTargetColorCount now reads a token's own colour -- it read 0 for every token before). Vigilance and lifelink are printed keywords read by the shared combat core in both worlds. A double striker's lifelink is ONE gain of 2xP rather than two events of P: the same life total, which is all this card reads; event-count inert in the Colossus Hammer list (no 'whenever you gain life' card); Clerics' per-event readers (Voice of the Blessed, Heliod, Well of Lost Dreams) see each lifelink combat-damage event once, and no Clerics card grants double strike. THE POST-COMBAT WINDOW: the life comes from lifelink, i.e. IN COMBAT, and the deck plays no second main, so 'attack with the vigilant Speaker, then tap it' was unfindable. ColossusHammerProvider opens a RESTRICTED post-combat main (RestrictedSecondMainLive / RestrictedSecondMainAdmits, the Angels Giada shape; lever MTG_SPEAKER_M2, heurarm SPEAKER_M2, DEFAULT ON, PROVISIONAL -- main 1 vs main 2 is the USER's call): it opens only when a source with tap_token_min_life_above_start > 0 passes TapTokenSourceLive after combat, and its whole menu is those activations (the search still branches: pass, or each live Speaker). It removes nothing the single-main deck could find before, and nothing else this list owns is created in combat. The main-1 activation stays enumerated -- the search weighs tapping now against Speaker's own attack; there is no main-1 prune. The life gate is re-read INSIDE a main: CollectActivationKeys carries kActTapTokenLive for a source passing TapTokenSourceLive, and PlanOpensBreakpoint marks breakpoint site 9 (MTG_BP_SPEAKER_GATE, DEFAULT ON) for a plan holding a life-gaining action while an own untapped, able-to-tap Speaker is below its gate, so a gain earlier in the same main (Martyr of Sands' sacrifice, a Soul Warden trigger on a creature cast, Ancestor's Prophet's +10) re-plans the rest of that main onto the Angel. In the Colossus Hammer list life otherwise rises only in combat (no main-phase lifegain, no life payment), so the breakpoint never arms there; in Clerics it arms routinely (Soul Warden / Soul's Attendant / Auriok Champion triggers on a creature cast, Ancestor's Prophet's +10), confirmed by the 2026-12-02 claude-play sweep (seeds 50004, 50011, 50016). Viewer: taptoken=Speaker of the Heavens; a plain cast=Speaker of the Heavens while a copy is in hand and one is on the battlefield means the HAND cast (CheckLine's hand-cast mirror), so the three copies stay unambiguous.
- coverage deferral -- Auriok Champion: Protection from black and from red is INERT on all four DEBT axes here: Damage -- nothing on either side deals damage (passive opponent never attacks/casts; its spawns are vanilla bodies; the deck has no burn); Enchant/Equip -- the deck runs zero Auras and zero Equipment, and colored protection would not stop a colourless Equipment anyway (unlike Progenitus' protection_from_everything, which DOES block one, CR 702.6b); Block -- the opponent never blocks; Target -- the opponent never targets, and every targeting source in this deck (Heliod, Sun-Crowned's counter trigger; Unexpectedly Absent) is WHITE, so this creature remains a legal Heliod target. Deliberately NOT given protection_from_everything: that would wrongly exclude it from Heliod's targets. The current list has no black or red permanent at all (the archived v1 list's Orzhov Basilica produced {B}, which was irrelevant anyway -- mana is not a source). Trigger: any_creature_enters_lifegain 1, the same model as Soul Warden -- fires for every OTHER creature entering on EITHER side, including the passive opponent's spawn tokens. The 'you may' is ALWAYS TAKEN (strictly beneficial: nothing here punishes life gain and every point feeds Pridemate/Voice/Archangel/Heliod/Serra Ascendant), a disclosed auto-decision, not a surfaced choice -- same treatment as Suture Priest. Each copy is its own trigger: the list's 3 Champions = 3 SEPARATE 1-life events per creature entering (CR 119.10; the archived v1 list ran 4).
- coverage deferral -- Heliod, Sun-Crowned: Devotion-gated creature-ness = creature_requires_devotion 5 + devotion_color "W", a LAYER-4 type-changing static evaluated by RefreshDevotionCreatures at the shared battlefield-membership chokepoints (enter cascade top, every death, the legend rule, exile/tuck, loyalty death, and both turn-start resyncs). It toggles CardType::Creature on the PERMANENT's own Card copy, so all existing IsCreature() sites become correct at once. DevotionTo counts Heliod's own {W} (CR 700.5) and hybrid pips both ways. Ordering is load-bearing: the refresh runs ABOVE FireEtbWatchers' IsCreature() gate, so a Heliod entering into devotion>=5 DOES fire Soul Warden and one entering below 5 does not (CR 603.6d + the printed ruling); when a later permanent lifts devotion to 5 Heliod flips on WITHOUT entering, so no enter watcher fires. Summoning sickness needs no new code -- entered_this_turn tracks control duration and clears at turn start (CR 302.6), so a Heliod that turns on turns after it landed may attack; is_animated is deliberately NOT reused because it would grant haste. Lifegain trigger = lifegain_target_own_counter, fired once per life-gaining EVENT by the shared GainLife hook (printed ruling: two lifelink attackers = two events; one 3-life gain = one event; 'for each' = one event; 2 Soul Wardens on one entrant = two events). Target is a RESOLUTION heuristic returning ONE pick (DefaultLifegainCounterTarget: the highest-power own creature that can still attack this turn, else the highest-power own creature; tie-break lowest m_number) rather than a searched branch: this deck produces 5-15 gain events per turn, so branching is a Cartesian explosion -- disclosed 6a; MTG_UNPRUNED does not open it. Human play picks off the board from every legal creature-or-enchantment, Heliod included -- legal (printed ruling: it can target itself) but dead value while it is not a creature. Activated ability = lifelink_grant_cost {1}{W}, PermAbilityMode::GrantLifelink: no {T}, no sacrifice, so repeatable within a turn and bounded only by mana (the Drain/ExileTop/IceCounter shape); it functions at devotion < 5 (printed ruling: a God's abilities work whether or not it is a creature). K capped by the count of OTHER own attack-eligible creatures lacking lifelink; the grant rides an until-EOT temp_lifelink flag on Permanent, cleared at both cleanup sites and folded into the sim key only when set; autonomous target = highest-power such attacker (human: board click over every other creature). Castable-and-activatable in ONE phase: a Heliod cast this turn with {1}{W} still open reaches the grant through breakpoint site 9 (post-entry activation), guarded by test/scenarios/critter_heliod_post_entry_lifelink_grant.json. Lifelink is NOT goldfish-inert here: each lifelink damage event is a life-gain event, which is a Heliod/Pridemate/Voice counter and an Archangel team pump. PARTIAL: Indestructible is wired (the lethal-damage SBA and both destroy effects read it) but structurally inert vs a passive opponent that never blocks, attacks, or casts removal. PARTIAL: the 'loses the creature type God' and 'removed from combat if it stops being a creature' halves of the type-changing static are unmodelled -- nothing reads the God subtype, and devotion can only fall if one of our own permanents leaves, which this opponent cannot cause.
- coverage deferral -- Cavern of Souls: Produces {C} plus all five colours; the colours pay only CREATURE spells (colored_creature_only) of the CHOSEN TYPE (colored_creature_chosen_type, 2026-12-02 for Clerics, whose Heliod, Sun-Crowned is a God, not a Cleric). The as-enters choice is made at every entry route (ResolveCcoChosenType): the deck's provider names the type (the generic pick is the deck's dominant creature subtype -- a provider one-option prune, surfaced per deck), and human play offers the `creature_type` menu (every creature type the deck carries, provider pick default) whenever some listed type is not an identity. IDENTITY FOLD: when every creature card the controller has (every zone, sideboard included) carries the chosen type, nothing is stored and the land stays 'any creature' -- exact, so mono-tribal lists (Slivers, Goblins, Elves, Beasts, Minotaur, Soldiers) are unchanged. Otherwise the type is stored on the permanent and every payer honours it (greedy payer, backtracker, flow oracle, payment oracle, exact order walk, mana cache key; the whole-turn batch prepay declines to the per-cast payer when a creature cast in the batch lacks the type). {C} pays anything. The uncounterable clause is not modelled -- inert: the passive opponent never counters.
- coverage deferral -- Ancestor's Prophet: PermAbilityMode::TapSubtypeLifegain (tap_subtype_cost_count 5 / tap_subtype_cost_subtype Cleric / tap_subtype_lifegain 10). NO {T} in the cost (CR 302.6 restricts only {T}/{Q} abilities), so summoning-sick Clerics and this creature itself may pay -- a Prophet cast this turn can tap itself (hand-source variants, needs_cast_mask bit0). WHICH five is a SEARCHED axis shared with Captivating Vampire's steal (StealTapSpec count vectors over identity classes, one variant per vector; within a class the lowest-numbered bodies tap -- an identity fold); the cost is paid by the one shared payer PayTapSubtypeCost inside ApplyPermAbility in both trailing passes. Classification difference from the steal: a body whose only {T} ability is a life-gated token ability (Speaker of the Heavens below its gate) is filed WITH the live-{T} bodies, because this +10 is exactly what lifts the gate -- otherwise the identity fold could tap the Speaker the gain is for. ONE GainLife(10) = ONE life-gain event (CR 119.10): Voice of the Blessed and Heliod each trigger once. A second activation in the same main (ten or more untapped Clerics) comes through breakpoint site 9 (activation key kActTapSubtypeLive = floor(untapped Clerics / 5)). Both mains, no main-1 prune; ClericsProvider opens a restricted post-combat main while an activation is live (MTG_CLERICS_PROPHET_M2, PROVISIONAL). Human play: tapgain=<source>, then the five bodies as board-click target prompts at resolution. PARTIAL (disclosed): no in-combat activation window (tapping vigilant attackers after they are declared, before damage) -- the engine has no such window for this ability; main 2 after combat covers every body that did not attack.
- coverage deferral -- Westvale Abbey: TRANSFORMING DFC, FRONT FACE (Westvale Abbey // Ormendahl, Profane Prince); listed under the front name as in every zone but the battlefield (CR 712.8). MANA: {C}. TOKEN: Sliver Hive's tap_token family (Action::Kind::TapForTokenPay, viewer verb taptoken=Westvale Abbey): the {T} is paid BEFORE the {5}, so the Abbey never funds itself; 'Pay 1 life' is part of the cost (tap_token_life_cost 1), legal only at life >= 1 (CR 119.4) -- one predicate, TapTokenSourceLive, read by the enumeration and both apply sites, which subtract the life after the mana. The token is a 1/1 WHITE AND BLACK Human Cleric (Prophet fodder, a Cleric for Cavern's chosen type), entering summoning-sick. TRANSFORM: PermAbilityMode::TapSacTransform (tap_sac_transform_cost {5} / _count 5 / _back_name / _untap) -- NOT transform_back_name, which would emit Bloodline Keeper's {T}-less transform. WHICH five creatures is SEARCHED: one variant per distinct count vector over FULL-identity readiness classes (a body's whole state minus tapped / new, times its readiness), with the SOUND readiness dominance fold (never a ready copy while a weaker copy of the same body is left over); no width cap, no 'weakest five' pick in the engine; within a class the lowest-numbered bodies go (an identity fold). Tokens, Ormendahl (the other Abbey's) and tapped or sick creatures are all legal. The five are sacrificed SIMULTANEOUSLY (SacrificeTogether): every one leaves before any cascade, so a Fiend Hunter among them returns its card only after all five are gone and a Soul Warden sacrificed in the same cost never sees it enter. Then the land transforms IN PLACE (same object, CR 712.8 / 701.28 -- not an entering: no Warden / Champion / Voice trigger) and untaps; Ormendahl has haste, so it may attack the turn the Abbey was played. A second Ormendahl meets the legend rule at once (LegendRuleSbaCheckpoint). Both mains, no main-1 prune; ClericsProvider opens its restricted post-combat main for a payable Abbey activation (MTG_CLERICS_WESTVALE_M2, PROVISIONAL), so 'attack with everything, then sacrifice five that attacked' is findable. Creatures added earlier in the same main (casts, tokens) reach the transform through breakpoint site 9 (activation key kActTapSacTransform = floor(own creatures / 5)). Human play: transform=Westvale Abbey, then five `sacrifice` board clicks. PARTIAL (disclosed): no opponent-end-step window for either ability (the token is identical there; the transform at end step would let surviving Wardens gain from the opponent's spawns -- a small edge main 2 gives up).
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
- allowlisted divergence -- Westvale Abbey [keywords]: Transforming DFC (Westvale Abbey // Ormendahl, Profane Prince): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Lifelink, Indestructible,
- allowlisted divergence -- Ormendahl, Profane Prince [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- oracle_text advisory -- Dauntless Dourbark: oracle_text diverges (similarity 0.68); scryfall="Dauntless Dourbark's power and toughness are each equal to the number of Forests you control plus the number o
- oracle_text advisory -- Timber Protector: oracle_text diverges (similarity 0.46); scryfall='Other Treefolk creatures you control get +1/+1.
Other Treefolk and Forests you control have indestructible.'
- oracle_text advisory -- Heartwood Storyteller: oracle_text diverges (similarity 0.66); scryfall="Whenever a player casts a noncreature spell, each of that player's opponents may draw a card."
- oracle_text advisory -- Great Oak Guardian: oracle_text diverges (similarity 0.58); scryfall='Flash (You may cast this spell any time you could cast an instant.)
Reach
When this creature enters, creatur
- oracle_text advisory -- Lord of the Undead: oracle_text diverges (similarity 0.50); scryfall='Other Zombie creatures get +1/+1.
{1}{B}, {T}: Return target Zombie card from your graveyard to your hand.'
- oracle_text advisory -- Lord of the Accursed: oracle_text diverges (similarity 0.48); scryfall='Other Zombies you control get +1/+1.
{1}{B}, {T}: All Zombies gain menace until end of turn.'
- oracle_text advisory -- Gravecrawler: oracle_text diverges (similarity 0.57); scryfall="This creature can't block.
You may cast this card from your graveyard as long as you control a Zombie."
- oracle_text advisory -- Deeproot Pilgrimage: oracle_text diverges (similarity 0.55); scryfall='Whenever one or more nontoken Merfolk you control become tapped, create a 1/1 blue Merfolk creature token with
- oracle_text advisory -- Svyelun of Sea and Sky: oracle_text diverges (similarity 0.73); scryfall='Svyelun has indestructible as long as you control at least two other Merfolk.
Whenever Svyelun attacks, draw 
- oracle_text advisory -- Wanderwine Prophets: oracle_text diverges (similarity 0.11); scryfall='Champion a Merfolk (When this enters, sacrifice it unless you exile another Merfolk you control. When this lea
- oracle_text advisory -- Arid Mesa: oracle_text diverges (similarity 0.43); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Plains card, put it onto the battl
- oracle_text advisory -- Decimator of the Provinces: oracle_text diverges (similarity 0.22); scryfall="Emerge {6}{G}{G}{G} (You may cast this spell by sacrificing a creature and paying the emerge cost reduced by t
- oracle_text advisory -- End-Raze Forerunners: oracle_text diverges (similarity 0.15); scryfall='Vigilance, trample, haste
When this creature enters, other creatures you control get +2/+2 and gain vigilance
- oracle_text advisory -- Flinthoof Boar: oracle_text diverges (similarity 0.17); scryfall='This creature gets +1/+1 as long as you control a Mountain.
{R}: This creature gains haste until end of turn.
- oracle_text advisory -- Herald of Ilharg: oracle_text diverges (similarity 0.24); scryfall='Trample
Whenever you cast a creature spell, put two +1/+1 counters on this creature. If that spell has mana v
- oracle_text advisory -- Herald's Horn: oracle_text diverges (similarity 0.26); scryfall="As this artifact enters, choose a creature type.
Creature spells you cast of the chosen type cost {1} less to
- oracle_text advisory -- Ilharg, the Raze-Boar: oracle_text diverges (similarity 0.21); scryfall="Trample
Whenever Ilharg attacks, you may put a creature card from your hand onto the battlefield tapped and a
- oracle_text advisory -- Raggadragga, Goreguts Boss: oracle_text diverges (similarity 0.23); scryfall='Each creature you control with a mana ability gets +2/+2.
Whenever a creature you control with a mana ability
- oracle_text advisory -- Gideon, Ally of Zendikar: oracle_text diverges (similarity 0.10); scryfall='+1: Until end of turn, Gideon becomes a 5/5 Human Soldier Ally creature with indestructible that\'s still a pl
- oracle_text advisory -- Basri, Tomorrow's Champion: oracle_text diverges (similarity 0.15); scryfall="{W}, {T}, Exert Basri: Create a 1/1 white Cat creature token with lifelink. (An exerted creature won't untap d
- oracle_text advisory -- Goblin Guide: oracle_text diverges (similarity 0.60); scryfall="Haste
Whenever this creature attacks, defending player reveals the top card of their library. If it's a land 
- oracle_text advisory -- Light Up the Stage: oracle_text diverges (similarity 0.69); scryfall='Spectacle {R} (You may cast this spell for its spectacle cost rather than its mana cost if an opponent lost li
- oracle_text advisory -- Crystalline Sliver: oracle_text diverges (similarity 0.61); scryfall="All Slivers have shroud. (They can't be the targets of spells or abilities.)"
- oracle_text advisory -- Galerider Sliver: oracle_text diverges (similarity 0.41); scryfall='Sliver creatures you control have flying.'
- oracle_text advisory -- Striking Sliver: oracle_text diverges (similarity 0.31); scryfall='Sliver creatures you control have first strike. (They deal combat damage before creatures without first strike
- oracle_text advisory -- Cloudshredder Sliver: oracle_text diverges (similarity 0.48); scryfall='Sliver creatures you control have flying and haste.'
- oracle_text advisory -- Hibernation Sliver: oracle_text diverges (similarity 0.49); scryfall='All Slivers have "Pay 2 life: Return this permanent to its owner\'s hand."'
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.23); scryfall="As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Unclaimed Territory: oracle_text diverges (similarity 0.15); scryfall='As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Secluded Courtyard: oracle_text diverges (similarity 0.21); scryfall='As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Mutavault: oracle_text diverges (similarity 0.56); scryfall="{T}: Add {C}.
{1}: This land becomes a 2/2 creature with all creature types until end of turn. It's still a l
- oracle_text advisory -- Aether Vial: oracle_text diverges (similarity 0.35); scryfall='At the beginning of your upkeep, you may put a charge counter on this artifact.
{T}: You may put a creature c
- oracle_text advisory -- Reliquary Tower: oracle_text diverges (similarity 0.44); scryfall='You have no maximum hand size.
{T}: Add {C}.'
- oracle_text advisory -- Dwarven Hold: oracle_text diverges (similarity 0.23); scryfall='This land enters tapped.
You may choose not to untap this land during your untap step.
At the beginning of y
- oracle_text advisory -- Mercadian Bazaar: oracle_text diverges (similarity 0.26); scryfall='This land enters tapped.
{T}: Put a storage counter on this land.
{T}, Remove any number of storage counters
- oracle_text advisory -- Rushwood Grove: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Put a storage counter on this land.
{T}, Remove any number of storage counters
- oracle_text advisory -- Hollow Trees: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped.
You may choose not to untap this land during your untap step.
At the beginning of y
- oracle_text advisory -- Tinder Farm: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.
{T}: Add {G}.
{T}, Sacrifice this land: Add {R}{W}.'
- oracle_text advisory -- Maze of Ith: oracle_text diverges (similarity 0.23); scryfall='{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creat
- oracle_text advisory -- Drop of Honey: oracle_text diverges (similarity 0.26); scryfall="At the beginning of your upkeep, destroy the creature with the least power. It can't be regenerated. If two or
- oracle_text advisory -- Fall of the Titans: oracle_text diverges (similarity 0.19); scryfall='Surge {X}{R} (You may cast this spell for its surge cost if you or a teammate has cast another spell this turn
- oracle_text advisory -- Temple of Epiphany: oracle_text diverges (similarity 0.60); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Thundering Falls: oracle_text diverges (similarity 0.63); scryfall='({T}: Add {U} or {R}.)
This land enters tapped.
When this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Land's Edge: oracle_text diverges (similarity 0.51); scryfall='Discard a card: If the discarded card was a land card, this enchantment deals 2 damage to target player or pla
- oracle_text advisory -- Throes of Chaos: oracle_text diverges (similarity 0.06); scryfall='Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland card tha
- oracle_text advisory -- Tournament Grounds: oracle_text diverges (similarity 0.37); scryfall='{T}: Add {C}.
{T}: Add {R}, {W}, or {B}. Spend this mana only to cast a Knight or Equipment spell.'
- oracle_text advisory -- Dauntless Bodyguard: oracle_text diverges (similarity 0.55); scryfall='As this creature enters, choose another creature you control.
Sacrifice this creature: The chosen creature ga
- oracle_text advisory -- Venerable Knight: oracle_text diverges (similarity 0.52); scryfall='When this creature dies, put a +1/+1 counter on target Knight you control.'
- oracle_text advisory -- Acclaimed Contender: oracle_text diverges (similarity 0.45); scryfall='When this creature enters, if you control another Knight, look at the top five cards of your library. You may 
- oracle_text advisory -- Knight Exemplar: oracle_text diverges (similarity 0.27); scryfall='First strike (This creature deals combat damage before creatures without first strike.)
Other Knight creature
- oracle_text advisory -- Valiant Knight: oracle_text diverges (similarity 0.18); scryfall='Other Knights you control get +1/+1.
{3}{W}{W}: Knights you control gain double strike until end of turn.'
- oracle_text advisory -- Kinsbaile Cavalier: oracle_text diverges (similarity 0.05); scryfall='Knight creatures you control have double strike.'
- oracle_text advisory -- Marshal of Zhalfir: oracle_text diverges (similarity 0.49); scryfall='Other Knights you control get +1/+1.
{W}{U}, {T}: Tap another target creature.'
- oracle_text advisory -- Haytham Kenway: oracle_text diverges (similarity 0.53); scryfall='Protection from Assassins
Other Knights you control get +2/+2 and have protection from Assassins.
When Hayth
- oracle_text advisory -- Adeline, Resplendent Cathar: oracle_text diverges (similarity 0.76); scryfall="Vigilance
Adeline's power is equal to the number of creatures you control.
Whenever you attack, for each opp
- oracle_text advisory -- Accorder Paladin: oracle_text diverges (similarity 0.33); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)'
- oracle_text advisory -- Silverblade Paladin: oracle_text diverges (similarity 0.25); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Niv-Mizzet, the Firemind: oracle_text diverges (similarity 0.16); scryfall='Flying
Whenever you draw a card, Niv-Mizzet deals 1 damage to any target.
{T}: Draw a card.'
- oracle_text advisory -- Niv-Mizzet, Parun: oracle_text diverges (similarity 0.23); scryfall="This spell can't be countered.
Flying
Whenever you draw a card, Niv-Mizzet deals 1 damage to any target.
Wh
- oracle_text advisory -- Curiosity: oracle_text diverges (similarity 0.16); scryfall='Enchant creature
Whenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Tandem Lookout: oracle_text diverges (similarity 0.38); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Hero of Bladehold: oracle_text diverges (similarity 0.50); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)
When
- oracle_text advisory -- Windswept Heath: oracle_text diverges (similarity 0.18); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Plains card, put it onto the battlef
- oracle_text advisory -- Marsh Flats: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Swamp card, put it onto the battlefi
- oracle_text advisory -- Bloodstained Mire: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Mountain card, put it onto the battle
- oracle_text advisory -- Wooded Foothills: oracle_text diverges (similarity 0.27); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Forest card, put it onto the battl
- oracle_text advisory -- Grove of the Burnwillows: oracle_text diverges (similarity 0.20); scryfall='{T}: Add {C}.
{T}: Add {R} or {G}. Each opponent gains 1 life.'
- oracle_text advisory -- Ignoble Hierarch: oracle_text diverges (similarity 0.56); scryfall='Exalted (Whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn.)
{T}: Add
- oracle_text advisory -- Skyshroud Cutter: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 5 life."
- oracle_text advisory -- Plague Drone: oracle_text diverges (similarity 0.70); scryfall='Flying
Rot Fly — If an opponent would gain life, that player loses that much life instead.'
- oracle_text advisory -- Aria of Flame: oracle_text diverges (similarity 0.78); scryfall='When this enchantment enters, each opponent gains 10 life.
Whenever you cast an instant or sorcery spell, put
- oracle_text advisory -- Fiery Justice: oracle_text diverges (similarity 0.54); scryfall='Fiery Justice deals 5 damage divided as you choose among any number of targets. Target opponent gains 5 life.'
- oracle_text advisory -- Swords to Plowshares: oracle_text diverges (similarity 0.17); scryfall='Exile target creature. Its controller gains life equal to its power.'
- oracle_text advisory -- Invigorate: oracle_text diverges (similarity 0.52); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have an opponent gain 3 life.
Target
- oracle_text advisory -- Reverent Silence: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 6 life.

- oracle_text advisory -- Idyllic Tutor: oracle_text diverges (similarity 0.30); scryfall='Search your library for an enchantment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Enlightened Tutor: oracle_text diverges (similarity 0.32); scryfall='Search your library for an artifact or enchantment card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Forbidden Orchard: oracle_text diverges (similarity 0.22); scryfall='{T}: Add one mana of any color.
Whenever you tap this land for mana, target opponent creates a 1/1 colorless 
- oracle_text advisory -- Reflecting Pool: oracle_text diverges (similarity 0.26); scryfall='{T}: Add one mana of any type that a land you control could produce.'
- oracle_text advisory -- Izzet Signet: oracle_text diverges (similarity 0.05); scryfall='{1}, {T}: Add {U}{R}.'
- oracle_text advisory -- Ponder: oracle_text diverges (similarity 0.14); scryfall='Look at the top three cards of your library, then put them back in any order. You may shuffle.
Draw a card.'
- oracle_text advisory -- Preordain: oracle_text diverges (similarity 0.27); scryfall='Scry 2, then draw a card. (To scry 2, look at the top two cards of your library, then put any number of them o
- oracle_text advisory -- Expressive Iteration: oracle_text diverges (similarity 0.45); scryfall='Look at the top three cards of your library. Put one of them into your hand, put one of them on the bottom of 
- oracle_text advisory -- Crackle with Power: oracle_text diverges (similarity 0.17); scryfall='Crackle with Power deals five times X damage to each of up to X targets.'
- oracle_text advisory -- Remand: oracle_text diverges (similarity 0.12); scryfall="Counter target spell. If that spell is countered this way, put it into its owner's hand instead of into that p
- oracle_text advisory -- Memory Lapse: oracle_text diverges (similarity 0.69); scryfall="Counter target spell. If that spell is countered this way, put it on top of its owner's library instead of int
- oracle_text advisory -- Distorting Wake: oracle_text diverges (similarity 0.34); scryfall="Return X target nonland permanents to their owners' hands."
- oracle_text advisory -- Icy Blast: oracle_text diverges (similarity 0.64); scryfall="Tap X target creatures.
Ferocious — If you control a creature with power 4 or greater, those creatures don't 
- oracle_text advisory -- Hinata, Dawn-Crowned: oracle_text diverges (similarity 0.31); scryfall='Flying, trample
Spells you cast cost {1} less to cast for each target.
Spells your opponents cast cost {1} m
- oracle_text advisory -- Izzet Boilerworks: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {U}{
- oracle_text advisory -- Orzhov Basilica: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {W}{
- oracle_text advisory -- Soulfire Eruption: oracle_text diverges (similarity 0.28); scryfall="Choose any number of target creatures, planeswalkers, and/or players. For each of them, exile the top card of 
- oracle_text advisory -- Magma Opus: oracle_text diverges (similarity 0.46); scryfall='Magma Opus deals 4 damage divided as you choose among any number of targets. Tap two target permanents. Create
- oracle_text advisory -- Reality Spasm: oracle_text diverges (similarity 0.20); scryfall='Choose one —
• Tap X target permanents.
• Untap X target permanents.'
- oracle_text advisory -- Ornithopter of Paradise: oracle_text diverges (similarity 0.13); scryfall='Flying
{T}: Add one mana of any color.'
- oracle_text advisory -- Gamble: oracle_text diverges (similarity 0.22); scryfall='Search your library for a card, put that card into your hand, discard a card at random, then shuffle.'
- oracle_text advisory -- Irencrag Feat: oracle_text diverges (similarity 0.10); scryfall='Add seven {R}. You can cast only one more spell this turn.'
- oracle_text advisory -- Pyretic Ritual: oracle_text diverges (similarity 0.05); scryfall='Add {R}{R}{R}.'
- oracle_text advisory -- Seething Song: oracle_text diverges (similarity 0.08); scryfall='Add {R}{R}{R}{R}{R}.'
- oracle_text advisory -- Desperate Ritual: oracle_text diverges (similarity 0.18); scryfall="Add {R}{R}{R}.
Splice onto Arcane {1}{R} (As you cast an Arcane spell, you may reveal this card from your han
- oracle_text advisory -- Dragonlord Kolaghan: oracle_text diverges (similarity 0.53); scryfall='Flying, haste
Other creatures you control have haste.
Whenever an opponent casts a creature or planeswalker 
- oracle_text advisory -- Karrthus, Tyrant of Jund: oracle_text diverges (similarity 0.37); scryfall='Flying, haste
When Karrthus enters, gain control of all Dragons, then untap all Dragons.
Other Dragon creatu
- oracle_text advisory -- Ruby Medallion: oracle_text diverges (similarity 0.17); scryfall='Red spells you cast cost {1} less to cast.'
- oracle_text advisory -- Lotus Bloom: oracle_text diverges (similarity 0.23); scryfall='Suspend 3—{0} (Rather than cast this card from your hand, pay {0} and exile it with three time counters on it.
- oracle_text advisory -- Rite of Flame: oracle_text diverges (similarity 0.21); scryfall='Add {R}{R}, then add {R} for each card named Rite of Flame in each graveyard.'
- oracle_text advisory -- Scourge of Valkas: oracle_text diverges (similarity 0.32); scryfall='Flying
Whenever this creature or another Dragon you control enters, it deals X damage to any target, where X 
- oracle_text advisory -- Lathliss, Dragon Queen: oracle_text diverges (similarity 0.31); scryfall='Flying
Whenever another nontoken Dragon you control enters, create a 5/5 red Dragon creature token with flyin
- oracle_text advisory -- Utvara Hellkite: oracle_text diverges (similarity 0.24); scryfall='Flying
Whenever a Dragon you control attacks, create a 6/6 red Dragon creature token with flying.'
- oracle_text advisory -- Dragonstorm: oracle_text diverges (similarity 0.16); scryfall='Search your library for a Dragon permanent card, put it onto the battlefield, then shuffle.
Storm (When you c
- oracle_text advisory -- Apex of Power: oracle_text diverges (similarity 0.15); scryfall='Exile the top seven cards of your library. Until end of turn, you may cast spells from among them.
If this sp
- oracle_text advisory -- Slippery Bogle: oracle_text diverges (similarity 0.41); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Gladecover Scout: oracle_text diverges (similarity 0.76); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Kor Spiritdancer: oracle_text diverges (similarity 0.53); scryfall='This creature gets +2/+2 for each Aura attached to it.
Whenever you cast an Aura spell, you may draw a card.'
- oracle_text advisory -- Light-Paws, Emperor's Voice: oracle_text diverges (similarity 0.74); scryfall='Whenever an Aura you control enters, if you cast it, you may search your library for an Aura card with mana va
- oracle_text advisory -- Ethereal Armor: oracle_text diverges (similarity 0.33); scryfall='Enchant creature
Enchanted creature gets +1/+1 for each enchantment you control and has first strike.'
- oracle_text advisory -- Rancor: oracle_text diverges (similarity 0.68); scryfall="Enchant creature
Enchanted creature gets +2/+0 and has trample.
When this Aura is put into a graveyard from 
- oracle_text advisory -- Daybreak Coronet: oracle_text diverges (similarity 0.35); scryfall='Enchant creature with another Aura attached to it
Enchanted creature gets +3/+3 and has first strike, vigilan
- oracle_text advisory -- Armadillo Cloak: oracle_text diverges (similarity 0.77); scryfall='Enchant creature
Enchanted creature gets +2/+2 and has trample.
Whenever enchanted creature deals damage, yo
- oracle_text advisory -- Hyena Umbra: oracle_text diverges (similarity 0.52); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has first strike.
Umbra armor (If enchanted creature woul
- oracle_text advisory -- Spirit Mantle: oracle_text diverges (similarity 0.66); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has protection from creatures.'
- oracle_text advisory -- Spider Umbra: oracle_text diverges (similarity 0.40); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has reach. (It can block creatures with flying.)
Umbra ar
- oracle_text advisory -- Ancestral Mask: oracle_text diverges (similarity 0.59); scryfall='Enchant creature
Enchanted creature gets +2/+2 for each other enchantment on the battlefield.'
- oracle_text advisory -- Alpha Authority: oracle_text diverges (similarity 0.54); scryfall="Enchant creature
Enchanted creature has hexproof and can't be blocked by more than one creature."
- oracle_text advisory -- Gryff's Boon: oracle_text diverges (similarity 0.75); scryfall='Enchant creature
Enchanted creature gets +1/+0 and has flying.
{3}{W}: Return this card from your graveyard 
- oracle_text advisory -- Audacity: oracle_text diverges (similarity 0.59); scryfall="Enchant creature
Enchanted creature gets +2/+0 and has trample. (It can deal excess combat damage to the play
- oracle_text advisory -- All That Glitters: oracle_text diverges (similarity 0.57); scryfall='Enchant creature
Enchanted creature gets +1/+1 for each artifact and/or enchantment you control.'
- oracle_text advisory -- Spirit Link: oracle_text diverges (similarity 0.47); scryfall='Enchant creature (Target a creature as you cast this. This card enters attached to that creature.)
Whenever e
- oracle_text advisory -- Lion Umbra: oracle_text diverges (similarity 0.77); scryfall='Enchant modified creature (Equipment, Auras its controller controls, and counters are modifications.)
Enchant
- oracle_text advisory -- Brushland: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{T}: Add {G} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Branchloft Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Darkbore Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {B}.'
- oracle_text advisory -- Goblin King: oracle_text diverges (similarity 0.31); scryfall='Other Goblins get +1/+1 and have mountainwalk.'
- oracle_text advisory -- Goblin Chieftain: oracle_text diverges (similarity 0.41); scryfall='Haste (This creature can attack and {T} as soon as it comes under your control.)
Other Goblin creatures you c
- oracle_text advisory -- Goblin Warchief: oracle_text diverges (similarity 0.52); scryfall='Goblin spells you cast cost {1} less to cast.
Goblins you control have haste.'
- oracle_text advisory -- Goblin Piledriver: oracle_text diverges (similarity 0.43); scryfall="Protection from blue (This creature can't be blocked, targeted, dealt damage, or enchanted by anything blue.)\
- oracle_text advisory -- Goblin Matron: oracle_text diverges (similarity 0.66); scryfall='When this creature enters, you may search your library for a Goblin card, reveal that card, put it into your h
- oracle_text advisory -- Mogg War Marshal: oracle_text diverges (similarity 0.56); scryfall='Echo {1}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Siege-Gang Commander: oracle_text diverges (similarity 0.58); scryfall='When this creature enters, create three 1/1 red Goblin creature tokens.
{1}{R}, Sacrifice a Goblin: This crea
- oracle_text advisory -- Skirk Prospector: oracle_text diverges (similarity 0.31); scryfall='Sacrifice a Goblin: Add {R}.'
- oracle_text advisory -- Krenko, Mob Boss: oracle_text diverges (similarity 0.43); scryfall='{T}: Create X 1/1 red Goblin creature tokens, where X is the number of Goblins you control.'
- oracle_text advisory -- Pashalik Mons: oracle_text diverges (similarity 0.52); scryfall='Whenever Pashalik Mons or another Goblin you control dies, Pashalik Mons deals 1 damage to any target.
{3}{R}
- oracle_text advisory -- Rundvelt Hordemaster: oracle_text diverges (similarity 0.36); scryfall="Other Goblins you control get +1/+1.
Whenever this creature or another Goblin you control dies, exile the top
- oracle_text advisory -- Goblin Lackey: oracle_text diverges (similarity 0.56); scryfall='Whenever this creature deals damage to a player, you may put a Goblin permanent card from your hand onto the b
- oracle_text advisory -- Muxus, Goblin Grandee: oracle_text diverges (similarity 0.46); scryfall='When Muxus enters, reveal the top six cards of your library. Put all Goblin creature cards with mana value 5 o
- oracle_text advisory -- Goblin Chainwhirler: oracle_text diverges (similarity 0.24); scryfall='First strike
When this creature enters, it deals 1 damage to each opponent and each creature and planeswalker
- oracle_text advisory -- Twinshot Sniper: oracle_text diverges (similarity 0.50); scryfall='Reach
When this creature enters, it deals 2 damage to any target.
Channel — {1}{R}, Discard this card: It de
- oracle_text advisory -- Stingscourger: oracle_text diverges (similarity 0.71); scryfall="Echo {3}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Hunted Phantasm: oracle_text diverges (similarity 0.34); scryfall="This creature can't be blocked.
When this creature enters, target opponent creates five 1/1 red Goblin creatu
- oracle_text advisory -- Suture Priest: oracle_text diverges (similarity 0.49); scryfall='Whenever another creature you control enters, you may gain 1 life.
Whenever a creature an opponent controls e
- oracle_text advisory -- Massacre Wurm: oracle_text diverges (similarity 0.38); scryfall='When this creature enters, creatures your opponents control get -2/-2 until end of turn.
Whenever a creature 
- oracle_text advisory -- Soul Warden: oracle_text diverges (similarity 0.15); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- Essence Warden: oracle_text diverges (similarity 0.24); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- City of Brass: oracle_text diverges (similarity 0.13); scryfall='Whenever this land becomes tapped, it deals 1 damage to you.
{T}: Add one mana of any color.'
- oracle_text advisory -- Defense of the Heart: oracle_text diverges (similarity 0.43); scryfall='At the beginning of your upkeep, if an opponent controls three or more creatures, sacrifice this enchantment, 
- oracle_text advisory -- Sylvan Scrying: oracle_text diverges (similarity 0.47); scryfall='Search your library for a land card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Crop Rotation: oracle_text diverges (similarity 0.42); scryfall='As an additional cost to cast this spell, sacrifice a land.
Search your library for a land card, put that car
- oracle_text advisory -- Varchild's War-Riders: oracle_text diverges (similarity 0.58); scryfall='Cumulative upkeep—Have an opponent create a 1/1 red Survivor creature token. (At the beginning of your upkeep,
- oracle_text advisory -- Azorius Chancery: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {W}{
- oracle_text advisory -- Tree of Tales: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Misty Rainforest: oracle_text diverges (similarity 0.15); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Island card, put it onto the battlef
- oracle_text advisory -- Verdant Catacombs: oracle_text diverges (similarity 0.26); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Forest card, put it onto the battlefi
- oracle_text advisory -- Scalding Tarn: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for an Island or Mountain card, put it onto the batt
- oracle_text advisory -- Cosmic Spider-Man: oracle_text diverges (similarity 0.33); scryfall='Flying, first strike, trample, lifelink, haste
At the beginning of combat on your turn, other Spiders you con
- oracle_text advisory -- Mana Cannons: oracle_text diverges (similarity 0.44); scryfall='Whenever you cast a multicolored spell, this enchantment deals X damage to any target, where X is the number o
- oracle_text advisory -- Ancient Cornucopia: oracle_text diverges (similarity 0.43); scryfall="Whenever you cast a spell that's one or more colors, you may gain 1 life for each of that spell's colors. Do t
- oracle_text advisory -- Two-Headed Hellkite: oracle_text diverges (similarity 0.26); scryfall='Flying, menace, haste
Whenever this creature attacks, draw two cards.'
- oracle_text advisory -- Progenitus: oracle_text diverges (similarity 0.28); scryfall="Protection from everything
If Progenitus would be put into a graveyard from anywhere, reveal Progenitus and s
- oracle_text advisory -- Faeburrow Elder: oracle_text diverges (similarity 0.36); scryfall='Vigilance
This creature gets +1/+1 for each color among permanents you control.
{T}: For each color among pe
- oracle_text advisory -- Bloom Tender: oracle_text diverges (similarity 0.52); scryfall='Vivid — {T}: For each color among permanents you control, add one mana of that color.'
- oracle_text advisory -- Deathrite Shaman: oracle_text diverges (similarity 0.46); scryfall='{T}: Exile target land card from a graveyard. Add one mana of any color. (Activate only as an instant.)
{B}, 
- oracle_text advisory -- Lightning Greaves: oracle_text diverges (similarity 0.18); scryfall="Equipped creature has haste and shroud. (It can't be the target of spells or abilities.)
Equip {0}"
- oracle_text advisory -- Maelstrom Archangel: oracle_text diverges (similarity 0.31); scryfall='Flying
Whenever this creature deals combat damage to a player, you may cast a spell from your hand without pa
- oracle_text advisory -- Jared Carthalion: oracle_text diverges (similarity 0.60); scryfall="+1: Create a 3/3 Kavu creature token with trample that's all colors.
−3: Choose up to two target creatures. F
- oracle_text advisory -- Nicol Bolas, Planeswalker: oracle_text diverges (similarity 0.21); scryfall="+3: Destroy target noncreature permanent.
−2: Gain control of target creature.
−9: Nicol Bolas deals 7 damag
- oracle_text advisory -- Oko, Thief of Crowns: oracle_text diverges (similarity 0.42); scryfall='+2: Create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token: You gain 3 life.")
+1: Targ
- oracle_text advisory -- Garth One-Eye: oracle_text diverges (similarity 0.34); scryfall="{T}: Choose a card name that hasn't been chosen from among Disenchant, Braingeyser, Terror, Shivan Dragon, Reg
- oracle_text advisory -- Black Lotus: oracle_text diverges (similarity 0.36); scryfall='{T}, Sacrifice this artifact: Add three mana of any one color.'
- oracle_text advisory -- Braingeyser: oracle_text diverges (similarity 0.03); scryfall='Target player draws X cards.'
- oracle_text advisory -- Terror: oracle_text diverges (similarity 0.32); scryfall="Destroy target nonartifact, nonblack creature. It can't be regenerated."
- oracle_text advisory -- Shivan Dragon: oracle_text diverges (similarity 0.32); scryfall='Flying
{R}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Regrowth: oracle_text diverges (similarity 0.46); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Unite the Coalition: oracle_text diverges (similarity 0.21); scryfall="Choose five. You may choose the same mode more than once.
• Target permanent phases out.
• Target player dra
- oracle_text advisory -- Disenchant: oracle_text diverges (similarity 0.21); scryfall='Destroy target artifact or enchantment.'
- oracle_text advisory -- Mirrorwing Dragon: oracle_text diverges (similarity 0.42); scryfall='Flying
Whenever a player casts an instant or sorcery spell that targets only this creature, that player copie
- oracle_text advisory -- Zada, Hedron Grinder: oracle_text diverges (similarity 0.57); scryfall='Whenever you cast an instant or sorcery spell that targets only Zada, copy that spell for each other creature 
- oracle_text advisory -- Goblin Instigator: oracle_text diverges (similarity 0.32); scryfall='When this creature enters, create a 1/1 red Goblin creature token.'
- oracle_text advisory -- Fists of Flame: oracle_text diverges (similarity 0.36); scryfall="Draw a card. Until end of turn, target creature gains trample and gets +1/+0 for each card you've drawn this t
- oracle_text advisory -- Luxurious Libation: oracle_text diverges (similarity 0.24); scryfall='Target creature gets +X/+X until end of turn. Create a 1/1 green and white Citizen creature token.'
- oracle_text advisory -- Fortifying Draught: oracle_text diverges (similarity 0.33); scryfall='You gain 2 life. Target creature gets +X/+X until end of turn, where X is the amount of life you gained this t
- oracle_text advisory -- Gold Rush: oracle_text diverges (similarity 0.36); scryfall='Create a Treasure token. Until end of turn, up to one target creature gets +2/+2 for each Treasure you control
- oracle_text advisory -- Ancestral Anger: oracle_text diverges (similarity 0.52); scryfall='Target creature gains trample and gets +X/+0 until end of turn, where X is 1 plus the number of cards named An
- oracle_text advisory -- Oracle's Restoration: oracle_text diverges (similarity 0.10); scryfall='Target creature you control gets +1/+1 until end of turn. You draw a card and gain 1 life.'
- oracle_text advisory -- Expedite: oracle_text diverges (similarity 0.29); scryfall='Target creature gains haste until end of turn.
Draw a card.'
- oracle_text advisory -- Impolite Entrance: oracle_text diverges (similarity 0.18); scryfall='Target creature gains trample and haste until end of turn.
Draw a card.'
- oracle_text advisory -- Scale the Heights: oracle_text diverges (similarity 0.49); scryfall='Put a +1/+1 counter on up to one target creature. You gain 2 life. You may play an additional land this turn.\
- oracle_text advisory -- Twinflame: oracle_text diverges (similarity 0.42); scryfall="Strive — This spell costs {2}{R} more to cast for each target beyond the first.
Choose any number of target c
- oracle_text advisory -- Gruul Turf: oracle_text diverges (similarity 0.39); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {R}{
- oracle_text advisory -- Kazandu Refuge: oracle_text diverges (similarity 0.50); scryfall='This land enters tapped.
When this land enters, you gain 1 life.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Rootbound Crag: oracle_text diverges (similarity 0.43); scryfall='This land enters tapped unless you control a Mountain or a Forest.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Colossus Hammer: oracle_text diverges (similarity 0.25); scryfall='Equipped creature gets +10/+10 and loses flying.
Equip {8} ({8}: Attach to target creature you control. Equip
- oracle_text advisory -- Loxodon Warhammer: oracle_text diverges (similarity 0.36); scryfall='Equipped creature gets +3/+0 and has trample and lifelink.
Equip {3}'
- oracle_text advisory -- Shadowspear: oracle_text diverges (similarity 0.54); scryfall='Equipped creature gets +1/+1 and has trample and lifelink.
{1}: Permanents your opponents control lose hexpro
- oracle_text advisory -- Grafted Wargear: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +3/+2.
Whenever this Equipment becomes unattached from a permanent, sacrifice that per
- oracle_text advisory -- O-Naginata: oracle_text diverges (similarity 0.49); scryfall='This Equipment can be attached only to a creature with power 3 or greater.
Equipped creature gets +3/+0 and h
- oracle_text advisory -- Ancient Den: oracle_text diverges (similarity 0.02); scryfall='{T}: Add {W}.'
- oracle_text advisory -- Bone Saw: oracle_text diverges (similarity 0.29); scryfall='Equipped creature gets +1/+0.
Equip {1} ({1}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Paradise Mantle: oracle_text diverges (similarity 0.10); scryfall='Equipped creature has "{T}: Add one mana of any color."
Equip {1}'
- oracle_text advisory -- Cathar's Shield: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +0/+3 and has vigilance.
Equip {3} ({3}: Attach to target creature you control. Equip 
- oracle_text advisory -- Accorder's Shield: oracle_text diverges (similarity 0.23); scryfall="Equipped creature gets +0/+3 and has vigilance. (Attacking doesn't cause it to tap.)
Equip {3} ({3}: Attach t
- oracle_text advisory -- Kite Shield: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +0/+3.
Equip {3} ({3}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Spidersilk Net: oracle_text diverges (similarity 0.22); scryfall='Equipped creature gets +0/+2 and has reach. (It can block creatures with flying.)
Equip {2} ({2}: Attach to t
- oracle_text advisory -- Golem-Skin Gauntlets: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+0 for each Equipment attached to it.
Equip {2} ({2}: Attach to target creature you
- oracle_text advisory -- Skateboard: oracle_text diverges (similarity 0.19); scryfall='When this Equipment enters, tap target permanent.
Equipped creature gets +1/+0 and has haste.
Equip {1} ({1}
- oracle_text advisory -- Dragonfire Blade: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +2/+2 and has hexproof from monocolored.
Equip {4}. This ability costs {1} less to act
- oracle_text advisory -- Deconstruction Hammer: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+1 and has "{3}, {T}, Sacrifice Deconstruction Hammer: Destroy target artifact or en
- oracle_text advisory -- Sram, Senior Edificer: oracle_text diverges (similarity 0.08); scryfall='Whenever you cast an Aura, Equipment, or Vehicle spell, draw a card.'
- oracle_text advisory -- Cid, Freeflier Pilot: oracle_text diverges (similarity 0.13); scryfall='Equipment and Vehicle spells you cast cost {1} less to cast.
Jump — During your turn, Cid has flying.
{2}, {
- oracle_text advisory -- Sigarda's Aid: oracle_text diverges (similarity 0.14); scryfall='You may cast Aura and Equipment spells as though they had flash.
Whenever an Equipment you control enters, yo
- oracle_text advisory -- Dwalin, Weaponmaster: oracle_text diverges (similarity 0.12); scryfall='First strike
Whenever Dwalin enters or attacks, put a hone counter on each Equipment you control. (Each hone 
- oracle_text advisory -- Ardenn, Intrepid Archaeologist: oracle_text diverges (similarity 0.17); scryfall='At the beginning of combat on your turn, you may attach any number of Auras and Equipment you control to targe
- oracle_text advisory -- Umezawa's Jitte: oracle_text diverges (similarity 0.47); scryfall="Whenever equipped creature deals combat damage, put two charge counters on Umezawa's Jitte.
Remove a charge c
- oracle_text advisory -- Kor Duelist: oracle_text diverges (similarity 0.43); scryfall='As long as this creature is equipped, it has double strike. (It deals both first-strike and regular combat dam
- oracle_text advisory -- Puresteel Paladin: oracle_text diverges (similarity 0.34); scryfall='Whenever an Equipment you control enters, you may draw a card.
Metalcraft — Equipment you control have equip 
- oracle_text advisory -- Balan, Wandering Knight: oracle_text diverges (similarity 0.30); scryfall='First strike
Balan has double strike as long as two or more Equipment are attached to it.
{1}{W}: Attach all
- oracle_text advisory -- Armored Skyhunter: oracle_text diverges (similarity 0.49); scryfall='Flying
Whenever this creature attacks, look at the top six cards of your library. You may put an Aura or Equi
- oracle_text advisory -- Kemba, Kha Regent: oracle_text diverges (similarity 0.34); scryfall='At the beginning of your upkeep, create a 2/2 white Cat creature token for each Equipment attached to Kemba.'
- oracle_text advisory -- Stoneforge Mystic: oracle_text diverges (similarity 0.44); scryfall='When this creature enters, you may search your library for an Equipment card, reveal it, put it into your hand
- oracle_text advisory -- Unexpectedly Absent: oracle_text diverges (similarity 0.28); scryfall="Put target nonland permanent into its owner's library just beneath the top X cards of that library."
- oracle_text advisory -- Boros Garrison: oracle_text diverges (similarity 0.34); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {R}{
- oracle_text advisory -- Elvish Archdruid: oracle_text diverges (similarity 0.38); scryfall='Other Elf creatures you control get +1/+1.
{T}: Add {G} for each Elf you control.'
- oracle_text advisory -- Priest of Titania: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {G} for each Elf on the battlefield.'
- oracle_text advisory -- Immaculate Magistrate: oracle_text diverges (similarity 0.16); scryfall='{T}: Put a +1/+1 counter on target creature for each Elf you control.'
- oracle_text advisory -- Joraga Warcaller: oracle_text diverges (similarity 0.31); scryfall='Multikicker {1}{G} (You may pay an additional {1}{G} any number of times as you cast this spell.)
This creatu
- oracle_text advisory -- Allosaurus Shepherd: oracle_text diverges (similarity 0.22); scryfall="This spell can't be countered.
Green spells you control can't be countered.
{4}{G}{G}: Until end of turn, ea
- oracle_text advisory -- Taunting Elf: oracle_text diverges (similarity 0.13); scryfall='All creatures able to block this creature do so.'
- oracle_text advisory -- Elvish Clancaller: oracle_text diverges (similarity 0.33); scryfall='Other Elves you control get +1/+1.
{4}{G}{G}, {T}: Search your library for a card named Elvish Clancaller, pu
- oracle_text advisory -- Galadhrim Brigade: oracle_text diverges (similarity 0.32); scryfall='Squad {1}{G} (As an additional cost to cast this spell, you may pay {1}{G} any number of times. When this crea
- oracle_text advisory -- Leaf-Crowned Visionary: oracle_text diverges (similarity 0.22); scryfall='Other Elves you control get +1/+1.
Whenever you cast an Elf spell, you may pay {G}. If you do, draw a card.'
- oracle_text advisory -- Marwyn, the Nurturer: oracle_text diverges (similarity 0.31); scryfall="Whenever another Elf you control enters, put a +1/+1 counter on Marwyn.
{T}: Add an amount of {G} equal to Ma
- oracle_text advisory -- Arbor Elf: oracle_text diverges (similarity 0.03); scryfall='{T}: Untap target Forest.'
- oracle_text advisory -- Wirewood Lodge: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{G}, {T}: Untap target Elf.'
- oracle_text advisory -- Worldly Tutor: oracle_text diverges (similarity 0.41); scryfall='Search your library for a creature card, reveal it, then shuffle and put the card on top.'
- oracle_text advisory -- Mirri's Guile: oracle_text diverges (similarity 0.44); scryfall='At the beginning of your upkeep, you may look at the top three cards of your library, then put them back in an
- oracle_text advisory -- Call of the Wild: oracle_text diverges (similarity 0.52); scryfall="{2}{G}{G}: Reveal the top card of your library. If it's a creature card, put it onto the battlefield. Otherwis
- oracle_text advisory -- Hornet Queen: oracle_text diverges (similarity 0.41); scryfall='Flying, deathtouch
When this creature enters, create four 1/1 green Insect creature tokens with flying and de
- oracle_text advisory -- Terastodon: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may destroy up to three target noncreature permanents. For each permanent put i
- oracle_text advisory -- Elderscale Wurm: oracle_text diverges (similarity 0.53); scryfall='Trample
When this creature enters, if your life total is less than 7, your life total becomes 7.
As long as 
- oracle_text advisory -- Craterhoof Behemoth: oracle_text diverges (similarity 0.44); scryfall='Haste
When this creature enters, creatures you control gain trample and get +X/+X until end of turn, where X 
- oracle_text advisory -- Worldspine Wurm: oracle_text diverges (similarity 0.39); scryfall="Trample
When this creature dies, create three 5/5 green Wurm creature tokens with trample.
When Worldspine W
- oracle_text advisory -- Vaultborn Tyrant: oracle_text diverges (similarity 0.47); scryfall="Trample
Whenever this creature or another creature you control with power 4 or greater enters, you gain 3 lif
- oracle_text advisory -- Natural Order: oracle_text diverges (similarity 0.38); scryfall='As an additional cost to cast this spell, sacrifice a green creature.
Search your library for a green creatur
- oracle_text advisory -- Turntimber Symbiosis: oracle_text diverges (similarity 0.45); scryfall='Look at the top seven cards of your library. You may put a creature card from among them onto the battlefield.
- oracle_text advisory -- Boros Reckoner: oracle_text diverges (similarity 0.12); scryfall='Whenever this creature is dealt damage, it deals that much damage to any target.
{R/W}: This creature gains f
- oracle_text advisory -- Burning-Fist Minotaur: oracle_text diverges (similarity 0.12); scryfall='First strike
{1}{R}, Discard a card: This creature gets +2/+0 until end of turn.'
- oracle_text advisory -- Deathbellow Raider: oracle_text diverges (similarity 0.16); scryfall='This creature attacks each combat if able.
{2}{B}: Regenerate this creature.'
- oracle_text advisory -- Fanatic of Mogis: oracle_text diverges (similarity 0.39); scryfall='When this creature enters, it deals damage to each opponent equal to your devotion to red. (Each {R} in the ma
- oracle_text advisory -- Gnarled Scarhide: oracle_text diverges (similarity 0.34); scryfall="Bestow {3}{B} (If you cast this card for its bestow cost, it's an Aura spell with enchant creature. It becomes
- oracle_text advisory -- Kragma Warcaller: oracle_text diverges (similarity 0.33); scryfall='Minotaur creatures you control have haste.
Whenever a Minotaur you control attacks, it gets +2/+0 until end o
- oracle_text advisory -- Neheb, the Worthy: oracle_text diverges (similarity 0.25); scryfall='First strike
Other Minotaurs you control have first strike.
As long as you have one or fewer cards in hand, 
- oracle_text advisory -- Rageblood Shaman: oracle_text diverges (similarity 0.35); scryfall='Trample
Other Minotaur creatures you control get +1/+1 and have trample.'
- oracle_text advisory -- Ragemonger: oracle_text diverges (similarity 0.45); scryfall='Minotaur spells you cast cost {B}{R} less to cast. This effect reduces only the amount of colored mana you pay
- oracle_text advisory -- Rakdos Carnarium: oracle_text diverges (similarity 0.36); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {B}{
- oracle_text advisory -- Sethron, Hurloon General: oracle_text diverges (similarity 0.34); scryfall='Whenever Sethron or another nontoken Minotaur you control enters, create a 2/3 red Minotaur creature token.
{
- oracle_text advisory -- Slaughter-Priest of Mogis: oracle_text diverges (similarity 0.21); scryfall='Whenever you sacrifice a permanent, this creature gets +2/+0 until end of turn.
{2}, Sacrifice another creatu
- oracle_text advisory -- Atsushi, the Blazing Sky: oracle_text diverges (similarity 0.43); scryfall='Flying, trample
When Atsushi dies, choose one —
• Exile the top two cards of your library. Until the end of 
- oracle_text advisory -- Inferno of the Star Mounts: oracle_text diverges (similarity 0.35); scryfall="This spell can't be countered.
Flying, haste
{R}: Inferno of the Star Mounts gets +1/+0 until end of turn. W
- oracle_text advisory -- Dragon Tempest: oracle_text diverges (similarity 0.34); scryfall='Whenever a creature you control with flying enters, it gains haste until end of turn.
Whenever a Dragon you c
- oracle_text advisory -- Urza's Incubator: oracle_text diverges (similarity 0.15); scryfall='As this artifact enters, choose a creature type.
Creature spells of the chosen type cost {2} less to cast.'
- oracle_text advisory -- Mind Stone: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.
{1}, {T}, Sacrifice this artifact: Draw a card.'
- oracle_text advisory -- Fire Diamond: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.
{T}: Add {R}.'
- oracle_text advisory -- Dragonspeaker Shaman: oracle_text diverges (similarity 0.15); scryfall='Dragon spells you cast cost {2} less to cast.'
- oracle_text advisory -- Glorybringer: oracle_text diverges (similarity 0.46); scryfall="Flying, haste
You may exert this creature as it attacks. When you do, it deals 4 damage to target non-Dragon 
- oracle_text advisory -- Haven of the Spirit Dragon: oracle_text diverges (similarity 0.32); scryfall='{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana only to cast a Dragon creature spell.
{2}, {T}
- oracle_text advisory -- Nest Invader: oracle_text diverges (similarity 0.27); scryfall='When this creature enters, create a 0/1 colorless Eldrazi Spawn creature token. It has "Sacrifice this token: 
- oracle_text advisory -- Young Pyromancer: oracle_text diverges (similarity 0.28); scryfall='Whenever you cast an instant or sorcery spell, create a 1/1 red Elemental creature token.'
- oracle_text advisory -- Undercellar Myconid: oracle_text diverges (similarity 0.39); scryfall='Whenever this creature enters or dies, create a 1/1 green Saproling creature token.
{T}: Add one mana of any 
- oracle_text advisory -- Frontline Heroism: oracle_text diverges (similarity 0.39); scryfall='When this enchantment enters, create a 1/1 red Soldier creature token with haste.
Whenever you cast a spell t
- oracle_text advisory -- Adarkar Wastes: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.
{T}: Add {W} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Caves of Koilos: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {W} or {B}. This land deals 1 damage to you.'
- oracle_text advisory -- Yavimaya Coast: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {G} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Llanowar Wastes: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {B} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Conservatory: oracle_text diverges (similarity 0.64); scryfall='This land enters tapped.
{T}: Add {G} or {W}.
{4}, {T}: Investigate. (Create a Clue token. It\'s an artifact
- oracle_text advisory -- Shivan Gorge: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}{R}, {T}: Shivan Gorge deals 1 damage to each opponent.'
- oracle_text advisory -- Mariposa Military Base: oracle_text diverges (similarity 0.26); scryfall='You may have this land enter tapped. If you do, you get two rad counters.
{T}: Add {C}.
{5}, {T}: Draw a car
- oracle_text advisory -- Eldrazi Displacer: oracle_text diverges (similarity 0.47); scryfall="Devoid (This card has no color.)
{2}{C}: Exile another target creature, then return it to the battlefield tap
- oracle_text advisory -- Emiel the Blessed: oracle_text diverges (similarity 0.48); scryfall="{3}: Exile another target creature you control, then return it to the battlefield under its owner's control.

- oracle_text advisory -- Cloud of Faeries: oracle_text diverges (similarity 0.25); scryfall='Flying
When this creature enters, untap up to two lands.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Peregrine Drake: oracle_text diverges (similarity 0.22); scryfall='Flying
When this creature enters, untap up to five lands.'
- oracle_text advisory -- Wild Growth: oracle_text diverges (similarity 0.50); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Cryptolith Rite: oracle_text diverges (similarity 0.05); scryfall='Creatures you control have "{T}: Add one mana of any color."'
- oracle_text advisory -- Overgrowth: oracle_text diverges (similarity 0.61); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional {G}{G}.'
- oracle_text advisory -- Fertile Ground: oracle_text diverges (similarity 0.49); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional one mana of any co
- oracle_text advisory -- Trace of Abundance: oracle_text diverges (similarity 0.34); scryfall="Enchant land
Enchanted land has shroud. (It can't be the target of spells or abilities.)
Whenever enchanted 
- oracle_text advisory -- Training Grounds: oracle_text diverges (similarity 0.49); scryfall="Activated abilities of creatures you control cost {2} less to activate. This effect can't reduce the mana in t
- oracle_text advisory -- Eladamri's Call: oracle_text diverges (similarity 0.61); scryfall='Search your library for a creature card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Stroke of Genius: oracle_text diverges (similarity 0.04); scryfall='Target player draws X cards.'
- oracle_text advisory -- Vexing Shusher: oracle_text diverges (similarity 0.05); scryfall="This spell can't be countered.
{R/G}: Target spell can't be countered."
- oracle_text advisory -- Essence Depleter: oracle_text diverges (similarity 0.13); scryfall='Devoid (This card has no color.)
{1}{C}: Target opponent loses 1 life and you gain 1 life. ({C} represents co
- oracle_text advisory -- Dimensional Infiltrator: oracle_text diverges (similarity 0.14); scryfall="Devoid (This card has no color.)
Flash
Flying
{1}{C}: Target opponent exiles the top card of their library.
- oracle_text advisory -- Living Wish: oracle_text diverges (similarity 0.08); scryfall='You may reveal a creature or land card you own from outside the game and put it into your hand. Exile Living W
- oracle_text advisory -- Aether Hub: oracle_text diverges (similarity 0.08); scryfall='When this land enters, you get {E} (an energy counter).
{T}: Add {C}.
{T}, Pay {E}: Add one mana of any colo
- oracle_text advisory -- Maelstrom Wanderer: oracle_text diverges (similarity 0.34); scryfall='Creatures you control have haste.
Cascade, cascade (When you cast this spell, exile cards from the top of you
- oracle_text advisory -- Annoyed Altisaur: oracle_text diverges (similarity 0.50); scryfall='Reach, trample
Cascade (When you cast this spell, exile cards from the top of your library until you exile a 
- oracle_text advisory -- Sakashima's Protege: oracle_text diverges (similarity 0.28); scryfall='Flash
Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Boarding Party: oracle_text diverges (similarity 0.62); scryfall='Haste
Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Breaching Dragonstorm: oracle_text diverges (similarity 0.26); scryfall="When this enchantment enters, exile cards from the top of your library until you exile a nonland card. You may
- oracle_text advisory -- Call Forth the Tempest: oracle_text diverges (similarity 0.40); scryfall="Cascade, cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland
- oracle_text advisory -- Creative Technique: oracle_text diverges (similarity 0.33); scryfall='Demonstrate (When you cast this spell, you may copy it. If you do, choose an opponent to also copy it.)
Shuff
- oracle_text advisory -- Dwarven Ruins: oracle_text diverges (similarity 0.09); scryfall='This land enters tapped.
{T}: Add {R}.
{T}, Sacrifice this land: Add {R}{R}.'
- oracle_text advisory -- Svyelunite Temple: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U}.
{T}, Sacrifice this land: Add {U}{U}.'
- oracle_text advisory -- Hickory Woodlot: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped with two depletion counters on it.
{T}, Remove a depletion counter from this land: Ad
- oracle_text advisory -- Melira, Sylvok Outcast: oracle_text diverges (similarity 0.34); scryfall="You can't get poison counters.
Creatures you control can't have -1/-1 counters put on them.
Creatures your o
- oracle_text advisory -- Vizier of Remedies: oracle_text diverges (similarity 0.55); scryfall='If one or more -1/-1 counters would be put on a creature you control, that many -1/-1 counters minus one are p
- oracle_text advisory -- Kitchen Finks: oracle_text diverges (similarity 0.44); scryfall="When this creature enters, you gain 2 life.
Persist (When this creature dies, if it had no -1/-1 counters on 
- oracle_text advisory -- Murderous Redcap: oracle_text diverges (similarity 0.51); scryfall="When this creature enters, it deals damage equal to its power to any target.
Persist (When this creature dies
- oracle_text advisory -- Carrion Feeder: oracle_text diverges (similarity 0.28); scryfall="This creature can't block.
Sacrifice a creature: Put a +1/+1 counter on this creature."
- oracle_text advisory -- Bloodthrone Vampire: oracle_text diverges (similarity 0.26); scryfall='Sacrifice a creature: This creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Recruiter of the Guard: oracle_text diverges (similarity 0.35); scryfall='When this creature enters, you may search your library for a creature card with toughness 2 or less, reveal it
- oracle_text advisory -- Ranger of Eos: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, you may search your library for up to two creature cards with mana value 1 or less,
- oracle_text advisory -- Severance Priest: oracle_text diverges (similarity 0.40); scryfall="Deathtouch
When this creature enters, target opponent reveals their hand. You may choose a nonland card from 
- oracle_text advisory -- Birthing Pod: oracle_text diverges (similarity 0.25); scryfall="({G/P} can be paid with either {G} or 2 life.)
{1}{G/P}, {T}, Sacrifice a creature: Search your library for a
- oracle_text advisory -- Chord of Calling: oracle_text diverges (similarity 0.25); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Reveillark: oracle_text diverges (similarity 0.22); scryfall="Flying
When this creature leaves the battlefield, return up to two target creature cards with power 2 or less
- oracle_text advisory -- Felidar Guardian: oracle_text diverges (similarity 0.18); scryfall="When this creature enters, you may exile another target permanent you control, then return that card to the ba
- oracle_text advisory -- Voice of Resurgence: oracle_text diverges (similarity 0.32); scryfall='Whenever an opponent casts a spell during your turn and when this creature dies, create a green and white Elem
- oracle_text advisory -- Scavenging Ooze: oracle_text diverges (similarity 0.23); scryfall='{G}: Exile target card from a graveyard. If it was a creature card, put a +1/+1 counter on this creature and y
- oracle_text advisory -- Ravenous Chupacabra: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, destroy target creature an opponent controls.'
- oracle_text advisory -- Reclamation Sage: oracle_text diverges (similarity 0.16); scryfall='When this creature enters, you may destroy target artifact or enchantment.'
- oracle_text advisory -- Celes, Rune Knight: oracle_text diverges (similarity 0.25); scryfall='When Celes enters, discard any number of cards, then draw that many cards plus one.
Whenever one or more othe
- oracle_text advisory -- Drifting Meadow: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {W}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Polluted Mire: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {B}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Smoldering Crater: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {R}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Blasted Landscape: oracle_text diverges (similarity 0.30); scryfall='{T}: Add {C}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fetid Pools: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {U} or {B}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Irrigated Farmland: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {W} or {U}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Canyon Slough: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {R}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Sheltered Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {G}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Scattered Groves: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {G} or {W}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Glittering Massif: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {W}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Festering Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {G}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Capital City: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{1}, {T}: Add one mana of any color.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Forsake the Worldly: oracle_text diverges (similarity 0.22); scryfall='Exile target artifact or enchantment.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fluctuator: oracle_text diverges (similarity 0.17); scryfall='Cycling abilities you activate cost {2} less to activate.'
- oracle_text advisory -- Drannith Stinger: oracle_text diverges (similarity 0.26); scryfall='Whenever you cycle another card, this creature deals 1 damage to each opponent.
Cycling {1} ({1}, Discard thi
- oracle_text advisory -- Hollow One: oracle_text diverges (similarity 0.20); scryfall="This spell costs {2} less to cast for each card you've cycled or discarded this turn.
Cycling {2} ({2}, Disca
- oracle_text advisory -- Unearth: oracle_text diverges (similarity 0.24); scryfall='Return target creature card with mana value 3 or less from your graveyard to the battlefield.
Cycling {2} ({2
- oracle_text advisory -- Scrying Sheets: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{1}{S}, {T}: Look at the top card of your library. If that card is snow, you may reveal it and 
- oracle_text advisory -- Skred: oracle_text diverges (similarity 0.23); scryfall='Skred deals damage to target creature equal to the number of snow permanents you control.'
- oracle_text advisory -- Coldsteel Heart: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.
As this artifact enters, choose a color.
{T}: Add one mana of the chosen color.
- oracle_text advisory -- Abominable Treefolk: oracle_text diverges (similarity 0.35); scryfall="Trample
Abominable Treefolk's power and toughness are each equal to the number of snow permanents you control
- oracle_text advisory -- Arcum's Astrolabe: oracle_text diverges (similarity 0.25); scryfall='({S} can be paid with one mana from a snow source.)
When this artifact enters, draw a card.
{1}, {T}: Add on
- oracle_text advisory -- Frost Augur: oracle_text diverges (similarity 0.39); scryfall="{S}, {T}: Look at the top card of your library. If it's a snow card, you may reveal it and put it into your ha
- oracle_text advisory -- Ice-Fang Coatl: oracle_text diverges (similarity 0.21); scryfall='Flash
Flying
When this creature enters, draw a card.
This creature has deathtouch as long as you control at
- oracle_text advisory -- Jorn, God of Winter: oracle_text diverges (similarity 0.10); scryfall='Whenever Jorn attacks, untap each snow permanent you control.'
- oracle_text advisory -- Kaldring, the Rimestaff: oracle_text diverges (similarity 0.17); scryfall='{T}: You may play target snow permanent card from your graveyard this turn. If you do, it enters tapped.'
- oracle_text advisory -- Marit Lage's Slumber: oracle_text diverges (similarity 0.35); scryfall="Whenever Marit Lage's Slumber or another snow permanent you control enters, scry 1.
At the beginning of your 
- oracle_text advisory -- Rimefeather Owl: oracle_text diverges (similarity 0.26); scryfall="Flying
Rimefeather Owl's power and toughness are each equal to the number of snow permanents on the battlefie
- oracle_text advisory -- Rimescale Dragon: oracle_text diverges (similarity 0.29); scryfall="Flying
{2}{S}: Tap target creature and put an ice counter on it. ({S} can be paid with one mana from a snow s
- oracle_text advisory -- Soul's Attendant: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Auriok Champion: oracle_text diverges (similarity 0.11); scryfall='Protection from black and from red
Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Ocelot Pride: oracle_text diverges (similarity 0.12); scryfall="First strike, lifelink
Ascend (If you control ten or more permanents, you get the city's blessing for the res
- oracle_text advisory -- Serra Ascendant: oracle_text diverges (similarity 0.21); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)
As long as you have 30 or mo
- oracle_text advisory -- Ajani's Pridemate: oracle_text diverges (similarity 0.09); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Voice of the Blessed: oracle_text diverges (similarity 0.26); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.
As long as this creature has four or more +1/+1
- oracle_text advisory -- Daxos, Blessed by the Sun: oracle_text diverges (similarity 0.18); scryfall="Daxos's toughness is equal to your devotion to white. (Each {W} in the mana costs of permanents you control co
- oracle_text advisory -- Archangel of Thune: oracle_text diverges (similarity 0.24); scryfall='Flying
Lifelink (Damage dealt by this creature also causes you to gain that much life.)
Whenever you gain li
- oracle_text advisory -- Heliod, Sun-Crowned: oracle_text diverges (similarity 0.13); scryfall="Indestructible
As long as your devotion to white is less than five, Heliod isn't a creature.
Whenever you ga
- oracle_text advisory -- Ranger-Captain of Eos: oracle_text diverges (similarity 0.12); scryfall="When this creature enters, you may search your library for a creature card with mana value 1 or less, reveal i
- oracle_text advisory -- Ajani, Strength of the Pride: oracle_text diverges (similarity 0.27); scryfall='+1: You gain life equal to the number of creatures you control plus the number of planeswalkers you control.

- oracle_text advisory -- Apex Altisaur: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, it fights up to one target creature you don't control.
Enrage — Whenever this crea
- oracle_text advisory -- World War Hulk: oracle_text diverges (similarity 0.17); scryfall='(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — The next red or 
- oracle_text advisory -- Ghalta, Stampede Tyrant: oracle_text diverges (similarity 0.17); scryfall='Trample
When Ghalta enters, put any number of creature cards from your hand onto the battlefield.'
- oracle_text advisory -- Lyra Dawnbringer: oracle_text diverges (similarity 0.11); scryfall='Flying
First strike (This creature deals combat damage before creatures without first strike.)
Lifelink (Dam
- oracle_text advisory -- Youthful Valkyrie: oracle_text diverges (similarity 0.08); scryfall='Flying
Whenever another Angel you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Bishop of Wings: oracle_text diverges (similarity 0.10); scryfall='Whenever an Angel you control enters, you gain 4 life.
Whenever an Angel you control dies, create a 1/1 white
- oracle_text advisory -- Righteous Valkyrie: oracle_text diverges (similarity 0.15); scryfall="Flying
Whenever another Angel or Cleric you control enters, you gain life equal to that creature's toughness.
- oracle_text advisory -- Seraph Sanctuary: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 1 life.
Whenever an Angel you control enters, you gain 1 life.
{T}: Add {C}.
- oracle_text advisory -- Resplendent Angel: oracle_text diverges (similarity 0.11); scryfall='Flying
At the beginning of each end step, if you gained 5 or more life this turn, create a 4/4 white Angel cr
- oracle_text advisory -- Legion Angel: oracle_text diverges (similarity 0.07); scryfall='Flying
When this creature enters, you may reveal a card you own named Legion Angel from outside the game and 
- oracle_text advisory -- Serra the Benevolent: oracle_text diverges (similarity 0.16); scryfall='+2: Creatures you control with flying get +1/+1 until end of turn.
−3: Create a 4/4 white Angel creature toke
- oracle_text advisory -- Giada, Font of Hope: oracle_text diverges (similarity 0.11); scryfall='Flying, vigilance
Each other Angel you control enters with an additional +1/+1 counter on it for each Angel y
- oracle_text advisory -- Saproling Burst: oracle_text diverges (similarity 0.13); scryfall='Fading 7 (This enchantment enters with seven fade counters on it. At the beginning of your upkeep, remove a fa
- oracle_text advisory -- Shroofus Sproutsire: oracle_text diverges (similarity 0.06); scryfall='Trample
Whenever a Saproling you control deals combat damage to a player, create that many 1/1 green Saprolin
- oracle_text advisory -- Slimefoot, the Stowaway: oracle_text diverges (similarity 0.05); scryfall='Whenever a Saproling you control dies, Slimefoot deals 1 damage to each opponent and you gain 1 life.
{4}: Cr
- oracle_text advisory -- Vitaspore Thallid: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Deathspore Thallid: oracle_text diverges (similarity 0.10); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Sporecrown Thallid: oracle_text diverges (similarity 0.22); scryfall="Each other creature you control that's a Fungus or Saproling gets +1/+1."
- oracle_text advisory -- Tukatongue Thallid: oracle_text diverges (similarity 0.13); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Yavimaya Sapherd: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Deathbloom Thallid: oracle_text diverges (similarity 0.05); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- The Mycotyrant: oracle_text diverges (similarity 0.18); scryfall='Trample
The Mycotyrant\'s power and toughness are each equal to the number of creatures you control that are 
- oracle_text advisory -- Simic Growth Chamber: oracle_text diverges (similarity 0.21); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {G}{
- oracle_text advisory -- Psychotrope Thallid: oracle_text diverges (similarity 0.22); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Concordant Crossroads: oracle_text diverges (similarity 0.01); scryfall='All creatures have haste.'
- oracle_text advisory -- Brightcap Badger: oracle_text diverges (similarity 0.12); scryfall='Each Fungus and Saproling you control has "{T}: Add {G}."
At the beginning of your end step, create a 1/1 gre
- oracle_text advisory -- Fungus Frolic: oracle_text diverges (similarity 0.10); scryfall='Create two 1/1 green Saproling creature tokens. (Then exile this card. You may cast the creature later from ex
- oracle_text advisory -- Spore Swarm: oracle_text diverges (similarity 0.06); scryfall='Create three 1/1 green Saproling creature tokens.'
- oracle_text advisory -- Saproling Migration: oracle_text diverges (similarity 0.13); scryfall='Kicker {4} (You may pay an additional {4} as you cast this spell.)
Create two 1/1 green Saproling creature to
- oracle_text advisory -- Doubling Season: oracle_text diverges (similarity 0.28); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Parallel Lives: oracle_text diverges (similarity 0.13); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Primal Vigor: oracle_text diverges (similarity 0.15); scryfall='If one or more tokens would be created, twice that many of those tokens are created instead.
If one or more +
- oracle_text advisory -- Beastmaster Ascension: oracle_text diverges (similarity 0.17); scryfall='Whenever a creature you control attacks, you may put a quest counter on this enchantment.
As long as this enc
- oracle_text advisory -- Thallid: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Thallid Shell-Dweller: oracle_text diverges (similarity 0.13); scryfall='Defender
At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters 
- oracle_text advisory -- Sporesower Thallid: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on each Fungus you control.
Remove three spore counters 
- oracle_text advisory -- Utopia Mycon: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Mycoloth: oracle_text diverges (similarity 0.14); scryfall='Devour 2 (As this creature enters, you may sacrifice any number of creatures. It enters with twice that many +
- oracle_text advisory -- Lightstall Inquisitor: oracle_text diverges (similarity 0.17); scryfall='Vigilance
When this creature enters, each opponent exiles a card from their hand and may play that card for a
- oracle_text advisory -- Lyra, Archangel of Dawn: oracle_text diverges (similarity 0.06); scryfall='Flying
Whenever you gain life, put a +1/+1 counter on each Angel you control.'
- oracle_text advisory -- Sunrise Sovereign: oracle_text diverges (similarity 0.10); scryfall='Other Giant creatures you control get +2/+2 and have trample.'
- oracle_text advisory -- Stinkdrinker Daredevil: oracle_text diverges (similarity 0.11); scryfall='Giant spells you cast cost {2} less to cast.'
- oracle_text advisory -- Giant Harbinger: oracle_text diverges (similarity 0.14); scryfall='When this creature enters, you may search your library for a Giant card, reveal it, then shuffle and put that 
- oracle_text advisory -- Risen Reef: oracle_text diverges (similarity 0.15); scryfall="Whenever this creature or another Elemental you control enters, look at the top card of your library. If it's 
- oracle_text advisory -- Flamekin Harbinger: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, you may search your library for an Elemental card, reveal it, then shuffle and put 
- oracle_text advisory -- Foundation Breaker: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, you may destroy target artifact or enchantment.
Evoke {1}{G} (You may cast this sp
- oracle_text advisory -- Fulminator Mage: oracle_text diverges (similarity 0.07); scryfall='Sacrifice this creature: Destroy target nonbasic land.'
- oracle_text advisory -- Pyroclasm: oracle_text diverges (similarity 0.05); scryfall='Pyroclasm deals 2 damage to each creature.'
- oracle_text advisory -- Hamletback Goliath: oracle_text diverges (similarity 0.09); scryfall="Whenever another creature enters, you may put X +1/+1 counters on this creature, where X is that creature's po
- oracle_text advisory -- Borderland Behemoth: oracle_text diverges (similarity 0.06); scryfall='Trample
This creature gets +4/+4 for each other Giant you control.'
- oracle_text advisory -- Inferno Titan: oracle_text diverges (similarity 0.13); scryfall='{R}: This creature gets +1/+0 until end of turn.
Whenever this creature enters or attacks, it deals 3 damage 
- oracle_text advisory -- Surtland Flinger: oracle_text diverges (similarity 0.18); scryfall="Whenever this creature attacks, you may sacrifice another creature. When you do, this creature deals damage eq
- oracle_text advisory -- Tectonic Giant: oracle_text diverges (similarity 0.16); scryfall='Whenever this creature attacks or becomes the target of a spell an opponent controls, choose one —
• This cre
- oracle_text advisory -- Metallic Mimic: oracle_text diverges (similarity 0.17); scryfall='As this creature enters, choose a creature type.
This creature is the chosen type in addition to its other ty
- oracle_text advisory -- Smokebraider: oracle_text diverges (similarity 0.12); scryfall='{T}: Add two mana in any combination of colors. Spend this mana only to cast Elemental spells or activate abil
- oracle_text advisory -- Incandescent Soulstoke: oracle_text diverges (similarity 0.10); scryfall='Other Elemental creatures you control get +1/+1.
{1}{R}, {T}: You may put an Elemental creature card from you
- oracle_text advisory -- Fury: oracle_text diverges (similarity 0.13); scryfall='Double strike
When this creature enters, it deals 4 damage divided as you choose among any number of target c
- oracle_text advisory -- Adaptive Automaton: oracle_text diverges (similarity 0.23); scryfall='As this creature enters, choose a creature type.
This creature is the chosen type in addition to its other ty
- oracle_text advisory -- Corsair Captain: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, create a Treasure token. (It\'s an artifact with "{T}, Sacrifice this token: Add on
- oracle_text advisory -- Dire Fleet Captain: oracle_text diverges (similarity 0.17); scryfall='Whenever this creature attacks, it gets +1/+1 until end of turn for each other attacking Pirate.'
- oracle_text advisory -- Goblin Tomb Raider: oracle_text diverges (similarity 0.09); scryfall='As long as you control an artifact, this creature gets +1/+0 and has haste.'
- oracle_text advisory -- Forerunner of the Coalition: oracle_text diverges (similarity 0.22); scryfall='When this creature enters, you may search your library for a Pirate card, reveal it, then shuffle and put that
- oracle_text advisory -- Staunch Crewmate: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, look at the top four cards of your library. You may reveal an artifact or Pirate ca
- oracle_text advisory -- Malcolm, the Eyes: oracle_text diverges (similarity 0.26); scryfall='Flying, haste
Whenever you cast your second spell each turn, investigate. (Create a Clue token. It\'s an arti
- oracle_text advisory -- Siren Stormtamer: oracle_text diverges (similarity 0.16); scryfall='Flying
{U}, Sacrifice this creature: Counter target spell or ability that targets you or a creature you contr
- oracle_text advisory -- Daring Buccaneer: oracle_text diverges (similarity 0.09); scryfall='As an additional cost to cast this spell, reveal a Pirate card from your hand or pay {2}.'
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.17); scryfall='Flying, ward {1}
When this creature enters, for each player, choose up to one other target artifact or creatu
- oracle_text advisory -- Spirebluff Canal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Blackcleave Cliffs: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {B} or {R}.'
- oracle_text advisory -- Battlefield Forge: oracle_text diverges (similarity 0.18); scryfall='{T}: Add {C}.
{T}: Add {R} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Karplusan Forest: oracle_text diverges (similarity 0.43); scryfall='{T}: Add {C}.
{T}: Add {R} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Tarnished Citadel: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{T}: Add one mana of any color. This land deals 3 damage to you.'
- oracle_text advisory -- Grand Coliseum: oracle_text diverges (similarity 0.53); scryfall='This land enters tapped.
{T}: Add {C}.
{T}: Add one mana of any color. This land deals 1 damage to you.'
- oracle_text advisory -- Ancient Tomb: oracle_text diverges (similarity 0.17); scryfall='{T}: Add {C}{C}. This land deals 2 damage to you.'
- oracle_text advisory -- Manabarbs: oracle_text diverges (similarity 0.12); scryfall='Whenever a player taps a land for mana, this enchantment deals 1 damage to that player.'
- oracle_text advisory -- Tamanoa: oracle_text diverges (similarity 0.13); scryfall='Whenever a noncreature source you control deals damage, you gain that much life.'
- oracle_text advisory -- Rhox Faithmender: oracle_text diverges (similarity 0.37); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)
If you would gain life, you 
- oracle_text advisory -- Vito, Thorn of the Dusk Rose: oracle_text diverges (similarity 0.16); scryfall='Whenever you gain life, target opponent loses that much life.
{3}{B}{B}: Creatures you control gain lifelink 
- oracle_text advisory -- Dina, Soul Steeper: oracle_text diverges (similarity 0.21); scryfall="Whenever you gain life, each opponent loses 1 life.
{1}, Sacrifice another creature: Dina gets +X/+0 until en
- oracle_text advisory -- Bilbo, Birthday Celebrant: oracle_text diverges (similarity 0.24); scryfall='If you would gain life, you gain that much life plus 1 instead.
{2}{W}{B}{G}, {T}, Exile Bilbo: Search your l
- oracle_text advisory -- Purity: oracle_text diverges (similarity 0.24); scryfall="Flying
If noncombat damage would be dealt to you, prevent that damage. You gain life equal to the damage prev
- oracle_text advisory -- Spellshock: oracle_text diverges (similarity 0.09); scryfall='Whenever a player casts a spell, this enchantment deals 2 damage to that player.'
- oracle_text advisory -- Pyrohemia: oracle_text diverges (similarity 0.11); scryfall='At the beginning of the end step, if no creatures are on the battlefield, sacrifice this enchantment.
{R}: Th
- oracle_text advisory -- Rolling Earthquake: oracle_text diverges (similarity 0.08); scryfall='Rolling Earthquake deals X damage to each creature without horsemanship and each player.'
- oracle_text advisory -- Beseech the Queen: oracle_text diverges (similarity 0.20); scryfall="({2/B} can be paid with any two mana or with {B}. This card's mana value is 6.)
Search your library for a car
- oracle_text advisory -- Green Sun's Zenith: oracle_text diverges (similarity 0.17); scryfall="Search your library for a green creature card with mana value X or less, put it onto the battlefield, then shu
- oracle_text advisory -- Dimir House Guard: oracle_text diverges (similarity 0.25); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
Sacrifice a creatu
- oracle_text advisory -- Shriekmaw: oracle_text diverges (similarity 0.26); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
When this creature
- oracle_text advisory -- Timeless Witness: oracle_text diverges (similarity 0.29); scryfall="When this creature enters, return target card from your graveyard to your hand.
Eternalize {5}{G}{G} ({5}{G}{
- oracle_text advisory -- Acidic Slime: oracle_text diverges (similarity 0.25); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
When this creature enters
- oracle_text advisory -- Ageless Entity: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, put that many +1/+1 counters on this creature.'
- oracle_text advisory -- Selesnya Sanctuary: oracle_text diverges (similarity 0.06); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {G}{
- oracle_text advisory -- Blossoming Sands: oracle_text diverges (similarity 0.06); scryfall='This land enters tapped.
When this land enters, you gain 1 life.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Verdant Sun's Avatar: oracle_text diverges (similarity 0.05); scryfall="Whenever this creature or another creature you control enters, you gain life equal to that creature's toughnes
- oracle_text advisory -- Feed the Clan: oracle_text diverges (similarity 0.04); scryfall='You gain 5 life.
Ferocious — You gain 10 life instead if you control a creature with power 4 or greater.'
- oracle_text advisory -- Nourish: oracle_text diverges (similarity 0.03); scryfall='You gain 6 life.'
- oracle_text advisory -- Eternal Witness: oracle_text diverges (similarity 0.13); scryfall='When this creature enters, you may return target card from your graveyard to your hand.'
- oracle_text advisory -- Elvish Harbinger: oracle_text diverges (similarity 0.20); scryfall='When this creature enters, you may search your library for an Elf card, reveal it, then shuffle and put that c
- oracle_text advisory -- Ezuri, Renegade Leader: oracle_text diverges (similarity 0.16); scryfall='{G}: Regenerate another target Elf.
{2}{G}{G}{G}: Elf creatures you control get +3/+3 and gain trample until 
- oracle_text advisory -- Scholar of Athreos: oracle_text diverges (similarity 0.13); scryfall='{2}{B}: Each opponent loses 1 life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Brindle Boar: oracle_text diverges (similarity 0.05); scryfall='Sacrifice this creature: You gain 4 life.'
- oracle_text advisory -- Weather the Storm: oracle_text diverges (similarity 0.14); scryfall='You gain 3 life.
Storm (When you cast this spell, copy it for each spell cast before it this turn.)'
- oracle_text advisory -- Utopia Sprawl: oracle_text diverges (similarity 0.21); scryfall='Enchant Forest
As this Aura enters, choose a color.
Whenever enchanted Forest is tapped for mana, its contro
- oracle_text advisory -- Crab Umbra: oracle_text diverges (similarity 0.16); scryfall='Enchant creature
{2}{U}: Untap enchanted creature.
Umbra armor (If enchanted creature would be destroyed, in
- oracle_text advisory -- Staff of Domination: oracle_text diverges (similarity 0.09); scryfall='{1}: Untap this artifact.
{2}, {T}: You gain 1 life.
{3}, {T}: Untap target creature.
{4}, {T}: Tap target 
- oracle_text advisory -- Galvanic Alchemist: oracle_text diverges (similarity 0.18); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Seedcradle Witch: oracle_text diverges (similarity 0.08); scryfall='{2}{G}{W}: Target creature gets +3/+3 until end of turn. Untap that creature.'
- oracle_text advisory -- Trufflesnout: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, choose one —
• Put a +1/+1 counter on this creature.
• You gain 4 life.'
- oracle_text advisory -- Heroes' Reunion: oracle_text diverges (similarity 0.01); scryfall='Target player gains 7 life.'
- oracle_text advisory -- Rest for the Weary: oracle_text diverges (similarity 0.05); scryfall='Target player gains 4 life.
Landfall — If you had a land enter the battlefield under your control this turn, 
- oracle_text advisory -- Accomplished Alchemist: oracle_text diverges (similarity 0.03); scryfall='{T}: Add one mana of any color.
{T}: Add X mana of any one color, where X is the amount of life you gained th
- oracle_text advisory -- Blighted Steppe: oracle_text diverges (similarity 0.04); scryfall='{T}: Add {C}.
{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you control.'
- oracle_text advisory -- Wellwisher: oracle_text diverges (similarity 0.02); scryfall='{T}: You gain 1 life for each Elf on the battlefield.'
- oracle_text advisory -- Nykthos Paragon: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, you may put that many +1/+1 counters on each creature you control. Do this only once e
- oracle_text advisory -- Blossoming Bogbeast: oracle_text diverges (similarity 0.05); scryfall='Whenever this creature attacks, you gain 2 life. Then creatures you control gain trample and get +X/+X until e
- oracle_text advisory -- Genesis Wave: oracle_text diverges (similarity 0.06); scryfall="Reveal the top X cards of your library. You may put any number of permanent cards with mana value X or less fr
- oracle_text advisory -- Champion of the Parish: oracle_text diverges (similarity 0.11); scryfall='Whenever another Human you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Field Marshal: oracle_text diverges (similarity 0.12); scryfall='Other Soldier creatures get +1/+1 and have first strike. (They deal combat damage before creatures without fir
- oracle_text advisory -- Thalia, Guardian of Thraben: oracle_text diverges (similarity 0.06); scryfall='First strike
Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Thalia's Lieutenant: oracle_text diverges (similarity 0.12); scryfall='When this creature enters, put a +1/+1 counter on each other Human you control.
Whenever another Human you co
- oracle_text advisory -- Rick, Steadfast Leader: oracle_text diverges (similarity 0.16); scryfall="As Greymond, Avacyn's Stalwart enters, choose two abilities from among first strike, vigilance, and lifelink.\
- oracle_text advisory -- Esper Sentinel: oracle_text diverges (similarity 0.14); scryfall="Whenever an opponent casts their first noncreature spell each turn, draw a card unless that player pays {X}, w
- oracle_text advisory -- Coppercoat Vanguard: oracle_text diverges (similarity 0.17); scryfall='Each other Human you control gets +1/+0 and has ward {1}. (Whenever it becomes the target of a spell or abilit
- oracle_text advisory -- Recruitment Officer: oracle_text diverges (similarity 0.17); scryfall='{3}{W}: Look at the top four cards of your library. You may reveal a creature card with mana value 3 or less f
- oracle_text advisory -- Jirina, Dauntless General: oracle_text diverges (similarity 0.09); scryfall="When Jirina enters, exile target player's graveyard.
Sacrifice Jirina: Humans you control gain hexproof and i
- oracle_text advisory -- Harbin, Vanguard Aviator: oracle_text diverges (similarity 0.08); scryfall='Flying
Whenever you attack with five or more Soldiers, creatures you control get +1/+1 and gain flying until 
- oracle_text advisory -- General Kudro of Drannith: oracle_text diverges (similarity 0.19); scryfall="Other Humans you control get +1/+1.
Whenever General Kudro or another Human you control enters, exile target 
- oracle_text advisory -- Cathar Commando: oracle_text diverges (similarity 0.06); scryfall='Flash
{1}, Sacrifice this creature: Destroy target artifact or enchantment.'
- oracle_text advisory -- Brutal Cathar: oracle_text diverges (similarity 0.10); scryfall='Whenever this creature enters or transforms into Brutal Cathar, exile target creature an opponent controls unt
- oracle_text advisory -- Moonrage Brute: oracle_text diverges (similarity 0.22); scryfall='First strike
Ward—Pay 3 life.
Nightbound (If a player casts at least two spells during their own turn, it be
- oracle_text advisory -- King Darien XLVIII: oracle_text diverges (similarity 0.17); scryfall='Other creatures you control get +1/+1.
{3}{G}{W}: Put a +1/+1 counter on King Darien and create a 1/1 white S
- oracle_text advisory -- Fortified Beachhead: oracle_text diverges (similarity 0.26); scryfall='As this land enters, you may reveal a Soldier card from your hand. This land enters tapped unless you revealed
- oracle_text advisory -- Silent Clearing: oracle_text diverges (similarity 0.10); scryfall='{T}, Pay 1 life: Add {W} or {B}.
{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Waterlogged Grove: oracle_text diverges (similarity 0.11); scryfall='{T}, Pay 1 life: Add {G} or {U}.
{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Adelbert Steiner: oracle_text diverges (similarity 0.02); scryfall='Lifelink
Adelbert Steiner gets +1/+1 for each Equipment you control.'
- oracle_text advisory -- Adaptive Omnitool: oracle_text diverges (similarity 0.07); scryfall='Equipped creature gets +1/+1 for each artifact you control.
Whenever equipped creature attacks, look at the t
- oracle_text advisory -- Kíli the Resourceful: oracle_text diverges (similarity 0.07); scryfall='Storied (If you control three or more artifacts, legendaries, and/or Sagas, you have an enduring story for the
- oracle_text advisory -- Almost Perfect: oracle_text diverges (similarity 0.20); scryfall='Enchant creature
Enchanted creature has base power and toughness 9/10 and has indestructible.'
- oracle_text advisory -- Arcanum Wings: oracle_text diverges (similarity 0.15); scryfall='Enchant creature
Enchanted creature has flying.
Aura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura ca
- oracle_text advisory -- Boseiju, Who Endures: oracle_text diverges (similarity 0.38); scryfall='{T}: Add {G}.
Channel — {1}{G}, Discard this card: Destroy target artifact, enchantment, or nonbasic land an 
- oracle_text advisory -- Botanical Sanctum: oracle_text diverges (similarity 0.29); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {G} or {U}.'
- oracle_text advisory -- Bruna, Light of Alabaster: oracle_text diverges (similarity 0.24); scryfall='Flying, vigilance
Whenever Bruna attacks or blocks, you may attach to it any number of Auras on the battlefie
- oracle_text advisory -- Colossification: oracle_text diverges (similarity 0.14); scryfall='Enchant creature
When this Aura enters, tap enchanted creature.
Enchanted creature gets +20/+20.'
- oracle_text advisory -- Eldrazi Conscription: oracle_text diverges (similarity 0.39); scryfall='Enchant creature
Enchanted creature gets +10/+10 and has trample and annihilator 2. (Whenever it attacks, def
- oracle_text advisory -- Glittering Wish: oracle_text diverges (similarity 0.06); scryfall='You may reveal a multicolored card you own from outside the game and put it into your hand. Exile Glittering W
- oracle_text advisory -- Indrik Umbra: oracle_text diverges (similarity 0.38); scryfall='Enchant creature
Enchanted creature gets +4/+4 and has first strike, and all creatures able to block it do so
- oracle_text advisory -- Mother of Runes: oracle_text diverges (similarity 0.13); scryfall='{T}: Target creature you control gains protection from the color of your choice until end of turn.'
- oracle_text advisory -- Mythic Proportions: oracle_text diverges (similarity 0.40); scryfall='Enchant creature
Enchanted creature gets +8/+8 and has trample.'
- oracle_text advisory -- Open the Armory: oracle_text diverges (similarity 0.21); scryfall='Search your library for an Aura or Equipment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Prodigious Growth: oracle_text diverges (similarity 0.26); scryfall='Enchant creature
Enchanted creature gets +7/+7 and has trample.'
- oracle_text advisory -- Seaside Citadel: oracle_text diverges (similarity 0.15); scryfall='This land enters tapped.
{T}: Add {G}, {W}, or {U}.'
- oracle_text advisory -- Skycloud Expanse: oracle_text diverges (similarity 0.06); scryfall='{1}, {T}: Add {W}{U}.'
- oracle_text advisory -- Somberwald Sage: oracle_text diverges (similarity 0.12); scryfall='{T}: Add three mana of any one color. Spend this mana only to cast creature spells.'
- oracle_text advisory -- Unflinching Courage: oracle_text diverges (similarity 0.43); scryfall='Enchant creature
Enchanted creature gets +2/+2 and has trample and lifelink. (Damage dealt by the creature al
- oracle_text advisory -- Linvala, Shield of Sea Gate: oracle_text diverges (similarity 0.31); scryfall="Flying
At the beginning of combat on your turn, if you have a full party, choose target nonland permanent an 
- oracle_text advisory -- Troyan, Gutsy Explorer: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}{U}. Spend this mana only to cast spells with mana value 5 or greater or spells with {X} in their 
- oracle_text advisory -- Detention Sphere: oracle_text diverges (similarity 0.25); scryfall="When this enchantment enters, you may exile target nonland permanent not named Detention Sphere and all other 
- oracle_text advisory -- Steel of the Godhead: oracle_text diverges (similarity 0.31); scryfall="Enchant creature
As long as enchanted creature is white, it gets +1/+1 and has lifelink. (Damage dealt by the
- oracle_text advisory -- Auroral Procession: oracle_text diverges (similarity 0.07); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Reborn Hope: oracle_text diverges (similarity 0.10); scryfall='Return target multicolored card from your graveyard to your hand.'
- oracle_text advisory -- Rampaging Baloths: oracle_text diverges (similarity 0.14); scryfall='Trample
Landfall — Whenever a land you control enters, create a 4/4 green Beast creature token.'
- oracle_text advisory -- Mossborn Hydra: oracle_text diverges (similarity 0.13); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
This crea
- oracle_text advisory -- Scythecat Cub: oracle_text diverges (similarity 0.16); scryfall='Trample
Landfall — Whenever a land you control enters, put a +1/+1 counter on target creature you control. If
- oracle_text advisory -- Scute Swarm: oracle_text diverges (similarity 0.15); scryfall="Landfall — Whenever a land you control enters, create a 1/1 green Insect creature token. If you control six or
- oracle_text advisory -- Moraug, Fury of Akoum: oracle_text diverges (similarity 0.17); scryfall="Each creature you control gets +1/+0 for each time it has attacked this turn.
Landfall — Whenever a land you 
- oracle_text advisory -- Avenger of Zendikar: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, create a 0/1 green Plant creature token for each land you control.
Landfall — When
- oracle_text advisory -- Omnath, Locus of Rage: oracle_text diverges (similarity 0.20); scryfall='Landfall — Whenever a land you control enters, create a 5/5 red and green Elemental creature token.
Whenever 
- oracle_text advisory -- Phylath, World Sculptor: oracle_text diverges (similarity 0.19); scryfall='When Phylath enters, create a 0/1 green Plant creature token for each basic land you control.
Landfall — When
- oracle_text advisory -- Courser of Kruphix: oracle_text diverges (similarity 0.17); scryfall='Play with the top card of your library revealed.
You may play lands from the top of your library.
Landfall —
- oracle_text advisory -- Khalni Heart Expedition: oracle_text diverges (similarity 0.19); scryfall='Landfall — Whenever a land you control enters, you may put a quest counter on this enchantment.
Remove three 
- oracle_text advisory -- Akoum Hellhound: oracle_text diverges (similarity 0.15); scryfall='Landfall — Whenever a land you control enters, this creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Brushfire Elemental: oracle_text diverges (similarity 0.26); scryfall="Haste
This creature can't be blocked by creatures with power 2 or less.
Landfall — Whenever a land you contr
- oracle_text advisory -- Rampant Growth: oracle_text diverges (similarity 0.16); scryfall='Search your library for a basic land card, put that card onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Search for Tomorrow: oracle_text diverges (similarity 0.26); scryfall='Search your library for a basic land card, put it onto the battlefield, then shuffle.
Suspend 2—{G} (Rather t
- oracle_text advisory -- Cultivate: oracle_text diverges (similarity 0.24); scryfall='Search your library for up to two basic land cards, reveal those cards, put one onto the battlefield tapped an
- oracle_text advisory -- Evolving Wilds: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Terramorphic Expanse: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Myriad Landscape: oracle_text diverges (similarity 0.25); scryfall='This land enters tapped.
{T}: Add {C}.
{2}, {T}, Sacrifice this land: Search your library for up to two basi
- oracle_text advisory -- Primeval Titan: oracle_text diverges (similarity 0.16); scryfall='Trample
Whenever this creature enters or attacks, you may search your library for up to two land cards, put t
- oracle_text advisory -- Radiant Fountain: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 2 life.
{T}: Add {C}.'
- oracle_text advisory -- Haunted Fengraf: oracle_text diverges (similarity 0.12); scryfall='{T}: Add {C}.
{3}, {T}, Sacrifice this land: Return a creature card at random from your graveyard to your han
- oracle_text advisory -- Temple of Abandon: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Deceit: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Enlightenment: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malady: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malice: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Mystery: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Plenty: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Triumph: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Zhalfirin Void: oracle_text diverges (similarity 0.74); scryfall='When this land enters, scry 1. (Look at the top card of your library. You may put that card on the bottom.)
{
- oracle_text advisory -- Crystal Grotto: oracle_text diverges (similarity 0.39); scryfall='When this land enters, scry 1.
{T}: Add {C}.
{1}, {T}: Add one mana of any color.'
- oracle_text advisory -- Rumble Arena: oracle_text diverges (similarity 0.44); scryfall='Vigilance
When this land enters, scry 1. (Look at the top card of your library. You may put it on the bottom.
- oracle_text advisory -- The Grey Havens: oracle_text diverges (similarity 0.24); scryfall='When The Grey Havens enters, scry 1.
{T}: Add {C}.
{T}: Add one mana of any color among legendary creature c
- oracle_text advisory -- Galadriel of Lothlórien: oracle_text diverges (similarity 0.24); scryfall='Whenever the Ring tempts you, if you chose a creature other than Galadriel as your Ring-bearer, scry 3.
Whene
- oracle_text advisory -- Clifftop Retreat: oracle_text diverges (similarity 0.37); scryfall='This land enters tapped unless you control a Mountain or a Plains.
{T}: Add {R} or {W}.'
- oracle_text advisory -- Furycalm Snarl: oracle_text diverges (similarity 0.31); scryfall="As this land enters, you may reveal a Mountain or Plains card from your hand. If you don't, this land enters t
- oracle_text advisory -- Steelshaper's Gift: oracle_text diverges (similarity 0.18); scryfall='Search your library for an Equipment card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Swiftblade Vindicator: oracle_text diverges (similarity 0.27); scryfall="Double strike (This creature deals both first-strike and regular combat damage.)
Vigilance (Attacking doesn't
- oracle_text advisory -- Lizard Blades: oracle_text diverges (similarity 0.11); scryfall="Double strike
Equipped creature has double strike.
Reconfigure {2} ({2}: Attach to target creature you contr
- oracle_text advisory -- Magnetic Theft: oracle_text diverges (similarity 0.04); scryfall="Attach target Equipment to target creature. (Control of the Equipment doesn't change.)"
- oracle_text advisory -- Forge Anew: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, return target Equipment card from your graveyard to the battlefield.
During you
- oracle_text advisory -- Raubahn, Bull of Ala Mhigo: oracle_text diverges (similarity 0.07); scryfall="Ward—Pay life equal to Raubahn's power.
Whenever Raubahn attacks, attach up to one target Equipment you contr
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.13); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
- oracle_text advisory -- Path to Exile: oracle_text diverges (similarity 0.12); scryfall='Exile target creature. Its controller may search their library for a basic land card, put that card onto the b
- oracle_text advisory -- Sulfur Falls: oracle_text diverges (similarity 0.27); scryfall='This land enters tapped unless you control an Island or a Mountain.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Gitaxian Probe: oracle_text diverges (similarity 0.16); scryfall="({U/P} can be paid with either {U} or 2 life.)
Look at target player's hand.
Draw a card."
- oracle_text advisory -- Generator Servant: oracle_text diverges (similarity 0.15); scryfall='{T}, Sacrifice this creature: Add {C}{C}. If any of that mana is spent on a creature spell, it gains haste unt
- oracle_text advisory -- Brainstorm: oracle_text diverges (similarity 0.07); scryfall='Draw three cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Legion Lieutenant: oracle_text diverges (similarity 0.11); scryfall='Other Vampires you control get +1/+1.'
- oracle_text advisory -- Vampire of the Dire Moon: oracle_text diverges (similarity 0.37); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
Lifelink (Damage dealt by
- oracle_text advisory -- Falkenrath Pit Fighter: oracle_text diverges (similarity 0.11); scryfall='{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards. Activate only if an opponent lost life this turn.
- oracle_text advisory -- Stromkirk Condemned: oracle_text diverges (similarity 0.15); scryfall='Discard a card: Vampires you control get +1/+1 until end of turn. Activate only once each turn.'
- oracle_text advisory -- Voldaren Estate: oracle_text diverges (similarity 0.35); scryfall='{T}: Add {C}.
{T}, Pay 1 life: Add one mana of any color. Spend this mana only to cast a Vampire spell.
{5},
- oracle_text advisory -- Bloodghast: oracle_text diverges (similarity 0.19); scryfall="This creature can't block.
This creature has haste as long as an opponent has 10 or less life.
Landfall — Wh
- oracle_text advisory -- Stromkirk Captain: oracle_text diverges (similarity 0.11); scryfall='First strike
Other Vampire creatures you control get +1/+1 and have first strike.'
- oracle_text advisory -- Drana, Liberator of Malakir: oracle_text diverges (similarity 0.14); scryfall='Flying, first strike
Whenever Drana deals combat damage to a player, put a +1/+1 counter on each attacking cr
- oracle_text advisory -- Mavren Fein, Dusk Apostle: oracle_text diverges (similarity 0.14); scryfall='Whenever one or more nontoken Vampires you control attack, create a 1/1 white Vampire creature token with life
- oracle_text advisory -- Vampire Socialite: oracle_text diverges (similarity 0.26); scryfall="Menace (This creature can't be blocked except by two or more creatures.)
When this creature enters, if an opp
- oracle_text advisory -- Falkenrath Gorger: oracle_text diverges (similarity 0.27); scryfall="Each Vampire creature card you own that isn't on the battlefield has madness. The madness cost is equal to its
- oracle_text advisory -- Markov Baron: oracle_text diverges (similarity 0.26); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Asylum Visitor: oracle_text diverges (similarity 0.33); scryfall="At the beginning of each player's upkeep, if that player has no cards in hand, you draw a card and you lose 1 
- oracle_text advisory -- Captivating Vampire: oracle_text diverges (similarity 0.12); scryfall='Other Vampire creatures you control get +1/+1.
Tap five untapped Vampires you control: Gain control of target
- oracle_text advisory -- Bloodline Keeper: oracle_text diverges (similarity 0.12); scryfall='Flying
{T}: Create a 2/2 black Vampire creature token with flying.
{B}: Transform this creature. Activate on
- oracle_text advisory -- Lord of Lineage: oracle_text diverges (similarity 0.17); scryfall='Flying
Other Vampire creatures you control get +2/+2.
{T}: Create a 2/2 black Vampire creature token with fl
- oracle_text advisory -- Kessig Wolf Run: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {C}.
{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn.'
- oracle_text advisory -- Harrow: oracle_text diverges (similarity 0.19); scryfall='As an additional cost to cast this spell, sacrifice a land.
Search your library for up to two basic land card
- oracle_text advisory -- Explosive Vegetation: oracle_text diverges (similarity 0.29); scryfall='Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Nature's Lore: oracle_text diverges (similarity 0.19); scryfall='Search your library for a Forest card, put that card onto the battlefield, then shuffle.'
- oracle_text advisory -- Three Visits: oracle_text diverges (similarity 0.18); scryfall='Search your library for a Forest card, put it onto the battlefield, then shuffle.'
- oracle_text advisory -- Vernal Bloom: oracle_text diverges (similarity 0.14); scryfall='Whenever a Forest is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Gauntlet of Power: oracle_text diverges (similarity 0.19); scryfall='As this artifact enters, choose a color.
Creatures of the chosen color get +1/+1.
Whenever a basic land is t
- oracle_text advisory -- Nissa, Who Shakes the World: oracle_text diverges (similarity 0.25); scryfall='Whenever you tap a Forest for mana, add an additional {G}.
+1: Put three +1/+1 counters on up to one target n
- oracle_text advisory -- Kalonian Hydra: oracle_text diverges (similarity 0.15); scryfall='Trample
This creature enters with four +1/+1 counters on it.
Whenever this creature attacks, double the numb
- oracle_text advisory -- Garruk, Primal Hunter: oracle_text diverges (similarity 0.20); scryfall='+1: Create a 3/3 green Beast creature token.
−3: Draw cards equal to the greatest power among creatures you c
- oracle_text advisory -- Primordial Hydra: oracle_text diverges (similarity 0.24); scryfall='This creature enters with X +1/+1 counters on it.
At the beginning of your upkeep, double the number of +1/+1
- oracle_text advisory -- Voracious Hydra: oracle_text diverges (similarity 0.21); scryfall="Trample
This creature enters with X +1/+1 counters on it.
When this creature enters, choose one —
• Double 
- oracle_text advisory -- Neverwinter Hydra: oracle_text diverges (similarity 0.29); scryfall='As this creature enters, roll X d6. It enters with a number of +1/+1 counters on it equal to the total of thos
- oracle_text advisory -- Steelbane Hydra: oracle_text diverges (similarity 0.16); scryfall='This creature enters with X +1/+1 counters on it.
{2}{G}, Remove a +1/+1 counter from this creature: Destroy 
- oracle_text advisory -- Gargos, Vicious Watcher: oracle_text diverges (similarity 0.23); scryfall="Vigilance
Hydra spells you cast cost {4} less to cast.
Whenever a creature you control becomes the target of
- oracle_text advisory -- Skyshroud Claim: oracle_text diverges (similarity 0.26); scryfall='Search your library for up to two Forest cards, put them onto the battlefield, then shuffle.'
- oracle_text advisory -- Martyr of Sands: oracle_text diverges (similarity 0.06); scryfall='{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain three times X life.'
- oracle_text advisory -- Walking Ballista: oracle_text diverges (similarity 0.06); scryfall='This creature enters with X +1/+1 counters on it.
{4}: Put a +1/+1 counter on this creature.
Remove a +1/+1 
- oracle_text advisory -- Abiding Grace: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your end step, choose one —
• You gain 1 life.
• Return target creature card with mana v
- oracle_text advisory -- Emeria, the Sky Ruin: oracle_text diverges (similarity 0.19); scryfall='This land enters tapped.
At the beginning of your upkeep, if you control seven or more Plains, you may return
- oracle_text advisory -- Brainsurge: oracle_text diverges (similarity 0.09); scryfall='Draw four cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Street Wraith: oracle_text diverges (similarity 0.26); scryfall="Swampwalk (This creature can't be blocked as long as defending player controls a Swamp.)
Cycling—Pay 2 life. 
- oracle_text advisory -- Unpredictable Cyclone: oracle_text diverges (similarity 0.31); scryfall="If a cycling ability of another nonland card would cause you to draw a card, instead exile cards from the top 
- oracle_text advisory -- Curator of Mysteries: oracle_text diverges (similarity 0.16); scryfall='Flying
Whenever you cycle or discard another card, scry 1.
Cycling {U} ({U}, Discard this card: Draw a card.
- oracle_text advisory -- Emrakul, the Aeons Torn: oracle_text diverges (similarity 0.14); scryfall="This spell can't be countered.
When you cast this spell, take an extra turn after this one.
Flying, protecti
- oracle_text advisory -- Ulamog, the Ceaseless Hunger: oracle_text diverges (similarity 0.15); scryfall='When you cast this spell, exile two target permanents.
Indestructible
Whenever Ulamog attacks, defending pla
- oracle_text advisory -- Ulamog, the Infinite Gyre: oracle_text diverges (similarity 0.31); scryfall='When you cast this spell, destroy target permanent.
Indestructible
Annihilator 4 (Whenever this creature att
- oracle_text advisory -- Long-Term Plans: oracle_text diverges (similarity 0.09); scryfall='Search your library for a card, then shuffle and put that card third from the top.'
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, pay X life.
All creatures get -X/-X until end of turn.'
- oracle_text advisory -- Lord of Atlantis: oracle_text diverges (similarity 0.47); scryfall="Other Merfolk get +1/+1 and have islandwalk. (They can't be blocked as long as defending player controls an Is
- oracle_text advisory -- Master of the Pearl Trident: oracle_text diverges (similarity 0.63); scryfall="Other Merfolk creatures you control get +1/+1 and have islandwalk. (They can't be blocked as long as defending
- oracle_text advisory -- Vodalian Hexcatcher: oracle_text diverges (similarity 0.39); scryfall='Flash
Other Merfolk you control get +1/+1.
Sacrifice a Merfolk: Counter target noncreature spell unless its 
- oracle_text advisory -- Phantasmal Image: oracle_text diverges (similarity 0.58); scryfall='You may have this creature enter as a copy of any creature on the battlefield, except it\'s an Illusion in add
- oracle_text advisory -- Cosi's Trickster: oracle_text diverges (similarity 0.38); scryfall='Whenever an opponent shuffles their library, you may put a +1/+1 counter on this creature.'
- oracle_text advisory -- Sink into Stupor: oracle_text diverges (similarity 0.58); scryfall="Return target spell or nonland permanent an opponent controls to its owner's hand."
- oracle_text advisory -- Dark Ritual: oracle_text diverges (similarity 0.04); scryfall='Add {B}{B}{B}.'
- oracle_text advisory -- Demonic Tutor: oracle_text diverges (similarity 0.21); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Diabolic Intent: oracle_text diverges (similarity 0.25); scryfall='As an additional cost to cast this spell, sacrifice a creature.
Search your library for a card, put that card
- oracle_text advisory -- Culling the Weak: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, sacrifice a creature.
Add {B}{B}{B}{B}.'
- oracle_text advisory -- Lake of the Dead: oracle_text diverges (similarity 0.14); scryfall="If this land would enter, sacrifice a Swamp instead. If you do, put this land onto the battlefield. If you don
- oracle_text advisory -- Profane Tutor: oracle_text diverges (similarity 0.27); scryfall='Suspend 2—{1}{B} (Rather than cast this card from your hand, pay {1}{B} and exile it with two time counters on
- oracle_text advisory -- Shadowborn Apostle: oracle_text diverges (similarity 0.17); scryfall='A deck can have any number of cards named Shadowborn Apostle.
{B}, Sacrifice six creatures named Shadowborn A
- oracle_text advisory -- Abhorrent Overlord: oracle_text diverges (similarity 0.24); scryfall='Flying
When this creature enters, create a number of 1/1 black Harpy creature tokens with flying equal to you
- oracle_text advisory -- Reaper from the Abyss: oracle_text diverges (similarity 0.15); scryfall='Flying
Morbid — At the beginning of each end step, if a creature died this turn, destroy target non-Demon cre
- oracle_text advisory -- Sire of Insanity: oracle_text diverges (similarity 0.14); scryfall='At the beginning of each end step, each player discards their hand.'
- oracle_text advisory -- Jetmir, Nexus of Revels: oracle_text diverges (similarity 0.40); scryfall='Creatures you control get +1/+0 and have vigilance as long as you control three or more creatures.
Creatures 
- oracle_text advisory -- Thrumming Stone: oracle_text diverges (similarity 0.17); scryfall='Spells you cast have ripple 4. (Whenever you cast a spell, you may reveal the top four cards of your library. 
- oracle_text advisory -- Chariot of Victory: oracle_text diverges (similarity 0.45); scryfall='Equipped creature has first strike, trample, and haste.
Equip {1}'
- oracle_text advisory -- Voyaging Satyr: oracle_text diverges (similarity 0.13); scryfall='{T}: Untap target land.'
- oracle_text advisory -- Surrak and Goreclaw: oracle_text diverges (similarity 0.63); scryfall='Trample
Other creatures you control have trample.
Whenever another nontoken creature you control enters, put
- oracle_text advisory -- Nylea, God of the Hunt: oracle_text diverges (similarity 0.54); scryfall="Indestructible
As long as your devotion to green is less than five, Nylea isn't a creature. (Each {G} in the 
- oracle_text advisory -- Extraplanar Lens: oracle_text diverges (similarity 0.51); scryfall='Imprint — When this artifact enters, you may exile target land you control.
Whenever a land with the same nam
- oracle_text advisory -- Horn of Greed: oracle_text diverges (similarity 0.27); scryfall='Whenever a player plays a land, that player draws a card.'
- oracle_text advisory -- Howling Mine: oracle_text diverges (similarity 0.37); scryfall="At the beginning of each player's draw step, if this artifact is untapped, that player draws an additional car
- oracle_text advisory -- Thraben Inspector: oracle_text diverges (similarity 0.26); scryfall='When this creature enters, investigate. (Create a Clue token. It\'s an artifact with "{2}, Sacrifice this toke
- oracle_text advisory -- Squadron Hawk: oracle_text diverges (similarity 0.19); scryfall='Flying
When this creature enters, you may search your library for up to three cards named Squadron Hawk, reve
- oracle_text advisory -- Curious Farm Animals: oracle_text diverges (similarity 0.10); scryfall='When this creature dies, you gain 3 life.
{2}, Sacrifice this creature: Destroy up to one target artifact or 
- oracle_text advisory -- Kami of False Hope: oracle_text diverges (similarity 0.09); scryfall='Sacrifice this creature: Prevent all combat damage that would be dealt this turn.'
- oracle_text advisory -- Enduring Innocence: oracle_text diverges (similarity 0.20); scryfall="Lifelink
Whenever one or more other creatures you control with power 2 or less enter, draw a card. This abili
- oracle_text advisory -- Lurrus of the Dream-Den: oracle_text diverges (similarity 0.23); scryfall='Companion — Each permanent card in your starting deck has mana value 2 or less. (If this card is your chosen c
- oracle_text advisory -- Careful Study: oracle_text diverges (similarity 0.27); scryfall='Draw two cards, then discard two cards.'
- oracle_text advisory -- Faithless Looting: oracle_text diverges (similarity 0.59); scryfall='Draw two cards, then discard two cards.
Flashback {2}{R} (You may cast this card from your graveyard for its 
- oracle_text advisory -- Purphoros, God of the Forge: oracle_text diverges (similarity 0.60); scryfall="Indestructible
As long as your devotion to red is less than five, Purphoros isn't a creature.
Whenever anoth
- oracle_text advisory -- Mystic Retrieval: oracle_text diverges (similarity 0.49); scryfall='Return target instant or sorcery card from your graveyard to your hand.
Flashback {2}{R} (You may cast this c
- oracle_text advisory -- Magus of the Bazaar: oracle_text diverges (similarity 0.22); scryfall='{T}: Draw two cards, then discard three cards.'
- oracle_text advisory -- Cephalid Coliseum: oracle_text diverges (similarity 0.62); scryfall='{T}: Add {U}. This land deals 1 damage to you.
Threshold — {U}, {T}, Sacrifice this land: Target player draws
- oracle_text advisory -- Golgari Grave-Troll: oracle_text diverges (similarity 0.53); scryfall='This creature enters with a +1/+1 counter on it for each creature card in your graveyard.
{1}, Remove a +1/+1
- oracle_text advisory -- Stinkweed Imp: oracle_text diverges (similarity 0.64); scryfall='Flying
Whenever this creature deals combat damage to a creature, destroy that creature.
Dredge 5 (If you wou
- oracle_text advisory -- Life from the Loam: oracle_text diverges (similarity 0.68); scryfall='Return up to three target land cards from your graveyard to your hand.
Dredge 3 (If you would draw a card, yo
- oracle_text advisory -- Keranos, God of Storms: oracle_text diverges (similarity 0.58); scryfall="Indestructible
As long as your devotion to blue and red is less than seven, Keranos isn't a creature.
Reveal
- oracle_text advisory -- Mogis, God of Slaughter: oracle_text diverges (similarity 0.58); scryfall="Indestructible
As long as your devotion to black and red is less than seven, Mogis isn't a creature.
At the 
- oracle_text advisory -- Klothys, God of Destiny: oracle_text diverges (similarity 0.65); scryfall="Indestructible
As long as your devotion to red and green is less than seven, Klothys isn't a creature.
At th
- oracle_text advisory -- Ephara, God of the Polis: oracle_text diverges (similarity 0.57); scryfall="Indestructible
As long as your devotion to white and blue is less than seven, Ephara isn't a creature.
At th
- oracle_text advisory -- Phenax, God of Deception: oracle_text diverges (similarity 0.65); scryfall='Indestructible
As long as your devotion to blue and black is less than seven, Phenax isn\'t a creature.
Crea
- oracle_text advisory -- Wild Defiance: oracle_text diverges (similarity 0.21); scryfall='Whenever a creature you control becomes the target of an instant or sorcery spell, that creature gets +3/+3 un
- oracle_text advisory -- Berserk: oracle_text diverges (similarity 0.25); scryfall='Cast this spell only before the combat damage step.
Target creature gains trample and gets +X/+0 until end of
- oracle_text advisory -- Temur Battle Rage: oracle_text diverges (similarity 0.33); scryfall='Target creature gains double strike until end of turn.
Ferocious — That creature also gains trample until end
- oracle_text advisory -- Might of Old Krosa: oracle_text diverges (similarity 0.33); scryfall='Target creature gets +2/+2 until end of turn. If you cast this spell during your main phase, that creature get
- oracle_text advisory -- Vines of Vastwood: oracle_text diverges (similarity 0.44); scryfall="Kicker {G} (You may pay an additional {G} as you cast this spell.)
Target creature can't be the target of spe
- oracle_text advisory -- Legion Leadership: oracle_text diverges (similarity 0.11); scryfall="Until end of turn, double target creature's power and it gains first strike."
- oracle_text advisory -- Spellskite: oracle_text diverges (similarity 0.18); scryfall='{U/P}: Change a target of target spell or ability to this creature. ({U/P} can be paid with either {U} or 2 li
- oracle_text advisory -- Blistering Firecat: oracle_text diverges (similarity 0.21); scryfall='Trample, haste
At the beginning of the end step, sacrifice this creature.
Morph {R}{R} (You may cast this ca
- oracle_text advisory -- Hystrodon: oracle_text diverges (similarity 0.31); scryfall='Trample
Whenever this creature deals combat damage to a player, you may draw a card.
Morph {1}{G}{G} (You ma
- oracle_text advisory -- Den Protector: oracle_text diverges (similarity 0.37); scryfall="Creatures with power less than this creature's power can't block it.
Megamorph {1}{G} (You may cast this card
- oracle_text advisory -- Fire-Lit Thicket: oracle_text diverges (similarity 0.36); scryfall='{T}: Add {C}.
{R/G}, {T}: Add {R}{R}, {R}{G}, or {G}{G}.'
- oracle_text advisory -- Drogskol Captain: oracle_text diverges (similarity 0.25); scryfall="Flying
Other Spirit creatures you control get +1/+1 and have hexproof. (They can't be the targets of spells o
- oracle_text advisory -- Supreme Phantom: oracle_text diverges (similarity 0.17); scryfall='Flying
Other Spirits you control get +1/+1.'
- oracle_text advisory -- Shacklegeist: oracle_text diverges (similarity 0.17); scryfall="Flying
This creature can block only creatures with flying.
Tap two untapped Spirits you control: Tap target 
- oracle_text advisory -- Spirit of the Labyrinth: oracle_text diverges (similarity 0.08); scryfall="Each player can't draw more than one card each turn."
- oracle_text advisory -- Flooded Strand: oracle_text diverges (similarity 0.12); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Island card, put it onto the battlef
- oracle_text advisory -- Geist of Saint Traft: oracle_text diverges (similarity 0.23); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)
Whenever Geist of
- oracle_text advisory -- Lingering Souls: oracle_text diverges (similarity 0.16); scryfall='Create two 1/1 white Spirit creature tokens with flying.
Flashback {1}{B} (You may cast this card from your g
- oracle_text advisory -- Patrician Geist: oracle_text diverges (similarity 0.14); scryfall='Flying
Other Spirits you control get +1/+1.
Spells you cast from your graveyard cost {1} less to cast.'
- oracle_text advisory -- Mausoleum Wanderer: oracle_text diverges (similarity 0.19); scryfall="Flying
Whenever another Spirit you control enters, this creature gets +1/+1 until end of turn.
Sacrifice thi
- oracle_text advisory -- Skyclave Apparition: oracle_text diverges (similarity 0.28); scryfall="When this creature enters, exile up to one target nonland, nontoken permanent you don't control with mana valu
- oracle_text advisory -- White Orchid Phantom: oracle_text diverges (similarity 0.21); scryfall='Flying, first strike
When this creature enters, destroy up to one target nonbasic land. Its controller may se
- oracle_text advisory -- Usher of the Fallen: oracle_text diverges (similarity 0.09); scryfall='Boast — {1}{W}: Create a 1/1 white Human Warrior creature token. (Activate only if this creature attacked this
- oracle_text advisory -- Millicent, Restless Revenant: oracle_text diverges (similarity 0.16); scryfall='Affinity for Spirits (This spell costs {1} less to cast for each Spirit you control.)
Flying
Whenever Millic
- oracle_text advisory -- Zhur-Taa Druid: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {G}.
Whenever you tap this creature for mana, it deals 1 damage to each opponent.'
- oracle_text advisory -- Spark Elemental: oracle_text diverges (similarity 0.46); scryfall="Trample, haste (This creature can deal excess combat damage to the player or planeswalker it's attacking. This
- oracle_text advisory -- Ball Lightning: oracle_text diverges (similarity 0.53); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
Haste (Th
- oracle_text advisory -- Flamekin Bladewhirl: oracle_text diverges (similarity 0.12); scryfall='As an additional cost to cast this spell, reveal an Elemental card from your hand or pay {3}.'
- oracle_text advisory -- Sunspine Lynx: oracle_text diverges (similarity 0.19); scryfall="Players can't gain life.
Damage can't be prevented.
When this creature enters, it deals damage to each playe
- oracle_text advisory -- Hellspark Elemental: oracle_text diverges (similarity 0.13); scryfall='Trample, haste
At the beginning of the end step, sacrifice this creature.
Unearth {1}{R} ({1}{R}: Return thi
- oracle_text advisory -- Nova Chaser: oracle_text diverges (similarity 0.12); scryfall='Trample
Champion an Elemental (When this enters, sacrifice it unless you exile another Elemental you control.
- oracle_text advisory -- Thunderkin Awakener: oracle_text diverges (similarity 0.17); scryfall="Haste
Whenever this creature attacks, choose target Elemental creature card in your graveyard with toughness 
- oracle_text advisory -- Mogg Maniac: oracle_text diverges (similarity 0.31); scryfall='Whenever this creature is dealt damage, it deals that much damage to target opponent or planeswalker.'
- oracle_text advisory -- Spiteful Sliver: oracle_text diverges (similarity 0.17); scryfall='Sliver creatures you control have "Whenever this creature is dealt damage, it deals that much damage to target
- oracle_text advisory -- Nomads en-Kor: oracle_text diverges (similarity 0.11); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Shaman en-Kor: oracle_text diverges (similarity 0.13); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Stuffy Doll: oracle_text diverges (similarity 0.14); scryfall='Indestructible
As this creature enters, choose a player.
Whenever this creature is dealt damage, it deals th
- oracle_text advisory -- Guilty Conscience: oracle_text diverges (similarity 0.13); scryfall='Enchant creature
Whenever enchanted creature deals damage, this Aura deals that much damage to that creature.
- oracle_text advisory -- Screaming Nemesis: oracle_text diverges (similarity 0.27); scryfall="Haste
Whenever this creature is dealt damage, it deals that much damage to any other target. If a player is d
- oracle_text advisory -- Blasphemous Act: oracle_text diverges (similarity 0.20); scryfall='This spell costs {1} less to cast for each creature on the battlefield.
Blasphemous Act deals 13 damage to ea
- oracle_text advisory -- Chain Reaction: oracle_text diverges (similarity 0.41); scryfall='Chain Reaction deals X damage to each creature, where X is the number of creatures on the battlefield.'
- oracle_text advisory -- Loran's Escape: oracle_text diverges (similarity 0.10); scryfall='Target artifact or creature gains hexproof and indestructible until end of turn. Scry 1.'
- oracle_text advisory -- Worn Powerstone: oracle_text diverges (similarity 0.15); scryfall='This artifact enters tapped.
{T}: Add {C}{C}.'
- oracle_text advisory -- Flooded Grove: oracle_text diverges (similarity 0.16); scryfall='{T}: Add {C}.
{G/U}, {T}: Add {G}{G}, {G}{U}, or {U}{U}.'
- oracle_text advisory -- Hedge Maze: oracle_text diverges (similarity 0.22); scryfall='({T}: Add {G} or {U}.)
This land enters tapped.
When this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Spawning Kraken: oracle_text diverges (similarity 0.20); scryfall='Whenever a Kraken, Leviathan, Octopus, or Serpent you control deals combat damage to a player, create a 9/9 bl
- oracle_text advisory -- Koma, World-Eater: oracle_text diverges (similarity 0.19); scryfall="This spell can't be countered.
Trample, ward {4}
Whenever Koma deals combat damage to a player, create four 
- oracle_text advisory -- Serpent of Yawning Depths: oracle_text diverges (similarity 0.29); scryfall="Krakens, Leviathans, Octopuses, and Serpents you control can't be blocked except by Krakens, Leviathans, Octop
- oracle_text advisory -- Lorthos, the Tidemaker: oracle_text diverges (similarity 0.24); scryfall="Whenever Lorthos attacks, you may pay {8}. If you do, tap up to eight target permanents. Those permanents don'
- oracle_text advisory -- Whelming Wave: oracle_text diverges (similarity 0.13); scryfall="Return all creatures to their owners' hands except for Krakens, Leviathans, Octopuses, and Serpents."
- oracle_text advisory -- Kiora Bests the Sea God: oracle_text diverges (similarity 0.23); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — Create an 8/8 bl
- oracle_text advisory -- Summon: Leviathan: oracle_text diverges (similarity 0.22); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — Return each crea
- oracle_text advisory -- Hullbreaker Horror: oracle_text diverges (similarity 0.12); scryfall="Flash
This spell can't be countered.
Whenever you cast a spell, choose up to one —
• Return target spell yo
- oracle_text advisory -- Brinelin, the Moon Kraken: oracle_text diverges (similarity 0.14); scryfall="When Brinelin enters and whenever you cast a spell with mana value 6 or greater, you may return target nonland
- oracle_text advisory -- Sin, Unending Cataclysm: oracle_text diverges (similarity 0.15); scryfall="Flying, trample
As Sin enters, remove all counters from any number of artifacts, creatures, and enchantments.
- oracle_text advisory -- Trench Gorger: oracle_text diverges (similarity 0.18); scryfall='Trample
When this creature enters, you may search your library for any number of land cards, exile them, then
- oracle_text advisory -- Maze's End: oracle_text diverges (similarity 0.30); scryfall="This land enters tapped.
{T}: Add {C}.
{3}, {T}, Return this land to its owner's hand: Search your library f
- oracle_text advisory -- Azorius Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {W} or {U}.'
- oracle_text advisory -- Boros Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {R} or {W}.'
- oracle_text advisory -- Dimir Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U} or {B}.'
- oracle_text advisory -- Golgari Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {B} or {G}.'
- oracle_text advisory -- Gruul Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Izzet Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Orzhov Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {W} or {B}.'
- oracle_text advisory -- Rakdos Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {B} or {R}.'
- oracle_text advisory -- Selesnya Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Simic Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {G} or {U}.'
- oracle_text advisory -- Planar Nexus: oracle_text diverges (similarity 0.39); scryfall="This land is every nonbasic land type. (Nonbasic land types include Cave, Desert, Gate, Lair, Locus, Mine, Pow
- oracle_text advisory -- Guild Summit: oracle_text diverges (similarity 0.35); scryfall='When this enchantment enters, you may tap any number of untapped Gates you control. Draw a card for each Gate 
- oracle_text advisory -- Gates Ablaze: oracle_text diverges (similarity 0.28); scryfall='Gates Ablaze deals X damage to each creature, where X is the number of Gates you control.'
- oracle_text advisory -- Archdruid's Charm: oracle_text diverges (similarity 0.45); scryfall="Choose one —
• Search your library for a creature or land card and reveal it. Put it onto the battlefield tap
- oracle_text advisory -- Gond Gate: oracle_text diverges (similarity 0.19); scryfall='Gates you control enter untapped.
{T}: Add {C}.
{T}: Add one mana of any color that a Gate you control could
- oracle_text advisory -- Exploration: oracle_text diverges (similarity 0.12); scryfall='You may play an additional land on each of your turns.'
- oracle_text advisory -- Burgeoning: oracle_text diverges (similarity 0.20); scryfall='Whenever an opponent plays a land, you may put a land card from your hand onto the battlefield.'
- oracle_text advisory -- Manabond: oracle_text diverges (similarity 0.32); scryfall='At the beginning of your end step, you may reveal your hand and put all land cards from it onto the battlefiel
- oracle_text advisory -- Amulet of Vigor: oracle_text diverges (similarity 0.10); scryfall='Whenever a permanent you control enters tapped, untap it.'
- oracle_text advisory -- Thran Portal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
As this land enters, choose a basic land
- oracle_text advisory -- Gateway Plaza: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped.
When this land enters, sacrifice it unless you pay {1}.
{T}: Add one mana of any co
- oracle_text advisory -- Sea Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than blue.
{T}: Add {U} or one mana of th
- oracle_text advisory -- Manor Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than green.
{T}: Add {G} or one mana of t
- oracle_text advisory -- Cliffgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than red.
{T}: Add {R} or one mana of the
- oracle_text advisory -- Citadel Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than white.
{T}: Add {W} or one mana of t
- oracle_text advisory -- Black Dragon Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than black.
{T}: Add {B} or one mana of t
- oracle_text advisory -- The Black Gate: oracle_text diverges (similarity 0.37); scryfall="As The Black Gate enters, you may pay 3 life. If you don't, it enters tapped.
{T}: Add {B}.
{1}{B}, {T}: Cho
- oracle_text advisory -- Heap Gate: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.
{1}, {T}: Add one mana of any color.
{1}, {T}, Tap an untapped Gate you control: Create a Trea
- oracle_text advisory -- Baldur's Gate: oracle_text diverges (similarity 0.22); scryfall='{T}: Add {C}.
{2}, {T}: Add X mana of any one color, where X is the number of other Gates you control.'
- oracle_text advisory -- Basilisk Gate: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}, {T}: Target creature gets +X/+X until end of turn, where X is the number of Gates you cont
- oracle_text advisory -- Talon Gates of Madara: oracle_text diverges (similarity 0.20); scryfall='When this land enters, up to one target creature phases out.
{T}: Add {C}.
{1}, {T}: Add one mana of any col
- oracle_text advisory -- Vexing Devil: oracle_text diverges (similarity 0.11); scryfall='When this creature enters, any opponent may have it deal 4 damage to them. If a player does, sacrifice this cr
- oracle_text advisory -- Golgari Rot Farm: oracle_text diverges (similarity 0.27); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {B}{
- oracle_text advisory -- Copperline Gorge: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Graven Cairns: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.
{B/R}, {T}: Add {B}{B}, {B}{R}, or {R}{R}.'
- oracle_text advisory -- Lotus Vale: oracle_text diverges (similarity 0.25); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Scorched Ruins: oracle_text diverges (similarity 0.50); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Lotus Field: oracle_text diverges (similarity 0.14); scryfall='Hexproof
This land enters tapped.
When this land enters, sacrifice two lands.
{T}: Add three mana of any on
- oracle_text advisory -- Blood Sun: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, draw a card.
All lands lose all abilities except mana abilities.'
- oracle_text advisory -- Fastbond: oracle_text diverges (similarity 0.19); scryfall="You may play any number of lands on each of your turns.
Whenever you play a land, if it wasn't the first land
- oracle_text advisory -- Grim Tutor: oracle_text diverges (similarity 0.17); scryfall='Search your library for a card, put that card into your hand, then shuffle. You lose 3 life.'
- oracle_text advisory -- Diabolic Revelation: oracle_text diverges (similarity 0.16); scryfall='Search your library for up to X cards, put those cards into your hand, then shuffle.'
- oracle_text advisory -- Dimir Machinations: oracle_text diverges (similarity 0.33); scryfall="Look at the top three cards of target player's library. Exile any number of those cards, then put the rest bac
- oracle_text advisory -- Keldon Champion: oracle_text diverges (similarity 0.35); scryfall='Haste
Echo {2}{R}{R} (At the beginning of your upkeep, if this came under your control since the beginning of
- oracle_text advisory -- Keldon Marauders: oracle_text diverges (similarity 0.26); scryfall='Vanishing 2 (This creature enters with two time counters on it. At the beginning of your upkeep, remove a time
- oracle_text advisory -- Flame Javelin: oracle_text diverges (similarity 0.18); scryfall="({2/R} can be paid with any two mana or with {R}. This card's mana value is 6.)
Flame Javelin deals 4 damage 
- oracle_text advisory -- Browbeat: oracle_text diverges (similarity 0.04); scryfall='Any player may have Browbeat deal 5 damage to them. If no one does, target player draws three cards.'
- oracle_text advisory -- Goblin Fireslinger: oracle_text diverges (similarity 0.07); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.'
- oracle_text advisory -- Vulshok Sorcerer: oracle_text diverges (similarity 0.06); scryfall='Haste
{T}: This creature deals 1 damage to any target.'
- oracle_text advisory -- Cinder Pyromancer: oracle_text diverges (similarity 0.10); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.
Whenever you cast a red spell, you may un
- oracle_text advisory -- Teetering Peaks: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.
When this land enters, target creature gets +2/+0 until end of turn.
{T}: Add {R}.'
- oracle_text advisory -- Worldfire: oracle_text diverges (similarity 0.09); scryfall="Exile all permanents. Exile all cards from all hands and graveyards. Each player's life total becomes 1."
- oracle_text advisory -- Keldon Halberdier: oracle_text diverges (similarity 0.38); scryfall='First strike
Suspend 4—{R} (Rather than cast this card from your hand, you may pay {R} and exile it with four
- oracle_text advisory -- Mystical Tutor: oracle_text diverges (similarity 0.31); scryfall='Search your library for an instant or sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Personal Tutor: oracle_text diverges (similarity 0.40); scryfall='Search your library for a sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Overmaster: oracle_text diverges (similarity 0.36); scryfall="The next instant or sorcery spell you cast this turn can't be countered.
Draw a card."
- oracle_text advisory -- Mistrise Village: oracle_text diverges (similarity 0.40); scryfall="This land enters tapped unless you control a Mountain or a Forest.
{T}: Add {U}.
{U}, {T}: The next spell yo
- oracle_text advisory -- Garruk's Packleader: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature you control with power 3 or greater enters, you may draw a card.'
- oracle_text advisory -- Krosan Warchief: oracle_text diverges (similarity 0.12); scryfall='Beast spells you cast cost {1} less to cast.
{1}{G}: Regenerate target Beast.'
- oracle_text advisory -- Questing Beast: oracle_text diverges (similarity 0.34); scryfall="Vigilance, deathtouch, haste
Questing Beast can't be blocked by creatures with power 2 or less.
Combat damag
- oracle_text advisory -- Thragtusk: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, you gain 5 life.
When this creature leaves the battlefield, create a 3/3 green Bea
- oracle_text advisory -- Cragplate Baloth: oracle_text diverges (similarity 0.15); scryfall="Kicker {2}{G}
This spell can't be countered.
Hexproof, haste
If this creature was kicked, it enters with fo
- oracle_text advisory -- Kaheera, the Orphanguard: oracle_text diverges (similarity 0.34); scryfall="Companion — Each creature card in your starting deck is a Cat, Elemental, Nightmare, Dinosaur, or Beast card. 
- oracle_text advisory -- Contested Cliffs: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{R}{G}, {T}: Target Beast creature you control fights target creature an opponent controls. (Ea
- oracle_text advisory -- Elder Gargaroth: oracle_text diverges (similarity 0.14); scryfall='Reach, vigilance, trample
Whenever this creature attacks or blocks, choose one —
• Create a 3/3 green Beast 
- oracle_text advisory -- Garruk's Harbinger: oracle_text diverges (similarity 0.19); scryfall='Hexproof from black
Whenever this creature deals combat damage to a player or planeswalker, look at that many
- oracle_text advisory -- Migloz, Maze Crusher: oracle_text diverges (similarity 0.18); scryfall='Migloz enters with five oil counters on it.
{1}, Remove an oil counter from Migloz: It gains vigilance and me
- oracle_text advisory -- Nykthos, Shrine to Nyx: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}, {T}: Choose a color. Add an amount of mana of that color equal to your devotion to that co
- oracle_text advisory -- Bloated Contaminator: oracle_text diverges (similarity 0.18); scryfall='Trample
Toxic 1 (Players dealt combat damage by this creature also get a poison counter.)
Whenever this crea
- oracle_text advisory -- Woodland Bellower: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may search your library for a nonlegendary green creature card with mana value 
- oracle_text advisory -- Sunpetal Grove: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control a Forest or a Plains.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Oblivion Ring: oracle_text diverges (similarity 0.17); scryfall="When this enchantment enters, exile another target nonland permanent.
When this enchantment leaves the battle
- oracle_text advisory -- Enchantress's Presence: oracle_text diverges (similarity 0.10); scryfall='Whenever you cast an enchantment spell, draw a card.'
- oracle_text advisory -- Sterling Grove: oracle_text diverges (similarity 0.19); scryfall="Other enchantments you control have shroud. (They can't be the targets of spells or abilities.)
{1}, Sacrific
- oracle_text advisory -- Enchanted Evening: oracle_text diverges (similarity 0.10); scryfall='All permanents are enchantments in addition to their other types.'
- oracle_text advisory -- Opalescence: oracle_text diverges (similarity 0.18); scryfall='Each other non-Aura enchantment is a creature in addition to its other types and has base power and base tough
- oracle_text advisory -- Calming Verse: oracle_text diverges (similarity 0.15); scryfall="Destroy all enchantments you don't control. Then if you control an untapped land, destroy all enchantments you
- oracle_text advisory -- Force of Vigor: oracle_text diverges (similarity 0.21); scryfall="If it's not your turn, you may exile a green card from your hand rather than pay this spell's mana cost.
Dest
- oracle_text advisory -- Parallax Wave: oracle_text diverges (similarity 0.21); scryfall="Fading 5 (This enchantment enters with five fade counters on it. At the beginning of your upkeep, remove a fad
- oracle_text advisory -- Scurry Oak: oracle_text diverges (similarity 0.52); scryfall='Evolve (Whenever a creature you control enters, if that creature has greater power or toughness than this crea
- oracle_text advisory -- Generous Ent: oracle_text diverges (similarity 0.46); scryfall='Reach
When this creature enters, create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token
- oracle_text advisory -- Wall of Blossoms: oracle_text diverges (similarity 0.23); scryfall='Defender
When this creature enters, draw a card.'
- oracle_text advisory -- Wall of Omens: oracle_text diverges (similarity 0.23); scryfall='Defender
When this creature enters, draw a card.'
- oracle_text advisory -- Wall of Denial: oracle_text diverges (similarity 0.39); scryfall="Defender, flying
Shroud (This creature can't be the target of spells or abilities.)"
- oracle_text advisory -- Shield Sphere: oracle_text diverges (similarity 0.29); scryfall='Defender
Whenever this creature blocks, put a -0/-1 counter on it.'
- oracle_text advisory -- Perimeter Captain: oracle_text diverges (similarity 0.37); scryfall='Defender
Whenever a creature you control with defender blocks, you may gain 2 life.'
- oracle_text advisory -- Assault Formation: oracle_text diverges (similarity 0.31); scryfall="Each creature you control assigns combat damage equal to its toughness rather than its power.
{G}: Target cre
- oracle_text advisory -- Arcades, the Strategist: oracle_text diverges (similarity 0.53); scryfall="Flying, vigilance
Whenever a creature you control with defender enters, draw a card.
Each creature you contr
- oracle_text advisory -- Overgrown Battlement: oracle_text diverges (similarity 0.20); scryfall='Defender
{T}: Add {G} for each creature you control with defender.'
- oracle_text advisory -- Tree of Redemption: oracle_text diverges (similarity 0.15); scryfall="Defender
{T}: Exchange your life total with this creature's toughness."
- oracle_text advisory -- Jaddi Offshoot: oracle_text diverges (similarity 0.33); scryfall='Defender
Landfall — Whenever a land you control enters, you gain 1 life.'
- oracle_text advisory -- Spara's Headquarters: oracle_text diverges (similarity 0.50); scryfall='({T}: Add {G}, {W}, or {U}.)
This land enters tapped.
Cycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Master Apothecary: oracle_text diverges (similarity 0.17); scryfall='Tap an untapped Cleric you control: Prevent the next 2 damage that would be dealt to any target this turn.'
- oracle_text advisory -- Battletide Alchemist: oracle_text diverges (similarity 0.34); scryfall='If a source would deal damage to a player, you may prevent X of that damage, where X is the number of Clerics 
- oracle_text advisory -- Soltari Visionary: oracle_text diverges (similarity 0.28); scryfall='Shadow (This creature can block or be blocked by only creatures with shadow.)
Whenever this creature deals da
- oracle_text advisory -- Glowrider: oracle_text diverges (similarity 0.10); scryfall='Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Fiend Hunter: oracle_text diverges (similarity 0.14); scryfall="When this creature enters, you may exile another target creature.
When this creature leaves the battlefield, 
- oracle_text advisory -- Leonin Relic-Warder: oracle_text diverges (similarity 0.22); scryfall="When this creature enters, you may exile target artifact or enchantment.
When this creature leaves the battle
- oracle_text advisory -- Ancestor's Prophet: oracle_text diverges (similarity 0.06); scryfall='Tap five untapped Clerics you control: You gain 10 life.'
- oracle_text advisory -- Westvale Abbey: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{5}, {T}, Pay 1 life: Create a 1/1 white and black Human Cleric creature token.
{5}, {T}, Sacr
- oracle_text advisory -- Ormendahl, Profane Prince: oracle_text diverges (similarity 0.07); scryfall='Flying, lifelink, indestructible, haste'
- oracle_text advisory -- Well of Lost Dreams: oracle_text diverges (similarity 0.15); scryfall='Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of life you gained. If yo
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).
- claude_sweep recorded at commit 62df45c88 (HEAD f3759e2c1355); re-run if play changed since (play_invariants + smoke digests track play live).

<!-- verify_deck:end -->
