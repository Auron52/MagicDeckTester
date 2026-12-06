# A 1v1 (duel) DecisionProvider: inventory of inherited goldfish assumptions, and a design

Status: DESIGN (2026-12-05), read-only audit of `wip/duel-s1` at `bf993863d`. Nothing here is built.
USER request, verbatim: *"Also, we'll need to actually have a different provider for 1v1 play."*

Every claim below was read from code (file:line in this worktree) or from a run artifact named in place.

## A. Inventory

### A.1 How each side's provider is chosen today

* **No manifest key, no duel route.** Both sides get `SelectDecisionProvider(deck)`
  (`src/ai/DecisionProviders.cpp:32068`) -> `DetectDecisionProvider` (`:30861`): archetype detection by CARD PARAMS.
  `GoldFishRunner::SetupGame` stamps it on the state (`src/runner/GoldFishRunner.cpp:2663`); every search and rollout
  copy inherits the pointer, and `ResolveProvider(s)` reads `s.m_provider` (`src/ai/DecisionProviders.h:6264`). The duel
  side setup calls that same `SetupGame` (`src/duel/DuelRunner.cpp:1087`). The B-side block in the manifest parser only
  PRINTS the provider name (`src/runner/BatchRunner.cpp:1177`).
* **Hazard:** `MTG_PROVIDER_DECK` pins one provider for the whole PROCESS (`DecisionProviders.cpp:32070-32075`), so in
  a duel it would hijack side B too.
* **What exp6b actually ran** (`build/scratch/duel/exp6b/merged.err`, the `[play] ... provider=` lines): side A =
  `EnchantedEvening` at d5 b20 (`source=default`: EE's profile has no `value_play`); side B = `AntiLifegain`,
  `BreachingDragonstorm`, `Burn`, `CreatureGiving`, `CritterLifegain`, `Cyclone`, `Dragons`, `LandfallElementals`,
  `Giants`, `Merfolk`, `Mill`, `ModernRwBurn` (a subclass of `AntiLifegainProvider`, `DecisionProviders.h:1852`),
  `OneDropBurn`, `PreventDamage`, `Spirits`, `Stompy`, each at its goldfish `value_play` depth/budget (or the default),
  with the budget overridden on the command line.
* **Mulligan:** each side mulligans on its GOLDFISH state, with spawns, before the duel state exists
  (`DuelRunner.cpp:1083-1090`, the pairing contract). Bottoming playouts are therefore run against the passive opponent.
  The value sidecar is attached to the duel state (`AttachProfile`, `DuelRunner.cpp:545-552`).

### A.2 Duel-specific hooks that already exist

None of them is a provider class. Each is a thread-local switch (`src/core/DuelHooks.h`,
`src/core/DuelResponseHooks.h`) that engine or provider code reads.

| hook | where | kind |
|---|---|---|
| `LandTimingRuleLive` (provider hook, default `duelhook::t_land_life`) gating `DuelLandTimingFold` | `DecisionProvider.h:634-640`; `TurnSolver.cpp:109407` | restriction (USER timing model) |
| shock held to main 2; held-fetch crack plans | `TurnSolver.cpp:3456`, `:109189` | plan generation |
| fetch held at every life in a duel | `DecisionProviders.cpp:27337-27340`, `:27367` | widening |
| fetch target mode searched / top1 / basic (`DuelBasicFetchPrune`) | `DecisionProviders.cpp:27245-27304` | `searched` bypasses ONLY `OnPlayFetchWidth`; the provider's `FetchSearchCandidates` call at `:27296-27297` still runs first, and Mill's one-name `FetchCandidates` (`:1588-1603`) is upstream of all of it |
| end-of-opponent's-turn fetch crack (searched on copies) | `DuelRunner.cpp:926`, `:997` | driver |
| Vexing Devil: the defender decides | `SpellEffects.h:16943`, `:16978` | **an engine-side decision rule** (USER-ruled) |
| race lookahead: the projected opponent attacks in rollouts | `DuelHooks.h` `t_opp_combat`; `GameEngine.cpp:365-369` | opponent model |
| response windows: Wave in combat, Force of Vigor on a cycle | `DuelResponseHooks.h`; `AIEngine.cpp:10543-10548` | driver |
| defender's searched blocks + `PruneObviousNoBlocks` (default off) | `DuelChannel.cpp:370`, `:409-423`; `BatchRunner.cpp:1235` | **a heuristic prune in the driver** |
| attack hold-back under `ctrl_block` (`HoldBackAttacker`) | `DecisionProviders.cpp:9070-9080`; `Blocking.cpp:1907` | standing attack exemption, engine-side |
| EE: Force of Vigor empty-set fold + own-target prune; Verse KEEP-only; Sprawl {W,G}; Grove/tutor prune; Wave+Opal end-step sweep | `DecisionProviders.cpp:39646-39760`, `:39597`; `DecisionProviders.h:5343`; `GameEngine.cpp:375` | EE goldfish provider (not duel-aware) |

### A.3 Inherited goldfish assumptions, and which break against a real opponent

Impact = likely effect on the duel's EE win share or on its truth. The CLAUDE.md shape of the fix is given in Part B.

| provider / hook | file:line | goldfish assumption | breaks in 1v1? | impact |
|---|---|---|---|---|
| **EE `TutorCandidates`** (Idyllic Tutor, Grove's sac tutor) | `DecisionProviders.cpp:39687-39731` | the only tutor targets worth having are missing lock pieces, one mana Aura, Presence. **Oblivion Ring is never a candidate**, and a Wave only while none is held | YES. The answer to a visible lethal board cannot be tutored | **HIGH** |
| **Attack declaration**: `GenericProvider::ShouldAttackWith` = true; `MayDeclineAttack` false for every gauntlet deck and EE (only Stuffy overrides, `:3559`) | `DecisionProviders.cpp:8668-8671`; `DecisionProvider.h:2580-2599` | no blockers, no crack-back: attack with everything | YES. `HoldBackAttacker` (`Blocking.cpp:1907`) holds only an attacker that would DIE to a block. It never holds a creature that is needed as a BLOCKER on the opponent's turn, and the search cannot branch it. Sampled losses `B__elementals__e147_g14` and `B__critter__e172_g07` attacked with EE's only blockers | **HIGH** |
| **Mill `NeverCast`**: Counterspell, Drown in the Loch, Fatal Push | `DecisionProviders.cpp:1605-1613` | *"This goldfish opponent casts no spells and presents no creatures"* | YES. A completeness loss: Mill never counters EE, so EE's 100% vs Mill is a model artifact. The USER named counterspells as EE's weakness | **HIGH** (for truth) |
| EE answer-vs-development preference (no hook; plan enumeration order) | (generic order) | development is always right | Partly. 14 of 40 sampled losses were "(i) an answer was there and went unused" (`duel-s1-results.md` §3b). Mostly the objective and lookahead (the R arm), not the provider. An ORDER hook can help only where a budget binds; b20 -> b100 moved only +1.3 pp (§12) | MED |
| **EE bottoming / keep** (no keep table; `card_scores` from goldfish: Wave -0.13/-0.36, O-Ring -0.29, FoV -0.33/-0.51, Verse -0.25; threshold -1e18) | `decks/Enchanted Evening/Enchanted Evening.profile.json`; `DuelRunner.cpp:1083-1086` | answers are dead cards | YES for which card goes to the bottom, since bottoming playouts run vs the passive opponent. Kept-hand SIZE barely matters (7: 29%, 6: 30%, 5: 26%, §3b) | MED |
| **Opponents' keep tables** (16 decks, K 10-21, R 30-60; `*.keepmodel.exhaustive.*`) | `decks/<Deck>/` | keep = fastest goldfish kill | YES, but measured small: Bnk arm +3.5 pp to EE on 4 decks (§0) | LOW-MED |
| **Value sidecars as the horizon leaf** (15 opponents carry `.value.json`; EE and Mill do not) | `DuelRunner.cpp:551` | leaf = goldfish turns-to-win | YES. It prices no opponent. With `race: on` the opponent's notional combat still runs before the leaf | MED |
| **`CreatureGivingProvider::DominanceOpponentBoard` = MoreDominates** | `DecisionProviders.h:2411` (comment `:2404-2410`) | *"an extra enemy creature has no downside at all"* | YES. A sound fold in goldfish is UNSOUND in a duel. Gifted bodies cross as a channel note today (`DuelChannel.h:76`), so it becomes live once gifts are carried | MED (soundness) |
| **Fixed-burn target axis off** (face only for `Any` targets) except `MidrangeBurn` | `DecisionProvider.h:310-319`; `SpellEffects.h:20332-20336` | no creatures worth killing | YES for Burn / 1-Drop Burn / Modern RW Burn vs EE's Opalescence bodies and blockers; mostly face is still right vs a combo deck | MED |
| **Stompy `TutorCandidates` "decided pick when lethality is certain"** (Natural Order) | `DecisionProviders.cpp:45164-45200` | lethality = lorded attack power vs life; no blocker term | YES. EE's animated enchantments block and the Wave exiles. A certain pick can be wrong | MED |
| Exalted attack rule (Anti-Lifegain, inherited by Modern RW Burn) | `DecisionProviders.cpp:12538-12551` | a lone exalted attacker is free | Partly. `HoldBackAttacker` runs first under `ctrl_block` | LOW-MED |
| Cast orders (USER-owned per deck; 13 of 17 override `CastOrderRank`; EE uses the generic, `DecisionProviders.cpp:9331`) | e.g. Burn `DecisionProviders.h:1822-1835` | ranks "provably non-negative in a goldfish" (`DecisionProvider.h:1790-1801`) | Rarely. They ORDER a searched set; combat-dependent orders (burn a blocker first) are the exception | LOW |
| Main-1 / main-2 split: `DeckUsesSecondMain` from card params; Burn / 1-Drop Burn `RestrictsMain2Casts` | `GoldFishRunner.cpp:59-120`; `DecisionProviders.h:1842-1847` | post-combat information is worthless | Partly. Main 1 stays fully searched. A deck without a second main cannot cast after seeing blocks. EE's 18 cards carry none of the scanned M2 params I checked | LOW |
| Discard buckets (USER-owned; 13 of 17 decks override) | e.g. Burn `DecisionProviders.cpp:17817`, Giants `:43711`, Critter `:34016` | the shed ranks are tuned to goldfish | Rarely matters: duel hands empty early | LOW |
| Hold-up vs tap-out: `PaymentHoldUp` default none | `DecisionProvider.h:3734-3739` | nothing to respond with | Not yet. S1 is sorcery-speed except the Wave combat and FoV cycle windows; FoV hard-cast hold-up is a named gap (§12 limit 4) | LOW now, MED later |
| Sweeper awareness: none anywhere. Projections carry no abilities (`def_absent`, plan §3.2) | `duel-s1-plan.md` §3.2 | n/a | Opponents cannot see the Wave+Opal sweep or the Verse, so they over-extend. A channel/model limit, not a provider one | MED (model) |
| Removal targets: Wave exile targets all legal (`DecisionProvider.h` `FadeExileCreatureTargets`); O-Ring searched on cast (pin `OR<n>`), unpinned put paths use `EtbDestroyTargetPick` "opponent first" | `DecisionProvider.h:4920-4927`, `:4988-5010`; `SpellEffects.h:23865` | any opponent permanent is equally worth removing | Only on put paths and beyond the horizon | LOW |
| Dig / scry one-option prunes (Cyclone `ScryKeepOnTop`, `DigOfferAt`; 1-Drop Burn `DigOfferAt`) | `DecisionProviders.h:4721+`, `:1908+` | tuned to clock speed | Weakly | LOW |
| EE Force of Vigor empty-set fold; own-target prune; Verse never SWEEP-SELF; Sprawl {W,G} | `DecisionProviders.cpp:39646-39684`, `:39597` | re-checked: nothing in EE reads instants cast | NO. Sound or USER-ruled for this list in a duel too | none |

**Engine-side items outside any provider** (for completeness; plan §6 item 4 already owes the audit):
the `DamageReflection` life fold, the `Dominance.h` opponent-board folds, and the beyond-horizon playout policy (greedy:
attack with everything, cast what fits). They are permitted greedy, but they still play goldfish.

## B. Design

### B.0 How much must be overridden: hook-by-hook sizing

USER, verbatim (2026-12-05): *"I guess arguably we could share some of the provider code, but a fair amount will need
to be overridden."*

**Method.** I counted every `... const override` declaration in the 17 provider classes (`src/ai/DecisionProviders.h`;
EE `:5297`, Mill `:488`, Giants `:938`, PreventDamage `:975`, Breaching `:1275`, AntiLifegain `:1309`, Burn `:1782`,
ModernRwBurn `:1852`, OneDropBurn `:1908`, CreatureGiving `:2386`, Stompy `:2978`, Dragons `:3212`, Critter `:3750`,
LandfallElementals `:4280`, Cyclone `:4721`, Spirits `:5159`, Merfolk `:5231`). Each override was bucketed by hook-name
regex. The total is 276: Cyclone 50, AntiLifegain 24, PreventDamage 22, Spirits 21, OneDropBurn 20, Burn 19, Mill 17,
Critter 16, Stompy 15, CreatureGiving 13, Dragons 11, Merfolk 11, EE 10, Breaching 8, Elementals 8, ModernRwBurn 7,
Giants 4. Of those, 34 are `Name`/`Certificate`, which leaves **~242 behaviour overrides**. Two caveats: the regex
missed a few multi-line declarations (for example AntiLifegain's `ShouldAttackWith`), and DecisionProviders.cpp has
inline/out-of-line extras. Read the counts as ±10%.

| family | overrides (17 decks) | group | why / which |
|---|---|---|---|
| deck mechanics (cantrip plans, breakpoints, copy / legend / Surgical / Hedron / Remand, card value) | ~97 | **SHARED** | card mechanics; no opponent premise |
| tutor / dig / fetch / scry / land-search width | ~55 | **SHARED** except ~7 | OVERRIDE: EE `TutorCandidates` (`.cpp:39687`), Stompy `TutorCandidates` (`.cpp:45164`), fetch widths of Cyclone / Spirits / AntiLifegain / Mill (`FetchSearchCandidates` `.cpp:26660`, `:41364`; Mill `FetchCandidates` `:1588`; `OnPlayFetchWidth` is already bypassed by `t_fetch_mode`) |
| cast order / main-1 vs main-2 / land-drop timing | ~51 (13 decks) | **USER-OWNED**: SHARED by default, OVERRIDE if the USER rules duel orders | ranks are proven in a goldfish (`DecisionProvider.h:1790-1801`). Burn's main-2 rule `DecisionProviders.h:1842` |
| discard buckets | ~11 (13 decks incl. `.cpp`) | **USER-OWNED**, SHARED by default | hands empty early in a duel |
| deck-specific targeting (Surgical, Hedron mill, Force of Vigor set, burn graveyard) | ~10 | SHARED, plus the burn axis OVERRIDE (3 decks) | `SearchesFixedBurnTargets` (`DecisionProvider.h:314`) on for Burn / 1-Drop / Modern RW |
| dominance / plan-list folds | ~7 | SHARED, except CreatureGiving | OVERRIDE `DominanceOpponentBoard` (`DecisionProviders.h:2411`): unsound in a duel |
| cast gates | ~5 | SHARED, except Mill | OVERRIDE Mill `NeverCast` (`.cpp:1605`) |
| mana payment / source rank | ~6 | **SHARED** | payment is a standing exemption; nothing opponent-specific |
| attack | 2 (+ the generic `ShouldAttackWith`) | **OVERRIDE** | the exalted rule (AntiLifegain / ModernRwBurn, `.cpp:12538`); `MayDeclineAttack` for all 17 (now only Stuffy) |
| mulligan / bottoming / keep floor | 0 (profiles carry it) | **NEW** where adopted | EE bottoming protects one answer; optional duel `KeepFloor` (`DecisionProvider.h:3980`) |
| block declaration | 0 (driver: `DuelChannel.cpp:370`) | **NEW** (moved in) | the obvious-block prune as a provider hook |
| defender's choices (Vexing Devil) | 0 (engine: `SpellEffects.h:16943`) | **NEW** (moved in) | a provider hook the engine asks |
| hold-up / responses | 0 (`PaymentHoldUp` unused by these decks except PreventDamage) | **NEW** | FoV hard cast, tax-counter exception (§12 limits 1 and 4) |
| answer-first ordering, threat-aware removal ordering, sweeper awareness | 0 | **NEW** | EE first; opponents' removal (Mill's Push / Drown once cast) |
| land timing / fetch mode | existing hook `LandTimingRuleLive` + `t_fetch_mode` | **NEW** (already duel-only; moves in) | `DecisionProvider.h:640`, `DecisionProviders.cpp:27300` |

**The ratio.**
* **By family (15): 6 SHARED, 3 OVERRIDE, 6 NEW.** Two of the SHARED families (cast order and main split, discard)
  are USER-owned and become OVERRIDE if the USER rules duel versions. Three more SHARED families carry one-deck
  exceptions.
* **By hook (~242 existing behaviour overrides):**
  * about 13 MUST be overridden for correctness or completeness (~5%): EE tutor, Stompy tutor, 4 fetch lists, 3 burn
    axes, Mill `NeverCast`, CreatureGiving dominance, and the 2 exalted attacks;
  * about 62 are USER-owned candidates (~26%): cast order and main split (~51), discard (~11);
  * about 167 are SHARED unchanged (~69%).
* **NEW duel-only hooks: ~8-9.** `MayDeclineAttack` for every deck, the block prune, the Devil defender, the land
  timing and fetch mode, hold-up, answer-first order, removal-target order, EE bottoming, and an optional keep floor.
  Most of them are deck-independent; EE needs its own versions of answer-first order, bottoming and hold-up.

So the USER's "a fair amount will need to be overridden" holds per DECK even though it is small per HOOK.
* 9 of 17 decks need at least one mandatory override: EE, Mill, Stompy, CreatureGiving, Burn, 1-Drop Burn, Modern RW
  Burn, AntiLifegain, Cyclone/Spirits (fetch).
* Every deck gets the NEW attack / block / defender hooks.
* 13 decks carry a USER-owned cast order or discard that may need a duel version.

### B.1 Structure: a shared duel base (mixin) plus an explicit duel class for EVERY deck

Shapes considered:

1. **Decorator** (`DuelProvider` holds a `const DecisionProvider&` and forwards). Rejected. `DecisionProvider` has ~470
   virtuals (`grep -c virtual src/ai/DecisionProvider.h`). Every hook added later and left unforwarded would silently
   fall to the BASE default instead of the deck's rule. It would also break the provider `dynamic_cast`s
   (`GoldFishRunner.cpp:74,99,191`).
2. **Duel branches inside each deck provider** (`if (DuelActive()) ...`). This is what exists today (`t_land_life`,
   `t_fetch_mode`). It spreads duel rules across 17 classes and 2 engine files, and it cannot be A/B'd as ONE provider.
3. **A thin `DuelLayer<Base>` alone** (my first draft). Rejected after the sizing. It would leave 9 decks' mandatory
   overrides with no home except special cases inside the template, and no place for the USER's per-deck duel orders.
4. **A non-template shared base class `DuelProviderBase`, plus per-deck duel providers.** C++ cannot make one class both
   the shared duel base AND inherit deck X's ~167 shared hooks without either copying them or using a mixin. A
   re-derivation would copy ~69% of each provider, and the copies would drift from the goldfish originals.
5. **Recommended: 3 + 4 combined.** The shared duel base is the mixin `template <class Base> class DuelBase : public
   Base`. It holds the deck-independent NEW hooks: attack holds through `MayDeclineAttack`, the block-declaration prune,
   the Devil defender, removal-target ordering, the default hold-up, land timing and fetch mode. Each deck then gets an
   explicit duel provider `class <Deck>Duel final : public DuelBase<<Deck>Provider>`, all 17 of them. It carries that
   deck's overrides: the ~13 mandatory ones now, and any USER-ruled duel cast order, main split or discard later.
   Most start nearly empty (Giants, Dragons, Merfolk, Critter, Elementals, Breaching, PreventDamage: no mandatory
   override). EE's is the largest (tutor list, answer-first order, bottoming, hold-up).
   * Inheritance keeps the ~69% shared with no copies and no forwarding gap, and the `dynamic_cast`s keep working.
   * The per-deck class is where the USER's per-deck duel decisions land, the same way each goldfish provider holds
     its deck's rulings.
   * `Name()` stays the deck's (BatchRunner prints it); add `DuelName()` for logs.
   * If the per-deck share of overrides grows past ~half (it will not unless the USER re-rules most cast orders),
     revisit a standalone duel provider per deck.

Selection plumbing: a `SelectDuelProvider(deck)` returning the static `<Deck>Duel` for the detected provider (one table
beside `DetectDecisionProvider`). The duel side sets `x.st.m_provider` right after `SetupGame` and BEFORE the mulligan
(`DuelRunner.cpp:1087`), so mulligan, bottoming, search and rollouts all see it. `MTG_PROVIDER_DECK` must not apply to
side B.

What moves INTO `DuelBase` (CLAUDE.md: heuristics live only in providers): `LandTimingRuleLive` (already a hook),
the `t_fetch_mode` dispatch, `PruneObviousNoBlocks` (as a provider hook over the block declarations; restrict-only),
and the Vexing Devil defender rule (as a provider hook the engine asks; the USER's rule text unchanged). The thread-locals
then become `DuelBase`'s configuration, not engine switches.

**Rules every duel hook obeys:** RESTRICT or ORDER options only; no collapse to one unbranched option inside the
window; the idle pass ("do nothing more") stays at every root; anything lossy is inert at `--budget-ms 0`, or it is a
USER-owned arm.

### B.2 What it covers first (priority = likely EE win-rate impact, then truth of the measurement)

1. **Searched attack holds (`MayDeclineAttack`)**, in `DuelBase`, for every deck. Name as MAY-DECLINE each untapped
   would-attack creature that could block a PROJECTED opponent attacker next turn (or whose staying home changes the
   opponent's race-leaf lethal). This ADMITS branches; the existing fan (`TurnSolver.cpp:108220-108278`, `Combat.cpp:61`)
   searches the subsets. Fold identical bodies by identity class (sound) so Opalescence boards do not explode 2^n. It
   removes a greedy (the standing exemption) from the duel window, so it is a play change, not a lever.
2. **EE duel tutor list**: append Oblivion Ring (and a second Parallax Wave) to the USER's rulings 15/16 list whenever
   the opponent has a nonland permanent. Appending widens a restriction, so it is always allowed. Whether the goldfish
   order still LEADS is a USER question (Q3).
3. **Completeness and soundness restorations (sound, default ON in the duel, no flag):** Mill `NeverCast` -> false;
   CreatureGiving `DominanceOpponentBoard` -> `EqualRequired`; `SearchesFixedBurnTargets` -> true for the three burn
   decks; Stompy's "decided pick" -> the contenders whenever the defender has an untapped creature or a Wave with
   counters. Each one only widens. They make opponents STRONGER, which is the point: the anchor is real play.
4. **EE answer-first ORDER** (a budget-staged admission order, the sanctioned wave shape): plans that activate the Wave,
   cast O-Ring or cast the Verse with EE in play are enumerated first while the projected opponent board threatens lethal.
   It is inert at b0 by construction. Expect a small effect, since budget barely binds (b100 +1.3 pp).
5. **EE bottoming**: protect one answer from the bottom when the hand holds one (a restriction of bottoming candidates).
   USER-owned (Q6).
6. Later, once the model has instants: `PaymentHoldUp` for FoV hard-cast and Hexcatcher tax (§12 limits 1 and 4).

### B.3 Selection

Automatic in duel mode, with a manifest key for A/B: duel block `"provider": "duel" | "goldfish"`, plus
`a_provider` / `b_provider` (the `two(...)` pattern, `BatchRunner.cpp:1220-1241`). Default `"goldfish"` until the first
measurement lands, then `"duel"`. The sound items (B.2 item 3) are not levers. They are always on inside the duel classes, so
a `"goldfish"` arm is only a measurement baseline and is deleted after adoption ("delete, don't lever").

**Built (WP11, 2026-12-06, branch `wip/duel-wp11`).** `src/ai/duel/`: `DuelBase.h` (the mixin), `OpponentProfile.h`,
`DuelProviders.{h,cpp}` (`SelectDuelProvider`, `DeriveOpponentProfile`, an exact-`typeid` registry of the 17 classes,
instances interned per (class, profile), process lifetime) and `<Deck>Duel.{h,cpp}` for the 17 decks, each empty except
`DuelName()` and, for 7 decks, `IsLockOrComboPiece` (feeds the OPPONENT's profile only). The key is parsed as above, but
the default is already `"duel"`: the empty classes play byte-for-byte as the goldfish providers (identity checked on 32
base8 duels and the goldfish/control job set), so the first package that changes a duel class's play carries its own
A/B against `"provider": "goldfish"`. The provider is stamped right after the goldfish `SetupGame` and before the
mulligan (`DuelRunner.cpp` setup / `ComputeMulligan`, re-stamped on a shared-mulligan copy), and `DuelMulliganKey()` is
appended to both shared-mulligan keys. Side B's goldfish provider is detected from its own list (never the
`MTG_PROVIDER_DECK` pin). Hooks pre-declared in `DecisionProvider.h` with goldfish defaults and no call site yet:
`EdictOrder`, `DefenderPermanentValue`, `OpponentTargetOrder`, `OffersOpponentWipeAbility`, `TuckRemovalX`,
`SweepXCandidates`, `OffersSacOutletWithoutPayoff`, `OffersPutSubset`, `DuelResponseMenu` / `DuelCounterResponseMenu`, and
the moved-in switches `DuelVexingDefender`, `DuelFetchMode`, `DuelBlockPruneLive` (DuelBase answers the first two from
the same thread-locals the engine reads; their call sites in SpellEffects.h, DecisionProviders.cpp and DuelChannel.h
are not yet switched over, to stay out of the WP1 / WP2 files).

**Trap: the shared-mulligan cache keys do not see this key.** A's key drops the whole `"duel"` object
(`BatchRunner.cpp:1272-1277`), and B's key is built from deck, profile, depth, budget, second main and seed only
(`:2884-2888`). If the provider changes the mulligan or bottoming (it will: the provider is stamped before the mulligan),
add `provider` to both keys, or two arms will share a mulligan computed under one arm.

### B.4 Measurement

* **Pairing**, as exp6b does it. Each job carries EE's `seed` + `game_index` and the opponent's `duel.seed` +
  `duel.game_index`; arms differ in ONE key. Checked: in `build/scratch/duel/exp6b/manifest.json`, all 1,600 `A__`/`C__`
  pairs match on all four, and the only differing duel key is `develop_alt`. A provider A/B is the same manifest with
  `provider` as the differing key: 15 decks x (100 set-1 + 50 `n` pairs), the exp7 shape.
* **Read**: EE win share, equal weight over decks; per-deck paired difference with se; discordant-pair sign test. Run
  `a_provider` and `b_provider` as separate arms so EE's gain is not netted against the opponents' gain.
* **Cost**: exp7 projected 6,750 duels (3 arms) at ~6-8 h on this box; the bud runs measured 14.5 h (b20) / 24.5 h (b100)
  CPU per 1,500 duels, mulligans excluded. One provider arm is about 1,500 duels, ~2-3 h wall.
* **Completeness check** (the budget rule): for each lossy item, rerun its changed duels at `budget_ms: 0` on both arms.
  The restricted arm must not lose a duel the unrestricted one wins.

### B.5 USER-owned decisions (questions, each with a recommended default; work proceeds on the default)

* **Q1. Opponents too?** Should the gauntlet decks also play through their duel classes, which makes them stronger and lowers
  EE's measured share, or only EE? *Default: both. The anchor is real play, and the USER already flagged the gauntlet's
  control cards as under-modelled.*
* **Q2. Attack-hold naming rule (B.2 item 1).** Its default is USER-owned once measured. *Default: ON in duel, name
  every creature that could block a projected attacker. Numbers to follow.*
* **Q3. EE duel tutor list.** Add O-Ring and a second Wave after the goldfish list, or ahead of it when a lethal board
  is visible? *Default: append after; ahead only under visible lethal.*
* **Q4. Duel cast orders and main splits** (every deck's order is the USER's). *Default: the goldfish orders unchanged;
  EE keeps the generic order; no new main-2 rules.*
* **Q5. Duel discard buckets.** *Default: unchanged.*
* **Q6. EE bottoming protects one answer** (B.2 item 5). *Default: OFF until measured; then numbers to the USER.*
* **Q7. Opponents' value sidecars in the duel leaf.** *Default: keep (the current setting); measure a no-sidecar arm
  for the opponents.*
* **Q8. Keep tables in 1v1** (see B.6). *Default: keep the goldfish tables; regenerate nothing; record the asymmetry
  beside every anchor number as now.*
* **Q9. Stompy Natural Order contenders in duel** (the USER's 2026-08-21 tutor doctrine). *Default: widen to the
  contenders when blockers or a Wave exist.*
* Already open, not re-asked: fetch mode default (§11/§12), the block-prune default, Devil "spare"/"soon" definitions.

### B.6 Where goldfish keep tables stop being valid, and the cost of duel tables

**Where they stop being valid.** A keep table answers "does this hand kill fastest vs a passive opponent" (R rollouts
per composition, turn-to-win metric). In a duel the right metric is P(win | the matchup), and the hands it prefers
differ wherever interaction matters: EE needs an answer (Wave / O-Ring / Verse) in hand, aggro needs early pressure,
not the fastest goldfish curve. The bucket features (`keep_model.extra_features`) carry no matchup term. Bottoming
playouts vs the passive opponent misrank answers in the same way. **Measured size today: small.** Bnk (opponent tables
off) moved EE +3.5 pp on 4 decks; EE's own kept size is flat.

**Cost estimate (method: rollouts in the shipped tables x measured per-duel CPU).**
* Rollouts already in the 16 goldfish tables (summed `count` over every composition of each `*.raw.json.gz`):
  0.7 M (1-Drop Burn) to 26.5 M (Anti-Lifegain); 127 M in total; median deck about 5 M.
* Goldfish rollouts at generation settings (d1-4, b1-3) are cheap: Giants sustained 46 rollouts/s on 24 threads
  (`docs/design/analysis-Giants.md:1811`, ~0.5 core-s each), Soldiers about 700/s (`analysis-Soldiers.md:1370`).
* A duel rollout is a whole duel: 34.8 s CPU at b20, 58.8 s at b100 (bud1/bud2, mulligans excluded, §12). Even at
  generation settings it is two engines plus forecasts.
* So **one** duel table of a median deck (~5 M rollouts) costs ~5 M x 35-59 s = 175-295 M core-s = 49-82 k core-h, i.e.
  **~85-140 days on 24 threads**, and the outcome is binary (higher variance than turn-to-win), so R would rise too.
  Tables are also matchup-specific: x16 opponents for EE, x1 per opponent vs EE.
* **Recommendation:** no exhaustive duel keep tables. If keeps prove to matter, the affordable shape is a small
  RESTRICTION on the goldfish table (a duel `KeepFloor`, `DecisionProvider.h:3980`, e.g. "EE keeps no 7 without an
  answer or a mana Aura"), measured as an arm. That is a USER-owned keep policy (Q8).
