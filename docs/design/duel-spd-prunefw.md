# Duel prune framework: prune by default, reopen on confounders (spd-prunefw, 2027-01-02)

Branch `wip/spd-prunefw`, based on `wip/ctl-int13kf` (6fa7ac7463). Part of the 01-02 speed fan-out
(`logs/duel/ideas/SPEED-BRIEF.md`; hard rules in `logs/duel/ideas/IDEAS-BRIEF.md`). Two sibling agents write deck prunes
on top of this layer: spd-prunecyc (Cyclone, EE) and spd-pruneaggro (Stompy, Merfolk, Midrange Burn).

**What this branch holds**

| Part | State |
|---|---|
| Inventory of every duel prune (section 2) | design (read-only survey) |
| Decision classes ranked by work, from set 11 logs (section 3) | measured offline from existing logs; no games run |
| Confounder model, tags and land classes for the 5 + next 5 decks (section 4) | **code + data**: `Confounders.h/.cpp`, `duel_card_confounders.json` (165 cards, every main-deck card of all 10 decks) |
| Prune gate + census (section 5) | **code**: `PruneGate.h/.cpp`, a `CensusRoot` in DuelRunner, `scripts/duel_prune_census.py` |
| Generic categories (section 6) | **code**: LAND_CANON (wired), EARLY_LAND_TAGS (wired), TARGET_TWIN (function only, no call site yet); all default OFF |
| Unit tests | **code**: `test/unit/test_duel_prunegate.cpp` |
| Validation plan, USER presentation (section 7) | design |

Nothing was built or run under the brief (inference only). Syntax was checked once through the small-job lane (section 9).
**Every lever is default OFF, and so is the census. With all of them off, play is byte-identical**: the new hooks return the
base answer and allocate nothing. The single exception is a one-time load of two small JSON files the first time an opted-in
deck reaches a hook with a lever or the census on.

---

## 1. USER rulings this implements (verbatim)

2026-12-30 (from `origin/land/fcm-20261227:docs/design/duel-heuristic-prunes.md`): prune CATEGORIES are shared; decks opt
into them with data, not code. Card tags carry severity (tempo / value / game). A counter deck is a land-drop punisher only
when the land is our last card. Tax counters make mana extra only past the largest tax.

2027-01-02, relayed by the coordinator:

1. *"Some of the prunes could be like "the order of these decisions don't matter so order them" type of thing. For example
   with land drops where we aren't missing any colours there are a number of ways of ordering them and most of the type a
   human will either just do so arbitrarily or based on a simple rule. For example, playing fast lands first, playing shocks
   or preferably triomes when we can play them tapped. Humans do not spend long on these decisions and its rare that there is
   a punish for doing so."*
2. *"We already have the Archive Trap example of when a certain type of land could punish, but there are also ones like Blood
   Sun, where you want to rid yourself of fetch lands early because they cease to work."*
3. *"More importantly than cracking them early is that you play them early. If they are played they can be cracked in
   response to Blood Sun, but if not you are out of luck."*
4. *"And importantly, even if effects like these impact some of the land order they rarely impact the whole order. So for
   example Blood Sun would not have to change the order you play one fetch land vs another fetchland or a non-fetchland vs
   another non-fetchland although it may have a small impact for certain types in the latter. Bouncelands would be the kind
   where it probably could change the order since you would rather play them late if possible. That's assuming we even find
   a reliable prune for bouncelands which may or may not be the case."*

How each one lands:
- (1) makes ORDER CANONICALISATION a first-class category (LAND_CANON, section 6.1; the other order classes are surveyed in
  section 6.4).
- (2) and (3) are land rules on the confounder card: `affects` (a land class or property) plus `act`. The act is reopen
  (full menu), promote (play that class first) or demote (play it last while another land remains). Blood Sun is
  `promote fetch`: the fetch is played early, and cracking stays "as late as possible, in response if need be". The EOT
  fetch rule is untouched.
- (4) is why the order is a list of CLASSES with a within-class rule, and why a confounder moves only a class boundary.
  Promote and demote never reorder within a class. Bouncelands are a separate, always-kept class until a census shows a
  rule (section 6.1).

Standing rules that bind every line of code here:
- **NO-GREEDY:** a category only restricts or orders. It never returns one option out of several, except the one-option
  shape that is already allowed.
- **"Do nothing more" is never prunable.**
- **Prunes are default OFF** until data shows them safe AND the USER agrees (2026-12-22).
- **A sound fold defaults ON with an identity test** (coordinator, 01-02).

---

## 2. Inventory of existing duel prunes (condensed)

Source: a read-only survey of `wip/spd-prunefw` @ 6fa7ac7463. Kind codes:
- **L** lossy narrowing; **O** order only; **C** completeness widening.
- **hs** = has a heurarm slot (so it can be pooled into one A/B batch); **env** = set per process only.

### 2.1 Land drop and fetch

| Flag | Default | Narrows | Reopens today | Status |
|---|---|---|---|---|
| MTG_DUEL_EARLY_LAND | OFF hs | Removes no-land plans and the no-land idle pass while standing mana < per-deck "always" threshold | human/unpruned; M >= ideal; Searing Blaze landfall hold; decklist punisher (Land Tax, Burgeoning, Archive Trap) | OFF pending A/B + USER |
| MTG_EE_LANDDROP_P1 | ON hs | EE no-land cast plans | human/unpruned; `hand_disruption`; EE census >= 6 | USER Q6 12-22 |
| MTG_EE_LANDDROP_P2 | OFF hs | also the no-land idle pass | same | OFF (conflicts with "do nothing more") |
| ruled fetch prune (`RuledFetchPrune`, manifest fetch mode 3) | ON | fetch targets to one, except mana-needed-now + nonbasic-only colour + pressures_life | human, `UnprunedGate::Fetch` | USER WP21 12-06 |
| MTG_DUEL_BASICS_VS_PUNISHER | ON hs | basics first in fetch / land-search ORDER | live only vs `punishes_nonbasics` | USER 12-26/12-28 |
| MTG_DUEL_LAND_NEED | ON hs | land-search pick order by pip need | none needed | shipped |
| MTG_DUEL_FETCH_DEFER | OFF hs | basic instead of shock | human/unpruned | OFF |
| MTG_DUEL_EOT_FETCH_RULE | ON hs | one-option crack at the opponent's end step | landfall payoff held; life unaffordable; known top | USER 12-31 |
| MTG_DUEL_NODROP_TIMING_FOLD / KNOWN_TOP_MAIN | ON env | fold-ish crack drops | human off | shipped |
| MTG_DUEL_MBURN_T1_MOUNTAIN | ON hs | first drop: no nonbasic while a basic is in hand (unless it makes a colour the basics do not) | human/unpruned at the call site | USER item 11 |
| MTG_DUEL_LIFE_TIE / PROGRESS_TIE | ON hs | tie orders | n/a | USER 12-30/12-31 |

### 2.2 Removal, threat, Terastodon, land hate

| Flag | Default | Narrows | Reopens today | Status |
|---|---|---|---|---|
| MTG_DUEL_TERA_PRUNE | ON **env** | Terastodon opposing menu (verdict, own-count range, cap 8) | **only `!DecisionUnpruned(TeraK)`, no human check**; desperate -> uncertain | USER 12-22 |
| MTG_DUEL_PERM_RANK | OFF hs | permanent rank for Terastodon / removal | via Tera path | USER item 9 |
| MTG_DUEL_THREAT_ORDER / THREAT_E1A | ON hs | target ORDER by owner threat tier | none needed | USER Q4 |
| MTG_DUEL_MER3 | OFF hs | opposing targets restricted to answer-first class | human/unpruned | OFF |
| MTG_DUEL_MER4 / ISLANDIZE_NOOP_LAST | ON | islandize host order | none | shipped |
| MTG_DUEL_RETURN_COUNTER_TOP | OFF hs | Remand only vs the top threat | c.human | USER item 4 |
| MTG_DUEL_LANDHATE_NEED, HEX_TAX_ORDER, SAC_VALUE_ORDER | OFF | orders | none | OFF |

### 2.3 Attack holds, EE, Stompy, Merfolk, Cyclone, MBurn

| Flag | Default | Narrows | Reopens today | Status |
|---|---|---|---|---|
| MTG_DUEL_ATTACK_HOLD | ON hs | C: adds up to 4 held-back attack classes | pre-combat, !human | USER D-6 |
| MTG_DUEL_AH_PRUNE_CHUMP / SAFE / THREAT_FIRST / ROOT_ONLY | OFF hs | drop / order holds | fan off in human play | A/B ready |
| MTG_EE_WAVE_WINDOWS | OFF hs | own-turn Wave targets by role | human/unpruned | USER item 3 |
| MTG_EE_ORING_HOLD | OFF hs | no O-Ring onto own blink-inert only | human | OFF |
| MTG_DUEL_EE_PITCH_BUCKET | ON **env** | FoV pitch to minimum RemovalLoss | human/unpruned | int13kc Q1 |
| MTG_EE_USER_PRUNE | ON | tutor and Grove rules | human, Tutor gate | USER-authored |
| EE `DuelResponseMenu` windows (no flag) | always | after-cast / blockers / attackers / begin-combat / end-step window restrictions | `MenuCtx::human` | USER-ruled |
| MTG_DUEL_STOMPY_TUTOR_SHORTLIST | OFF hs | tutor shortlist, floor 2 | human, Tutor gate | USER item 8 |
| MTG_DUEL_STOMPY_THREAT | ON **env** | threat tiers (order) | none | int13ke Q |
| MTG_DUEL_VIAL_WINDOWS | OFF hs | main-phase Vial puts | c.human | USER item 7 |
| Merfolk opresp Vial windows (no flag) | always | after-blockers lords / Image only | **no human reopen** | built-in |
| Cyclone `SweepXCandidates` (no flag) | always | X in {all, spare} | XSpell gate; **no human check** | built-in |
| MTG_DUEL_INSTANT_WINDOWS | OFF hs | own-turn instant windows | human | USER item 12 |
| MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE | OFF **env** | surplus Remands | **unpruned only** | OFF |
| MTG_DUEL_CYC_PB_BUCKETS / DELUGE_PRESSURE | OFF hs | put-back buckets / Deluge level | human | USER item 5 |
| MTG_CYCLONE_KEEP_LAST_CYCLONE | OFF hs | never cycle the last Cyclone | human | USER item 6 |
| MTG_DUEL_CYCLE_NEEDS_REPLACER | ON hs | end-step cycling only with a Cyclone out | c.human | USER Q12 |
| MTG_DUEL_MBURN_MUSTKILL | OFF hs | fixed burn creature targets | human, FixedBurnTarget gate | USER item 10 |
| Opponent-turn response menus (no flag) | always | window set; burn / draw / face-burn timing | c.human | built-in |

### 2.4 Vote, idle, ties (src/ai/NcK.h)

NCK_IDLE_YIELDS (ON hs), the IDLE_* variants (ON env), NOWIN_TOPS (ON), and the LAND_TWIN / HONEST_TWIN / LONE_PROPOSAL folds
(ON) are all orders or folds. NCK_SUPERMAJ and NCK_ADAPT_K are OFF (USER items 13, 14). Sound folds already ON:
FC_ADD_TRUNC, WAVE_TWIN_FOLD, BLOCK_ONE_FOLD, FC_ADD_BLIND, CF_ZONE_FOLD, OUTCOME_DUP_FOLD, and the SameCombatFacts block
folds.

### 2.5 What the inventory says about a framework (each point is addressed in the column on the right)

| Gap found | Addressed by |
|---|---|
| Two role systems. `deckprune::SetCardRoleTable` is never called, so `CardRolesOf` always falls back to card data. `duelroles::Find` serves EE. | A third table was NOT merged in; the confounder table is separate by design (section 4.3). A merge is mechanical and owed. |
| `OpponentProfile` bits describe the decklist, not the live game. **No rule reads live opponent resources** (untapped mana, hand size). | `duelconf::Ctx` grades each tag Board / Known / Likely / Gone from PUBLIC zones, and carries opp untapped mana and hand size (`CanRespondNow`). |
| Several rules have no human reopen (TERA_PRUNE, the Merfolk opresp Vial windows, CYC_SURPLUS_REMAND, SweepXCandidates). | The gate adds kHuman / kUnpruned structurally. Old rules are NOT migrated (out of scope; listed for the deck agents). |
| Many lossy levers are env-only, so they cannot be pooled into one A/B. | Every new category gets a heurarm slot. Migrating the old env-only levers is owed. |
| Reopens are written inside each rule and **none is logged** (the USER's 12-31 "flag the cut cases"). | The census records every would-be prune and its reopen reasons. |
| Duplicates: early land vs EE LANDDROP_P1; three permanent rankings; three Remand narrowings. | EARLY_LAND_TAGS feeds the one DuelBase punisher test. The rest is left to the deck agents. |

---

## 3. Which decision classes generate the work (set 11 control, 84 games, 160.1 CPU-h)

Scripts: `build/scratch/spd-prunefw/{classwork.py, extract_votes.py, dcost_agg.py}`; tables in `classwork_s11_ctl.md`
(scratch, regenerable). Sources are the per-half-turn CPU accounting and the [nc-k] vote lines.

**CPU by component** (all decks):

| Component | CPU-h | Share | Notes |
|---|---|---|---|
| Counterfactual forecast games | 108.1 | **68%** | Set 10 was also 68%. EE's addition CFs alone are 79.7 h (88% of EE's CPU). **EE->Cyclone is 51.0 h, 32% of the set.** Removal / counter CFs are <= 10-15%. |
| Vote stage 2 | 22.0 | 14% | Completeness rounds are 93% of EE's stage 2; re-scores are 44% of Cyclone's. |
| Stage 1 (K=8 world searches) | 14.8 | 9% | |
| Main forecasts | 9.7 | 6% | |
| Response windows (as responder) | 5.5 | 3% | but **26% of response moves exceed 60 s** |
| Mid-turn re-solves | 5.9 own | 3.7% | ~28 h once their CF is charged |
| Lookahead block search | 2-8% | | The 12-31 "79% of Merfolk" figure is not confirmed. |
| MBurn main-2 re-entry loop (> 20 decisions in a half-turn) | | 13% of MBurn | A defect, not a prune target. Owed to spd-pruneaggro. |

**Stage-2 work by the axis a losing candidate differs on.** Each cell is a share of that deck's stage-2 CPU. "single" = it
differs on this axis only; "any" = it differs on this axis, maybe with others. The collapse factor is N / N_after if the axis
were fixed to the played value.

| Axis | single | any | Collapse factor (EE / Cyc / Mer / Stompy / MBurn) |
|---|---|---|---|
| hold vs deploy (`<pass>` vs a plan) | 20% | 20% | unprunable ("do nothing more") |
| cast set: swap / more / less | 9 / 7 / 6% | 16-19% | the search's real job |
| **land drop choice** (which / none / entry mode) | **5%** | **25%** | **1.22 / 1.26 / 1.26 / 1.23 / 1.06** |
| fetch target / crack timing | 1% | 12% | 1.12 / 1.05 / 1.00 / 1.00 / 1.00 |
| targets | 3% | 4% | 1.40 / 1.16 / 1.03 / **2.97** / 1.15 |
| attack holds | 1% | 3% | 1.03-1.18 |
| **cast order (same set)** | **0%** | **0%** | 1.00 everywhere |
| **mana payment / pitch** | **0%** | **0%** | 1.00 everywhere |
| Remand / counter pins | 0% | 0% | |
| multi-axis | 31% | | |

**Ranking of classes a provider-side prune can reach** (by CPU it could remove):
1. **Forecast CF addition games (68%)**. Far the largest, and **outside this framework**. They are opponent-model work, USER
   item 1, not ruled. The confounder table could later SCOPE them (e.g. CF additions only for cards whose tags are likely and
   castable now); that is a proposal for the forecast agents, not built here.
2. **Land drop choice.** About 25% of stage-2 candidates touch it, and fixing it collapses 1.22-1.26x in four decks. It is
   the largest in-window class that humans play by a simple rule, and it also appears in every stage-1 world search (world
   root options: median 7-12, p90 44-80). It is LAND_CANON's target.
3. **Targets.** Stompy 2.97x, EE 1.40x. Some of this is sound (field-identical twins; TARGET_TWIN) and the rest is deck
   judgement (spd-pruneaggro).
4. **Response windows.** Small CPU, but the worst per-move latency. Live-resource confounders (`CanRespondNow`) are the
   missing reopen the survey found.
5. **Cast order, payment, tap order.** **0% at vote level: already folded or exempt.** No category is needed (section 6.4).

What could not be measured: set 11's batch.err lacks the [duel-cf], [fc-trace], [budget-bind] and [duel-dcost] lines, so
the put-back share and the per-CF cause are unknown. The census (section 5.3) is the instrument that fills this in for the
prunable classes.

---

## 4. Confounder model and card classification

### 4.1 Model

A **confounder** is anything that makes the canonical choice possibly wrong. There are two sides:
- **Opposing-side** (tags on the opponent's cards): what the card can do TO US. Each tag is graded from PUBLIC information
  only. The determinised hidden hand is never read.
  - **Board**: it is on the opponent's battlefield.
  - **Known**: it is in the opponent's publicly known hand (`m_public_known`).
  - **Likely**: copies remain unseen (decklist count minus public copies in play, graveyard, exile and known hand).
  - **Gone**: every copy is accounted for.
- **Own-side** (`self` tags on our cards): what our own card wants from our choices. These are `land_subtype` (Utopia Sprawl
  needs a Forest host), `landfall` (a fetch is two landfall events) and `land_count`.

**Fail safe.** An opposing card missing from the table sets `kIncompleteList`, which reopens every category. The same happens
when there is no decklist. A wrong card list can therefore only cost speed, never a line.

**Three actions** a confounder can take on an ordered-class category (USER 01-02, items 2-4):
- **reopen**: keep the full menu (e.g. a colour need that the options differ on);
- **promote class X**: restrict the candidate set to class X while one is in hand, i.e. the alternative canonical order
  ("play it first"). Blood Sun promotes fetch.
- **demote class X**: remove class X while any other land remains ("play it last"). Price of Progress and Wasteland demote
  nonbasic; Archive Trap and Cosi's Trickster demote library-searching lands; Lord of Atlantis, Master of the Pearl Trident
  and Tide Shaper demote Island-typed lands; Street Wraith demotes Swamp-typed lands.

Promote and demote act on one class boundary only, never within a class (USER item 4). A promote and a demote that hit the
same land reopen. Every rule carries the USER's **severity** (tempo / value / game) for the census and for the USER's review;
no code reads severity yet.

**"Play the vulnerable land early" (USER item 3) generalised.** The rule shape is "a land that stops working, or stops being
crackable, once the hoser lands: promote it", while the activation timing stays as late as possible. It fits:
- Blood Sun vs fetch;
- Blood Moon and Back to Basics vs fetch (crack in response to the hoser, for a basic). Neither card is in cards.json, so
  neither is in the table; see Q6.
- Wasteland vs fetch (a cracked fetch is a basic Wasteland cannot hit).

It does not fit Price of Progress (a played nonbasic is what it counts), so that rule is a demote.

### 4.2 Schema (`src/cards/data/duel_card_confounders.json`, loader `src/ai/duel/Confounders.cpp`)

```
"<card>": { "speed": "sorcery|instant|flash|permanent|land",
            "tags": [counter, free, removal_instant, removal_noncreature, burn_face, flash_blocker, trick,
                     sweeper_creature, sweeper_noncreature, discard, hand_punish, land_drop_punish, search_punish,
                     nonbasic_punish, land_ability_punish, island_punish, swamp_punish, land_hate, graveyard_hate,
                     mill, attack_lock],
            "self": [land_subtype, landfall, land_count], "self_subtype": "Forest",
            "counter": "hard|tax|tempo|conditional", "tax": 2,
            "land": "basic|fast|check|shock|triome|tapland|horizon|filter|fetch      (narrowable)
                     |bounce|depletion|storage|utility|manland|mdfc",                (always kept)
            "searches": true, "nonmana": true,
            "land_rules": [ {"affects": "fetch|nonbasic|basic|island_typed|swamp_typed|searches_library|
                                        nonmana_ability|utility", "act": "reopen|promote|demote",
                             "sev": "tempo|value|game"} ] }
```

- A parse error names the card and field (`[duel-confounders] ...`), and the table then counts as incomplete, so it reopens.
- The unit test checks that the table covers every card of all 10 decks, and that its land set equals cards.json's lands.
- Override path: `MTG_DUEL_CONFOUNDERS_FILE`.

### 4.3 Why a separate table, not `duel_card_roles.json`

The roles table (89 cards) says what a card IS to its owner: threat tier, mana, lord. Its reader is `duelroles::Find`. The
confounder table says what a card DOES TO THE OTHER PLAYER, plus land classes.
- Different consumers, different vocabulary, and no overlapping field. Keeping them apart let this branch land without
  touching a reader the EE Wave windows depend on.
- Merging is mechanical: one file, two sections, one loader. It is owed together with retiring `deckprune::CardRolesOf`'s
  never-loaded table (survey gap 1).

### 4.4 Classification of the 10 decks (the confounders each deck PRESENTS to its opponent)

| Deck | Opposing-side confounders (tags, land rules) | Own-side (self) | Land classes |
|---|---|---|---|
| Enchanted Evening | Parallax Wave (removal_instant), Force of Vigor (free, removal_noncreature), Calming Verse (sweeper_noncreature) | Utopia Sprawl: land_subtype Forest | basic, check, shock, fetch x2 |
| Stompy | Call of the Wild (flash_blocker), Terastodon (land_hate) | none | basic only |
| Merfolk | Vodalian Hexcatcher (counter tax 1, free, flash_blocker), Sink into Stupor (counter tempo), Aether Vial (flash_blocker), Spreading Seas / Tide Shaper (land_hate); **Lord of Atlantis, Master of the Pearl Trident: demote island_typed (value); Tide Shaper: demote island_typed (tempo); Cosi's Trickster: demote searches_library (tempo)** | none | basic, fast, horizon, utility x2 |
| Cyclone | Remand (counter tempo), Toxic Deluge (sweeper_creature), Ulamog (mill); **Street Wraith: demote swamp_typed (tempo)** | none | basic, shock x3, filter, tapland, fetch, triome |
| Midrange Burn | Bolt, Magma Jet, Lavamancer, Searing Blaze (removal_instant, burn_face), Fireblast (free); **Price of Progress: demote nonbasic (value)** | Searing Blaze: landfall | basic, horizon |
| Delver Counterspell | Counterspell, Dismiss, Cryptic, Sublime Epiphany (hard), Spell Pierce (tax 2), Memory Lapse (tempo), Gearhulk (conditional) | none | basic, utility |
| 8 Rack | Thoughtseize, Inquisition, Raven's Crime, Wrench Mind, Liliana (discard); The Rack, Shrieking Affliction (hand_punish); Ensnaring Bridge (attack_lock); Dismember (free) | none | basic, utility x2, manland |
| Dragonstorm | none that touch our choices | none | basic, storage x2, depletion, utility |
| Mill | Counterspell (hard), Drown in the Loch (conditional); Archive Trap (free, mill; **demote searches_library, game**); Surgical Extraction (graveyard_hate); the Crabs and other mill | Hedron Crab, Ruin Crab: landfall | basic x2, fast, check, shock, fetch x2, utility |
| White Knights | Swords, Unexpectedly Absent (removal_instant), Dauntless Bodyguard (trick), Aether Vial | none | basic, depletion |

Cards outside the 10 lists, added because the USER named them or an existing rule uses them:
- Blood Sun: land_ability_punish; promote fetch (value).
- Wasteland: demote nonbasic. Strip Mine: land_hate.
- Burgeoning, Land Tax: land_drop_punish.
- Force of Will: counter hard, free.

**Bouncelands:** none of the 10 decks plays one, so there is nothing to census yet. The class exists and is always kept.

---

## 5. The framework (code)

### 5.1 The gate: `src/ai/duel/PruneGate.h`, `duelprune::Decide`

The API a deck agent calls:

```cpp
duelprune::Proposal p;
p.cat   = "my_category";      // stable snake_case census name
p.n     = int(opts.size());
p.keep  = {...};              // indices it would keep, canonical order
p.order = {...};              // optional full canonical order (refill / reorder source)
p.idle  = idle_index;         // -1 if the menu has no "do nothing more" option
p.reopen = bits;              // duelprune::Bit(kPunisher) | ... ; 0 = the prune applies
p.single_ok = false;          // true only for an already-allowed one-option shape
p.reorder_only = false;       // true: an ORDER category (keeps every option, re-ordered)
duelprune::Result r = duelprune::Decide(state, p, MyLeverOn(), &labels);
// offer r.keep (indices into opts, in order)
```

Invariants, all enforced inside `Decide` so no call site can forget them:
- `HumanPlayActive()` or `DecisionUnpruned()` adds kHuman / kUnpruned, which reopens.
- If the lever is off, or any reopen bit outside `kInfoBits` is set, the result is the identity: every index, original order.
- The idle index is always kept.
- If the keep set would be a single option and `single_ok` is false, it is refilled to 2 from the canonical order
  (NO-GREEDY).
- `reorder_only` keeps every option.
- With the lever off and the census off, nothing beyond the result vector is allocated.

Levers: every category has `MTG_DUEL_PC_<NAME>` (EnvOn, default OFF) and a heurarm slot (`DUEL_PC_LAND_CANON`,
`DUEL_PC_TARGET_TWIN`, `DUEL_PC_EARLY_LAND_TAGS`), so the arms of an A/B pool into one batch.

Opt-in: `duelprune::OptedIn(deck, "cat")` and `OptParam(deck, "cat", "param", default)` read
`src/cards/data/duel_prune_optin.json`, keyed by `DuelName()`. A category applies only when its lever is on AND the deck opts
in. Every entry there is an agent PROPOSAL; the USER owns them (Q1).

### 5.2 Confounder context: `duelconf::Ctx`

`duelconf::Build(state, me, opp)` returns per tag `{board, known, unseen}` counts, the opponent's hand size, untapped mana and
lands, the active land rules with their grade and source card, and `max_tax`. Helpers: `TagGrade`, `Likely` and
`CanRespondNow(tag)`. `CanRespondNow` is true when a source is on the board, or in hand together with untapped mana or a
likely free card. The context reads only public zones, and a unit test checks this.

Deck agents should use `Ctx` for their reopen checks instead of new `OpponentProfile` bits. It is the "live opponent
resources" confounder the survey found missing. Example: an instant-window prune reopens when
`ctx.CanRespondNow(duelconf::kCounter)`.

### 5.3 Census (`MTG_DUEL_PRUNE_CENSUS=1`, log only)

**What it is for.** It gives per-prune safety data from a normal set run, with every lever off, so play does not change.

**How it works:**
- `duelprune::CensusRoot` is constructed in `DuelRunner.cpp` at the start of each side's half-turn, right after
  `DuelLifeScope`.
- It records the real state's signature `RootSig`: turn, active player, our lands played this turn, our sorted hand card
  numbers, and our sorted permanents.
- Every `Decide` call at a node whose state has that signature ("root-equivalent": the real decision, seen in any world
  search or re-solve) is recorded once per (category, signature). There are at most 32 records per half-turn.
- Lane threads (duel-parworlds runs worlds on lane threads) find the root through a mutex-guarded registry, matched by turn
  and then signature.
- At the end of the half-turn each record is printed with what actually happened: which of our cards left the hand, and
  which lands entered.
- Each category also prints node counters:
  `[prune-census-sum] ... evals= would_narrow= reopened=`.

**Reading it:** `python3 scripts/duel_prune_census.py <batch.err> [--cat land_canon]`. It reports, per category:
- records and applied records;
- reopen reasons;
- **cut_chosen**: how often the full search played an option the prune would have cut, with repro lines (job, gi, round,
  side).

That number is the first safety figure for the USER (section 7).

**Caveats:**
- The sum counters cover the deciding thread only.
- A mid-turn re-solve's records are attributed to the half-turn's single outcome diff.
- Check in the first minutes of a census run that records appear at all. If `rec=0`, the root match is failing.

### 5.4 Hooks added to existing files (minimal, as the brief required)

| File | Change |
|---|---|
| `src/ai/duel/DuelBase.h` | **(1)** new `LandPlayOffered` override = `Base::LandPlayOffered(...) && duelprune::LandCanonOffered(...)`. It composes with MBurn's T1_MOUNTAIN, which calls `DuelBase<...>::LandPlayOffered`. **(2)** `OpponentPunishesLandDrop` takes the tag path when EARLY_LAND_TAGS is on and the deck opts in. **(3)** `EarlyLandForced` records a census note first, when the census is on. |
| `src/duel/DuelRunner.cpp` | one `CensusRoot` line per half-turn |
| `src/ai/HeuristicArm.h` | three slots |
| `CMakeLists.txt` | three sources + one test |

**No per-deck provider file was edited.**

---

## 6. Generic categories

### 6.1 LAND_CANON: order canonicalisation of the land drop (`MTG_DUEL_PC_LAND_CANON`, default OFF)

**Mechanism** (`duelprune::LandCanon`; call site `LandPlayOffered`, already gated by `!HumanPlayActive() &&
!DecisionUnpruned()` in TurnSolver):

- Input: the distinct land names in hand. MDFC fronts are skipped, so they are always offered.
- **Slots.** Up to three names are kept, each the best of its slot:
  - **untapped slot**: untapped-free, non-fetch lands, ranked Fast < Check < Basic < Filter < Horizon. This is USER item 1's
    "fast lands first" (a fast land is free only early), and a horizon land is saved for its draw later. If no land is
    untapped for free, the best shock fills this slot.
  - **tapped slot**: Triome < Tapland < "enters tapped now anyway" < Shock (paid tapped). This is USER item 1's "shocks or
    preferably triomes when we can play them tapped". It keeps the entry-mode axis searched.
  - **fetch slot** (`keep_fetch`, default 1): the fetch that fetches the most land types.
- **Within a class**: colours the deck needs (x10) + total colours, then name. Fully determined; no ties (the USER's "full
  list, one item per position" rule).
- **Always kept**: bounce, depletion, storage, utility, manland, MDFC, and any land the table does not classify.
- **Reopen (full menu)** on any of:
  - an incomplete opponent list;
  - a colour our hand needs that the candidate lands differ on (mono pips, plus hybrid pips read from `hybrid_pair`);
  - our own `land_subtype` card with no host of that subtype (Utopia Sprawl with no unenchanted Forest);
  - our own landfall card when the fetch vs non-fetch choice differs (a fetch is two landfall events);
  - an opposing `reopen` rule;
  - a promote and a demote that hit the same land.
- **Promote / demote**: applied to the class set before the slots are filled (section 4.1).
- **Not touched**: land vs no land, the idle pass, the fetch crack timing. The land choice is offered as a menu of names, and
  the search still branches over them and over every plan.

**Soundness class: LOSSY ORDER CANONICALISATION.** It is a heuristic restriction, so default OFF and it needs data plus USER
agreement. It is not a fold: sequencing untapped lands does interact with later turns, and the colour-need and self-tag
reopens are what keep that rare.
- `single_ok = true`: the WHICH-land sub-choice may collapse to one name when the hand holds one class. That is the
  one-option shape the USER asked for ("humans... just do so arbitrarily or based on a simple rule"). Land vs no-land and
  entry mode remain searched, so it is never one option out of the whole menu.

**Expected effect:**
- Upper bound from section 3: fixing the land axis collapses stage 2 by 1.22-1.26x in EE / Cyclone / Merfolk / Stompy (MBurn
  1.06x). Stage 2 is 14% of CPU, so that is ~2.5-3% of total CPU from stage 2, plus a similar factor on the stage-1 world
  searches (9% of CPU), where land names multiply every plan.
- LAND_CANON keeps up to 3 names, so it realises part of that bound: **an estimated 2-4% of small-set CPU**. The win is
  larger in decks with more land classes (Cyclone has 8), and there is none for Stompy (basics only; not opted in).
- The second benefit is the USER's diagnostic one: land-name noise leaves the census and the vote axes.

**Bouncelands:** always kept, as their own class. A "play late" rule is a candidate for when a deck with one arrives. It
needs its own census (USER item 4: "may or may not be the case").

### 6.2 EARLY_LAND_TAGS (`MTG_DUEL_PC_EARLY_LAND_TAGS`, default OFF; read only under `MTG_DUEL_EARLY_LAND`)

**Mechanism.** It replaces the three-name punisher list with a tag test. It yields "search the no-land line" when any of
these holds:
- land_drop_punish, hand_punish or discard is Likely (Land Tax, Burgeoning, The Rack, 8 Rack's discard);
- search_punish is Likely and we hold a searching land (Archive Trap, Cosi's Trickster);
- a counter is Likely and our hand is <= 1 card (USER 12-30 counter ruling).

An incomplete list yields a reopen reason.

**Soundness.** It only ADDS reopens to an already-lossy prune, so it is strictly less lossy than EARLY_LAND. It is not
adoptable on its own; it rides EARLY_LAND's A/B.

**Known gap:** the USER's 12-30 **stall test** is not implemented. EARLY_LAND's census records still show which reopen fired
(`NoteEarlyLand`), so the census can show where a stall test would have mattered.

### 6.3 TARGET_TWIN (`MTG_DUEL_PC_TARGET_TWIN`, default OFF)

**Mechanism.** `TwinTargetReps` / `TargetTwinFilter`: permanents with the same name, controller and owner that pass the
engine's `LegendCopiesInterchangeable` test (field-identical except card number) are one option. The first is the
representative.

**Soundness: SOUND FOLD candidate**, default ON once an identity run shows byte-identical play on the repros (coordinator
01-02).

**State: function only, NOT WIRED.** Several target sites already fold (SameCombatFacts, WAVE_TWIN_FOLD, the Tera reps, the
islandize folds). Wiring must start with a census of which target sites still see twins; Stompy's 2.97x target factor is
the first place to look. Owed to the deck agents (spd-pruneaggro for Stompy) or a follow-up; the API is ready.

### 6.4 Other order-canonicalisation classes (USER item 1's shape), surveyed

| Class | Work today | Verdict |
|---|---|---|
| Land drop which-land | 25% of stage-2 candidates, 1.2x | LAND_CANON (built) |
| Fetch target among equivalents | 1% single / 12% any; ruled fetch prune already one-option | covered; no new category |
| Fetch crack timing | EOT rule ON (USER 12-31) | covered. Blood Sun does not change it (USER item 3). |
| Cast order of independent spells | **0% at vote level** (collapse 1.00) | already folded (order-free memo, NcK twin folds); nothing to do |
| Mana payment / tap order | **0%** | standing exemption; nothing to do |
| Attack declaration order | attacks are a set; holds are 1-3% | nothing to order; attack-hold prunes exist (OFF, A/B ready) |
| Trigger order (simultaneous own triggers) | not separable in set 11 (no axis line) | a census candidate: apply `reorder_only` at the trigger-order site once a deck shows it |
| Land Aura host / islandize host | orders exist (ON) | covered |
| Brainstorm put-back / Ponder order | Cyclone buckets (OFF, item 5) | the deck agent's |

**Finding:** apart from the land drop, the "order doesn't matter" classes are already folded or exempt at vote level. The
remaining branching is in what to cast, whether to hold, and targets.

### 6.5 FETCH_CRACK_CANON (design only; handed over by spd-prunecyc as its D1)

**Evidence** (spd-prunecyc, `docs/design/duel-spd-prunecyc.md` on `wip/spd-prunecyc`, D1). In AB__*__Stompy__Cyclone__01
seq 133, two lines appear as separate top lines with the same value:
- `Seething Song + Ulamog + Scalding Tarn`
- `Scalding Tarn + Seething Song + Ulamog`

The set-11 axis table shows this as part of "fetch target / crack timing" (1% single / 12% any), not as cast order, because
the crack is not a cast.

**Rule.** Within a plan that cracks a fetch this turn, the crack goes immediately before the first action that reads the
library or spends the fetched land's mana. If no action does, it goes LAST. spd-prunecyc proposed "first"; I recommend
"last", because it matches the USER's "crack as late as possible" ruling and keeps the crack available in response
(Q8).

**Confounders:**
- a known library top (`Library::KnownAt(0)`, after a Ponder or Brainstorm keep), where the shuffle is itself a decision;
- a Brainstorm in hand (crack after it, to shuffle the put-backs away);
- an own landfall payoff (Searing Blaze, the Crabs), reusing the `landfall` self tag;
- an opposing shuffle or search punisher. This reuses the `search_punish` tag: Cosi's Trickster, Archive Trap.

**Soundness.** Information-set equivalence: the two orders differ only in the hidden library order, so only clairvoyant lines
are lost (USER 10-13: clairvoyant wins are not regressions). That makes it a fold candidate: default ON after an identity
check on non-clairvoyant repros, with the census recording every case where a confounder kept both orders.

**Where.** It is a plan-sequence fold, not a menu restriction, so it sits where plans are deduplicated (TurnSolver / NcK
plan keys), with a provider hook for the confounder test. It cannot go through `LandPlayOffered`. Not built here. It needs
the owner of the plan-key code, and the census API (`duelprune::Decide` with `reorder_only`) is ready for its records.

---

## 7. Validation plan, and how each prune goes to the USER

All stages use ONE pooled batch each (never a per-deck loop), on the combined branch, and run when the coordinator schedules
CPU. Deck agents are inference only.

1. **Identity.** With every lever and the census off, the pooled small-set repro batch must be byte-identical to the base
   binary. With the census on, it must also be byte-identical: the census only logs.
2. **Census run** (`MTG_DUEL_PRUNE_CENSUS=1`). Shape: the set-11 deal (5 decks round robin, 84 games), in one batch.
   - In the first 10 minutes, check that `[prune-census]` lines appear for the opted-in decks.
   - Then run `duel_prune_census.py` and report, per category: applied rate, reopen reasons, and `cut_chosen` with the repro
     list.
   - A category with `cut_chosen` at 0 (or only clairvoyant cases) goes to stage 3.
   - Each non-clairvoyant cut is root-caused first (USER 12-22: *"If the prune is lossy on a non-clairvoyant scale then we
     would need to figure out why that is the case and address it"*), on both sides of the duel. It is confirmed on a second
     seed set before being treated as real.
3. **Held-out A/B** per category.
   - The heurarm slot goes ON in one arm (flags / `b_flags` per job; side A's job flags govern both sides' forecasts), pooled
     with the control arm in one batch.
   - Seeds disjoint from the census deal.
   - Metric: **win%** (the duel objective, USER 12-26), per deck pair, plus CPU per half-turn and the move-time distribution
     (USER 12-31 targets: median ~5 s, max 60 s).
4. **Large-budget check** (USER 12-22): every game the A/B arm loses that the control won is replayed at DPE / d8 b0 from the
   deviation, to see whether the cut line holds the best play.
5. **USER presentation**, one table row per prune:

   | Prune | Decks opted in | CPU saved (h, %) | Win% delta (+/- se) | census applied / cut_chosen | cut cases: clairvoyant / root-caused / open | DPE verdicts | Recommended default |
   |---|---|---|---|---|---|---|---|

   Each row comes with its repro lines and the card-level reason for every cut case. Adoption happens only on the USER's
   explicit agreement. Until then the lever stays OFF.

TARGET_TWIN takes the fold route instead: an identity run on the repros, then default ON, with no USER adoption step beyond
reporting.

---

## 8. Risks

- **Lossy land sequencing.** Holding a fetch for a later landfall turn, or keeping a basic for a later Price of Progress
  hand, are choices LAND_CANON can remove when no confounder fires. This is why it is default OFF, and the census plus DPE
  check exists to find exactly these cases.
- **Table errors.** A mis-tagged card. Missing cards reopen, but a wrong tag does not. The tests check coverage and land-set
  equality, not tag correctness. The tags are agent-written from oracle text and cards.json and need a review (Q3).
- **Root matching.** If the census root signature misses (for example, a state field changes at the start of the half-turn),
  the census is silently empty. Stage 2 checks for this first.
- **Thread-locals vs lanes.** The LAND_CANON memo and the opt-in cache are per thread; lane threads rebuild them. That costs
  correctness nothing, but adds a small cost per lane.
- **Opponent-side use.** `LandPlayOffered` also runs for the opponent projection inside forecasts when the opponent's deck
  opts in. That is intended: forecasts get cheaper too. But the A/B must attribute effects by side.
- **Syntax only.** Nothing was compiled into a binary or run. The first build on the combined branch must run the new unit
  test.

## 9. Files

Code:
- `src/ai/duel/Confounders.h`, `src/ai/duel/Confounders.cpp`
- `src/ai/duel/PruneGate.h`, `src/ai/duel/PruneGate.cpp`
- `src/ai/duel/PruneCategories.h`, `src/ai/duel/PruneCategories.cpp`

Data:
- `src/cards/data/duel_card_confounders.json`
- `src/cards/data/duel_prune_optin.json`

Tests and tools:
- `test/unit/test_duel_prunegate.cpp`
- `scripts/duel_prune_census.py`

Hooks: `src/ai/duel/DuelBase.h`, `src/duel/DuelRunner.cpp`, `src/ai/HeuristicArm.h`, `CMakeLists.txt`.

Syntax check: one lane run (`box_lane.sh --slots 1`, 13:24Z) of `-fsyntax-only` with the Release flags of
ctl-int13kf's compile_commands over Confounders.cpp, PruneGate.cpp, PruneCategories.cpp, test_duel_prunegate.cpp,
MidrangeBurnDuel.cpp (includes DuelBase.h) and DuelRunner.cpp: **all 6 clean (rc=0, 0 errors)**. Log:
`build/scratch/spd-prunefw/syn/run.out`. Not linked and not run: the first build must run `test_duel_prunegate`.

## 10. Ranking (expected value, this branch's parts)

1. **Census + gate.** The instrument every deck prune needs for its USER table, and the "flag the cut cases" the USER asked
   for on 12-31. No play change.
2. **LAND_CANON.** The largest in-window class humans play by rule. An estimated 2-4% of small-set CPU, plus a clearer
   census.
3. **Confounder table and `Ctx`.** It lets the deck agents' prunes reopen on live opponent resources. This is the survey's
   biggest gap.
4. **TARGET_TWIN.** Sound, but its value is unknown until target sites are censused.
5. **EARLY_LAND_TAGS.** A correctness refinement of an OFF prune.

The largest lever overall, the CF addition games (68%), is outside this framework (USER item 1, forecast agents).

---

## 11. Questions for the USER (each with my recommended default; none blocks the work)

**Q1. Which decks opt into which categories, and `keep_fetch`.**
- The proposal opts LAND_CANON into EE, Merfolk, Cyclone, MBurn, Delver and Mill, each with `keep_fetch = 1`. Stompy,
  8 Rack, Dragonstorm and White Knights are left out: basics plus always-kept classes only, so there is nothing to canonise.
- EARLY_LAND_TAGS and TARGET_TWIN are opted in for all 10.
- `keep_fetch = 1` keeps the fetch as its own option beside the untapped and tapped picks. This costs about one extra name
  when a fetch is in hand, and keeps fetch-vs-untapped searched. Fetch-then-landfall and thinning are real choices, and
  MBurn has Searing Blaze.
- **Recommend:** as proposed. Revisit `keep_fetch = 0` for EE only if the census shows the fetch slot is almost never
  chosen over the untapped pick.

**Q2. Fiery Islet (MBurn) and horizon lands in the untapped order.**
- The class order puts Basic before Horizon, so with a Mountain and a Fiery Islet in hand the Islet is held for its late draw
  ability.
- T1_MOUNTAIN already does this on turn 1. LAND_CANON extends it to every turn. It would play the Islet first only when the
  Mountain is not in hand, or when the Islet's colour is needed.
- **Recommend:** Basic before Horizon on every turn, as built.

**Q3. Severities and directions of the agent-written land rules.**
- Price of Progress: demote nonbasic, value.
- Wasteland: demote nonbasic, value.
- Archive Trap: demote searches_library, game.
- Cosi's Trickster: demote searches_library, tempo.
- Lord of Atlantis / Master of the Pearl Trident: demote island_typed, value (islandwalk).
- Tide Shaper: demote island_typed, tempo.
- Street Wraith: demote swamp_typed, tempo (swampwalk).
- Blood Sun: promote fetch, value.
- Demote means "play it last while another land remains", and it never touches the land-vs-no-land choice.
- **Recommend:** as listed. Note the Street Wraith and Tide Shaper ones are weak; Tide Shaper islandises a land anyway, so
  either could be dropped if the census shows them costing lines.

**Q4. TARGET_TWIN default.** It is a sound fold by the engine's own identity test. **Recommend:** default ON after an identity
run, once a call site is wired. Until wired it does nothing.

**Q5. Bouncelands.** No deck in the 10 plays one. **Recommend:** keep the class always-kept. Add a "play late" census rule
when a deck with bouncelands enters the duel set.

**Q6. Blood Moon and Back to Basics.** They are not in cards.json, so they are not in the table.
- The USER named them. The rule I would write for both is `promote fetch` (play fetches early and crack for a basic in
  response), plus the existing basics-first fetch order.
- **Recommend:** add both when a deck plays them. The rule shape is ready and needs no code.

**Q7. Severity use.** Every rule carries tempo / value / game, but no code reads it. An option is to let `game` severity
always reopen instead of demote. **Recommend:** no. Demote is the human rule, and the census will show whether game-severity
cases need more.

**Q8. Where a fetch crack goes when no action in the plan needs it (FETCH_CRACK_CANON, section 6.5).** The fold keeps ONE
position for a crack that nothing in the plan reads. spd-prunecyc proposed first; the alternative is last.
**Recommend:** last. It matches your "crack as late as possible" ruling and keeps the crack available in response
(Blood Sun). The fold is not built yet, so this only matters once someone builds it.
