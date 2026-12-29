// SHRINES (2026-12-27; docs/design/shrines/upkeep.md section 11 and firstmain.md section 10, part 1): the Hondens, Sanctum of
// All, Paradox Haze, the first-main Sanctums, and the one shared crossing pin (GameState::scripted_shrine_crossing).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
const char* kRage   = "Honden of Infinite Rage";
const char* kReach  = "Honden of Night's Reach";
const char* kWeb    = "Honden of Life's Web";
const char* kFire   = "Honden of Cleansing Fire";
const char* kHaze   = "Paradox Haze";
const char* kAll    = "Sanctum of All";
const char* kFangs  = "Sanctum of Stone Fangs";
const char* kCalm   = "Sanctum of Calm Waters";
const char* kFruit  = "Sanctum of Fruitful Harvest";
const char* kLight  = "Sanctum of Tranquil Light";
const char* kHeight = "Sanctum of Shattered Heights";

void LoadShrineCards()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card ShrineCard(const char* name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void OnBoard(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = ShrineCard(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}
void LibTop(GameState& s, const std::vector<const char*>& names, int first = 60)
{ for (const char* n : names) { s.players[0].library.push_back(ShrineCard(n, first++)); } }
// Turn 5, our second main; the next upkeep and first main are turn 6's.
GameState Board(const std::vector<const char*>& permanents)
{
    LoadShrineCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PostCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int n = 1;
    for (const char* p : permanents) { OnBoard(s, p, n++); }
    return s;
}
std::int64_t Pin(const std::vector<int>& ranks)
{
    std::int64_t pin = 0;
    for (std::size_t i = 0; i < ranks.size(); ++i) { pin |= static_cast<std::int64_t>(ranks[i]) << (kShrinePinBits * i); }
    return pin;
}
int CountOf(const GameState& s, const char* name)
{ return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p) { return p.card.m_name == name; })); }
int Tokens(const GameState& s)
{ return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p) { return p.is_token && p.card.IsCreature(); })); }
bool Holds(const std::vector<Card>& zone, const char* name)
{ return std::any_of(zone.begin(), zone.end(), [&](const Card& c) { return c.m_name == name; }); }
int RankOf(const GameState& s, const char* name, ShrineTutorOption::Zone z)
{
    const std::vector<ShrineTutorOption> m = ShrineTutorMenu(s, 0, false);
    for (std::size_t i = 0; i < m.size(); ++i)
    { if (m[i].zone == z && (m[i].def == nullptr || m[i].def->card.m_name == name)) { return static_cast<int>(i); } }
    FAIL("not on the menu: ", name);
    return -1;
}
int DeclineRank(const GameState& s) { return RankOf(s, "", ShrineTutorOption::Zone::Decline); }
const auto kLib = ShrineTutorOption::Zone::Library;
const auto kGy  = ShrineTutorOption::Zone::Graveyard;
struct ScopedHeadsShr
{
    int saved;
    explicit ScopedHeadsShr(int n) : saved(gamesetup::t_setup.opponent_heads) { gamesetup::t_setup.opponent_heads = n; }
    ~ScopedHeadsShr() { gamesetup::t_setup.opponent_heads = saved; }
};
bool CanPay(GameState s, const std::string& cost)
{ return TapForCostDirect(s, ParseManaCostText(cost), false); }
}

TEST_CASE("Shrines: reviewed cast order and trailing activation order")
{
    GameState s = Board({ "Forest" });
    ShrinesProvider p;
    const std::vector<const char*> order = {
        "Wild Growth", "Utopia Sprawl", kLight, "Sterling Grove", kAll, kFangs, kFruit,
        kRage, kHaze, kHeight, kCalm, kReach, kFire, kWeb, "Sphere of Safety" };
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(order[i]);
        REQUIRE(d != nullptr);
        CHECK(p.CastOrderRank(s, *d) == static_cast<int>(i) + 1);
        CHECK(p.CastOrderTierName(static_cast<int>(i) + 1) != nullptr);
    }
    Action height;
    height.kind = Action::Kind::ActivatePermAbility;
    height.ability_mode = Action::AbilityMode::DiscardDamageCreature;
    Action grove = height;
    grove.ability_mode = Action::AbilityMode::SacTutorTop;
    const CardDefinition* hd = CardDatabase::Instance().Lookup(kHeight);
    const CardDefinition* gd = CardDatabase::Instance().Lookup("Sterling Grove");
    REQUIRE(hd != nullptr);
    REQUIRE(gd != nullptr);
    CHECK(p.ActivationOrderRankForAction(s, *hd, height)
          < p.ActivationOrderRankForAction(s, *gd, grove));
}

TEST_CASE("Shrines: Utopia Sprawl moves first when its colour must fund a later cast")
{
    GameState s = Board({ "Forest", "Forest", "Plains" });
    ShrinesProvider p;
    s.m_provider = &p;
    s.deck_has_land_aura = true;
    auto cast = [&](const char* name, int number, int host)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        s.players[0].hand.push_back(ShrineCard(name, number));
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = name;
        a.def = d;
        a.cost = d->card.m_mana_cost;
        a.is_noncreature = true;
        a.card_mv = a.cost.ManaValue();
        a.enchant_target = host;
        return a;
    };
    Action growth = cast("Wild Growth", 10, 1);   // Forest #1 will pay for Growth, so the Aura is inert this turn.
    Action sprawl = cast("Utopia Sprawl", 11, 2);
    sprawl.chosen_x = 3;                            // Black: the extra mana on Forest #2 funds Stone Fangs.
    Action fangs = cast(kFangs, 12, 0);
    const std::vector<Action> acts = { growth, sprawl, fangs };
    std::vector<int> order = { 0, 1, 2 };
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, acts, order));
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, { 1, 0, 2 }));
    CHECK(TurnSolver::AuraPayableOrder(s, acts, order));
    CHECK(order == (std::vector<int>{ 1, 0, 2 }));

    OnBoard(s, "Swamp", 4);                        // Both orders now pay; preserve Wild Growth first.
    order = { 0, 1, 2 };
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, order));
    CHECK_FALSE(TurnSolver::AuraPayableOrder(s, acts, order));
    CHECK(order == (std::vector<int>{ 0, 1, 2 }));
}

TEST_CASE("Shrines: each Honden reads the live Shrine count at the upkeep")
{
    GameState s = Board({ kRage, kFire, kFangs });
    PerformUpkeepShrines(s);
    CHECK(s.players[1].life == 17);
    CHECK(s.players[0].life == 26);
}

TEST_CASE("Shrines: Sanctum of All puts first, so the Hondens count the new Shrine; a decline leaves the library alone")
{
    GameState s = Board({ kAll, kRage, kFire });
    LibTop(s, { "Forest", kLight, "Island", "Swamp" });
    GameState take = s;
    take.scripted_shrine_crossing = Pin({ 0, RankOf(s, kLight, kLib) });   // ordinal 1 = Infinite Rage's target (the face)
    PerformUpkeepShrines(take);
    CHECK(take.players[1].life == 16);
    CHECK(take.players[0].life == 28);
    CHECK(CountOf(take, kLight) == 1);
    CHECK(take.players[0].library.size() == 3);
    GameState no = s;
    no.scripted_shrine_crossing = Pin({ 0, DeclineRank(s) });
    PerformUpkeepShrines(no);
    CHECK(no.players[1].life == 17);
    CHECK(no.players[0].life == 26);
    CHECK(no.players[0].library == s.players[0].library);
    CHECK(no.search_count == s.search_count);
}

TEST_CASE("Shrines: six Shrines double the triggers; the sixth arriving in this upkeep does not")
{
    GameState six = Board({ kAll, kRage, kWeb, kFire, kFruit, kLight });
    CHECK(ShrineTriggerCopies(six, 0, 2) == 2);
    CHECK(ShrineTriggerCopies(six, 0, 1) == 1);   // "another Shrine": Sanctum of All does not double itself
    PerformUpkeepShrines(six);                    // nothing to find: only the decline
    CHECK(six.players[1].life == 8);
    CHECK(Tokens(six) == 12);
    CHECK(six.players[0].life == 44);
    GameState five = Board({ kAll, kRage, kFruit, kLight, kHeight });
    LibTop(five, { kFangs });
    five.scripted_shrine_crossing = Pin({ 0, RankOf(five, kFangs, kLib) });
    PerformUpkeepShrines(five);
    CHECK(five.players[1].life == 14);   // once, for six
    SUBCASE("...but the additional upkeep of a Paradox Haze doubles")
    {
        GameState h = Board({ kAll, kRage, kFruit, kLight, kHeight, kHaze });
        LibTop(h, { kFangs });
        h.scripted_shrine_crossing = Pin({ 0, RankOf(h, kFangs, kLib) });   // then faces, and only a decline is left
        PerformUpkeepShrines(h);
        CHECK(h.players[1].life == 20 - 6 - 12);
    }
}

TEST_CASE("Shrines: every Paradox Haze adds one upkeep, and Haze survives with no host")
{
    GameState s = Board({ kRage, kWeb, kHaze, kHaze });
    PerformUpkeepShrines(s);
    CHECK(s.players[1].life == 14);
    CHECK(Tokens(s) == 6);
    SweepOrphanedAuras(s);
    CHECK(CountOf(s, kHaze) == 2);
}

TEST_CASE("Shrines: a Honden put in upkeep 1 first triggers in upkeep 2")
{
    for (bool haze : { false, true })
    {
        GameState s = haze ? Board({ kAll, kHaze }) : Board({ kAll });
        LibTop(s, { kRage, "Forest" });
        s.scripted_shrine_crossing = Pin({ RankOf(s, kRage, kLib) });
        PerformUpkeepShrines(s);
        CHECK(CountOf(s, kRage) == 1);
        CHECK(s.players[1].life == (haze ? 18 : 20));
    }
}

TEST_CASE("Shrines: a second copy dies to the legend rule with no keep decision; a graveyard put does not shuffle")
{
    GameState s = Board({ kAll, kRage });
    LibTop(s, { kRage, "Forest" });
    s.scripted_shrine_crossing = Pin({ 0, RankOf(s, kRage, kLib) });
    PerformUpkeepShrines(s);
    CHECK(CountOf(s, kRage) == 1);
    CHECK(Holds(s.players[0].graveyard, kRage));
    CHECK(s.players[1].life == 18);
    GameState two = Board({ kRage, kRage });
    two.battlefield[1].entered_this_turn = true;
    CHECK(LegendCopiesInterchangeable(two, { 0, 1 }));

    GameState g = Board({ kAll });
    LibTop(g, { "Forest", "Island" });
    g.players[0].graveyard.push_back(ShrineCard(kFangs, 40));
    const auto before = g.players[0].library;
    const std::vector<ShrineTutorOption> menu = ShrineTutorMenu(g, 0, false);
    CHECK(menu.size() == 1);   // a free graveyard put of a new name dominates the decline
    CHECK(ShrineTutorMenu(g, 0, true).size() == 2);   // the person is offered both
    PerformUpkeepShrines(g);
    CHECK(CountOf(g, kFangs) == 1);
    CHECK(g.players[0].graveyard.empty());
    CHECK(g.players[0].library == before);
    CHECK(g.search_count == Board({}).search_count);
}

TEST_CASE("Shrines: Night's Reach empties what it can, and one head of two")
{
    GameState s = Board({ kReach, kFruit, kLight });
    s.players[1].hand = { ShrineCard("Forest", 80), ShrineCard("Island", 81) };
    GameState one = s;
    PerformUpkeepShrines(one);
    CHECK(one.players[1].hand.empty());
    ScopedHeadsShr heads(2);
    s.opponent2_hand = { ShrineCard("Forest", 82), ShrineCard("Island", 83) };
    GameState first = s;
    PerformUpkeepShrines(first);
    CHECK(first.players[1].hand.empty());
    CHECK(first.opponent2_hand.size() == 2);
}

TEST_CASE("Shrines: the Infinite Rage target menu, its token fold and the two-copy symmetry fold")
{
    GameState s = Board({ kAll, kRage, kFire, kFruit, kLight, kHeight });   // six: Rage triggers twice, nothing to put
    s.deck_has_first_main_shrines = true;
    CreateTokens(s, 0, 3, 1, 1, { "Spirit" });
    const std::vector<int> menu = ShrineDamageTargets(s, 0);
    REQUIRE(menu.size() == 3);   // their face, one of three identical Spirits, our face
    std::vector<long long> pins;
    TurnSolver::ShrineBoundaryForTest(s, &pins);
    CHECK(pins.size() == 6);     // t(t+1)/2 for t = 3
    CHECK(std::set<long long>(pins.begin(), pins.end()).size() == 6);
    s.scripted_shrine_crossing = Pin({ 1, 0 });   // copy 1 at a Spirit; copy 2's menu starts there: the same Spirit
    PerformUpkeepShrines(s);
    CHECK(s.players[1].life == 20);
    CHECK(Tokens(s) == 2);
}

TEST_CASE("Shrines: one Paradox Haze and nine names give 52 distinct answers")
{
    GameState s = Board({ kAll, kHaze });
    s.deck_has_first_main_shrines = true;
    LibTop(s, { kReach, kWeb, kFire, kFangs, kFruit, kLight, kHeight, kRage, kCalm, "Forest", "Island", "Swamp" });
    // Calm Waters' and Infinite Rage's own ordinals would multiply the count: read the put pairs off the final boards.
    std::vector<long long> pins;
    const std::vector<GameState> out = TurnSolver::ShrineBoundaryForTest(s, &pins);
    CHECK(std::set<long long>(pins.begin(), pins.end()).size() == pins.size());
    std::set<std::vector<int>> pairs;
    for (const GameState& g : out)
    {
        std::vector<int> put;
        for (const Permanent& p : g.battlefield) { if (!p.is_token && p.card.m_number >= 60) { put.push_back(p.card.m_number); } }
        pairs.insert(put);
    }
    CHECK(pairs.size() == 52);
}

TEST_CASE("Shrines: a deck pairing Paradox Haze with another upkeep trigger is refused, naming the card")
{
    LoadShrineCards();
    Decklist d;
    d.mainboard = { ShrineCard(kHaze, 0), ShrineCard("Aether Vial", 0) };
    GameState s;
    try { GoldFishRunner::StampDeckTraits(s, d); FAIL("the deck was accepted"); }
    catch (const std::runtime_error& e) { CHECK(std::string(e.what()).find("Aether Vial") != std::string::npos); }
    d.mainboard = { ShrineCard(kHaze, 0), ShrineCard(kRage, 0) };
    GoldFishRunner::StampDeckTraits(s, d);
    CHECK(static_cast<bool>(s.deck_has_upkeep_shrines));
    CHECK_FALSE(static_cast<bool>(s.deck_has_first_main_shrines));
}

TEST_CASE("Shrines: Stone Fangs drains X once per trigger, and we gain X once in Two-Headed Giant")
{
    GameState a = Board({ kFangs, kFire, kRage });
    PerformFirstMainShrines(a);
    CHECK(a.players[1].life == 17);
    CHECK(a.players[0].life == 23);
    GameState six = Board({ kFangs, kFire, kRage, kWeb, kReach, kAll });
    PerformFirstMainShrines(six);
    CHECK(six.players[1].life == 8);
    CHECK(six.players[0].life == 32);
    GameState five = Board({ kFangs, kFire, kRage, kWeb, kAll });
    PerformFirstMainShrines(five);
    CHECK(five.players[1].life == 15);
    ScopedHeadsShr heads(2);
    GameState h = Board({ kFangs, kFire, kRage });
    h.players[1].life = 30;
    PerformFirstMainShrines(h);
    CHECK(h.players[1].life == 24);
    CHECK(h.players[0].life == 23);
}

TEST_CASE("Shrines: Calm Waters draws, discards the pinned name, or declines")
{
    GameState s = Board({ kCalm, kFire, kRage });
    s.players[0].hand = { ShrineCard("Forest", 50), ShrineCard("Island", 51) };
    LibTop(s, { "Swamp", "Mountain", "Plains", "Forest", "Forest" });
    // The menu order is the provider's shed order on the post-draw hand; find Mountain's rank on it.
    GameState drawn = s;
    DrawCardsLogged(drawn, 0, 3);
    const std::vector<InternedName> order = ShrineLootDiscardOrder(drawn, 0);
    REQUIRE(order.size() == 5);
    const int rank = static_cast<int>(std::find(order.begin(), order.end(), InternedName("Mountain")) - order.begin());
    GameState take = s;
    take.scripted_shrine_crossing = Pin({ rank });
    PerformFirstMainShrines(take);
    CHECK(take.players[0].hand.size() == 4);
    CHECK(Holds(take.players[0].graveyard, "Mountain"));
    CHECK(take.players[0].cards_drawn_this_turn == s.players[0].cards_drawn_this_turn + 3);
    CHECK(take.scripted_shrine_crossing == -1);
    GameState no = s;
    no.scripted_shrine_crossing = Pin({ 5 });
    PerformFirstMainShrines(no);
    CHECK(no.players[0].hand == s.players[0].hand);
    CHECK(no.players[0].library == s.players[0].library);
    CHECK(no.players[0].graveyard.empty());
}

TEST_CASE("Shrines: Calm Waters and the empty library")
{
    GameState s = Board({ kCalm });
    PerformFirstMainShrines(s);
    CHECK_FALSE(s.player_lost_on_draw);
    GameState t = Board({ kCalm, kFire, kRage });
    LibTop(t, { "Forest", "Forest" });
    t.scripted_shrine_crossing = Pin({ 1 });   // rank 0 declines when the library cannot feed the draw
    PerformFirstMainShrines(t);
    CHECK(t.player_lost_on_draw);
    GameState k = Board({ kFangs, kCalm });    // Stone Fangs first: the opponent is dead before the draw
    k.players[1].life = 2;
    k.scripted_shrine_crossing = Pin({ 1 });
    PerformFirstMainShrines(k);
    CHECK(OpponentHasLost(k));
    CHECK_FALSE(k.player_lost_on_draw);
}

TEST_CASE("Shrines: a doubled Calm Waters loots twice")
{
    GameState s = Board({ kCalm, kFire, kRage, kWeb, kReach, kAll });
    s.players[0].hand = { ShrineCard("Forest", 50) };
    for (int i = 0; i < 14; ++i) { s.players[0].library.push_back(ShrineCard(i % 2 ? "Island" : "Swamp", 60 + i)); }
    PerformFirstMainShrines(s);
    CHECK(s.players[0].hand.size() == 1 + 12 - 2);
    CHECK(s.players[0].graveyard.size() == 2);
    CHECK(s.players[0].library.size() == 2);
}

TEST_CASE("Shrines: Fruitful Harvest makes X mana of ONE color, gone with the main phase")
{
    GameState s = Board({ kFruit, kFire, kRage });
    PerformFirstMainShrines(s);
    REQUIRE(s.battlefield.size() == 4);
    CHECK(CanPay(s, "{W}{W}{W}"));
    CHECK(CanPay(s, "{2}{G}"));
    CHECK_FALSE(CanPay(s, "{W}{U}"));
    CHECK_FALSE(CanPay(s, "{W}{U}{B}"));
    CHECK_FALSE(CanPay(s, "{4}"));
    CHECK(ShrineCount(s, 0) == 3);
    CHECK_FALSE(s.battlefield.back().card.IsLand());
    CHECK_FALSE(s.battlefield.back().card.HasType(CardType::Enchantment));
    CHECK_FALSE(s.battlefield.back().card.HasType(CardType::Artifact));
    GameState spend = s;
    REQUIRE(TapForCostDirect(spend, ParseManaCostText("{R}"), false));
    CHECK(spend.floating_mana.red == 2);
    CHECK(spend.floating_mana.Total() == 2);
    for (GameState* g : { &s, &spend })
    {
        CrossManaBoundary(*g, 0);
        CHECK(g->battlefield.size() == 3);
        CHECK(g->floating_mana.Total() == 0);
    }
    GameState six = Board({ kFruit, kFire, kRage, kWeb, kReach, kAll });
    PerformFirstMainShrines(six);
    CHECK(six.battlefield.size() == 8);
    REQUIRE(TapForCostDirect(six, ParseManaCostText("{5}{W}"), false));
    CHECK(TapForCostDirect(six, ParseManaCostText("{5}{U}"), false));
    GameState two = Board({ kFruit, kFire, kRage, kWeb, kReach, kAll });
    PerformFirstMainShrines(two);
    CHECK(CanPay(two, "{W}{U}"));
    CHECK_FALSE(CanPay(two, "{W}{U}{B}"));
}

TEST_CASE("Shrines: a main phase that has already begun does not trigger again")
{
    GameState s = Board({ kFangs, kFruit });
    PerformFirstMainShrines(s);
    s.StampMain1Hand();
    PerformFirstMainShrines(s);
    CHECK(s.players[1].life == 18);
    CHECK(s.battlefield.size() == 3);
}

TEST_CASE("Shrines: the executor and the rollout cross the upkeep and the first main identically")
{
    GameState s = Board({ kAll, kRage, kWeb, kFangs, kCalm, kFruit, kHaze });
    s.players[1].life = 60;   // alive throughout: a kill in the upkeep ends the game there in both worlds
    s.players[0].hand = { ShrineCard("Forest", 50) };
    LibTop(s, { "Swamp", kFire, "Mountain", "Plains", "Forest", "Island", kLight, "Island", "Forest", "Plains", "Swamp",
                 "Mountain", "Forest", "Forest", "Island", "Swamp", "Plains", "Mountain", "Forest", "Island", "Forest",
                 "Swamp", "Plains", "Forest", "Island", "Mountain" });
    // Upkeep 1: Rage at the face, the second menu entry; upkeep 2: likewise; then the third discard of the first loot.
    for (const std::int64_t pin : { Pin({ 0, 0 }), Pin({ 0, 1, 0, 0, 0, 2 }), Pin({ 0, 2, 0, 0, 1, 1, 1 }) })
    {
        GameState rollout = s, executor = s;
        rollout.scripted_shrine_crossing = executor.scripted_shrine_crossing = pin;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(rollout));
        // The executor begins at our upkeep: give it the turn counter and the untap step's hand-off the rollout made.
        AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
        GameEngine engine(ai);
        REQUIRE(engine.AdvanceToFirstMainForTest(executor));
        CHECK(executor.players[0].life == rollout.players[0].life);
        CHECK(executor.players[1].life == rollout.players[1].life);
        CHECK(executor.players[0].hand == rollout.players[0].hand);
        CHECK(executor.players[0].library == rollout.players[0].library);
        CHECK(executor.players[0].graveyard == rollout.players[0].graveyard);
        REQUIRE(executor.battlefield.size() == rollout.battlefield.size());
        for (std::size_t i = 0; i < executor.battlefield.size(); ++i)
        { CHECK(executor.battlefield[i].card.m_name == rollout.battlefield[i].card.m_name); }
        CHECK(executor.m1start_hand_mask[0] == rollout.m1start_hand_mask[0]);
        CHECK(executor.scripted_shrine_crossing == -1);
        CHECK(rollout.scripted_shrine_crossing == -1);
    }
}

TEST_CASE("Shrines: the crossing digit covers Calm Waters, also when Sanctum of All fetches it")
{
    GameState s = Board({ kCalm });
    s.players[0].hand = { ShrineCard("Forest", 50), ShrineCard("Forest", 51), ShrineCard("Island", 52) };
    LibTop(s, { "Forest", "Swamp", "Mountain", "Plains", "Plains" });   // the draw step, then the loot's Swamp
    std::vector<long long> pins;
    TurnSolver::ShrineBoundaryForTest(s, &pins);
    CHECK(pins.size() == 4);   // Forest, Island, Swamp, decline
    CHECK(std::set<long long>(pins.begin(), pins.end()).size() == 4);

    GameState a = Board({ kAll });
    a.players[0].hand = { ShrineCard("Forest", 50) };
    LibTop(a, { kCalm, "Island", "Swamp", "Mountain", "Plains", "Forest" });
    const std::vector<GameState> out = TurnSolver::ShrineBoundaryForTest(a, &pins);
    int with_calm = 0, without = 0, declined = 0;
    for (const GameState& g : out)
    {
        if (CountOf(g, kCalm) == 0) { ++without; continue; }
        ++with_calm;
        if (g.players[0].graveyard.empty()) { ++declined; }
    }
    CHECK(without == 1);      // Sanctum of All declines: nothing else to ask
    CHECK(with_calm >= 3);    // each discard, and
    CHECK(declined == 1);     // ...Calm Waters' own decline

    GameState other = Board({ "Forest" });
    TurnSolver::ShrineBoundaryForTest(other, &pins);
    CHECK(pins.back() == -2);
}

TEST_CASE("Shrines: Life's Web's Spirits are summoning sick the turn they are made")
{
    GameState s = Board({ kWeb });
    LibTop(s, { "Forest", "Forest", "Forest" });
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    REQUIRE(Tokens(s) == 1);
    CHECK(s.battlefield.back().entered_this_turn);
}

TEST_CASE("An upkeep kill with an empty library is a win in the rollout, as in the executor")
{
    GameState s = Board({ kRage });
    s.players[0].library = {};
    s.players[1].life = 1;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.players[1].life <= 0);
    CHECK_FALSE(s.player_lost_on_draw);
}
