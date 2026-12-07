# Analysis ledger -- Wellwisher Elves

Deck: `decks/Wellwisher Elves/Wellwisher Elves.cod` (60 main, mono-G, 18 Forest). Started 2026-12-06.
Named by the USER 2026-12-06 ("Wellwisher Elves"; the deck owner likes lifegain, so at least one or two
lifegain cards are likely to stay). Work tree: `.claude/worktrees/wellwisher-elves` on `wip/wellwisher-elves`
(base origin 2d10f49f5).

Sibling list: `decks/Elves` (analysis-Elves.md). Shared core: Archdruid, Priest of Titania, Llanowar,
Clancaller, Joraga Warcaller, Genesis Wave, Ezuri, Wirewood Lodge, Taunting Elf, Allosaurus Shepherd.
This list adds 4 Imperious Perfect, 4 Wellwisher, Dwynen, Pelt Collector, Reclamation Sage, Fyndhorn Elves;
drops Brigade, Leaf-Crowned Visionary, Crossroads, Magistrate, Marwyn, Cavern.
Sideboard (4 Elvish Visionary, 1 Gladecover Scout) is UNREACHABLE (no wish) and not scanned.

## Stage 1 -- coverage (2026-12-06)

Missing (3): Imperious Perfect, Dwynen Gilt-Leaf Daen, Pelt Collector. Every other card full (from Elves /
SelesnyaLifegain / Stompy). No fetchlands. Inherited disclosures: Taunting Elf lure (USER-APPROVED);
Reclamation Sage ETB unmodelled (inert here: no artifact/enchantment on either side in this list);
Wellwisher x Wirewood Lodge second activation DEFERRED (see the card's note); Shepherd uncounterable/Dinosaur.
Goldfish note: nothing in this list READS life, so Wellwisher's / Dwynen's lifegain scores nothing in a goldfish.

## Provider design (USER 2026-12-06)

USER, verbatim: "There might be some logic in common with the other elf deck. I'll let you figure out how best to
reuse that. Maybe it would be preferable to have some shared baseline code rather than just inheriting one from the
other. That way it would be obvious if you are changing both. The shared baseline could either be a parent class
they share or shared functions, whatever you find more useful."
Built (2026-12-06): a shared PARENT CLASS, `ElvesBaseProvider : SelesnyaLifegainProvider` (DecisionProviders.h, under a
banner saying a change there moves BOTH decks), holding every hook ElvesProvider had: XCandidates (Wave X menu + X
cap), PlanListFilterLive / PlanListAdmitAt (ElvesScalingAdmit, the USER's scaling-sink rule + hold-back band),
PlanListFilterBeforeAxes / PlanListAdmitReadsLazyViews, ManaSourceRank (MTG_ELVES_TAP_ORDER), CleanupDiscardCandidates /
CleanupDiscardShedStable (the USER's mana/threat buckets), and GenesisWavePutPicks (put-all). It RE-DECLARES
Certificate() and Name() pure, so it can never be routed to and never silently passes SelesnyaLifegain's answers on
(provider_audit.py skips a class declaring `Certificate() const override = 0` as a shared abstract base).
`ElvesProvider` and `WellwisherElvesProvider` are thin: Name + Certificate only. Why a parent class and not shared
free functions: every hook is a DecisionProvider virtual, so a base class shares them with zero call-site code and
the compiler keeps the two decks in lockstep; the free functions that already existed (ElvesScalingAdmit,
ElvesHoldBack*) stay free (unit tests drive them directly).

Routing: `wwelves` signature in DetectDecisionProvider (Imperious Perfect's tap_token_cost making an ELF token, OR
Dwynen's attack_lifegain_per_attacking_subtype "Elf"; each carried by no other card), routed ABOVE `elves` (the list
also runs Joraga Warcaller / Allosaurus Shepherd, which set `elves`; before this it rode ElvesProvider). Excluded:
Pelt Collector (a green aggro staple), Wellwisher (SelesnyaLifegain runs it), every card shared with decks/Elves.
Caveat: an Elves list that adds Imperious Perfect or Dwynen would route to WellwisherElves (both pinned in
test_pirates_provider.cpp's every-deck table).

List-specific arguments RE-DERIVED for this pool (both hold): Genesis Wave put-all (every permanent here is a land
without drawback or an Elf creature; Ezuri / Dwynen singletons; Reclamation Sage's ETB is optional with no target) and
the Wave X cap (nothing adds to the library, nothing reads X / mana value).

Inherited USER-owned policies (the default for this list, NOT decided -- open USER decisions):
* the scaling-sink rule + hold-back band (sinks here: Genesis Wave X, Joraga Warcaller's multikick, Ezuri's main-phase
  pump count; no Brigade);
* the tap order (MTG_ELVES_TAP_ORDER);
* the cleanup-discard buckets -- USER 2026-12-06, VERBATIM: "The approximate idea of the discard heuristic is probably
  okay, but we will likely need to make some tweaks, at the minimum for new cards." Done: the bucket SHAPE stays shared
  in ElvesBaseProvider::CleanupDiscardCandidates; the per-card classification is two per-list virtuals
  (DiscardThreatValue, DiscardScalingThreat; base = decks/Elves' readings, so Elves is unchanged) and
  WellwisherElvesProvider overrides DiscardThreatValue. DRAFT classification for this list (USER to tweak):
  Imperious Perfect = lord rank 3, not a scaling sink (its token is once per untap for a fixed {G}: a body engine,
  not a mana sink); Dwynen = lord rank 3 (anthem on a 3/4; lifegain scores nothing); Pelt Collector = rank 1 (THE one
  override, was 0: it grows as bigger Elves land, so it is kept over the plain bodies, below Shepherd and the lords);
  Wellwisher = plain body rank 0 (its only ability gains life, which nothing here reads -- raise it if the USER wants
  the lifegain kept); Reclamation Sage = plain body rank 0 (its optional ETB has no target here); Fyndhorn Elves =
  MANA, a flat dork like Llanowar (read off `produces`). The Elves-only readings (Magistrate, Crossroads, Brigade,
  Visionary, Marwyn, Cavern) never meet a card here. Before this ruling the inherited reading was: Imperious Perfect and Dwynen = OTHER threats at
  the lord rank (3); Wellwisher, Pelt Collector, Reclamation Sage and Taunting Elf = "plain bodies" (rank 0, no
  ability the rule values) and are shed FIRST among threats; Fyndhorn Elves = MANA (flat dork); Warcaller / Wave /
  Ezuri / Shepherd = SCALING. The USER likes the lifegain cards in this list, so Wellwisher being shed first may not
  be what they want.

## Stage 2 -- implementation (2026-12-06, wip/wellwisher-elves)

Oracle text and costs fetched from Scryfall (curl) and pasted verbatim.

| card | tier | template + params | engine | viewer |
|---|---|---|---|---|
| Imperious Perfect {2}{G} 2/2 Elf Warrior | 1 | lord_effect; `subtypes_affected [Elf]` +1/+1, `lord_excludes_self`; `tap_token_cost {G}`, `tap_token_power/toughness 1`, `tap_token_subtypes [Elf, Warrior]`, `tap_token_color G` (the Lord of Lineage shape) | none new: the tap_token family (`Action::Kind::TapForTokenPay`, `TapTokenSourceLive`: untapped, summoning sickness), a SEARCHED trailing plan action in every main (the greedy post-cast sinks were deleted 2026-09-30); NEW site-9 key `kActScaledDorkTokens` so the token reaches the same main's Priest / Archdruid taps (see the gap fix below) | A: board activation `taptoken=Imperious Perfect` |
| Dwynen, Gilt-Leaf Daen {2}{G}{G} 3/4 legendary Elf Warrior, reach | 2 | lord_effect; lord +1/+1 other Elves; NEW `attack_lifegain_per_attacking_subtype "Elf"`; keyword Reach (inert tag) | `ApplyAttackLifegainTeamPump` gains a FIRST pass (both worlds' declare-attackers, one shared helper): per attacking Dwynen, ONE GainLife of the attacking Elves we control (itself included), before any Bogbeast-type X read; projection twin `CountAttackLifegainTeamPump`; a term of the SL_SECOND_MAIN lever (default OFF) in `DeckUsesSecondMain` | none (mandatory trigger; attackers = existing decision) |
| Pelt Collector {G} 1/1 Elf Warrior | 2 | vanilla_creature; NEW `own_creature_enters_greater_power_self_counters 1`, NEW `counter_threshold_trample 3` | enter half in `FireCreatureEnterWatchers` (both worlds): another creature we control enters with LIVE power strictly greater than Pelt's live power -> 1 counter via AddPlusCounters (a `DefHasCreatureEnterWatcher` term); trample toggled by `RefreshCounterThresholdKeywords` | none (mandatory) |

Goldfish note (as in Stage 1): nothing in this list READS life, so Dwynen's (and Wellwisher's) gains are modelled
faithfully and score nothing here.

**Deferrals -- all PROVISIONAL (USER sign-off owed):**
1. Imperious Perfect: no opponent-turn / end-step activation window. WHY inert: the main-phase activation weakly
   dominates it vs a passive opponent (same untapped Perfect -- it cannot have attacked either way -- same untapped
   lands, and the token exists earlier and still attacks next turn).
2. **DONE 2026-12-06 (`MTG_LODGE_RETOKEN`).** Imperious Perfect x Wirewood Lodge second token in one turn: the SAME deferred Lodge-target gap already documented
   on Wellwisher (ApplyUntapCreature auto-targets the highest mana yield and fires nothing after the untap; one untap action, no target
   variants).
   The Lodge target choice as a whole (attack vs re-tap, Perfect's second token, and Wellwisher's second life tap, which the
   USER deferred to 1v1 play on 2026-12-06) is collected in `docs/design/lodge-untap-target-choice.md`.
3. Dwynen's reach: inert -- reach only matters when blocking; the goldfish opponent never attacks.
4. Pelt Collector's DIES half: no creature we control can die in this list (no sacrifice outlet/cost, the opponent
   never blocks or deals damage, no -1/-1, both legends -- Ezuri, Dwynen -- are singletons so no legend-rule death,
   Shepherd's base set ends without lowering toughness). Modelling it needs the dying permanent's last-known POWER at
   every death site (OnCreatureDies receives only the card and counter counts).
5. Pelt Collector's trample: modelled (keyword toggled at 3 counters) but inert (nothing blocks) -- not a deferral.

**Completeness gap FIXED (2026-12-06): Imperious Perfect's token, THEN the scaled dorks.** The activation is a
TRAILING action (after the plan's casts, both worlds), and nothing re-planned after it, so "{G}, {T}: an Elf token, THEN
tap Priest of Titania / Elvish Archdruid for one more each" in the same main was unfindable at any budget (with one
untapped scaled Elf dork that is mana-neutral; with two or more it nets mana). Of the two fix shapes, BUILT: the site-9
key (the kActLifeYield / Westvale Abbey precedent). NOT built: a searched before/after-casts position for the activation
-- it would need the plan enumerator to price casts with the token's credit AND both apply worlds to run an activation
ahead of the cast section; the site-9 shape re-plans the rest of the main against the REAL board instead, so it needs no
new pricing and both worlds already share it.
* `kActScaledDorkTokens` (TurnSolver.cpp, CollectActivationKeys): an own untapped, able-to-tap scaled mana dork (Priest /
  Archdruid / Overgrown Battlement; Marwyn via her watched subtype) keyed with the number of TOKEN creatures its count
  includes (`ScaledDorkTokenFeed`). A token arriving mid-plan -> a NEW key -> breakpoint site 9 re-plans the rest of the
  main (searched-only: the base plan, i.e. "do nothing more", stays a sibling). Casts never move it (the enumeration's
  dork-growth credit already prices a cast Elf); a declined tap is never re-opened; a tapped dork has no key.
* `PlanOpensBreakpoint` marks site 9 for a plan holding a TapForTokenPay whose creature token an own untapped,
  able-to-tap scaled dork counts (wave-0 variants); every other plan is reached by the latent route as before.
* No flag (a completeness route, not a lever); no heuristic; both worlds read the one CollectActivationKeys.
* Tests (test_wellwisher_elves.cpp section 5): the key/mark (and its negatives: cast Elf, tapped dorks, declined tap, no
  dork); the 8-mana Craterhoof line found as a site-9 variant of the token plan in BOTH worlds with the no-continuation
  base still offered; an unbudgeted depth-2 search turn takes it. All four checks FAIL on the pre-fix engine
  (`logs/wwelves/holefix_tests_before_fix.txt`).
* Which decks can move: only a board with a token a scaled dork counts. Suite decks with a scaled dork: Elves (no token
  maker), Selesnya Lifegain (none), Stompy Surprise (Insect / Elephant / Wurm / Dinosaur tokens -- not Elves), Walls
  (Battlement; no defender tokens). BUT decks/Elves has a token maker after all: Galadhrim Brigade's SQUAD copies are
  Elf TOKENS, and the enumeration's dork-growth credit counts one feeder per Brigade cast, not its squad copies -- the
  same hole ("cast Brigade with squad, then tap the Priest at the grown count") -- so Elves moves where a squad
  resolves beside an untapped Priest / Archdruid. Validity scope, not a GT-preserving scope: the key stays general.
* MEASURED (2026-12-06, one pooled batch per arm, base = the pre-fix HEAD binary, d5 b20 for WW (no profile yet), each
  other deck at its profile depth with b20; held-out seeds 7141001.. / 7123001..):

  | job | games | changed | faster | slower | avg before -> after | units |
  |---|---|---|---|---|---|---|
  | WW std d5b20 | 600 | 1 | 0 | 0 | 4.6133 -> 4.6133 | x1.054 |
  | WW 2HG d5b20 | 400 | 3 | 0 | 0 | 5.0350 -> 5.0350 | x1.099 |
  | Elves std play (d6b20) | 800 | 0 | 0 | 0 | 4.2125 (digest equal) | x1.001 |
  | Elves 2HG play (d6b20) | 600 | 3 | 2 (gi158, gi234: 5->4) | 0 | 4.5550 -> 4.5517 | x1.050 |
  | Elves d3b10 / d0 | 300 / 2000 | 0 / 0 | -- | -- | digests equal | x1.000 |
  | Stompy, Selesnya Lifegain, Walls (std 300 + 2HG 200 each) | 1,500 | 0 | -- | -- | every digest and .wins line equal | x1.000 |

  So: no slower game anywhere; Elves 2HG two games a turn faster; the WW cost is the new site-9 variants. Elves' suite
  GT will move in 2HG rows (a play change to accept at landing -- the parent's call, not done here).

## Viewer classification (2c-ter)

| card | choice | bucket | surface |
|---|---|---|---|
| Imperious Perfect | whether / when to make a token ({G},{T}) | A | main_phase board activation `taptoken=Imperious Perfect` (Action::Kind::TapForTokenPay; searched autonomously, never auto-taken) |
| Dwynen, Gilt-Leaf Daen | -- | none | mandatory attack trigger; WHICH creatures attack is the existing `attackers` decision |
| Pelt Collector | -- | none | mandatory intervening-if counter; trample is a static grant |

`audit_viewer_decisions.py "decks/Wellwisher Elves/Wellwisher Elves.cod" --no-sweep`: rc 0; expected types dragon /
firebreathe; the one oracle advisory is Reclamation Sage's (already disclosed). New params classified in INERT_PARAMS:
`own_creature_enters_greater_power_self_counters`, `attack_lifegain_per_attacking_subtype`, `counter_threshold_trample`.

## Stage 2 gates (2026-12-06)
* Cost audit (`audit_card_costs.py --deck`): rc 0, 17 of 17 costed cards compared, all match Scryfall.
* Field audit: `--update` for the three new cards only (snapshot now 1001 cards); offline `audit_card_fields.py`: all
  hard fields match; the three new oracle advisories are the bracket notes only.
* Stage 3 coverage (`analyze_deck.py --coverage-only`): missing [], every card `full`, no gaps; remaining bracket notes
  are the disclosed deferrals above and the inherited ones from Stage 1.
* Units (2026-12-06, after the gap fix): full `mtg-test` 4680 / 4680 (assertions 3,776,695).
* decks/Elves byte-identity of the Stage 2 cards + shared base + discard hooks (before the gap fix), binary built from
  9ad658318..7c08a8adb vs base 2d10f49f5: 3,700 pooled games (std play d6b20 800, 2HG play 600, d3b10 300, d0 2000) --
  all 4 job digests (std acacb890084a8e24, 2HG 2ef31bb426b19573, d3 c46e1ab5aa398ae5, d0 20d896ebed1629c9) and all
  3,700 per-game `.wins` lines identical. After the gap fix: std / d3 / d0 still identical, 2HG moves (squad tokens;
  table above).

## USER decisions (2026-12-06) -- resolved unless marked OPEN
1. **Deferrals.** USER, VERBATIM: "Hmm... That's a good point on the Perfect with Wirewood lodge. That is likely a case we
   should actually support. The others can be deferred." So:
   * Imperious Perfect x Wirewood Lodge second token: **to be SUPPORTED** (no longer a deferral). Work branch
     `wip/wwelves-perfectlodge`; see `docs/design/lodge-untap-target-choice.md`.
     **DONE 2026-12-06** (`MTG_LODGE_RETOKEN`, default ON): the Lodge's untap can target a tap-token Elf and fire its
     token again; deferral 2 above is closed. A/B and design: `lodge-untap-target-choice.md`, "Perfect retoken".
   * Perfect's end-step window, Dwynen's reach, Pelt Collector's dies half: **deferred, signed off.**
2. **Inherited Elves policies.** USER, VERBATIM: "Yes, I think that makes sense, though let's revisit if we run into any
   issues." The scaling-sink rule + hold-back band and MTG_ELVES_TAP_ORDER stay ON for this list (revisit on issues).
3. **Discard classification.** USER, VERBATIM: "No, not for goldfishing. In 1v1 play we should also do it based on what is
   most useful for handling your opponent, which could be recurring lifegain vs an aggressive burn deck and maybe some
   other situations, but more often is probably going to be building the board up." So Wellwisher stays rank 0 (a plain
   body) for goldfish; the DRAFT classification stands. For 1v1 (deferred): the discard should weigh what handles the
   opponent, e.g. keeping recurring lifegain vs aggressive burn, and more often building the board.
4. **Cast order: LANDED 2026-12-06 with `wip/wwelves-land` (`MTG_ELVES_CAST_ORDER`: this list ON, decks/Elves OFF; see the
   cast-order passes below).** The USER rejected the two 5e levers in favour of an explicit, USER-reviewed
   one-item-per-line cast + ability order for both Elves decks (cheapest first; Marwyn first when affordable; a haste
   fallback; the Lodge untap left to the mana engine). Rulings, the list and the measurements live on
   `wip/elves-castorder` (`logs/wwelves/castorder-handoff.md`) and land with it.
5. **Lodge untap of Wellwisher** (a second life tap): deferred to 1v1 play (USER, VERBATIM: "I guess for things like
   Wellwisher Elves we might want to have the option to untap Wellwisher, but we wouldn't need this until 1v1 play.").

Landing note (status, not a question): the gap fix moves decks/Elves' 2HG play (2 of 600 held-out games a turn faster,
none slower), so Elves' 2HG GT rows move with it; WW itself is not in the suite yet.

## Stage 5 -- verification (2026-12-06, wip/wellwisher-elves)

Binary: HEAD b9ebc2c44 (src = the Stage 4 tree + the Wellwisher fold and the two A/B levers below). Held-out seeds
(disjoint from the suite and every earlier WW run): std 9401001.., 2HG 9402001.. (life 30, two heads). Every
measurement is ONE pooled `mtg --batch` (32 threads, MTG_RSS_CAP_GB=16), arms paired game by game (seed = base + gi).
Manifests / helpers: `logs/wwelves/s5/` (gen_manifest_a.py, gen_manifest_d.py, pairdiff.py, gamesum.py); scratch
`build/scratch/wwelves/s5/`. Unit suite after the change: 4681 / 4681 (3,776,732 assertions).

### 5b multi-depth sanity (profile attached; play setting d5 b20)

| cell | std games | std avg | 2HG games | 2HG avg |
|---|---|---|---|---|
| d0 | 2000 | 5.1640 | 1000 | 5.6010 |
| d3 b10 | 400 | 4.6575 | 300 | 4.9700 |
| d5 b20 (play) | 1000 | 4.6070 | 600 | 5.0150 |

Paired (same games): d0 -> d3 std 194 faster / 0 slower, 2HG 152 / 0; d3 -> d5 std 1 faster / 0 slower (400), 2HG
3 / 0 (300). MONOTONE in both formats. (The unpaired 2HG d3 4.970 < d5 5.015 is sample composition: on d3's 300 games
d5 averages 4.960.) Plausible clock: d5 std wins T4 43%, T5 54%, T6+ 3.3%; 2HG T4 17%, T5 68%. Decks/Elves at its play
setting is ~4.2 std; this list trades Brigade / Visionary / Crossroads for lords + Perfect and is ~0.4 t slower --
consistent with no haste enabler. d0 loses 3 / 2000 std, 5 / 1000 2HG; d5 loses none.

Outliers read (win turn >= 7 at d5 b20: std gi 305, 369, 487; 2HG gi 137, 181, 227, 267, 345, 400, 401, 444, 467, 569,
573). std 487 (T8, read in full): a 2-Forest keep (Dwynen, Clancaller, Archdruid, 2x Genesis Wave) that never draws a
third land or a 1-drop dork until T7 -- stuck on 2 mana with a hand of 3+-drops; play is correct. Every outlier was
then re-run (5c below) and none moves at any budget or at d8 b0, so all 14 are deck/draw-limited, not search-limited.

### 5c budget starvation

Every outlier at d5 b200, d5 b2000 and d8 b0 (unlimited): all 14 games give the SAME win turn at all three settings
as at d5 b20 (std 305/369 T7, 487 T8; 2HG 444 T8, the rest T7). No starvation; d5 b20 is adequate for this deck.
(batch D, `build/scratch/wwelves/s5/D.out`.)

### decks/Elves byte-identity (the change touches only WellwisherElvesProvider + two appended heurarm slots)

Elves std play 800 / 2HG play 600 / d3 b10 300 / d0 2000 (the Stage 2 identity manifest): all four digests equal the
after-gap-fix values (acacb890084a8e24, 063e9738b94a570b, c46e1ab5aa398ae5, 20d896ebed1629c9). Elves unchanged.

### Inherited Elves levers ON vs OFF on THIS list (batch A; default = ON; the default for this list is the USER's)

| lever (arm = OFF) | fmt | games | avg ON -> OFF | OFF slower / faster | units ON vs OFF |
|---|---|---|---|---|---|
| MTG_ELVES_SCALING_PRUNE | std | 1000 | 4.6070 -> 4.6070 | 0 / 0 | 13,312,874 vs 13,444,098 (ON -1.0%) |
| MTG_ELVES_SCALING_PRUNE | 2HG | 600 | 5.0150 -> 5.0150 | 0 / 0 | 20,817,019 vs 20,916,592 (ON -0.5%) |
| MTG_ELVES_TAP_ORDER | std | 1000 | 4.6070 -> 4.6230 (+0.0160, t 3.8) | 17 / 1 | 13,312,874 vs 13,597,621 (ON -2.1%) |
| MTG_ELVES_TAP_ORDER | 2HG | 600 | 5.0150 -> 5.0383 (+0.0233, t 3.8) | 14 / 0 | 20,817,019 vs 21,578,461 (ON -3.5%) |

* Scaling-sink rule: play-identical on 1,600 paired games (not one win turn moved), ~1% fewer units. On this list
  the rule removes little work (no Brigade; the sinks are Wave X, Warcaller multikick and Ezuri's pump count).
* Tap order: ON is better AND cheaper in both formats. Its ONE slower game (std gi 756: ON T5, OFF T4) RECOVERS at
  d8 b0 with the order ON (T4; the OFF arm also T4) -- a budget line-shift, not a deleted line.
* Both stay ON (inherited); recommendation: keep both ON for this list. The USER decides.

### Wellwisher's life tap -- a SOUND fold, built and ON (`MTG_WWELVES_WELLWISHER_FOLD`, commit b9ebc2c44)

Premise verified against cards.json (every card of the list, 2026-12-06): no card reads our life or the life gained
(no threshold, no pay-life, no gain watcher, no X = life); Dwynen's gain feeds nothing either; the goldfish opponent
deals no damage. The activation's only other effect is tapping Wellwisher (nothing counts tapped creatures; Wirewood
Lodge's auto-target untaps the highest-YIELD tapped Elf; CORRECTION 2026-12-06: `PermanentManaYield` reports 1 for ANY permanent, so Wellwisher ties a one-mana dork and the tie goes to battlefield order -- a tapped Wellwisher can only draw that untap AWAY from a real dork, which still leaves the line without the tap at least as good). So "the same line without the tap" weakly
dominates every line with it: a dominance fold, default ON (CLAUDE.md). WellwisherElvesProvider::CollectedActionAllowed
refuses an ActivatePermAbility/TapLifegain whose source has `tap_lifegain_per_subtype` (Wellwisher); CollectActions
applies it to the search, rollout, d0 runner and executor alike; HUMAN PLAY KEEPS IT (CollectActions skips provider
restrictions under HumanPlayActive). decks/Elves cannot move (no Wellwisher; ElvesProvider has no override). Unit
test: "Wellwisher's life tap: offered on the generic menu, folded by WellwisherElvesProvider, kept by ElvesProvider".

| fmt | games | avg fold ON / OFF | OFF slower / faster | units ON vs OFF | cpu ms ON vs OFF |
|---|---|---|---|---|---|
| std | 1000 | 4.6070 / 4.6080 | 1 / 0 | 13,312,874 vs 18,446,352 (-27.8%) | 702,987 vs 1,075,754 (-34.7%) |
| 2HG | 600 | 5.0150 / 5.0217 | 4 / 0 | 20,817,019 vs 29,839,676 (-30.2%) | 1,282,527 vs 1,941,493 (-33.9%) |

No game slower with the fold; five a turn faster (the freed budget). ~30% less search on this deck.

### 5i discard -- the bound and the classification A/B (batch A)

Stage 4's evidence pass: DISCARD_UNLABELLED -- 0 real cleanup sheds in 400 d3 games, 2,420 ROLLOUT sheds (2,419 with
< 4 lands out), each taking index 0 of the ranking. Bound per the skill: `MTG_SHED_WORST=1` (the rollout sheds the
LAST-ranked candidate) vs the default, paired:

| cell | games | default -> worst | worst slower / faster |
|---|---|---|---|
| d0 | 2000 | 5.1640 -> 5.1640 (digest equal) | 0 / 0 |
| d3 b10 | 400 | 4.6575 -> 4.6575 (digest equal) | 0 / 0 |
| d5 b20 std | 500 | 4.6360 -> 4.6380 (+0.0020) | 1 / 0 (gi 98: T4 -> T5) |
| d5 b20 2HG | 300 | 4.9600 -> 4.9600 | 0 / 0 |

So the ENTIRE value of any cleanup ranking on this deck is bounded by ~0.002 t/game (1 game in 1,300 searched games):
the axis is effectively inert here (the deck empties its hand; the rollout sheds land in unconverted positions).

Classification (`MTG_WWELVES_DISCARD_DRAFT`, default ON = the draft; =0 = decks/Elves' reading, i.e. Pelt Collector
rank 0 instead of 1 -- the draft's only difference): std 1000 and 2HG 600 games at d5 b20 are DIGEST-IDENTICAL to the
draft (563624336a55b0c4 / 0edca9fe8590d6f8), units within 0.2%. The draft and the inherited reading play the same
games. Recommendation: keep the draft (Pelt Collector is genuinely not a plain body), but the measurement cannot
distinguish them; the per-card readings (Wellwisher rank 0, Sage rank 0, Perfect / Dwynen lord rank 3) are the USER's
call and cost nothing measurable either way.

### 5c2 horizon-honest tie-break (`scripts/leaf_tiebreak_check.py --gate-cells`; the profile has no value_play, so the
"play" cell would resolve to d0 -- the gate cells d3 b10 + d5 b20 ARE the play setting here)

Gate 1 (aggregate): 24,000 paired std games (12 blocks x 1000 x {d3, d5}): 1 changed (better, -1 turn), 0 worse;
verdict NO SIGN (binding 0.004%). Batch A's 2HG companion (`MTG_LEAF_GRADE_NOWIN=0`, d5 b20): std 1000 digest-identical,
2HG 600 win turns identical (digest differs only in lines). Gate 2 (game by game): there is no regressed game to
re-run. Reading: the stored-value failure mode cannot bite where the lever essentially never binds -- this deck's
rollouts reach a win inside the horizon; the tie-break moved 1 game in 25,600. Default ON kept (it costs nothing). Not
re-run at the suggested --blocks 121 (~480k games for a lever bounded below 0.0001 t/game). Output:
`logs/wwelves/s5/leaf_tiebreak.txt`, `logs/leaf_tiebreak/wwelves_s5.out`.

### 5f runtime -- where the cost is (per-decision census, `scripts/turn_census_run.sh`, d5 b20, 20,480 games / 105,409 decisions, seeds 910000..930479; `logs/wwelves/s5/census_d5/`)

* Cost after the Wellwisher fold: ~13.3k units / 0.70 s CPU per std game, ~34.7k / 2.1 s per 2HG game at d5 b20 (Elves
  ships ~1.6k units / 0.09 s per std game at its play setting). The fold above was this stage's big cut (-28% / -30%).
* Units by site: la_cand 38%, fs_pre 25%, rollout_step 11%, greedy_fallback 8%, bp waves 12%, enum_charge 5.5%.
  Concentration is mild (slowest 10% of decisions = 43.5% of units; max/median 52x); continuation-memo hit rate holds
  on the tail (0.734 median vs 0.738 slowest decile); 1.6% of decisions exceed their budget, none > 5x. 53% of units
  are ladder warm-up (iterative deepening, superseded) -- an engine-wide shape property, not this deck's.
* FINDING -- silently dropped trailing activations: act_fired 11.49M vs drops 21.88M (tapped 9.71M, noTap 9.41M,
  unpaid 2.76M; median 0.35 of fired). By card (MTG_ACT_DROP_AUDIT=2, 10 games): Wirewood Lodge 9,664 of 10,013
  (tapped 6,298 -- the plan's casts paid with the Lodge's {C}, so its "{G},{T}: untap target Elf" can no longer fire;
  noTap 2,717; unpaid 649), Elvish Clancaller 317 unpaid, Allosaurus Shepherd 32 unpaid. Each dropped variant plays
  as its no-activation twin, i.e. a duplicate the search scores again. Wirewood Lodge is shared with decks/Elves, so
  the remedy is engine-level (the untap enumerated only where the payment can leave the Lodge untapped, or the
  dropped variant folded into its twin) and moves Elves too: NOT built here (scope: Elves must stay byte-identical
  unless general), recorded as the next 5f lever to size. Not a correctness defect -- what is executed is right.

### 5e oracle diff (same seeds as batch A, d5 b20, per game vs base)

| oracle (env) | fmt | games | oracle faster / slower | net | units/game base -> oracle |
|---|---|---|---|---|---|
| MTG_UNPRUNED=1 | std | 600 | 4 / 5 | +1 | 13.3k -> 36.1k (2.7x) |
| MTG_UNPRUNED=1 | 2HG | 400 | 6 / 7 | +1 | 34.7k -> 77.9k (2.2x) |
| MTG_SEARCH_ORDER=1 | std | 600 | 5 / 2 | -3 | 13.3k -> 22.4k (1.7x) |
| MTG_SEARCH_ORDER=1 | 2HG | 400 | 6 / 2 | -4 | 34.7k -> 53.2k (1.5x) |

The SAME games are a turn faster under BOTH oracles: std gi 261, 263, 397, 545 (5 -> 4; 199 under search-order only);
2HG gi 1, 36, 65, 82, 125, 316 (5 -> 4). So the shipped cast ORDER misses a line the full permutation finds -- a 5e
ordering gap (UNPRUNED's other gates add nothing beyond it and cost 2.7x).
Oracle-slower games (std 66, 98; 2HG 91, 256 under search-order) are the oracle's own budget dilution (skill step 4).

### 5e -- the 11 oracle-faster games: classification, the rule, two proposed levers (2026-12-06, stage5b)

Scratch `build/scratch/wwelves/s5b/` (manifests + .out/.err + per-game traces, `logs/wwelves/s5b/README.txt`).

**Classification.** Default engine at d8 b0 (unlimited): 10 of the 11 stay a turn slow (only 2HG gi 82 recovers, T4)
-- the shipped order makes the lines UNFINDABLE, not merely under-budgeted. `MTG_FULL_DEPTH=1 MTG_FD_ORACLE=1` at d5 b20:
no `[fd-diverge]` in any of the 11 (digests equal the default run) -> a COVERAGE gap (the search predicts and realises
the slower turn; it never reaches the faster line), not a rollout/executor mismatch.

**What the oracle lines do (traces, default vs MTG_SEARCH_ORDER).** Every faster line plays the scaled dork (Priest of
Titania / Elvish Archdruid) early, then on the big turn casts the fixed-cost Elves FIRST (on lands / flat dorks) and
taps the scaled dork only after they are out; a kicked Joraga Warcaller goes LAST, sized off the grown dork. E.g. std
263 T4: Clancaller ({G}{G}, two Forests) -> Priest taps for 5 -> Warcaller kicked x2 = lethal; the default casts the
same set in HAND order (the Warcaller was drawn earlier), its payment taps Priest at 4, Clancaller is unpayable.
Root cause: GenericProvider's dork-growth tier (CastOrderRank 9) ranks EVERY Elf alike when a scaled dork is live, so
the stable sort leaves plan (= hand) order; the enumerator's growth credit prices the subset as payable, so the line is
offered, realised short in BOTH worlds, and scored as the slower turn at any budget.

**The rule, as two levers (both DEFAULT OFF -- cast order is the USER's; nothing adopted):**
1. `MTG_ELVES_SINK_LAST` (ElvesBaseProvider::CastOrderActionRank, SHARED with decks/Elves): a kicked multikicker /
   squad cast (K > 0, the scaling sink) ranks 11, after every creature tier. An unkicked Warcaller keeps its tier.
2. `MTG_WWELVES_FEEDER_CHEAP_FIRST` (WellwisherElvesProvider::ArrangeCastOrder, LIST-SPECIFIC): the fixed-cost casts
   that feed a live scaled dork go cheapest first (stable), the ScaledLandGrowerOrder rule for scaled dorks.

The 11 games (d5 b20 and d8 b0 identical): sink-last recovers 6 (std 261 397 545; 2HG 1 82 125), cheap-first 2 (2HG
65 316), both 9 (+ std 263, which needs both). Not recovered by either: std 199 and 2HG 36 -- both oracle lines run
through Wirewood Lodge re-tapping the grown Priest mid-sequence (the Lodge-burst sequencing, the same Lodge the 5f
dropped-activation finding is about); left to the search, no rule proposed.

**Held-out with/without A/B** (fresh seeds std 9411001 / 2HG 9412001, d5 b20, paired per game; `AB*.err`):

| arm vs OFF | fmt | games | avg OFF -> arm | faster / slower | units arm vs OFF |
|---|---|---|---|---|---|
| both | std | 3000 | 4.6247 -> 4.6177 (-0.0070) | 21 / 0 | +0.3% |
| both | 2HG | 1500 | 5.0153 -> 5.0040 (-0.0113) | 17 / 0 | +0.1% |
| sink-last only | std | 3000 | -> 4.6230 | 5 / 0 | -0.3% |
| sink-last only | 2HG | 1500 | -> 5.0127 | 4 / 0 | -0.0% |
| cheap-first only | std | 3000 | -> 4.6193 | 16 / 0 | +0.3% |
| cheap-first only | 2HG | 1500 | -> 5.0067 | 13 / 0 | +0.2% |

No slower game in any arm, so there is no d8 b0 recovery owed on this list. The two levers are complementary (5+16 = 21
std, 4+13 = 17 2HG: no overlap).

**decks/Elves** (the shared lever must be measured there too; Elves at ITS play setting, value_play d6 from its
profile; 2000 std / 1000 2HG on the same fresh seeds):
* Both rules in the shared base (the first build): std 17 faster / 3 slower (net -14), 2HG 13 / 4 (net -9), units -3%.
  But 5 of the 7 slower games stay slower at d8 b0 (std 60, 1287; 2HG 287, 666, 879) -- the cheap-first rule DELETES
  lines there: every one recovers with sink-last alone. Mechanisms read off the traces: Concordant Crossroads (std 60:
  every Elf cast taps the same turn, so a Priest cast mid-line is a new scaled source and its slot sets its yield) and
  Leaf-Crowned Visionary (std 1287: an Elf-CAST watcher that must precede the Elves it draws off). Neither card is in
  this list, so cheap-first was moved into WellwisherElvesProvider with its pool premise written down (no haste source,
  no cast watcher, no enter-counter dork); a first carve-out (keep hasted dorks in place) changed nothing and was dropped.
* Sink-last alone on Elves: std 2000 3 faster / 0 slower (4.2090 -> 4.2075), 2HG 1000 9 faster / 1 slower (4.5270 ->
  4.5190); the slower game (2HG 9412001+752, T4 -> T5) RECOVERS at d8 b0 with sink-last on (T4). Units +0.1% std,
  -1.6% 2HG.
* decks/Elves byte-identity with both levers at their default (OFF): the Stage 2 identity manifest's four digests
  (std play / 2HG play / d3 / d0) all equal acacb890084a8e24 / 063e9738b94a570b / c46e1ab5aa398ae5 / 20d896ebed1629c9.
  Wellwisher Elves default play is the OFF arm above (unchanged).

**Recommendation for the USER (cast order is yours):** turn on BOTH for Wellwisher Elves (21 + 17 games a turn faster
in 4,500, zero slower, ~cost-neutral), and sink-last for decks/Elves (12 faster / 1 slower that recovers at d8 b0).
Neither is adopted; both ship default OFF. Not built: a unit test for either lever (they are A/B levers pending the
USER); the Lodge-burst residual (std 199, 2HG 36).


## Claude-play sweep

commit: `0d83fb0c6` (frozen binary build/scratch/wwelves/sweep/mtg; Stage 4 profile)
seeds: 9910000 + gi, gi 0..15 (`--claude-play --seed S --max-turns 8 --reveal 6 --threads 1`), std
games: 16
flags: 0 unresolved

Driver: Claude (Sonnet sweep agents, one game each, 2026-12-06). Per-game rows: `logs/wwelves/sweep_results.jsonl`.

* **Win turns:** 10 tie, the search faster in 4 (gi 3, 4, 8, 14: one turn each), Claude faster in 2 (gi 10, 12). Both
  Claude-faster games are KEEP divergences: Claude kept a 1-land 7 that the AI's mulligan policy throws back. With the
  keep forced, the search also wins T4 in both, so the gap is the keep policy (settled by the mulligan profile later), not play.
* **Two real flags, both FIXED** (on `wip/wwelves-sweepfix`, cherry-picked here as bbc883409 / 778108076 / 7bb04e982):
  1. gi 3 (display only): the claude-play plan summary printed a kicked Joraga Warcaller's tag twice ("(kicked xN)
     (kicked xN)"). `SummarizePlan` had two writers; the generic `a.kicked` block is now the only one. Fixture
     `test/scenarios/wwelves_warcaller_kick_tag_once.json`.
  2. gi 8 (human play + autonomous pool): a lone Wirewood Lodge untap was offered on a T3 board where every {G} source
     was tapped. Root cause: `AddSourceToPool` credited the Lodge's untap burst (a tapped Elvish Archdruid's yield)
     with nothing able to make the {G} that starts it. The pool now credits the burst only when an outside {G} feed
     exists (`MTG_UNTAP_BURST_SEED`, default ON). Fixtures `wwelves_lodge_burst_no_feed_seed.json` (fails pre-fix) and
     `wwelves_lodge_burst_with_feed_seed.json` (positive control). Identity A/B: 1 of 600 Lodge-deck games changed its
     digest and 0 changed their win turn; Stompy Surprise (no Lodge) was byte-identical. A dated correction is in
     `docs/design/enumerated-but-unplayable-activations.md` §1.
* **False positives, dismissed:** gi 0 (a Wellwisher tap missing from the summary came from the agent's own next trailing
  choice) and gi 1 (a dropped Genesis Wave in a `not_verified` multi-spell proposal, the documented playable-subset caveat).
* **Verified by hand along the way:** the Imperious Perfect token, the Wellwisher life count, the Warcaller multikicker
  (up to x7), Genesis Wave X=3/6, the Shepherd base 5/5, lord bonuses and Priest/Archdruid yields.
  Seldom exercised: Pelt Collector, Dwynen, Ezuri, and the Lodge untap actually firing.

## Stage 5g -- earliest-win rule miner (2026-12-06, PARTIAL)

The miner run (`MTG_DUMP_EWINS=1 MTG_SEARCH_ORDER=1`, seeds 2002 then 3003, d5 b3000) was killed by the 2026-12-06 WSL
restart. The partial dump, `logs/heuristics/Wellwisher Elves.ewins.jsonl` (1,374 decisions, turns 1-8), was mined
as it stood: `python3 scripts/analyze_earliest_wins.py` -> `logs/wwelves/miner_partial_report.txt`.

- **ORDER rules have tiny support (at most 4 decisions per rule) and are dominated by ties (6-61 per rule).** None
  contradicts the USER-reviewed cast order (`ElvesExplicitOrder`, wip/elves-castorder):
  - Consistent with the list: Clancaller before Wellwisher (4/0), Priest before Genesis Wave (3/0), Pelt Collector
    before Joraga Warcaller (3/0).
  - "Clancaller / Wellwisher / Priest before Joraga Warcaller" (4/0, 4/1, 4/1) contradicts the list's UNKICKED Warcaller
    rank but matches its KICKED rank (line 19). The dump records the card name only, not the kick count, so the two
    cannot be told apart here.
- **INCLUSION:** the 1-mana dorks, Archdruid and Priest help most (avgdelta -0.18 to -0.31). Wellwisher (+0.14), Genesis
  Wave (+0.14) and Ezuri (+0.23) are slower to cast on average but each has help > 0, so all are situational: left to the
  search, no gate.
- **No new rule proposed.** Re-running the miner to full size would only add support to rules the USER list already
  encodes; not owed unless the cast-order re-measure turns up a mechanism the list misses.

## Elves cast order -- the USER's rule, built and measured (2026-12-06, wip/elves-castorder) -- Wellwisher Elves ON, Elves OFF (see the third pass below)

USER (2026-12-06, VERBATIM): "But yes, cheap elves should go first typically. Though, in the other elf deck we need to
think about whether they have haste as, in that case, we may want to play more scaling elves before we run out of mana.
That said, even in that case you want to play cheapest first if you can." And: "That said, I would like you to make a
cast (and ability, but not mana ones) order with one item on each line." / "And I will review it." (the coordinator is
drafting that list; this build encodes the stated rule until it arrives).

**Built** (`MTG_ELVES_CAST_ORDER`, heurarm ELVES_CAST_ORDER, shared ElvesBaseProvider::ArrangeCastOrder; DEFAULT OFF while
the bar below is unmet): Concordant Crossroads first, Leaf-Crowned Visionary (an Elf-cast watcher) next, then every
creature cast CHEAPEST FIRST by its own cost (a kicked sink at its kicked cost; at equal cost scaled dork, fixed dork,
other); noncreatures (Genesis Wave) keep their place. A payable-order ladder judged by `ElvesOrderPays` (a small model of
this pool's mana: scaled dorks tapped last at their grown count, Crossroads-hasted dorks joining as sources): ideal ->
(haste live) the k cheapest scaled dorks earlier -> the watcher un-hoisted -> the comparator's order -> ideal. The
per-deck explicit list hook (`ElvesExplicitOrder`, casts and non-mana abilities, one item per line) is in place and EMPTY.
`MTG_WWELVES_FEEDER_CHEAP_FIRST` is RETIRED (subsumed). Unit tests: 4 cases in test/unit/test_elves.cpp.

**The 5 decks/Elves games the 5e feeder-only cheap-first lost** (seeds 9411001 / 9412001): four are the Visionary
(std 1287, 2HG 287 / 666 / 879 cast the 1-drop before Leaf-Crowned Visionary and lost its draw) -- the watcher-first key
addresses that; one (std 60) is a Crossroads haste turn. The std 60 T3 board as a scenario
(`logs/wwelves/castorder/g60t3_scenario.json`, d8 b0): ONLY Clancaller -> Priest -> Taunting Elf wins T3; every order
with Taunting Elf before the Priests, and Priest-first, fails -- although `ElvesOrderPays` says cheapest-first pays the
line with mana to spare. So the haste loss is NOT payability (the haste rung never fires): the winning Genesis Wave X=3
exists only through a mid-line re-solve, and which order reaches it is an engine mechanism still to be root-caused.

**Held-out A/B AB1** (fresh seeds std 9431001+gi / 2HG 9432001+gi, one pooled batch, arms innermost; Wellwisher d5 b20,
Elves value_play d6 b20; arms off / on / both = on + MTG_ELVES_SINK_LAST):

| deck fmt | games | avg off -> on | faster / slower (net) | units on vs off |
|---|---|---|---|---|
| Elves std | 2000 | 4.2130 -> 4.2045 | 22 / 5 (-17) | +0.6% |
| Elves 2HG | 1000 | 4.5250 -> 4.5070 | 20 / 2 (-18) | -3.7% |
| Wellwisher std | 2000 | 4.6015 -> 4.5940 | 15 / 0 (-15) | -1.0% |
| Wellwisher 2HG | 1000 | 4.9980 -> 4.9920 | 8 / 2 (-6) | +0.4% |

`both` (+ sink-last) is game-for-game identical to `on` in every block (cheapest-first by kicked cost already puts the
kicked sink late): sink-last adds nothing on top of this rule.

**d8 b0 on the 9 slower games:** recover -- Elves 2HG 132, Wellwisher 2HG 240. Do NOT recover -- Elves std 46, 181, 580,
1290, 1659; Elves 2HG 290; Wellwisher 2HG 359. Std 46 / 181 diverge at T1 and are Crossroads lines (the off arm wins T3
with hasted Priests); Wellwisher 359 (no haste in that list) also diverges at T1. So the adoption bar is NOT met and the
rule stays DEFAULT OFF; root-causing the seven and amending the rule is the open work (handoff:
`logs/wwelves/castorder-handoff.md`).

### The USER-REVIEWED list, encoded and measured (2026-12-06, second pass) -- DEFAULT OFF, bar unmet for decks/Elves

USER rulings (VERBATIM, 2026-12-06): "But yes, cheap elves should go first typically. Though, in the other elf deck we
need to think about whether they have haste as, in that case, we may want to play more scaling elves before we run out of
mana. That said, even in that case you want to play cheapest first if you can." / "That said, I would like you to make a
cast (and ability, but not mana ones) order with one item on each line." / "And I will review it." After review:
"Marwyn, the Nurturer is likely an exception. It should go at the start if possible. If mana doesn't allow this,
(because you need to play other 1-drops first to afford the line) then it should go as soon as allowed. Lodge untap
would ideally just be handled by the mana engine, ensuring either the creature is available to attack or that it can
tap for mana again." Provider design: "Maybe it would be preferable to have some shared baseline code rather than just
inheriting one from the other. That way it would be obvious if you are changing both."

**Encoded** (`kElvesUserOrder` in ElvesBaseProvider::ElvesExplicitOrder: ONE shared table, one item per USER line,
rank = line x 10, a per-deck mask; `MTG_ELVES_CAST_ORDER`, still DEFAULT OFF): 0 Marwyn [E], 1 Crossroads [E], 2 the
1-mana mana Elves, 3 Pelt Collector [W], 4 Taunting Elf / Warcaller unkicked / Shepherd, 5 Perfect token [W, ability],
6 Leaf-Crowned Visionary [E], 7 Priest, 8 Clancaller, 9 Wellwisher [W], 10 Archdruid, 11 Perfect [W], 12 Ezuri,
13 Brigade unsquadded [E], 14 Reclamation Sage [W], 15 Dwynen [W], 16 Magistrate [E], 17 Clancaller fetch (ability),
18 Genesis Wave, 19 any KICKED creature cast (multikicker / squad: keyed on the action; this subsumes the deleted
`MTG_ELVES_SINK_LAST`), 20 Magistrate counters, 21 Shepherd 5/5, 22 Ezuri pump, 23 Wellwisher life (abilities). Every
main-deck card of both lists is on it (an unlisted card -- only sideboard cards -- takes the end of its cost band).
Ladder ("ideal, else earliest payable", judged by `ElvesOrderPays`): list order -> haste rung (Crossroads live: the k
cheapest scaled dorks right after Marwyn/Crossroads) -> Marwyn one position later at a time (in the list order, then in
each haste order) -> the comparator's order -> (nothing provably pays) the comparator's order. Ability lines rank the
trailing activation pass only, with NEGATIVE ranks so every unlisted activation (the Lodge untap) keeps its emission
order after them. Unit tests (test_elves.cpp): Marwyn first when affordable; Marwyn after the 1-drop she needs (haste
board); the haste fallback (Priest first / cheapest-first kept when it pays); Pelt after the mana Elves and before the
other 1-drops; the list's 1-drops before the Visionary and a kicked cast last.

**Mechanisms found and fixed** (d8 b0 bisect: `MTG_ELVES_ORDER_TURNS=a-b`, diagnostic, applies the order on turns a..b
only):
1. ENGINE COMPLETENESS HOLE (std 9431001+60 T3): Genesis Wave's X menu (`DorkGrowthXPotential`) read only the board's
   dorks, so a line whose Crossroads-hasted Priests fund the Wave was unfindable at ANY budget (X <= 2 at the turn's
   start; X = 3 appeared only after a mid-turn re-solve). Fix: `HastedHandDorkXPotential` (TurnSolver.cpp; an upper
   bound, the subset payer still prices every X; `MTG_HASTE_DORK_X_POTENTIAL`, default ON, heurarm slot for
   attribution). Fixture: unit test "Genesis Wave: the X menu credits same-plan Priests hasted by Concordant Crossroads"
   (X <= 2 with the fix off, >= 3 on); the g60 scenario now wins T3 under the list (it lost before). Attribution on the
   generic order (AB3 arm offNF = fix OFF vs off): Elves std 0 faster / 15 slower without the fix, 2HG 0 / 7 -- the fix
   is strictly better. It also widens the X menu for ANY deck with a board haste lord and a mana creature in hand at the
   three DorkGrowthXPotential sites: a play change for those decks (smoke GT may move on landing).
2. Ability ranks sorted the unranked Lodge untap AHEAD of the listed activations (Wellwisher std 9441001+153 T4).
   Fixed (negative ranks). Recovers.
3. `ElvesOrderPays` judged casts only: Crossroads first tapped the Archdruid before the Elves entered and left no {G}
   for the Lodge burst, so Shepherd's {4}{G}{G} went unpaid while the comparator's order paid it (Elves std 9441001+1878
   T3). The walk now prices the line's trailing activations, with the Lodge's untap burst at the tail. Recovers.
4. When no order provably pays, the first build kept the list order, which the payer then realised short (Wellwisher
   2HG 9442001+864 T3: the board Priest tapped early; the comparator's order fed the Lodge burst). Rung 5 now keeps the
   comparator's order (`MTG_ELVES_NONEPAY_IDEAL=1`, diagnostic, restores the old rung). Recovers.
5. NOT FIXED -- the ORDER ITSELF (decks/Elves): line 6 puts Leaf-Crowned Visionary after the 1-drops, so a 1-drop cast
   before it loses its paid draw (std 9441001+54 T3: off casts Visionary, Visionary, Taunting; the list Taunting first).
   `MTG_ELVES_ORDER_VIS_FIRST` (measurement variant, Visionary at rank 15, right after Crossroads) recovers these.
6. NOT FIXED -- realisation mismatches on T3 where `ElvesOrderPays` says the list order pays and the engine's payer
   realises it short (traced on 2HG 9442001+50: Marwyn grown by the Clancaller lord; 2HG +90 / 679 / 948 and std +1150
   share the T3 bisect signature but were not traced one by one), and a T1/T2 search
   choice in Wellwisher 2HG 9432001+359 (the list on T2 alone makes T1 play Warcaller instead of Llanowar; off wins T4,
   list T5, at d5 b20 AND d8 b0). The model is a small hand walk of this pool's mana; the engine's payer schedules the
   Lodge burst and the scaled taps itself.

**A/B AB3** (fresh held-out seeds std 9451001+gi, 2HG 9452001+gi; ONE pooled `mtg --batch`, arms innermost, 18,000
games; Wellwisher d5 b20, decks/Elves at its profile's play setting; 2HG = starting_life 30 + opponent_heads 2 in the
manifest; every arm carries the X fix except offNF; `logs/wwelves/castorder/AB3.summary.txt`):

| deck / format | arm | games | avg off | avg arm | faster | slower | net | units |
|---|---|---|---|---|---|---|---|---|
| Elves std | list | 2000 | 4.2160 | 4.2055 | 24 | 3 | -21 | -1.3% |
| Elves std | listV (proposal) | 2000 | 4.2160 | 4.2045 | 24 | 1 | -23 | -0.2% |
| Elves std | offNF (fix off) | 2000 | 4.2160 | 4.2235 | 0 | 15 | +15 | +0.3% |
| Elves 2HG | list | 1000 | 4.5460 | 4.5300 | 18 | 2 | -16 | -0.6% |
| Elves 2HG | listV (proposal) | 1000 | 4.5460 | 4.5320 | 15 | 1 | -14 | +1.5% |
| Elves 2HG | offNF (fix off) | 1000 | 4.5460 | 4.5530 | 0 | 7 | +7 | +0.6% |
| Wellwisher std | list | 2000 | 4.6175 | 4.6130 | 9 | 0 | -9 | -0.0% |
| Wellwisher 2HG | list | 1000 | 5.0030 | 4.9980 | 6 | 1 | -5 | +0.2% |

**d8 b0 on every AB3 slower game** (`logs/wwelves/castorder/AB3.d8.wins.txt`): list -- Elves 2HG 599 recovers, 349 does
not (off 4, list 5); Elves std 1054 (3 -> 4), 1349 (4 -> 5), 1741 (3 -> 4) do not; Wellwisher 2HG 863 recovers. listV --
349, 1349, 1741 recover (the Visionary mechanism), 1054 does not, 599 recovers.
Earlier sample (AB2, seeds 9441001 / 9442001, the same rule before fixes 2-4; d8 b0 after them, D8E): 13 of 31 slower
games still slower -- 12 decks/Elves (mechanisms 5 and 6) and Wellwisher 2HG 9432001+359 (mechanism 6).

**Default: OFF for both decks** (byte-identical to the shipped order). decks/Elves misses the bar (4 AB3 slower games do
not recover at d8 b0). Wellwisher Elves meets it on AB3 (both formats net better, its one slower game recovers) but has
one known d8 b0 loss on the earlier seed set (2HG 9432001+359) -- the USER's call whether that blocks it.

Checks (2026-12-06): full `mtg-test` target built; `-tc="*Elves*,*elves*,*Lodge*,*Marwyn*,*Genesis Wave*"` 82/82 pass, haste / X / Fungus / Hydra filters 160/160 pass; every `elves_*` / `wwelves_*` scenario passes with the order OFF and ON.

### Third pass (2026-12-06): the ENGINE pay check, Crossroads-late, the fresh-seed re-measure -- Wellwisher ON, Elves OFF

**The engine pay check (`MTG_ELVES_ENGINE_PAY`, heurarm ELVES_ENGINE_PAY, default ON; it only acts while the cast order
is on).** The hand walk `ElvesOrderPays` said "the list order pays" on lines the engine's payer realised short
(mechanism 6). The ladder now judges each candidate order with the engine itself. `ElvesOrderShortfall` copies the
board, forces the candidate as the line's cast sequence (a thread-local that ElvesBaseProvider::ArrangeCastOrder honours
for that trial line only), and applies the line through `TurnSolver::ApplyPlan`. That is the apply the rollout scores
and the executor mirrors: whole-turn prepay, the shared payer, pay-draw pins, trailing activations and the Wirewood Lodge
untap. It counts the steps the apply DROPS (`PlayDropSinkScope`: an unpaid cast, an unpaid activation, an activation whose
{T} a cast's payment took).
- Candidates run in ladder order: the list order, then the haste rungs, then the Marwyn-later rungs, then the
  comparator's order. The first that drops nothing is taken. If none pays in full, the first with the fewest drops is
  taken.
- ORDERING ONLY: one order per line. The search still branches over every plan, kick count, Wave X and pay-draw pin.
- Cost: no trial when only one candidate exists. A trial never nests (inside a trial, other arrangements use the hand
  walk). Results are memoised per (board, line, order).
- `MTG_ELVES_ENGINE_PAY=0` restores the hand walk, byte-identical to b60e844ba.
- Diagnostic: `MTG_ELVES_ORDER_PROBE=1` prints a `[elves-trial]` line per trial.
- Unit tests: the cast-order tests now hold their casts in hand, because the trial casts from the real hand.

It recovers the mechanism-6 games: 2HG 9442001+50 (the T3 line {Clancaller, Shepherd, Archdruid} is short in list order
and paid in the comparator's order), std 9431001+181 and std 9441001+1150. It cannot see an order that PAYS but leaves
less mana for a later continuation (mechanism 7) or a payer tie-break (359), because nothing drops.

**Mechanism 7 -- Crossroads first (Elves; found with the turn bisect and scenario `logs/wwelves/castorder/s1054.json`).**
The generic order casts Concordant Crossroads LAST in its line, and the list casts it first (line 1). In std
9451001+1054 the off T3 plan is {Shepherd, Clancaller, Crossroads}. The board Priest of Titania pays Crossroads at 4
Elves and floats 3, and a breakpoint continuation casts Archdruid + Magistrate off that float and the now-hasted
Archdruid. With Crossroads first, a land pays it and the Priest taps earlier at a lower count, so less mana reaches the
continuation. Nothing drops, so the engine check is blind to it.
- Proposal `MTG_ELVES_ORDER_XROADS_LATE` (heurarm slot, measurement variant, default OFF): Crossroads goes to the end
  of the line unless the same line casts a mana creature (then the haste rung needs it first).
- It recovers 1054 and 1741 at d8 b0, but not 290 or 1290. Combined with the Visionary hoist (`listVX`) it recovers 290,
  90, 1290 and 1054.

**Wellwisher 2HG 9432001+359: how a turn-2 rule changes a turn-1 choice.** At d8 b0 the T1 search looks ahead through
T2 and T3; this is plain lookahead, with no memo shared across turns. The T2 order (Llanowar Elves before Priest of
Titania) changes only the BATTLEFIELD ORDER of the two T2 Elves. At T3 the line {Wirewood Lodge, Imperious Perfect,
Joraga Warcaller kicked x3} pays either way. But with the Priest last on the battlefield, the payer covers Perfect with
both Llanowars and keeps a Forest. The Forest then goes to Warcaller and leaves a wasted floating {G}, and no Llanowar is
left to attack on T3, so the T4 kill is lost. The T1-Llanowar subtree therefore loses its T4 win, and the search plays T1
Warcaller (a T5 line) instead.
- Proven with the generic order on permuted boards: [Forest, Llanowar, Forest, Llanowar, Priest] loses (T5) and
  [.., Priest, Llanowar] wins (T4). Scenarios: `logs/wwelves/castorder/s359_t3A.json` / `s359_t3B.json`.
- Exec-tap traces. A: Perfect is paid by Forest, Llanowar, Forest; Warcaller by Priest + Lodge. B: Perfect is paid by
  Llanowar, Forest, Llanowar; Warcaller by Forest + Priest + Lodge, with {G} left floating.
- This is the payer's battlefield-order tie-break (which green source the line hold keeps for the trailing Lodge untap,
  a land or an attacker). It is NOT a shortfall and NOT the order, so the engine check cannot fix it. The fix belongs in
  the mana engine: the USER's Lodge ruling, *"ensuring either the creature is available to attack or that it can tap
  for mana again"*. That is engine work outside the cast order, and is recorded here as an open gap.

**Game 948 (Elves 2HG 9442001, T3 bisect).** The off arm plays T2 Priest, then T3 Clancaller, Visionary, Priest and
Taunting Elf (Taunting Elf is drawn mid-line off the Visionary), and wins T4. The list arm plays T2 Clancaller and wins T5.
From the off arm's own T2 and T3 boards, with the real top cards and a filler library, every arm wins T4 (scenarios
`s948t2.json`, `s948.json`), so the line is reachable under the list order. The flip depends on the deeper library cards
that the order-dependent Visionary draws hit. NOT traced further. Games 346 and 1659 bisect to T4+ and were not traced.

**A/B AB4 + AB5** (FRESH seeds std 9461001+gi, 2HG 9462001+gi; one pooled `mtg --batch` per round, arms innermost; AB4
21,000 games, AB5 9,066 games including the d8 jobs. Wellwisher plays at d5 b20, Elves at its profile setting. 2HG =
starting_life 30 + opponent_heads 2 in the manifest. The `off` arm is byte-identical across the two rounds. Summaries:
`logs/wwelves/castorder/AB4.summary.txt`, `AB5.summary.txt`. The units column is the reliable cost measure; ms was
contended by builds.)

| deck / format | arm | games | avg off | avg arm | faster | slower | net | units |
|---|---|---|---|---|---|---|---|---|
| Elves std | list | 2000 | 4.2190 | 4.2070 | 27 | 3 | -24 | -2.5% |
| Elves std | listV (Visionary hoist) | 2000 | 4.2190 | 4.2065 | 26 | 1 | -25 | +1.7% |
| Elves std | listM (Marwyn variant) | 2000 | 4.2190 | 4.2075 | 25 | 2 | -23 | -3.2% |
| Elves std | listX (Crossroads late) | 2000 | 4.2190 | 4.2070 | 27 | 3 | -24 | -2.4% |
| Elves std | listVX (both) | 2000 | 4.2190 | 4.2065 | 26 | 1 | -25 | +1.8% |
| Elves 2HG | list | 1000 | 4.5510 | 4.5370 | 19 | 5 | -14 | -4.4% |
| Elves 2HG | listV | 1000 | 4.5510 | 4.5370 | 18 | 4 | -14 | -1.5% |
| Elves 2HG | listM | 1000 | 4.5510 | 4.5380 | 17 | 4 | -13 | -3.0% |
| Elves 2HG | listX | 1000 | 4.5510 | 4.5370 | 19 | 5 | -14 | -4.1% |
| Elves 2HG | listVX | 1000 | 4.5510 | 4.5370 | 18 | 4 | -14 | -1.8% |
| Wellwisher std | list | 2000 | 4.6105 | 4.6045 | 12 | 0 | -12 | +1.2% |
| Wellwisher std | listM | 2000 | 4.6105 | 4.6050 | 11 | 0 | -11 | +0.8% |
| Wellwisher 2HG | list | 1000 | 5.0100 | 4.9960 | 14 | 0 | -14 | +0.7% |
| Wellwisher 2HG | listM | 1000 | 5.0100 | 4.9990 | 11 | 0 | -11 | +0.7% |

**d8 b0, every slower game of every sample** (win turn per arm; `logs/wwelves/castorder/D8.all.txt`):

| game | off | list | listV | listX | listVX |
|---|---|---|---|---|---|
| Elves 2HG 9432001+290 | 3 | 4 | 4 | 4 | **3** |
| Elves 2HG 9442001+50 | 4 | **4** | **4** | - | - |
| Elves 2HG 9442001+90 | 4 | 5 | 5 | 5 | **4** |
| Elves 2HG 9442001+346 | 5 | 6 | 6 | **5** | **5** |
| Elves 2HG 9442001+679 | 4 | 5 | 5 | 5 | 5 |
| Elves 2HG 9442001+948 | 4 | 5 | 5 | 5 | 5 |
| Elves 2HG 9452001+349 | 4 | 5 | **4** | 5 | **4** |
| Elves 2HG 9462001+82 | 4 | 5 | **4** | 5 | **4** |
| Elves 2HG 9462001+191 | 4 | **4** | 5 | **4** | 5 |
| Elves 2HG 9462001+415 | 4 | 5 | **4** | 5 | **4** |
| Elves 2HG 9462001+520 | 4 | 5 | 5 | 5 | 5 |
| Elves 2HG 9462001+680 | 4 | **4** | **4** | **4** | **4** |
| Elves 2HG 9462001+788 | 3 | 4 | 4 | 4 | 4 |
| Elves std 9431001+181 | 3 | **3** | **3** | - | - |
| Elves std 9431001+1290 | 3 | 4 | 4 | 4 | **3** |
| Elves std 9431001+1659 | 4 | 5 | 5 | 5 | 5 |
| Elves std 9441001+54 | 4 | 5 | **4** | 5 | **4** |
| Elves std 9441001+1150 | 4 | **4** | **4** | - | - |
| Elves std 9441001+1755 | 4 | 5 | **4** | 5 | **4** |
| Elves std 9451001+1054 | 3 | 4 | 4 | **3** | **3** |
| Elves std 9451001+1349 | 4 | 5 | **4** | 5 | **4** |
| Elves std 9451001+1741 | 3 | 4 | **3** | **3** | **3** |
| Elves std 9461001+248 | 3 | 4 | **3** | 4 | **3** |
| Elves std 9461001+1270 | 3 | 4 | 4 | 4 | 4 |
| Elves std 9461001+1568 | 4 | 5 | **4** | 5 | **4** |
| Wellwisher 2HG 9432001+359 | 4 | 5 | - | - | - |

Still slower at d8 b0 (Elves, over the 25 games above): list 20, listV 12, listX 17, listVX 7 (2HG 679, 948, 520, 788, 191; std 1659, 1270).
Game 191 is slower only with the Visionary hoist.

**Defaults (`ElvesCastOrderOn(wellwisher)`; the default is now per deck, `MTG_ELVES_CAST_ORDER=0/1` pins both).**
- **Wellwisher Elves: ON.** It meets the bar on the fresh seeds: no slower game in 3,000 (std -12, 2HG -14). The one
  known d8 b0 loss, 2HG 9432001+359 from an earlier sample, is the payer's battlefield-order tie-break above, not the
  order. Whether that blocks the default is the USER's call; reverting is one line.
- **Elves: OFF.** No arm meets the bar. Every Elves arm is net better at b20, but with the USER's list 20 slower games do
  not recover at d8 b0. With both proposals 7 still do not: 2HG 679, 948, 520, 788, 191 and std 1659, 1270.
  `MTG_ELVES_ORDER_VIS_FIRST` and `MTG_ELVES_ORDER_XROADS_LATE` are PROPOSALS for the USER, measured and not adopted.

**Checks (2026-12-06, full `mtg-test` target built from this tree).** `-tc="*Elves*,*elves*,*Lodge*,*Marwyn*,*haste*,*X*"`: 1064/1064 test cases pass with the default, with `MTG_ELVES_CAST_ORDER=0` and with `=1`. All five `elves_*` / `wwelves_*` scenarios pass under each of the three settings (15/15).

## Stage 5j -- regression-suite membership (2026-12-06, wip/wwelves-land)

* Keys `wwelves` / `wwelves2hg`, all three tiers, the decks/Elves P5 ENTRY shape: smoke d0 1000, d3 b10 10, d5 b20 40,
  2HG d5 b20 20; regression d0 1000, d3 15, d5 2x60, 2HG 30; overnight ENTRY d0 4x2000, d3 25, d5 4x300 (no 2HG rows).
  Expand the overnight rows to the FULL set just before the keep table is adopted.
* Unbudgeted backstop: 28 blocks screened (30001..30541 step 20, 3 games, d3+d5, abandon_units 2M): every game finished,
  6 games over 5 s (blocks 30101 / 30161 / 30181 / 30321; the worst 32 s). 20-game confirmation: regression 30061,
  overnight 30261 (0 slow games).
* Cost gate (`suite_gate.py --cost`): wwelves 2878 ms/game vs hinata 9113 ms/game in the same run = 0.32x (limit 3x),
  PASS. Timed in a 2-slot lane beside a 32-thread generation, so both absolute numbers are contended.
* GT accepted: smoke (full tier), regression (`--deck` scoped), overnight (`--deck=wwelves,wwelves2hg`).
  `suite_gate.py --require` passes, so the mulligan profile and the value leaf may run.

## Artifacts (2026-12-07, wip/artifacts-land)

* **Keep table:** `mullgen.sh run "decks/Wellwisher Elves"` (recipe complete, K=16, gen setting d1 b1, src tree
  `6bb28dea2`, worktree `wwe-gen`). Paired keep A/B -0.1840t (4/4 seeds, t -13.0), confounded bottoming A/B
  -0.0458t (4/4, t -10.0); VALIDATION PASSED.
  Overnight rows were expanded to the FULL set first (d5 play rows 300 -> 425; no wwelves2hg overnight rows) and accepted with the table absent (0 games changed,
  20 keys re-defined across the three decks landed together). Adoption attribution (`test/keep_adoption_attribution.py`,
  OFF/ON replays pooled into one batch per arm, both sides reproducing their baselines), mull count / bottom /
  order-only / residue: smoke 563/73/4/0; regression 629/112/2/0; overnight 5147/731/33/0. 0 unexplained. GT accepted in all three tiers.
* **Value leaf:** `valueleaf.sh run "decks/Wellwisher Elves"` (queue `logs/vlq_wellwisher_elves`). Phase E.5
  ADOPTED shape #3, the leafless final-depth single pass (nlfit): -0.00200t at 0.673x units (staged learned leaf
  -0.00125 at 0.756x, nlesc -0.00200 at 0.767x, emul +0.00100 at 0.902x also passed; nlfit is the cheapest). Phase
  E.7 ADOPTED play setting d6b20 (0.981x units, +0.00000; the b30/b40 arms are small trades for the USER). E.6: no
  allowance (no ladder escalations). E.8 skipped (leafless). `Wellwisher Elves.value.json` is the nlfit sidecar
  with the enabled d6/b20 block; the staged model ships inert as `Wellwisher Elves.value.DISABLED.json`. Play rows
  stay b20. Suite (smoke/regression/overnight): searched slower 0/0/1, faster 0/3/3; the one slower game
  (overnight s5005 gi232 4->5, same hand and draws) persists at 4x/16x budget, and at d8 b0 BOTH the old
  (no-sidecar) and new decks play it to T5 with the same digest, so the old T4 was a line the deeper blind
  search does not choose either. GT accepted in all three tiers.
