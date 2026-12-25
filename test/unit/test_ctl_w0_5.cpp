// Control decks W0-5 (2026-12-25; docs/design/control-decks-integration-plan-batch5.md §1a): the batch-5 DATA-ONLY cards.
//   * Glacial Fortress (Braid of Fire, Esper Curse Control): the Sulfur Falls check land on Plains / Island.
//   * Raffine's Tower, Spara's Headquarters (Reduce Cost Instants): the Raugrin Triome tri-land shape.
//   * Great Furnace (Confusion sideboard): the Ancient Den artifact land, reached by Karn, the Great Creator's -2.
//   * Cunning Wish (Reduce Cost Instants): Living Wish on an instant, restricted to instants.
//   * Exclude (Reduce Cost Instants sideboard): Dismiss restricted to creature spells (Muddle's type filter).
//   * Evacuation (Reduce Cost Instants sideboard): Whelming Wave's mass bounce with no exception, on an instant.
//   * Supreme Verdict is P26's row (wip/ctl-p26); its E55 destroy-all owner-routing check is pinned here through Wrath of
//     God, which runs the same resolver.
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead package W0-5): the integrator's first build is the first run.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const char* const kGlacial  = "Glacial Fortress";
const char* const kRaffine  = "Raffine's Tower";
const char* const kSpara    = "Spara's Headquarters";
const char* const kFurnace  = "Great Furnace";
const char* const kCunning  = "Cunning Wish";
const char* const kExclude  = "Exclude";
const char* const kEvac     = "Evacuation";

const CardDefinition& W5Def(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card W5Card(const std::string& name, int number)
{
    Card c = W5Def(name).card;
    c.m_number = number;
    return c;
}

int W5Put(GameState& s, const std::string& name, int number, int controller = 0, int owner = -1)
{
    Permanent p;
    p.card             = W5Card(name, number);
    p.controller_index = controller;
    p.owner_index      = owner < 0 ? controller : owner;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// A scheduled opponent spawn (GameEngine's shape: a "N/N Creature" with no subtypes, numbered from
// kFirstOppSpawnNumber, is_token NOT set).
void W5Spawn(GameState& s, int k, int controller = 1)
{
    Permanent p;
    p.card.m_name = "3/3 Creature";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power     = 3;
    p.card.m_toughness = 3;
    p.card.m_number    = GameState::kFirstOppSpawnNumber + k;
    p.controller_index = controller;
    p.owner_index      = 1;
    s.battlefield.push_back(p);
}

const GenericProvider& W5Generic()
{
    static const GenericProvider p;
    return p;
}

GameState W5Board()
{
    GameState s;
    s.m_provider          = &W5Generic();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    return s;
}

bool W5OnBf(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

bool W5InZone(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

bool W5Has(const std::vector<std::string>& v, const std::string& s)
{
    return std::find(v.begin(), v.end(), s) != v.end();
}
}  // namespace

TEST_CASE("W0-5 Glacial Fortress: a check land on a controlled Plains or Island; no land types of its own")
{
    const CardDefinition& gf = W5Def(kGlacial);
    CHECK(gf.tmpl == CardTemplate::BasicLand);
    CHECK(gf.card.IsLand());
    CHECK(gf.card.m_subtypes.size() == 0);   // no fetchland finds it
    CHECK_FALSE(IsBasicLandCard(gf));
    CHECK_FALSE(gf.params.enters_tapped);
    CHECK(gf.params.produces == std::vector<Color>{ Color::White, Color::Blue });
    CHECK(gf.params.checkland_subtypes == std::vector<std::string>{ "Plains", "Island" });
    CHECK(gf.params.checkland_min_count == 1);

    GameState s = W5Board();
    CHECK(LandWouldEnterTapped(s, gf, true, 0));             // no land at all
    W5Put(s, "Sulfur Falls", 10);
    W5Put(s, "Reflecting Pool", 11);
    CHECK(LandWouldEnterTapped(s, gf, true, 0));             // lands, but none with a Plains or Island type
    W5Put(s, kRaffine, 12, /*controller=*/1);
    CHECK(LandWouldEnterTapped(s, gf, true, 0));             // the opponent's Plains Island Swamp does not count
    W5Put(s, kRaffine, 13);
    CHECK_FALSE(LandWouldEnterTapped(s, gf, true, 0));       // our tri-land's printed Plains / Island does

    GameState h = W5Board();
    W5Put(h, "Hallowed Fountain", 20);
    CHECK_FALSE(LandWouldEnterTapped(h, gf, true, 0));
}

TEST_CASE("W0-5 Raffine's Tower and Spara's Headquarters: tapped tri-lands with cycling {3}, found by printed subtype")
{
    const CardDefinition& rt = W5Def(kRaffine);
    const CardDefinition& sh = W5Def(kSpara);
    for (const CardDefinition* d : { &rt, &sh })
    {
        CHECK(d->tmpl == CardTemplate::BasicLand);
        CHECK(d->params.enters_tapped);
        REQUIRE(d->params.cycling_cost.has_value());
        CHECK(d->params.cycling_cost->ManaValue() == 3);
        CHECK_FALSE(IsBasicLandCard(*d));
        CHECK(d->card.m_subtypes.size() == 3);
        GameState s = W5Board();
        W5Put(s, "Island", 10);
        W5Put(s, "Plains", 11);
        CHECK(LandWouldEnterTapped(s, *d, true, 0));        // tapped whatever we control
    }
    CHECK(rt.params.produces == std::vector<Color>{ Color::White, Color::Blue, Color::Black });
    CHECK(sh.params.produces == std::vector<Color>{ Color::Green, Color::White, Color::Blue });
    for (const char* t : { "Plains", "Island", "Swamp" }) { CHECK(CardHasSubtype(rt.card, t)); }
    for (const char* t : { "Forest", "Plains", "Island" }) { CHECK(CardHasSubtype(sh.card, t)); }
    CHECK_FALSE(CardHasSubtype(rt.card, "Forest"));
    CHECK_FALSE(CardHasSubtype(sh.card, "Swamp"));

    // Reduce Cost Instants' three fetchlands each find BOTH Towers (and never Glacial Fortress or Great Furnace, which
    // carry no land type). The generic fetch list is what the deck's provider (ReduceCostSorceries, no fetch override)
    // returns; it orders and never narrows.
    GameState s = W5Board();
    int n = 900;
    for (const char* lib : { kRaffine, kSpara, kGlacial, kFurnace, "Island" })
    { s.players[0].library.push_back(W5Card(lib, n++)); }
    for (const char* fetch : { "Flooded Strand", "Polluted Delta", "Misty Rainforest" })
    {
        const std::vector<std::string> c = W5Generic().FetchCandidates(s, 0, W5Def(fetch).params);
        CHECK_MESSAGE(W5Has(c, kRaffine), fetch);
        CHECK_MESSAGE(W5Has(c, kSpara), fetch);
        CHECK_MESSAGE(!W5Has(c, kGlacial), fetch);
        CHECK_MESSAGE(!W5Has(c, kFurnace), fetch);
    }
}

TEST_CASE("W0-5 Great Furnace: an Artifact Land in Karn's -2 pool (KarnWishPins reads the definition's Artifact type)")
{
    const CardDefinition& gf = W5Def(kFurnace);
    CHECK(gf.tmpl == CardTemplate::BasicLand);
    CHECK(gf.card.IsLand());
    CHECK(gf.card.HasType(CardType::Artifact));
    CHECK(gf.card.m_subtypes.size() == 0);
    CHECK_FALSE(IsBasicLandCard(gf));
    CHECK_FALSE(gf.params.enters_tapped);
    CHECK(gf.params.produces == std::vector<Color>{ Color::Red });

    GameState s = W5Board();
    s.players[0].sideboard.push_back(W5Card(kFurnace, 200000));
    s.players[0].sideboard.push_back(W5Card("Llanowar Elves", 200001));   // not an artifact
    const std::vector<std::string> pins = KarnWishPins(s, 0);
    REQUIRE(!pins.empty());
    CHECK(pins.front().empty());                 // the decline ("you may") first
    CHECK(W5Has(pins, kFurnace));                // fails without the entry: LookupCached returns null
    CHECK_FALSE(W5Has(pins, "Llanowar Elves"));
}

TEST_CASE("W0-5 Cunning Wish: an instant wish restricted to instants; the end-step tutor shape; its deck deals the side")
{
    const CardDefinition& cw = W5Def(kCunning);
    CHECK(cw.card.IsInstant());
    CHECK(cw.card.m_mana_cost.ManaValue() == 3);
    CHECK(cw.params.tutor_to_hand);
    CHECK(cw.params.wish_from_sideboard);
    CHECK(cw.params.exiles_self_on_resolve);
    CHECK(cw.params.tutor_types == std::vector<std::string>{ "Instant" });
    // The duel's OwnActionOptions offers it at the other side's end step through IsInstantTutor (an anonymous-namespace
    // predicate in OpponentResponses.cpp); these are its conjuncts.
    CHECK(IsLibraryTutor(cw.params));
    CHECK(cw.params.targeting == Targeting::None);
    CHECK_FALSE(cw.card.m_mana_cost.has_x);
    CHECK(cw.params.draw == 0);

    // The tutor list reads the SIDEBOARD and keeps only instants (each card's DEFINITION).
    GameState s = W5Board();
    int n = 200000;
    for (const char* sb : { kExclude, kEvac, "Ponder", "Llanowar Elves", kFurnace })
    { s.players[0].sideboard.push_back(W5Card(sb, n++)); }
    s.players[0].library.push_back(W5Card("Lightning Bolt", 900));   // a library instant: not a wish target
    const std::vector<std::string> c = W5Generic().TutorCandidates(s, 0, cw.params);
    CHECK(c.size() == 2);
    CHECK(W5Has(c, kExclude));
    CHECK(W5Has(c, kEvac));
    CHECK_FALSE(W5Has(c, "Lightning Bolt"));

    Decklist deck;
    deck.mainboard.push_back(W5Card(kCunning, 1));
    deck.mainboard.push_back(W5Card("Island", 2));
    deck.sideboard.push_back(W5Card(kExclude, 61));
    CHECK(GoldFishRunner::DeckWishesFromSideboard(deck));
    GameState d = W5Board();
    GoldFishRunner::DealWishPool(d, deck);
    REQUIRE(d.players[0].sideboard.size() == 1);
    CHECK(d.players[0].sideboard[0].m_name.str() == kExclude);
}

TEST_CASE("W0-5 Exclude: a hard counter of a creature spell that draws; the goldfish rider never takes a noncreature")
{
    const CardDefinition& ex = W5Def(kExclude);
    CHECK(ex.tmpl == CardTemplate::CounterSpell);
    CHECK(ex.card.IsInstant());
    CHECK(ex.params.counters_target_spell_to_graveyard);
    CHECK_FALSE(ex.params.counters_target_spell_to_hand);
    CHECK(ex.params.draw == 1);
    CHECK(ex.params.counter_target_spell_types == std::vector<std::string>{ "Creature" });

    // The ONE type filter both counter legality sites read (the goldfish rider and the duel's CounterLegal).
    CHECK(CounterTargetTypeOk(ex.params, W5Def("Llanowar Elves").card));
    CHECK_FALSE(CounterTargetTypeOk(ex.params, W5Def("Lightning Bolt").card));
    CHECK_FALSE(CounterTargetTypeOk(ex.params, W5Def("Ponder").card));

    GameState s = W5Board();
    CHECK(CounterRiderCanTarget(s, 0, ex, W5Def("Llanowar Elves")));
    CHECK_FALSE(CounterRiderCanTarget(s, 0, ex, W5Def("Lightning Bolt")));
    CHECK_FALSE(CounterRiderCanTarget(s, 0, ex, W5Def("Ponder")));

    // Reduce Cost Instants casts no creature spell: with only noncreature spells in hand no plan casts Exclude.
    for (int i = 0; i < 6; ++i) { W5Put(s, "Island", 10 + i); }
    W5Put(s, "Mountain", 16);
    s.players[0].hand.push_back(W5Card(kExclude, 30));
    s.players[0].hand.push_back(W5Card("Lightning Bolt", 31));
    s.players[0].hand.push_back(W5Card("Ponder", 32));
    s.players[0].lands_played_this_turn = 1;
    bool any = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.card_name == kExclude || a.remand_by == kExclude) { any = true; } }
    }
    CHECK_FALSE(any);
}

namespace
{
// Our Llanowar Elves (41), an opponent-OWNED Llanowar Elves we control (100042, the opponent's number band), two spawns
// (one on each side), and five Islands for {3}{U}{U}.
GameState EvacBoard()
{
    GameState s = W5Board();
    for (int i = 0; i < 5; ++i) { W5Put(s, "Island", 10 + i); }
    W5Put(s, "Llanowar Elves", 41);
    W5Put(s, "Llanowar Elves", 100042, /*controller=*/0, /*owner=*/1);
    W5Spawn(s, 0);
    W5Spawn(s, 1, /*controller=*/0);
    s.players[0].lands_played_this_turn = 1;
    return s;
}
void CheckEvacResult(const GameState& s)
{
    CHECK_FALSE(W5OnBf(s, 41));
    CHECK(W5InZone(s.players[0].hand, 41));             // to its owner's hand
    CHECK_FALSE(W5OnBf(s, 100042));
    CHECK(W5InZone(s.players[1].hand, 100042));         // the stolen creature goes back to its OWNER
    CHECK_FALSE(W5InZone(s.players[0].hand, 100042));
    CHECK_FALSE(W5OnBf(s, GameState::kFirstOppSpawnNumber));       // spawns cease to exist (CR 111.7)
    CHECK_FALSE(W5OnBf(s, GameState::kFirstOppSpawnNumber + 1));
    CHECK_FALSE(W5InZone(s.players[1].hand, GameState::kFirstOppSpawnNumber));
    int islands = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Island") { ++islands; } }
    CHECK(islands == 5);                                 // lands stay
}
}  // namespace

TEST_CASE("W0-5 Evacuation: an instant reaches the mass bounce in the executor AND the rollout (no card-type gate)")
{
    const CardDefinition& ev = W5Def(kEvac);
    CHECK(ev.card.IsInstant());
    CHECK(ev.params.bounce_all_creatures);
    CHECK(ev.params.bounce_all_creatures_except_subtypes.empty());
    CHECK(ev.card.m_mana_cost.ManaValue() == 5);

    // The executor: EffectHandler's custom non-permanent branch.
    GameState ex = EvacBoard();
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W5Card(kEvac, 4343);
    e.controller_index = 0;
    EffectHandler::Resolve(ex, e, ev);
    CheckEvacResult(ex);

    // The rollout: a searched plan casting it from hand, applied by TurnSolver (apply_one's param-keyed chain).
    GameState s = EvacBoard();
    s.players[0].hand.push_back(W5Card(kEvac, 4343));
    bool any = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool casts = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == kEvac) { casts = true; } }
        if (!casts) { continue; }
        any = true;
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
        CheckEvacResult(t);
        break;
    }
    CHECK(any);
}

TEST_CASE("W0-5 Supreme Verdict's E55 check: destroy-all files a stolen creature in its OWNER's graveyard")
{
    // Supreme Verdict's row is P26's (wip/ctl-p26); it runs Wrath of God's resolver (destroy_all_types [Creature]), so
    // the owner routing is pinned on Wrath of God here and holds for Verdict by construction.
    GameState s = W5Board();
    W5Put(s, "Llanowar Elves", 41);
    W5Put(s, "Llanowar Elves", 100042, /*controller=*/0, /*owner=*/1);   // the opponent's number band, not a spawn
    W5Spawn(s, 0);
    ResolveDestroyAll(s, 0, W5Def("Wrath of God"), "DN");
    CHECK_FALSE(W5OnBf(s, 41));
    CHECK_FALSE(W5OnBf(s, 100042));
    CHECK_FALSE(W5OnBf(s, GameState::kFirstOppSpawnNumber));
    CHECK(W5InZone(s.players[0].graveyard, 41));
    CHECK(W5InZone(s.players[1].graveyard, 100042));
    CHECK_FALSE(W5InZone(s.players[0].graveyard, 100042));
    CHECK_FALSE(W5InZone(s.players[1].graveyard, GameState::kFirstOppSpawnNumber));   // a spawn is a token
}

TEST_CASE("W0-5 a Karn deck's side zone is dealt: DeckWishesFromSideboard reads the -2 loyalty wish")
{
    // Before W0-5 the deal was gated on the SPELL wish's param alone (wish_from_sideboard), so a deck whose only wish is
    // Karn, the Great Creator (Confusion, Artifact Destruction) had an EMPTY Player::sideboard in every real game and the
    // -2 could only decline or take an exiled artifact. Fails without the GoldFishRunner change.
    Decklist deck;
    deck.mainboard.push_back(W5Card("Karn, the Great Creator", 1));
    deck.mainboard.push_back(W5Card("Mountain", 2));
    deck.sideboard.push_back(W5Card(kFurnace, 61));
    deck.sideboard.push_back(W5Card("Ancient Den", 62));
    CHECK(GoldFishRunner::DeckWishesFromSideboard(deck));
    GameState s = W5Board();
    GoldFishRunner::DealWishPool(s, deck);
    REQUIRE(s.players[0].sideboard.size() == 2);
    CHECK(s.players[0].sideboard[0].m_number == 200000);   // the wish pool's own number base (DealWishPool)
    const std::vector<std::string> pins = KarnWishPins(s, 0);
    CHECK(W5Has(pins, kFurnace));
    CHECK(W5Has(pins, "Ancient Den"));

    // No wish in the main deck: the side zone stays undealt (every existing wishless deck is byte-identical).
    Decklist plain;
    plain.mainboard.push_back(W5Card("Mountain", 1));
    plain.sideboard.push_back(W5Card(kFurnace, 61));
    CHECK_FALSE(GoldFishRunner::DeckWishesFromSideboard(plain));
    GameState p = W5Board();
    GoldFishRunner::DealWishPool(p, plain);
    CHECK(p.players[0].sideboard.empty());

    // Karn in the SIDEBOARD only is no wish (it could never be activated), and Karn with no sideboard deals nothing.
    Decklist side_karn;
    side_karn.mainboard.push_back(W5Card("Mountain", 1));
    side_karn.sideboard.push_back(W5Card("Karn, the Great Creator", 61));
    CHECK_FALSE(GoldFishRunner::DeckWishesFromSideboard(side_karn));
    Decklist no_side;
    no_side.mainboard.push_back(W5Card("Karn, the Great Creator", 1));
    CHECK_FALSE(GoldFishRunner::DeckWishesFromSideboard(no_side));
}
