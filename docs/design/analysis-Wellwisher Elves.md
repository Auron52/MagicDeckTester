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
| Imperious Perfect {2}{G} 2/2 Elf Warrior | 1 | lord_effect; `subtypes_affected [Elf]` +1/+1, `lord_excludes_self`; `tap_token_cost {G}`, `tap_token_power/toughness 1`, `tap_token_subtypes [Elf, Warrior]`, `tap_token_color G` (the Lord of Lineage shape) | none new: the tap_token family (`Action::Kind::TapForTokenPay`, `TapTokenSourceLive`: untapped, summoning sickness), a SEARCHED trailing plan action in every main (the greedy post-cast sinks were deleted 2026-09-30) | A: board activation `taptoken=Imperious Perfect` |
| Dwynen, Gilt-Leaf Daen {2}{G}{G} 3/4 legendary Elf Warrior, reach | 2 | lord_effect; lord +1/+1 other Elves; NEW `attack_lifegain_per_attacking_subtype "Elf"`; keyword Reach (inert tag) | `ApplyAttackLifegainTeamPump` gains a FIRST pass (both worlds' declare-attackers, one shared helper): per attacking Dwynen, ONE GainLife of the attacking Elves we control (itself included), before any Bogbeast-type X read; projection twin `CountAttackLifegainTeamPump`; a term of the SL_SECOND_MAIN lever (default OFF) in `DeckUsesSecondMain` | none (mandatory trigger; attackers = existing decision) |
| Pelt Collector {G} 1/1 Elf Warrior | 2 | vanilla_creature; NEW `own_creature_enters_greater_power_self_counters 1`, NEW `counter_threshold_trample 3` | enter half in `FireCreatureEnterWatchers` (both worlds): another creature we control enters with LIVE power strictly greater than Pelt's live power -> 1 counter via AddPlusCounters (a `DefHasCreatureEnterWatcher` term); trample toggled by `RefreshCounterThresholdKeywords` | none (mandatory) |

Goldfish note (as in Stage 1): nothing in this list READS life, so Dwynen's (and Wellwisher's) gains are modelled
faithfully and score nothing here.

**Deferrals -- all PROVISIONAL (USER sign-off owed):**
1. Imperious Perfect: no opponent-turn / end-step activation window. WHY inert: the main-phase activation weakly
   dominates it vs a passive opponent (same untapped Perfect -- it cannot have attacked either way -- same untapped
   lands, and the token exists earlier and still attacks next turn).
2. Imperious Perfect x Wirewood Lodge second token in one turn: the SAME deferred Lodge-target gap already documented
   on Wellwisher (ApplyUntapCreature auto-targets the highest mana yield; Perfect's is 0; one untap action, no target
   variants).
3. Dwynen's reach: inert -- reach only matters when blocking; the goldfish opponent never attacks.
4. Pelt Collector's DIES half: no creature we control can die in this list (no sacrifice outlet/cost, the opponent
   never blocks or deals damage, no -1/-1, both legends -- Ezuri, Dwynen -- are singletons so no legend-rule death,
   Shepherd's base set ends without lowering toughness). Modelling it needs the dying permanent's last-known POWER at
   every death site (OnCreatureDies receives only the card and counter counts).
5. Pelt Collector's trample: modelled (keyword toggled at 3 counters) but inert (nothing blocks) -- not a deferral.

**Completeness gap to raise (not a clause deferral): Imperious Perfect's token BEFORE the plan's casts.** The
activation is a TRAILING action (after the plan's casts, both worlds), and nothing re-plans after it, so "{G}, {T}: an
Elf token, THEN tap Priest of Titania / Elvish Archdruid for one more" in the same main is unfindable at any budget.
With one untapped scaled Elf dork that is mana-neutral (the token is free); with two or more it nets mana. Fix shape
(not built here): a site-9 key on an untapped scaled Elf dork's live yield, armed only when a plan holds an Elf-token
activation (the kActLifeYield / Accomplished Alchemist precedent), or a searched before/after-casts position for the
activation (the reveal-outlet position fan). Owed: a census of how often a Perfect and an untapped scaled dork
coexist at a main where the plan casts something.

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
