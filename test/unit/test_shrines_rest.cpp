// SHRINES, part 2 (2026-12-27; docs/design/shrines/rest.md section 10): Serra's Sanctum, the vivid lands, Shattered Heights'
// ability, the duplicate-legend prune, Sterling Grove's windows, ShrinesProvider and its plan folds.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/LinePayProbe.h"
#include "ai/SearchBudget.h"
#include "ai/TranspositionTable.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>
bool FilterWalkPaysForTest(const GameState& state, const std::vector<Action>& cands, const std::vector<int>& sel);   // TurnSolver.cpp

namespace
{
const std::vector<const char*> kSrOrder = {
    "Wild Growth", "Utopia Sprawl", "Sanctum of Tranquil Light", "Sterling Grove", "Sanctum of All", "Sanctum of Stone Fangs",
    "Sanctum of Fruitful Harvest", "Honden of Infinite Rage", "Paradox Haze", "Sanctum of Shattered Heights",
    "Sanctum of Calm Waters", "Honden of Night's Reach", "Honden of Cleansing Fire", "Honden of Life's Web",
    "Sphere of Safety" };

Card SrCard(const std::string& name, int number)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
const Decklist& SrDeck()
{
    static const Decklist d = [] {
        Decklist k;
        int n = 900;
        for (const char* nm : kSrOrder) { k.mainboard.push_back(SrCard(nm, n++)); }
        for (const char* nm : { "Forest", "Plains", "Serra's Sanctum", "Vivid Meadow" }) { k.mainboard.push_back(SrCard(nm, n++)); }
        return k;
    }();
    return d;
}
void SrPut(GameState& s, const std::string& name, int number, int attached_to = 0, int controller = 0)
{
    Permanent p;
    p.card = SrCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.aura_attached_to = attached_to;
    s.battlefield.push_back(p);
}
// Our main phase 1 of turn 5, the land drop spent.
GameState SrBoard(const std::vector<const char*>& permanents, const std::vector<const char*>& hand = {},
                  const std::vector<const char*>& library = {})
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.step  = Step::MainPhase;
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    int n = 1;
    for (const char* p : permanents) { SrPut(s, p, n++); }
    n = 50;
    for (const char* h : hand) { s.players[0].hand.push_back(SrCard(h, n++)); }
    n = 100;
    for (const char* l : library) { s.players[0].library.push_back(SrCard(l, n++)); }
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(SrCard("Forest", 200 + k)); }
    for (int k = 0; k < 12; ++k) { s.players[1].library.push_back(SrCard("Plains", 300 + k)); }
    s.m_provider = &DetectDecisionProvider(SrDeck());
    GoldFishRunner::StampDeckTraits(s, SrDeck());
    return s;
}
bool SrPay(GameState s, const std::string& cost) { return TapForCostDirect(s, ParseManaCostText(cost), false); }
bool SrHas(const std::vector<Card>& z, const std::string& n)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_name == n; }); }
int SrCount(const GameState& s, const std::string& n)
{ return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p) { return p.card.m_name == n; })); }
std::set<std::string> SrCasts(const TurnSolver::Plan& p)
{
    std::set<std::string> out;
    for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { out.insert(a.card_name.str()); } }
    return out;
}
bool SrAnyCast(const std::vector<TurnSolver::Plan>& ps, const std::string& n)
{ return std::any_of(ps.begin(), ps.end(), [&](const TurnSolver::Plan& p) { return SrCasts(p).count(n) != 0; }); }
// The menu a search root scores: the enumeration, plus the pass every searched host appends when the enumeration has no
// empty plan (IdlePassMissing -> AppendIdlePassAxes). The enumeration itself holds the pass only while the land drop is
// open. HoldPassAppendedForTest is the hosts' own test, IdlePassWithAxes what they append.
std::vector<TurnSolver::Plan> SrRootMenu(const GameState& s, bool pre)
{
    std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, pre);
    if (plans.empty() || TurnSolver::HoldPassAppendedForTest(s, plans))
    { for (TurnSolver::Plan& p : TurnSolver::IdlePassWithAxes(s)) { plans.push_back(std::move(p)); } }
    return plans;
}
const Action* SrHeights(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::DiscardDamageCreature) { return &a; } }
    return nullptr;
}
}

TEST_CASE("Serra's Sanctum makes one white per enchantment we control, counted live")
{
    GameState s = SrBoard({ "Serra's Sanctum", "Sterling Grove", "Honden of Infinite Rage" });
    CHECK(SrPay(s, "{W}{W}"));
    CHECK_FALSE(SrPay(s, "{W}{W}{W}"));
    CHECK_FALSE(SrPay(s, "{G}"));
    SrPut(s, "Wild Growth", 20, 1);                            // an Aura on it counts and adds its own {G}
    CHECK(SrPay(s, "{G}{W}{W}{W}"));
    CHECK_FALSE(SrPay(s, "{G}{W}{W}{W}{W}"));
    GameState none = SrBoard({ "Serra's Sanctum" });
    SrPut(none, "Honden of Infinite Rage", 20, 0, 1);          // theirs does not count
    CHECK_FALSE(SrPay(none, "{1}"));
}

TEST_CASE("Serra's Sanctum: the payment memo follows the count both ways")
{
    GameState three = SrBoard({ "Serra's Sanctum", "Sterling Grove", "Honden of Infinite Rage", "Paradox Haze" });
    GameState five = three;
    SrPut(five, "Sanctum of Stone Fangs", 20);
    SrPut(five, "Sphere of Safety", 21);
    GameState two = three;
    two.battlefield.pop_back();
    for (int round = 0; round < 2; ++round)
    {
        CHECK_FALSE(SrPay(three, "{4}{W}"));
        CHECK(SrPay(five, "{4}{W}"));
        CHECK_FALSE(SrPay(two, "{4}{W}"));
    }
}

TEST_CASE("Serra's Sanctum grows inside a plan: the first enchantment helps pay for the second")
{
    // Plains pays Tranquil Light {W}; the Sanctum then counts it and makes 4 for Cleansing Fire {3}{W}.
    for (const bool enough : { true, false })
    {
        std::vector<const char*> board = { "Serra's Sanctum", "Plains", "Honden of Infinite Rage", "Sanctum of Stone Fangs" };
        if (enough) { board.push_back("Paradox Haze"); }
        GameState s = SrBoard(board, { "Sanctum of Tranquil Light", "Honden of Cleansing Fire" });
        const std::set<std::string> both = { "Sanctum of Tranquil Light", "Honden of Cleansing Fire" };
        const TurnSolver::Plan* plan = nullptr;
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        for (const TurnSolver::Plan& p : plans) { if (SrCasts(p) == both) { plan = &p; break; } }
        if (!enough)
        {
            if (plan != nullptr)
            {
                TurnSolver::ApplyPlan(s, *plan, true);
                CHECK(SrCount(s, "Sanctum of Tranquil Light") + SrCount(s, "Honden of Cleansing Fire") < 2);
            }
            continue;
        }
        REQUIRE(plan != nullptr);
        TurnSolver::ApplyPlan(s, *plan, true);
        CHECK(SrCount(s, "Sanctum of Tranquil Light") == 1);
        CHECK(SrCount(s, "Honden of Cleansing Fire") == 1);
    }
}

TEST_CASE("a depleted counter land makes its own colour only")
{
    GameState m = SrBoard({ "Vivid Meadow" });
    m.battlefield[0].charge_counters = 1;
    CHECK(SrPay(m, "{R}"));
    REQUIRE(TapForCostDirect(m, ParseManaCostText("{W}"), false));
    CHECK(m.battlefield[0].charge_counters == 1);       // white is free
    m.battlefield[0].tapped = false;
    m.battlefield[0].charge_counters = 0;
    CHECK(SrPay(m, "{W}"));
    CHECK_FALSE(SrPay(m, "{U}"));
    CHECK_FALSE(SrPay(m, "{R}"));
    for (const int counters : { 0, 1 })   // the two other counter lands of the pool are what they were
    {
        GameState c = SrBoard({ "Vivid Creek" });
        c.battlefield[0].charge_counters = counters;
        CHECK(SrPay(c, "{U}"));
        CHECK(SrPay(c, "{W}") == (counters > 0));
        CHECK(SrPay(c, "{G}") == (counters > 0));
        CHECK_FALSE(SrPay(c, "{C}"));
        GameState t = SrBoard({ "Tendo Ice Bridge" });
        t.battlefield[0].charge_counters = counters;
        CHECK(SrPay(t, "{C}"));
        CHECK(SrPay(t, "{U}") == (counters > 0));
        CHECK(SrPay(t, "{W}") == (counters > 0));
    }
}

TEST_CASE("Shattered Heights: a Shrine goes to the graveyard, a creature takes X")
{
    GameState s = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Sanctum of Stone Fangs", "Plains" },
                          { "Honden of Life's Web", "Forest" });
    SrPut(s, "Goblin Guide", 30, 0, 1);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* plan = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        const Action* a = SrHeights(p);
        if (a == nullptr) { continue; }
        CHECK(a->discard_name == "Honden of Life's Web");   // a land has no payoff here
        plan = &p;
    }
    REQUIRE(plan != nullptr);
    TurnSolver::ApplyPlan(s, *plan, true);
    CHECK(SrHas(s.players[0].graveyard, "Honden of Life's Web"));
    CHECK(SrHas(s.players[0].hand, "Forest"));
    CHECK(SrCount(s, "Goblin Guide") == 0);
    CHECK_FALSE(SrPay(s, "{1}"));
    CHECK(SrCount(s, "Sanctum of Shattered Heights") == 1);
}

TEST_CASE("Shattered Heights is not offered without a target, without Sanctum of All, or for a Shrine already ours")
{
    auto offered = [](GameState s) {
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { if (SrHeights(p) != nullptr) { return true; } }
        return false; };
    GameState no_target = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Plains" }, { "Honden of Life's Web" });
    CHECK_FALSE(offered(no_target));
    GameState no_all = SrBoard({ "Sanctum of Shattered Heights", "Plains" }, { "Honden of Life's Web" });
    SrPut(no_all, "Goblin Guide", 30, 0, 1);
    CHECK_FALSE(offered(no_all));
    GameState dup = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Honden of Life's Web", "Plains" }, { "Honden of Life's Web" });
    SrPut(dup, "Goblin Guide", 30, 0, 1);
    CHECK_FALSE(offered(dup));
    // The rule itself allows a land, and the liveness is per name.
    const std::string forest = "Forest", haze = "Paradox Haze";
    GameState r = SrBoard({ "Sanctum of Shattered Heights" }, { "Forest", "Paradox Haze" });
    SrPut(r, "Goblin Guide", 30, 0, 1);
    CHECK(PermAbilitySourceLive(r, 0, 1, PermAbilityMode::DiscardDamageCreature, &forest));
    CHECK_FALSE(PermAbilitySourceLive(r, 0, 1, PermAbilityMode::DiscardDamageCreature, &haze));
}

TEST_CASE("Shrines: no duplicate legendary enchantment is cast; the idle pass and the other casts stay")
{
    GameState s = SrBoard({ "Honden of Infinite Rage", "Mountain", "Mountain", "Mountain", "Plains" },
                          { "Honden of Infinite Rage", "Sanctum of Tranquil Light", "Sanctum of Tranquil Light" });
    CreateTokens(s, 0, 2, 1, 1, { "Spirit" });
    const std::vector<TurnSolver::Plan> plans = SrRootMenu(s, true);
    CHECK_FALSE(SrAnyCast(plans, "Honden of Infinite Rage"));
    CHECK(SrAnyCast(plans, "Sanctum of Tranquil Light"));
    bool idle = false;
    for (const TurnSolver::Plan& p : plans)
    {
        idle = idle || (p.actions.empty() && p.land_to_play.empty());
        CHECK(p.actions.size() <= 1);   // the second Tranquil Light in hand is not cast beside the first
    }
    CHECK(idle);
}

TEST_CASE("Shrines: the cast-dominance fold drops the subsets, never the idle pass")
{
    GameState s = SrBoard({ "Mountain", "Mountain", "Mountain", "Plains", "Swamp", "Swamp", "Swamp" },
                          { "Honden of Infinite Rage", "Sanctum of Tranquil Light", "Sanctum of Stone Fangs" });
    std::set<std::set<std::string>> seen;
    for (const TurnSolver::Plan& p : SrRootMenu(s, true)) { seen.insert(SrCasts(p)); }
    CHECK(seen.count({ "Honden of Infinite Rage", "Sanctum of Tranquil Light", "Sanctum of Stone Fangs" }) == 1);
    CHECK(seen.count({}) == 1);
    CHECK(seen.size() == 2);
}

TEST_CASE("Shrines: a dominating plan the payer cannot make drops nothing")
{
    // One Forest: Utopia Sprawl's red cannot pay for both; whatever the gates admit, each single cast stays.
    GameState s = SrBoard({ "Forest", "Plains", "Swamp" }, { "Utopia Sprawl", "Wild Growth", "Sanctum of Stone Fangs" });
    std::set<std::set<std::string>> seen;
    std::set<std::set<std::string>> made;
    for (const TurnSolver::Plan& p : SrRootMenu(s, true))
    {
        seen.insert(SrCasts(p));
        GameState after = s;
        TurnSolver::ApplyPlan(after, p, true);
        std::set<std::string> in_play;
        for (const char* n : { "Utopia Sprawl", "Wild Growth", "Sanctum of Stone Fangs" }) { if (SrCount(after, n) > 0) { in_play.insert(n); } }
        made.insert(in_play);
    }
    CHECK(seen.count({}) == 1);
    // Every maximal set the mana really makes is reached: {Sprawl or Growth on the Forest} plus Stone Fangs.
    CHECK(made.count({ "Utopia Sprawl", "Sanctum of Stone Fangs" }) == 1);
    CHECK(made.count({ "Wild Growth", "Sanctum of Stone Fangs" }) == 1);
}

TEST_CASE("Shrines: the idle pass is offered in both mains, with the land drop open or spent, and in a mid-phase re-solve")
{
    for (const bool pre : { true, false })
    {
        for (const int lands : { 0, 1 })
        {
            GameState s = SrBoard({ "Mountain", "Mountain", "Mountain", "Plains", "Sterling Grove", "Sanctum of Shattered Heights", "Sanctum of All" },
                                  { "Honden of Infinite Rage", "Sanctum of Tranquil Light", "Forest" });
            SrPut(s, "Goblin Guide", 30, 0, 1);
            if (!pre) { s.phase = Phase::PostCombatMain; }
            s.players[0].lands_played_this_turn = lands;
            s.floating_mana.red = 2;   // Fruitful Harvest's mana, part way through the phase
            bool idle = false, cast = false;
            for (const TurnSolver::Plan& p : SrRootMenu(s, pre))
            { idle = idle || (p.actions.empty() && p.land_to_play.empty()); cast = cast || !p.actions.empty(); }
            CHECK(idle);
            CHECK(cast);
            // With the drop open no fold may have removed the enumeration's own pass.
            if (pre && lands == 0) { CHECK_FALSE(TurnSolver::HoldPassAppendedForTest(s, TurnSolver::EnumerateMainPlans(s, pre))); }
        }
    }
}

TEST_CASE("Shrines: Sterling Grove looks for anything but a legend we have; it sits on top for this turn's draw")
{
    GameState s = SrBoard({ "Sterling Grove", "Forest", "Honden of Infinite Rage" }, { "Sanctum of All" },
                          { "Honden of Infinite Rage", "Sanctum of All", "Sanctum of Stone Fangs", "Sterling Grove", "Utopia Sprawl" });
    const CardDefinition* g = CardDatabase::Instance().Lookup("Sterling Grove");
    REQUIRE(g != nullptr);
    REQUIRE(g->activated_tutor != nullptr);
    std::vector<std::string> c = ResolveProvider(s).TutorCandidates(s, 0, *g->activated_tutor);
    std::sort(c.begin(), c.end());
    CHECK(c == std::vector<std::string>{ "Sanctum of Stone Fangs", "Sterling Grove", "Utopia Sprawl" });
    int leads = 0, trailing = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { for (const Action& a : p.actions) { if (a.ability_mode == Action::AbilityMode::SacTutorTop) { ++(TurnSolver::IsSacTutorTopLead(a) ? leads : trailing); } } }
    CHECK(leads == 0);
    CHECK(trailing > 0);
}

TEST_CASE("Shrines: the Grove window sees the library after Sanctum of All and both upkeeps")
{
    // Sanctum of All (two upkeeps, Paradox Haze) empties the library of its only two Shrines first; the window then offers
    // the names that are left, never the Shrines already put.
    GameState s = SrBoard({ "Sterling Grove", "Forest", "Sanctum of All", "Paradox Haze" }, {},
                          { "Sanctum of Stone Fangs", "Honden of Infinite Rage", "Utopia Sprawl" });
    PerformUpkeepShrines(s);
    CHECK(SrCount(s, "Sanctum of Stone Fangs") == 1);
    CHECK(SrCount(s, "Honden of Infinite Rage") == 1);
    s.phase = Phase::Beginning;
    s.step  = Step::Upkeep;
    std::set<std::string> names;
    const auto options = GameEngine::UpkeepTutorOptions(s);
    REQUIRE_FALSE(options.empty());
    CHECK(options.front().first == -1);   // entry 0 is "hold", with no name
    for (const auto& o : options) { if (o.first != -1) { names.insert(o.second); } }
    CHECK(names == std::set<std::string>{ "Utopia Sprawl" });
}

TEST_CASE("Shrines: the trigger prunes")
{
    GameState s = SrBoard({ "Sanctum of All", "Honden of Infinite Rage", "Honden of Life's Web" }, {},
                          { "Honden of Infinite Rage", "Sanctum of Stone Fangs" });
    CreateTokens(s, 0, 2, 1, 1, { "Spirit" });
    CHECK(ShrineDamageTargets(s, 0) == std::vector<int>{ 0 });
    std::vector<ShrineTutorOption> menu = ShrineTutorMenu(s, 0, false);
    REQUIRE(menu.size() == 1);                              // no decline, no duplicate
    CHECK(menu[0].def->card.m_name == "Sanctum of Stone Fangs");
    CHECK(ShrineTutorMenu(s, 0, true).size() == 3);         // the person sees everything
    // A Grove used in a main phase left an enchantment on top: declining saves it from the shuffle.
    s.players[0].graveyard.push_back(SrCard("Sterling Grove", 40));
    CHECK(ShrineTutorMenu(s, 0, false).size() == 2);
    // The discard: only the dead copy, and what Sanctum of All can bring back.
    const std::vector<Card> hand = { SrCard("Honden of Infinite Rage", 60), SrCard("Forest", 61), SrCard("Paradox Haze", 62),
                                     SrCard("Honden of Night's Reach", 63) };
    std::vector<const Card*> cards;
    std::vector<InternedName> names;
    for (const Card& c : hand) { cards.push_back(&c); names.push_back(c.m_name); }
    std::vector<InternedName> kept = names;
    ResolveProvider(s).ShrineLootRestrict(s, 0, cards, kept);
    REQUIRE(kept.size() == 2);
    CHECK(kept[0] == "Honden of Infinite Rage");
    CHECK(kept[1] == "Honden of Night's Reach");
    cards.erase(cards.begin());
    names.erase(names.begin());
    kept = names;
    ResolveProvider(s).ShrineLootRestrict(s, 0, cards, kept);
    CHECK(kept == names);
}

TEST_CASE("Shrines: one full cast order, and routing that captures no other deck")
{
    GameState s = SrBoard({});
    CHECK(std::string(ResolveProvider(s).Name()) == "Shrines");
    int last = 0;
    for (const char* nm : kSrOrder)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
        REQUIRE(d != nullptr);
        const int r = ResolveProvider(s).CastOrderRank(s, *d);
        CHECK(r > last);
        last = r;
    }
    Decklist other;
    int n = 1;
    for (const char* nm : { "Sterling Grove", "Serra's Sanctum", "Paradox Haze", "Utopia Sprawl", "Wild Growth", "Windswept Heath" })
    { other.mainboard.push_back(SrCard(nm, n++)); }
    CHECK(std::string(DetectDecisionProvider(other).Name()) != "Shrines");
}

TEST_CASE("Shrines: Shattered Heights is offered after combat only when an attacker was worth keeping until then")
{
    GameState s = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Plains" }, { "Honden of Life's Web", "Utopia Sprawl" });
    CreateTokens(s, 0, 1, 1, 1, { "Spirit" });
    s.phase = Phase::PostCombatMain;
    CHECK_FALSE(ResolveProvider(s).RestrictedSecondMainLive(s));   // nothing attacked: main 1 was as good
    s.battlefield.back().tapped = true;
    CHECK(ResolveProvider(s).RestrictedSecondMainLive(s));
    bool heights = false, other = false;
    for (const TurnSolver::Plan& p : SrRootMenu(s, false))
    { if (SrHeights(p) != nullptr) { heights = true; } else if (!p.actions.empty()) { other = true; } }
    CHECK(heights);
    CHECK_FALSE(other);
    GameState dry = s;
    for (Permanent& p : dry.battlefield) { p.tapped = true; }
    CHECK_FALSE(ResolveProvider(dry).RestrictedSecondMainLive(dry));
    s.players[0].hand.erase(s.players[0].hand.begin());
    CHECK_FALSE(ResolveProvider(s).RestrictedSecondMainLive(s));   // no Shrine to discard
}

TEST_CASE("Shrines: the dominance fold reaches plans with Grove's sacrifice, and Shattered Heights without a target")
{
    GameState s = SrBoard({ "Sterling Grove", "Mountain", "Mountain", "Mountain", "Mountain", "Plains" },
                          { "Sanctum of Shattered Heights", "Sanctum of Tranquil Light" }, { "Sanctum of Stone Fangs", "Paradox Haze" });
    const CardDefinition* h = CardDatabase::Instance().Lookup("Sanctum of Shattered Heights");
    REQUIRE(h != nullptr);
    const int opens = DecisionProvider::kCastDomOpensBp;
    CHECK((ResolveProvider(s).CastDominanceClass(s, *h) & opens) == 0);
    std::set<std::set<std::string>> with_act, without;
    for (const TurnSolver::Plan& p : SrRootMenu(s, true))
    {
        const bool act = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a) { return a.ability_mode == Action::AbilityMode::SacTutorTop; });
        (act ? with_act : without).insert(SrCasts(p));
    }
    const std::set<std::string> both = { "Sanctum of Shattered Heights", "Sanctum of Tranquil Light" };
    CHECK(with_act == std::set<std::set<std::string>>{ both });                        // five mana: 3 + 1 + the Grove's 1
    CHECK(without == std::set<std::set<std::string>>{ both, std::set<std::string>{} });
    // With a target, and a Shrine Sanctum of All would bring back, the mana left over has a use: the smaller plan stays.
    GameState t = SrBoard({ "Sanctum of All", "Mountain", "Mountain", "Mountain", "Mountain" },
                          { "Sanctum of Shattered Heights", "Honden of Life's Web" });
    CreateTokens(t, 0, 1, 1, 1, { "Spirit" });
    CHECK(ResolveProvider(t).PostEntryActivationLive(t, *h));
    CHECK_FALSE(ResolveProvider(s).PostEntryActivationLive(s, *h));
    // Every breakpoint variant names a base plan of the same actions (the fold may not leave their indices behind).
    GameState u = SrBoard({ "Sanctum of All", "Mountain", "Mountain", "Forest", "Plains", "Plains" }, { "Sterling Grove", "Honden of Infinite Rage", "Sanctum of Tranquil Light" },
                          { "Sanctum of Stone Fangs" });
    const std::vector<TurnSolver::Plan> menu = TurnSolver::EnumerateMainPlans(u, true);
    int variants = 0;
    for (const TurnSolver::Plan& p : menu)
    {
        if (p.bp_base < 0) { continue; }
        ++variants;
        REQUIRE(p.bp_base < static_cast<int>(menu.size()));
        CHECK(menu[static_cast<std::size_t>(p.bp_base)].bp_choice == -1);
        CHECK(menu[static_cast<std::size_t>(p.bp_base)].actions == p.actions);
    }
    CHECK(variants > 0);
    CHECK((ResolveProvider(t).CastDominanceClass(t, *h) & opens) != 0);
}

// ---- integrator 5 (2026-12-27): the code review's findings and the edge bound -----------------------------------------

TEST_CASE("Shrines pin: eleven choices fit, through the wide form")
{
    int sizes[kShrineMaxOrdinals], ranks[kShrineMaxOrdinals];
    std::fill(sizes, sizes + kShrineMaxOrdinals, 1); std::fill(ranks, ranks + kShrineMaxOrdinals, 0);
    for (int j = 0; j < 11; ++j) { sizes[j] = 2 + j; ranks[j] = (j * 3 + 1) % sizes[j]; }
    GameState s;
    s.scripted_shrine_crossing = PackShrinePin(ranks, sizes);
    CHECK((s.scripted_shrine_crossing & kShrineWideTag) != 0);
    for (int j = 0; j < 11; ++j) { CHECK(TakeShrineRank(s, sizes[j]) == ranks[j]); }
    CHECK(TakeShrineRank(s, 5) == 0);   // a choice the crossing had not met yet
    sizes[10] = 1; ranks[10] = 0;
    CHECK((PackShrinePin(ranks, sizes) & kShrineWideTag) == 0);   // ten choices keep the fixed form
}

TEST_CASE("Shattered Heights: a sick Spirit is hit before one that can attack, distinct bodies are distinct options")
{
    GameState s = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Mountain" }, { "Honden of Infinite Rage" });
    CreateTokens(s, 0, 2, 1, 1, { "Spirit" }, {});
    std::vector<int> spirits;
    for (Permanent& p : s.battlefield)
    { if (p.card.IsCreature()) { p.entered_this_turn = !spirits.empty(); spirits.push_back(p.card.m_number); } }
    REQUIRE(spirits.size() == 2);
    REQUIRE(DiscardDamageTargetClasses(s, 0) == std::vector<int>{ spirits[1] });
    GameState r = s;
    ResolveDiscardDamage(r, 0, *CardDatabase::Instance().Lookup("Sanctum of Shattered Heights"), "Honden of Infinite Rage");
    int left = 0;
    for (const Permanent& p : r.battlefield) { if (p.card.IsCreature()) { left = p.card.m_number; } }
    CHECK(left == spirits[0]);
    SrPut(s, "Ajani's Pridemate", 40);
    const std::vector<int> two = DiscardDamageTargetClasses(s, 0);
    REQUIRE(two.size() == 2);
    std::set<std::string> pins;
    for (const TurnSolver::Plan& p : SrRootMenu(s, true))
    { if (const Action* a = SrHeights(p)) { pins.insert(a->discard_name.str()); } }
    CHECK(pins.size() == 2);
    GameState q = s;
    ResolveDiscardDamage(q, 0, *CardDatabase::Instance().Lookup("Sanctum of Shattered Heights"), "Honden of Infinite Rage@@40");
    CHECK(SrCount(q, "Ajani's Pridemate") == 0);
    CHECK(SrHas(q.players[0].graveyard, "Honden of Infinite Rage"));
}

TEST_CASE("Shrines cast dominance keeps the plan that pays for Shattered Heights after combat")
{
    GameState s = SrBoard({ "Sanctum of All", "Sanctum of Shattered Heights", "Paradox Haze", "Plains", "Plains", "Swamp" },
                          { "Sanctum of Stone Fangs", "Sanctum of Tranquil Light", "Honden of Infinite Rage" });
    const std::set<std::string> alone = { "Sanctum of Stone Fangs" };
    auto has = [&] { const auto m = SrRootMenu(s, true); return std::any_of(m.begin(), m.end(), [&](const TurnSolver::Plan& p) { return SrCasts(p) == alone && SrHeights(p) == nullptr; }); };
    CHECK_FALSE(has());   // no creature: nothing to do after combat
    CreateTokens(s, 0, 1, 1, 1, { "Spirit" }, {});
    s.battlefield.back().entered_this_turn = false;
    CHECK(has());
}

TEST_CASE("Shrines cast dominance keeps one plan that holds a card back for Calm Waters")
{
    GameState s = SrBoard({ "Sanctum of Calm Waters", "Plains", "Plains", "Plains" }, { "Forest", "Sanctum of Tranquil Light" });
    s.players[0].lands_played_this_turn = 0;
    int cast_only = 0, land_only = 0;
    for (const TurnSolver::Plan& p : SrRootMenu(s, true))
    {
        if (p.land_to_play.empty() && SrCasts(p).size() == 1) { ++cast_only; }
        if (!p.land_to_play.empty() && SrCasts(p).empty()) { ++land_only; }
    }
    CHECK(cast_only == 1);   // the land is the spare
    CHECK(land_only == 0);   // the one representative only
    s.battlefield.erase(s.battlefield.begin());
    cast_only = 0;
    for (const TurnSolver::Plan& p : SrRootMenu(s, true)) { if (p.land_to_play.empty() && SrCasts(p).size() == 1) { ++cast_only; } }
    CHECK(cast_only == 0);
}

TEST_CASE("Shrines edge bound: next turn's most damage, worked by hand")
{
    GameState s = SrBoard({ "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Plains" }, {}, { "Sanctum of Tranquil Light" });
    s.phase = Phase::PostCombatMain;
    const DecisionProvider& pv = ResolveProvider(s);
    // Rage 2 + Fangs 2 = 4, and 2 a turn for the opponent's own fetches: 8.
    s.players[1].life = 8;  CHECK_FALSE(pv.ProvenNoWinThrough(s, 6));
    s.players[1].life = 9;  CHECK(pv.ProvenNoWinThrough(s, 6));
    CHECK_FALSE(pv.ProvenNoWinThrough(s, 7));   // two turns ahead: no claim
    SrPut(s, "Sanctum of All", 41);              // a put in the upkeep: 4 Shrines at Rage, 4 at Fangs
    s.players[1].life = 12; CHECK_FALSE(pv.ProvenNoWinThrough(s, 6));
    s.players[1].life = 13; CHECK(pv.ProvenNoWinThrough(s, 6));
    SrPut(s, "Ajani's Pridemate", 42);           // a body the bound does not know
    CHECK_FALSE(pv.ProvenNoWinThrough(s, 6));
}

// ---- The play sweep's defects (2026-12-27, logs/shrines/sweep) ------------------------------------------------------
namespace
{
int SrTapped(const GameState& s, const std::string& n)
{ return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p) { return p.tapped && p.card.m_name == n; })); }
int SrCounters(const GameState& s, const std::string& n)
{ for (const Permanent& p : s.battlefield) { if (p.card.m_name == n) { return p.charge_counters; } } return -1; }
void SrVivid(GameState& s, int counters)
{ for (Permanent& p : s.battlefield) { if (p.card.m_name.str().rfind("Vivid", 0) == 0) { p.charge_counters = counters; } } }
}

TEST_CASE("Shrines: an Aura line does not tap Serra's Sanctum before the Aura grows it")
{
    // Sweep seed 9101 T5's shape. Sanctum counts two enchantments; Sprawl and Sanctum of All make four. Sprawl's {G} is
    // the Pool's; Swamp, Mountain, Plains and the enchanted Tomb hold the five colours, so nothing needs the Sanctum.
    GameState s = SrBoard({ "Breeding Pool", "Serra's Sanctum", "Overgrown Tomb", "Vivid Meadow", "Vivid Creek", "Mountain", "Plains",
                            "Sanctum of Tranquil Light", "Sanctum of Stone Fangs" },
                          { "Utopia Sprawl", "Sanctum of All" });
    SrVivid(s, 1);
    int seen = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SrCasts(p) != std::set<std::string>{ "Utopia Sprawl", "Sanctum of All" }) { continue; }
        GameState w = s;
        TurnSolver::ApplyPlan(w, p, true);
        REQUIRE(SrCount(w, "Sanctum of All") == 1);
        ++seen;
        // Untapped, or tapped for all four.
        const bool ok = SrTapped(w, "Serra's Sanctum") == 0 || w.floating_mana.white >= 3;
        CHECK(ok);
    }
    CHECK(seen > 0);
}

TEST_CASE("Shrines: a payment spares a vivid counter when the same mana comes free")
{
    // Seed 9102 T4: {2}{G} off a floating {B}, Plains under Wild Growth and Vivid Creek.
    for (int plains : { 1, 2 })   // either battlefield order (the sweep's board has the Creek first)
    {
        GameState s = plains == 1 ? SrBoard({ "Plains", "Vivid Creek" }) : SrBoard({ "Vivid Creek", "Plains" });
        SrPut(s, "Wild Growth", 20, plains);
        SrVivid(s, 2);
        s.floating_mana.black = 1;
        REQUIRE(TapForCostDirect(s, ParseManaCostText("{2}{G}"), false));
        CHECK(SrCounters(s, "Vivid Creek") == 2);
        CHECK(SrTapped(s, "Vivid Creek") == 0);
    }
    // A counter the cost needs is spent.
    GameState t = SrBoard({ "Plains", "Vivid Creek" });
    SrVivid(t, 2);
    REQUIRE(TapForCostDirect(t, ParseManaCostText("{W}{G}"), false));
    CHECK(SrCounters(t, "Vivid Creek") == 1);
}

TEST_CASE("Shrines: the whole-turn prepay spares a vivid counter too")
{
    // Seed 9105 T6's shape: the {U} of {W}{U}{B}{R}{G} is Vivid Creek's own colour, never Meadow's last counter.
    GameState s = SrBoard({ "Vivid Meadow", "Vivid Creek", "Plains", "Swamp", "Mountain", "Forest" }, { "Sanctum of All" });
    SrVivid(s, 1);
    int seen = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!SrCasts(p).count("Sanctum of All")) { continue; }
        GameState w = s;
        TurnSolver::ApplyPlan(w, p, true);
        REQUIRE(SrCount(w, "Sanctum of All") == 1);
        ++seen;
        CHECK(SrCounters(w, "Vivid Meadow") == 1);
        CHECK(SrCounters(w, "Vivid Creek") == 1);
    }
    CHECK(seen > 0);
}

TEST_CASE("Shrines: a {1} cost taps the bare land before its enchanted twin")
{
    for (int host : { 1, 2 })
    {
        GameState s = SrBoard({ "Breeding Pool", "Breeding Pool" });
        SrPut(s, "Utopia Sprawl", 20, host);
        REQUIRE(TapForCostDirect(s, ParseManaCostText("{1}"), false));
        CHECK(s.battlefield[static_cast<std::size_t>(host - 1)].tapped == false);
        CHECK(s.battlefield[static_cast<std::size_t>(2 - host)].tapped);
        CHECK(s.floating_mana.Total() == 0);
        // {2}: the enchanted land alone.
        GameState t = SrBoard({ "Breeding Pool", "Breeding Pool" });
        SrPut(t, "Wild Growth", 20, host);
        REQUIRE(TapForCostDirect(t, ParseManaCostText("{1}{G}"), false));
        CHECK(t.floating_mana.Total() == 0);
    }
}

TEST_CASE("Shrines: two Wild Growths and the Shrine their mana pays are one line")
{
    // Seed 9107 T4's defect: five lands, seven mana owed. The apply pays all three; the enumeration's walk stranded a
    // colour at every pair of hosts, so no menu held the line at any budget.
    GameState s = SrBoard({ "Overgrown Tomb", "Vivid Creek", "Island", "Temple Garden", "Breeding Pool" },
                          { "Wild Growth", "Wild Growth", "Sanctum of All" });
    SrVivid(s, 2);
    bool all = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 3 || !SrCasts(p).count("Sanctum of All")) { continue; }
        GameState w = s;
        TurnSolver::ApplyPlan(w, p, true);
        all = all || (SrCount(w, "Wild Growth") == 2 && SrCount(w, "Sanctum of All") == 1);
    }
    CHECK(all);
}

// ---- Work the search repeated for nothing (2026-12-27, integrator 10) ----------------------------------------------
namespace
{
struct SrArm   // pin one heurarm slot for the scope
{
    heurarm::Slot s;
    SrArm(heurarm::Slot slot, int v) : s(slot) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~SrArm() { heurarm::t_arm[s] = -1; }
};
struct SrRoll { int win; long long units; };
SrRoll SrRollout(const GameState& s, int cutoff, long long budget = 50'000'000)
{
    TurnSolver::ClearPerGameCaches();
    TurnSolver::KillOnlyTally t;
    const int w = TurnSolver::SimulateToEndForTest(s, 1, 8, cutoff, /*second_main=*/false, &t, budget);
    return { w, t.units };
}
// Turn 8 of 8: lands for everything, a hand of Shrines and two mana Auras, one Spirit that can attack.
GameState SrLastTurn(int opp_life)
{
    GameState s = SrBoard({ "Forest", "Breeding Pool", "Temple Garden", "Swamp", "Mountain", "Plains", "Island", "Overgrown Tomb",
                            "Honden of Infinite Rage", "Sanctum of Stone Fangs" },
                          { "Utopia Sprawl", "Wild Growth", "Honden of Life's Web", "Sanctum of Fruitful Harvest", "Forest" });
    s.turn_number = 8;
    s.players[0].lands_played_this_turn = 0;
    s.players[1].life = opp_life;
    s.opponent_plays_lands = false;
    CreateTokens(s, 0, 1, 1, 1, { "Spirit" });
    for (Permanent& p : s.battlefield) { p.entered_this_turn = false; }
    return s;
}
}

TEST_CASE("Shrines: a rollout's cutoff turn is played idle, with the solved turn's answer")
{
    for (int life : { 1, 20 })   // the Spirit kills, or nothing does
    {
        const GameState s = SrLastTurn(life);
        REQUIRE(ResolveProvider(s).MainInertThisRound(s));
        SrRoll on, off;
        { SrArm a(heurarm::INERT_LAST_MAIN, 1); SrArm e(heurarm::SHRINES_EDGE_BOUND, 1); on = SrRollout(s, 8); }
        { SrArm a(heurarm::INERT_LAST_MAIN, 0); off = SrRollout(s, 8); }
        CHECK(on.win == off.win);
        CHECK(on.win == (life == 1 ? 8 : 9));
        CHECK(on.units <= off.units);
        if (life == 1) { CHECK(on.units == 1); }   // the turn step alone
    }
}

TEST_CASE("Shrines: the last turn scores one plan per class of Shrines put down")
{
    const GameState s = SrLastTurn(20);
    SrRoll on, off;
    { SrArm a(heurarm::HORIZON_CLASS_FOLD, 1); on = SrRollout(s, 9); }
    { SrArm a(heurarm::HORIZON_CLASS_FOLD, 0); off = SrRollout(s, 9); }
    CHECK(on.win == off.win);
    CHECK(on.units < off.units);
    // The key: colour, host and land are not in it; the Shrines are; the idle pass has none.
    const DecisionProvider& pv = ResolveProvider(s);
    std::set<std::string> keys;
    int plans = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        std::string k;
        const bool folds = pv.HorizonPlanClass(s, DecisionProvider::PlanView{ &p.actions, &p.land_to_play, &p }, k);
        CHECK(folds == !p.actions.empty());
        if (folds) { keys.insert(k); ++plans; }
    }
    CHECK(plans > 3 * static_cast<int>(keys.size()));
    // Not folded where the rest of the plan could reach the grade: a Shattered Heights in play, a low life total of ours, a
    // cleanup discard under Sanctum of All.
    auto folds_any = [&](const GameState& g)
    {
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(g, true))
        {
            std::string k;
            if (pv.HorizonPlanClass(g, DecisionProvider::PlanView{ &p.actions, &p.land_to_play, &p }, k)) { return true; }
        }
        return false;
    };
    CHECK(folds_any(s));
    GameState low = s;
    low.players[0].life = 6;
    CHECK_FALSE(folds_any(low));
    GameState heights = SrBoard({ "Forest", "Island", "Sanctum of Shattered Heights" }, { "Utopia Sprawl", "Wild Growth" });
    CHECK_FALSE(folds_any(heights));
    std::vector<const char*> many(10, "Utopia Sprawl");
    CHECK_FALSE(folds_any(SrBoard({ "Forest", "Sanctum of All" }, many)));
    CHECK(folds_any(SrBoard({ "Forest", "Honden of Infinite Rage" }, many)));
}

namespace
{
SrRoll SrLadder(const GameState& s, int max_turns, int aspiration)
{
    SrArm a(heurarm::SHRINES_LADDER_ASPIRATION, aspiration);
    TurnSolver::ClearPerGameCaches();
    TranspositionTable tt;
    SearchBudget b(50'000'000);
    const int w = TurnSolver::FullSearchLineHybrid(s, 3, max_turns, /*second_main=*/false, &tt, &b, nullptr, 0, 20).win_turn;
    return { w, b.Used() };
}
}

TEST_CASE("Shrines: the ladder's deeper passes start at the win in hand")
{
    // Three casts compete for five lands and the one that wins first is listed last, before the horizon: the two listed
    // before it need only be searched as far as the win the pass before found. (Where the first plan listed is the winner, or
    // the win is on the last turn, the bound has nothing to cut.)
    GameState s = SrBoard({ "Temple Garden", "Breeding Pool", "Overgrown Tomb", "Mountain" },
                          { "Sphere of Safety", "Paradox Haze", "Sanctum of Calm Waters", "Swamp" },
                          { "Honden of Infinite Rage", "Plains", "Honden of Night's Reach", "Sanctum of Stone Fangs", "Island",
                            "Honden of Cleansing Fire", "Honden of Life's Web", "Swamp", "Sterling Grove", "Sanctum of Tranquil Light" });
    s.turn_number = 4;
    s.players[0].lands_played_this_turn = 0;
    s.opponent_plays_lands = false;
    const SrRoll off = SrLadder(s, 10, 0), on = SrLadder(s, 10, 1);
    MESSAGE("ladder units without the bound " << off.units << ", with it " << on.units);
    CHECK(on.win == off.win);
    CHECK(on.win < 10);
    CHECK(on.units < off.units);
    // And no win turn moves on the last-turn boards.
    for (int life : { 9, 16, 24, 32 })
    {
        GameState t = SrLastTurn(life);
        t.turn_number = 5;
        CHECK(SrLadder(t, 8, 1).win == SrLadder(t, 8, 0).win);
    }
}

TEST_CASE("Shrines: the ladder's bound is not carried from one game to the next")
{
    // Two games of one seed on one worker thread: the first one's win turn bounded the second one's first pass too tightly,
    // which was then searched twice.
    GameState first = SrLastTurn(16), second = SrLastTurn(24);
    first.turn_number = second.turn_number = 5;
    second.game_seed = first.game_seed + 1;
    const SrRoll alone = SrLadder(second, 8, 1);
    second.game_seed = first.game_seed;
    REQUIRE(SrLadder(first, 8, 1).win < alone.win);
    const SrRoll after = SrLadder(second, 8, 1);
    CHECK(after.win == alone.win);
    CHECK(after.units == alone.units);
}

TEST_CASE("Human menu: over the order bound each cast set is listed once, in an order that makes every cast")
{
    struct Seam { ~Seam() { humanorder::t_fan_force = -1; } } seam;
    // Plains and the Sanctum (3 enchantments) make {W}{W}{W}{W}: Tranquil Light first grows the Sanctum and both casts pay;
    // Cleansing Fire first spends it all and strands Tranquil Light.
    const GameState s = SrBoard({ "Serra's Sanctum", "Plains", "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Paradox Haze" },
                                { "Honden of Cleansing Fire", "Sanctum of Tranquil Light" });
    const std::set<std::string> both = { "Sanctum of Tranquil Light", "Honden of Cleansing Fire" };
    int folded = -1;
    auto menu = [&](int bound)
    {
        humanorder::t_fan_force = bound;
        TurnSolver::ClearPerGameCaches();
        std::vector<TurnSolver::Plan> v = TurnSolver::EnumerateMainPlans(s, true);
        folded = viewerplancap::Last().folded_order_sets;
        return v;
    };
    auto of_both = [&](const std::vector<TurnSolver::Plan>& v)
    {
        std::vector<TurnSolver::Plan> out;
        for (const TurnSolver::Plan& p : v) { if (SrCasts(p) == both) { out.push_back(p); } }
        return out;
    };
    const std::vector<TurnSolver::Plan> full = menu(0);   // 0 = no fold: every order
    CHECK(folded == 0);
    const std::vector<TurnSolver::Plan> orders = of_both(full);
    REQUIRE(orders.size() == 2);
    CHECK(std::count_if(orders.begin(), orders.end(), [](const TurnSolver::Plan& p) { return p.would_drop.empty(); }) == 1);

    CHECK(menu(2).size() == full.size());   // two orders are within a bound of two
    CHECK(folded == 0);

    const std::vector<TurnSolver::Plan> fold = menu(1);
    CHECK(folded == 1);
    const std::vector<TurnSolver::Plan> one = of_both(fold);
    REQUIRE(one.size() == 1);
    CHECK(one[0].would_drop.empty());
    GameState t = s;
    TurnSolver::ApplyPlan(t, one[0], true);
    CHECK(SrCount(t, "Sanctum of Tranquil Light") == 1);
    CHECK(SrCount(t, "Honden of Cleansing Fire") == 1);
    // No cast set is lost.
    std::set<std::set<std::string>> a, b;
    for (const TurnSolver::Plan& p : full) { a.insert(SrCasts(p)); }
    for (const TurnSolver::Plan& p : fold) { b.insert(SrCasts(p)); }
    CHECK(a == b);
}

TEST_CASE("Shattered Heights is not offered beside the cast of the last card it could discard")
{
    struct Seam { ~Seam() { humanorder::t_unpinned_heights = false; } } seam;
    // Sphere of Safety is neither a land nor a Shrine: once Stone Fangs is cast nothing is left to discard.
    GameState s = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Swamp", "Swamp", "Plains", "Plains", "Plains", "Plains",
                            "Plains", "Plains" }, { "Sanctum of Stone Fangs", "Sphere of Safety" });
    SrPut(s, "Goblin Guide", 40, 0, 1);   // a creature to aim at
    auto count = [&](bool with_fangs, bool with_sphere)
    {
        TurnSolver::ClearPerGameCaches();
        int n = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const std::set<std::string> c = SrCasts(p);
            if (SrHeights(p) != nullptr && (c.count("Sanctum of Stone Fangs") != 0) == with_fangs
                && (c.count("Sphere of Safety") != 0) == with_sphere) { ++n; }
        }
        return n;
    };
    for (bool human : { true, false })   // the person's unnamed activation, then the search's, which names its card
    {
        CAPTURE(human);
        humanorder::t_unpinned_heights = human;
        CHECK(count(true, false) == 0);
        CHECK(count(true, true) == 0);
    }
    // Still offered while the hand keeps a card for it: one Plains casts neither card and pays the {1}.
    s = SrBoard({ "Sanctum of Shattered Heights", "Sanctum of All", "Plains" }, { "Sanctum of Stone Fangs", "Sphere of Safety" });
    SrPut(s, "Goblin Guide", 40, 0, 1);
    humanorder::t_unpinned_heights = true;
    CHECK(count(false, false) > 0);
}

TEST_CASE("Honden of Infinite Rage aimed at ourselves for lethal ends the game in the upkeep")
{
    TargetChooser self = [](const GameState&, const CardDefinition&, int me, int, int, const std::vector<ChosenTarget>&)
    { return std::vector<ChosenTarget>{ ChosenTarget{ 0, me, 0 } }; };
    struct Restore { TargetChooser* was = g_play_target_chooser; ~Restore() { g_play_target_chooser = was; } } restore;
    // Three Shrines: Rage deals 3. Stone Fangs would drain the opponent out in the first main phase.
    auto board = [&](int life)
    {
        GameState s = SrBoard({ "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Honden of Cleansing Fire" });
        s.players[0].life = life;
        s.players[1].life = 3;
        return s;
    };
    auto play = [](GameState& s)
    {
        AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/0, /*budget_ms=*/0);
        GameEngine ge(eng);
        return ge.PlayOutFrom(s, s.turn_number, GameEngine::ResumeAt::UpkeepTail);
    };
    GameState dead = board(3);
    CHECK_FALSE(dead.own_death_live);   // the deck is not stamped
    const std::size_t lib = dead.players[0].library.size();
    g_play_target_chooser = &self;
    CHECK(play(dead) == -1);
    CHECK(dead.players[0].life == 0);                // Cleansing Fire never resolves
    CHECK(dead.players[1].life == 3);
    CHECK(dead.players[0].library.size() == lib);    // no draw step

    GameState alive = board(4);
    CHECK(play(alive) == alive.turn_number);         // at 1 life (then 4) the turn goes on, and Stone Fangs wins it
    CHECK_FALSE(alive.own_death_live);
}


// ---- CPU that bought nothing (2026-12-27, integrator 12) ------------------------------------------------------------
namespace
{
// A menu as text, in list order: land, then each action with every field that tells two casts apart.
std::vector<std::string> SrMenu(const GameState& s, bool pre = true)
{
    TurnSolver::ClearPerGameCaches();
    std::vector<std::string> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, pre))
    {
        CHECK(p.pay_ask.v == -1);   // no plan leaves its enumeration with an open question
        std::string t = p.land_to_play + "|" + p.fetch_target + "|" + std::to_string(p.land_slot);
        for (const Action& a : p.actions)
        {
            t += ";" + a.card_name.str() + ":" + std::to_string(static_cast<int>(a.kind)) + ":" + std::to_string(a.hand_index) + ":"
               + std::to_string(a.enchant_target) + ":" + std::to_string(a.chosen_x) + ":" + a.tutor_target.str();
        }
        out.push_back(t);
    }
    return out;
}
std::vector<GameState> SrMenuBoards()
{
    std::vector<GameState> v;
    v.push_back(SrLastTurn(20));
    // Growth, Sprawl and three casts over five lands: many sets the flat gates admit and no payment makes.
    v.push_back(SrBoard({ "Overgrown Tomb", "Vivid Creek", "Island", "Temple Garden", "Breeding Pool" },
                        { "Wild Growth", "Wild Growth", "Sanctum of All", "Sanctum of Stone Fangs" }));
    SrVivid(v.back(), 2);
    v.push_back(SrBoard({ "Serra's Sanctum", "Forest", "Swamp", "Vivid Meadow", "Sterling Grove", "Paradox Haze" },
                        { "Utopia Sprawl", "Wild Growth", "Sanctum of Stone Fangs", "Honden of Infinite Rage", "Sphere of Safety", "Plains" }));
    SrVivid(v.back(), 4);
    v.back().players[0].lands_played_this_turn = 0;
    v.push_back(SrBoard({ "Forest", "Plains", "Swamp", "Sterling Grove" }, { "Utopia Sprawl", "Sanctum of Fruitful Harvest", "Mountain" }));
    v.back().players[0].lands_played_this_turn = 0;
    return v;
}
}

TEST_CASE("Shrines: the dominance fold asks the payer late and by index, and keeps the same plans in the same order")
{
    long long late = 0, early = 0;
    for (const GameState& s : SrMenuBoards())
    {
        for (const bool pre : { true, false })
        {
            std::vector<std::string> reference;
            { SrArm a(heurarm::CASTDOM_LAZY_PAY, 0); SrArm b(heurarm::CASTDOM_INDEX, 0);
              const long long t = TurnSolver::CastDomPayAsks(); reference = SrMenu(s, pre); early += TurnSolver::CastDomPayAsks() - t; }
            { SrArm a(heurarm::CASTDOM_LAZY_PAY, 0); SrArm b(heurarm::CASTDOM_INDEX, 1); CHECK(SrMenu(s, pre) == reference); }
            { SrArm a(heurarm::CASTDOM_LAZY_PAY, 1); SrArm b(heurarm::CASTDOM_INDEX, 0); CHECK(SrMenu(s, pre) == reference); }
            { SrArm a(heurarm::CASTDOM_LAZY_PAY, 1); SrArm b(heurarm::CASTDOM_INDEX, 1);
              const long long t = TurnSolver::CastDomPayAsks(); CHECK(SrMenu(s, pre) == reference); late += TurnSolver::CastDomPayAsks() - t; }
            CHECK(!reference.empty());
        }
    }
    CHECK(late > 0);
    CHECK(late < early);
}

namespace
{
// The two casts of a menu line (Wild Growth and `other`), aimed at host `host`.
std::vector<Action> SrGrowthLine(const char* other, int host)
{
    const GameState wide = SrBoard({ "Forest", "Forest", "Plains", "Plains", "Swamp", "Swamp", "Mountain", "Island" }, { "Wild Growth", other });
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(wide, true))
    {
        if (p.actions.size() != 2 || !SrCasts(p).count(other) || !SrCasts(p).count("Wild Growth")) { continue; }
        std::vector<Action> line = p.actions;
        for (Action& a : line) { if (a.card_name == "Wild Growth") { a.enchant_target = host; } }
        return line;
    }
    REQUIRE(false);
    return {};
}
bool SrShort(const GameState& s, const std::vector<Action>& line)
{
    std::vector<int> sel;
    for (std::size_t k = 0; k < line.size(); ++k) { sel.push_back(static_cast<int>(k)); }
    return TurnSolver::AuraLineShort(s, line, sel);
}
}

TEST_CASE("Shrines: the land-Aura line bound, worked by hand")
{
    const char* harvest = "Sanctum of Fruitful Harvest";   // {2}{G}
    // One green land. The Growth on it is paid by it, so its extra {G} never comes; on a Plains it does.
    GameState s = SrBoard({ "Forest", "Plains", "Plains" });
    CHECK(SrShort(s, SrGrowthLine(harvest, 1)));
    CHECK_FALSE(SrShort(s, SrGrowthLine(harvest, 2)));
    // A tapped host adds nothing, and a floating {G} pays the Growth.
    s.battlefield[1].tapped = true;
    CHECK(SrShort(s, SrGrowthLine(harvest, 2)));
    s.floating_mana.green = 1;
    CHECK_FALSE(SrShort(s, SrGrowthLine(harvest, 1)));
    // Serra's Sanctum: the Growth counts once it is there, so it makes {W}{W} and the Growth's {G}.
    GameState t = SrBoard({ "Forest", "Serra's Sanctum", "Paradox Haze" });
    CHECK_FALSE(SrShort(t, SrGrowthLine(harvest, 2)));
    CHECK(SrShort(t, SrGrowthLine(harvest, 1)));                     // the Forest is spent on the Growth
    CHECK(SrShort(t, SrGrowthLine("Honden of Life's Web", 2)));      // {4}{G}: five against three
    // {W} pays no {B}: enough mana, the wrong colour.
    CHECK(SrShort(t, SrGrowthLine("Sanctum of Stone Fangs", 2)));
    // A Vivid Meadow out of counters makes {W} only.
    GameState v = SrBoard({ "Vivid Meadow", "Forest", "Plains" });
    SrVivid(v, 1);
    CHECK_FALSE(SrShort(v, SrGrowthLine(harvest, 2)));
    v.battlefield[0].charge_counters = 0;
    CHECK(SrShort(v, SrGrowthLine(harvest, 2)));
    // An Aura that adds one mana of ANY colour (Fertile Ground, {1}{G}; Eldrazi Displacer Flicker, T3). Yavimaya Coast pays
    // the first Growth, base 1's {C}{G} pays Fertile Ground onto base 2, and base 2's any-colour mana pays the second Growth.
    GameState f = SrBoard({ "Mariposa Military Base", "Mariposa Military Base", "Yavimaya Coast" });
    auto aura = [&](const char* name, int host)
    {
        Action a = SrGrowthLine(harvest, host)[0];
        if (a.card_name != "Wild Growth") { a = SrGrowthLine(harvest, host)[1]; }
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        a.card_name = name; a.def = d; a.cost = d->card.m_mana_cost; a.enchant_target = host;
        return a;
    };
    CHECK_FALSE(SrShort(f, { aura("Wild Growth", 1), aura("Wild Growth", 1), aura("Fertile Ground", 2) }));
    CHECK_FALSE(SrShort(f, { aura("Wild Growth", 1), aura("Wild Growth", 1), aura("Wild Growth", 2) }));     // Coast, then base 1, then base 2
    CHECK(SrShort(f, { aura("Fertile Ground", 1), aura("Fertile Ground", 1), aura("Wild Growth", 1) }));      // one {G}, and host 1 pays once
    // No claim beside a source the bound does not price.
    GameState m = SrBoard({ "Forest", "Plains", "Plains" });
    m.players[0].swamp_bbbb_emblem = true;
    CHECK_FALSE(SrShort(m, SrGrowthLine(harvest, 1)));
}

namespace
{
// Does applying `line` cast every card of it?
bool SrMadeInFull(const GameState& s, const TurnSolver::Plan& line)
{
    GameState w = s;
    TurnSolver::ApplyPlan(w, line, true);
    std::map<std::string, int> cast;
    for (const Action& x : line.actions) { ++cast[x.card_name.str()]; }
    return std::all_of(cast.begin(), cast.end(), [&](const auto& c) { return SrCount(w, c.first) == SrCount(s, c.first) + c.second; });
}
}

TEST_CASE("Shrines: the land-Aura line bound refuses no line that is made in full, and moves no menu")
{
    for (const GameState& s : SrMenuBoards())
    {
        std::vector<std::string> on, off;
        { SrArm a(heurarm::AURA_LINE_BOUND, 1); on = SrMenu(s); }
        { SrArm a(heurarm::AURA_LINE_BOUND, 0); off = SrMenu(s); }
        CHECK(on == off);
    }
    // Every line with a mana Aura (the dominance fold off: it leaves only the largest), on the board as it is and with each
    // land tapped in turn. The apply is the reference: what it makes in full the bound may not refuse.
    int made = 0, refused = 0;
    SrArm bound(heurarm::AURA_LINE_BOUND, 0), fold(heurarm::SHRINES_CAST_DOMINANCE, 0);
    for (GameState s : SrMenuBoards())
    {
        // The bound reads the board after the land drop, so the drop is made here.
        for (std::size_t k = 0; k < s.players[0].hand.size(); ++k)
        {
            const std::string name = s.players[0].hand[k].m_name.str();
            if (name != "Forest" && name != "Plains" && name != "Mountain") { continue; }
            s.players[0].hand.erase(s.players[0].hand.begin() + static_cast<std::ptrdiff_t>(k));
            SrPut(s, name.c_str(), 40);
            break;
        }
        s.players[0].lands_played_this_turn = 1;
        TurnSolver::ClearPerGameCaches();
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const bool casts = std::all_of(p.actions.begin(), p.actions.end(), [](const Action& x) { return x.kind == Action::Kind::CastFromHand; });
            if (!casts || !(SrCasts(p).count("Wild Growth") || SrCasts(p).count("Utopia Sprawl"))) { continue; }
            for (std::size_t k = 0; k <= s.battlefield.size(); ++k)
            {
                GameState t = s;
                if (k < s.battlefield.size())
                {
                    if (t.battlefield[k].tapped || !t.battlefield[k].card.IsLand()) { continue; }
                    t.battlefield[k].tapped = true;
                }
                const bool full = SrMadeInFull(t, p), refuse = SrShort(t, p.actions);
                made += full ? 1 : 0;
                refused += refuse ? 1 : 0;
                CHECK_FALSE((full && refuse));
            }
        }
    }
    MESSAGE("land-Aura lines made in full " << made << ", refused " << refused);
    CHECK(made > 20);
    CHECK(refused > 20);
}

namespace
{
// A mana Aura's cast aimed at host `host` (a Sprawl making {`colour`}).
Action SrAuraCast(const char* name, int host, int colour = 0)
{
    Action a = SrGrowthLine("Sanctum of Fruitful Harvest", host)[0];
    if (a.card_name != "Wild Growth") { a = SrGrowthLine("Sanctum of Fruitful Harvest", host)[1]; }
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    a.card_name = name; a.def = d; a.cost = d->card.m_mana_cost; a.enchant_target = host; a.chosen_x = colour;
    return a;
}
}

TEST_CASE("Land-Aura line bound: a hybrid pip takes either colour, an untapper's mana comes after it")
{
    const auto cast = [](const char* name) { return SrAuraCast(name, 0); };
    // Trace of Abundance, {R/W}{G}, adds one mana of any colour. Forest and Plains pay it; the Swamp under it pays {U}.
    const GameState h = SrBoard({ "Forest", "Plains", "Swamp" });
    CHECK_FALSE(SrShort(h, { SrAuraCast("Trace of Abundance", 3), cast("Training Grounds") }));
    CHECK(SrShort(h, { SrAuraCast("Trace of Abundance", 2), cast("Training Grounds") }));      // the Plains is spent on it
    CHECK_FALSE(SrShort(SrBoard({ "Forest", "Mountain", "Swamp" }), { SrAuraCast("Trace of Abundance", 3), cast("Training Grounds") }));
    CHECK(SrShort(SrBoard({ "Forest", "Swamp", "Swamp" }), { SrAuraCast("Trace of Abundance", 3) }));     // neither {R} nor {W}
    // Peregrine Drake, {4}{U}, untaps five lands. Four lands never reach it, with a Growth or without.
    CHECK(SrShort(SrBoard({ "Forest", "Island", "Island", "Island" }), { SrAuraCast("Wild Growth", 1), cast("Peregrine Drake") }));
    // Five do: the Growth on a second land first, or the Drake first and the Growth off the Forest it untapped.
    CHECK_FALSE(SrShort(SrBoard({ "Forest", "Island", "Island", "Island", "Island" }), { SrAuraCast("Wild Growth", 2), cast("Peregrine Drake") }));
    CHECK_FALSE(SrShort(SrBoard({ "Forest", "Island", "Island", "Island", "Island" }), { SrAuraCast("Wild Growth", 1), cast("Peregrine Drake") }));
    // A Cloud of Faeries already out untapped its lands when it entered.
    CHECK(SrShort(SrBoard({ "Brushland", "Cloud of Faeries" }), { SrAuraCast("Wild Growth", 1), SrAuraCast("Wild Growth", 1) }));
    // No claim with a Panharmonicon out (the Drake untaps twice).
    CHECK_FALSE(SrShort(SrBoard({ "Forest", "Island", "Island", "Panharmonicon" }), { SrAuraCast("Wild Growth", 1), cast("Peregrine Drake") }));
}

namespace
{
// Board / hand pairs of Eldrazi Displacer Flicker: hybrid Auras, land untappers in hand and already out.
const std::vector<std::pair<std::vector<const char*>, std::vector<const char*>>>& SrEdfBoards()
{
    static const std::vector<std::pair<std::vector<const char*>, std::vector<const char*>>> boards = {
        { { "Yavimaya Coast", "Brushland", "Aether Hub", "Wild Growth" }, { "Trace of Abundance", "Overgrowth", "Fertile Ground", "Training Grounds", "Living Wish" } },
        { { "Yavimaya Coast", "Yavimaya Coast", "Conservatory", "Adarkar Wastes" }, { "Wild Growth", "Wild Growth", "Cloud of Faeries", "Overgrowth", "Eldrazi Displacer" } },
        { { "Yavimaya Coast", "Brushland", "Conservatory", "Kitchen", "Mariposa Military Base" }, { "Overgrowth", "Trace of Abundance", "Peregrine Drake", "Cloud of Faeries" } },
        { { "Yavimaya Coast", "Brushland", "Azorius Chancery", "Kitchen" }, { "Wild Growth", "Fertile Ground", "Peregrine Drake", "Emiel the Blessed" } },
        { { "Yavimaya Coast", "Brushland", "Aether Hub", "Cloud of Faeries", "Training Grounds" }, { "Trace of Abundance", "Overgrowth", "Overgrowth", "Fertile Ground", "Living Wish" } },
    };
    return boards;
}
GameState SrEdfBoard(const std::pair<std::vector<const char*>, std::vector<const char*>>& b)
{
    GameState s = SrBoard(b.first, b.second);
    for (Permanent& q : s.battlefield) { if (q.card.m_name == "Wild Growth") { q.aura_attached_to = s.battlefield[0].card.m_number; } }
    return s;
}
}

TEST_CASE("Land-Aura line bound: on Eldrazi Displacer Flicker boards it refuses no line that is made in full")
{
    int made = 0, refused = 0, untap_made = 0;
    SrArm bound(heurarm::AURA_LINE_BOUND, 0);
    for (const auto& b : SrEdfBoards())
    {
        const GameState s = SrEdfBoard(b);
        // The menu of the board with every land untapped, each line then asked with one land tapped as well.
        TurnSolver::ClearPerGameCaches();
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (p.actions.empty() || !std::all_of(p.actions.begin(), p.actions.end(), [](const Action& x) { return x.kind == Action::Kind::CastFromHand; })) { continue; }
            for (std::size_t k = 0; k <= s.battlefield.size(); ++k)
            {
                GameState t = s;
                if (k < s.battlefield.size())
                {
                    if (!t.battlefield[k].card.IsLand()) { continue; }
                    t.battlefield[k].tapped = true;
                }
                const bool full = SrMadeInFull(t, p), refuse = SrShort(t, p.actions);
                made += full ? 1 : 0;
                refused += refuse ? 1 : 0;
                untap_made += full && (SrCasts(p).count("Peregrine Drake") || SrCasts(p).count("Cloud of Faeries")) ? 1 : 0;
                CHECK_FALSE((full && refuse));
            }
        }
    }
    MESSAGE("EDF lines made in full " << made << " (with an untapper " << untap_made << "), refused " << refused);
    CHECK(made > 20);
    CHECK(untap_made > 5);
    CHECK(refused > 20);
}

TEST_CASE("Land-Aura line bound: skipping the second pass changes no order's answer")
{
    int pays = 0, fails = 0, filter_pays = 0, filter_fails = 0;
    for (const auto& b : SrEdfBoards())
    {
        const GameState s = SrEdfBoard(b);
        TurnSolver::ClearPerGameCaches();
        std::vector<TurnSolver::Plan> plans;
        { SrArm off(heurarm::AURA_LINE_BOUND, 0); plans = TurnSolver::EnumerateMainPlans(s, true); }
        for (const TurnSolver::Plan& p : plans)
        {
            if (p.actions.size() < 2 || p.actions.size() > 4
                || !std::all_of(p.actions.begin(), p.actions.end(), [](const Action& x) { return x.kind == Action::Kind::CastFromHand; })) { continue; }
            std::vector<int> ord;
            for (std::size_t k = 0; k < p.actions.size(); ++k) { ord.push_back(static_cast<int>(k)); }
            do
            {
                bool on = false, off = false;
                { SrArm a(heurarm::AURA_LINE_BOUND, 0); TurnSolver::ClearPerGameCaches(); off = TurnSolver::OrderPaysSequentially(s, p.actions, ord); }
                { SrArm a(heurarm::AURA_LINE_BOUND, 1); TurnSolver::ClearPerGameCaches(); on = TurnSolver::OrderPaysSequentially(s, p.actions, ord); }
                CHECK(on == off);
                (off ? pays : fails) += 1;
                // The filter-aware walk pays the Auras first whatever the selection order.
                { SrArm a(heurarm::AURA_LINE_BOUND, 0); TurnSolver::ClearPerGameCaches(); off = FilterWalkPaysForTest(s, p.actions, ord); }
                { SrArm a(heurarm::AURA_LINE_BOUND, 1); TurnSolver::ClearPerGameCaches(); on = FilterWalkPaysForTest(s, p.actions, ord); }
                CHECK(on == off);
                (off ? filter_pays : filter_fails) += 1;
            } while (std::next_permutation(ord.begin(), ord.end()));
        }
    }
    MESSAGE("EDF orders that pay " << pays << ", that do not " << fails << "; filter walk " << filter_pays << " / " << filter_fails);
    CHECK(filter_pays > 50);
    CHECK(filter_fails > 50);
    CHECK(pays > 50);
    CHECK(fails > 50);
}

TEST_CASE("Land-Aura line bound: an activation is a cost, and five or more Auras are read in a fixed order")
{
    const auto cast = [](const char* name) { return SrAuraCast(name, 0); };
    const auto blink = []
    {
        Action a; a.kind = Action::Kind::ActivateBlink; a.card_name = "Eldrazi Displacer"; a.chosen_x = 1;
        a.def = CardDatabase::Instance().LookupInterned(a.card_name); a.cost.generic = 2; a.cost.colorless = 1;
        return a;
    };
    int pays = 0, fails = 0;
    for (const int floating : { 0, 141 })   // a combo turn's float: colourless beyond what any line can spend
    for (const bool mariposa : { false, true })
    {
        GameState s = SrBoard({ "Conservatory", "Yavimaya Coast", mariposa ? "Mariposa Military Base" : "Kitchen", "Brushland", "Eldrazi Displacer" }, {});
        const int c0 = s.battlefield[0].card.m_number, c1 = s.battlefield[1].card.m_number;
        s.floating_mana.colorless = floating;
        const std::vector<std::vector<Action>> lines = {
            { SrAuraCast("Trace of Abundance", c0), SrAuraCast("Trace of Abundance", c0), SrAuraCast("Trace of Abundance", c1) },
            { SrAuraCast("Wild Growth", c0), SrAuraCast("Overgrowth", c0), SrAuraCast("Fertile Ground", c0), cast("Cloud of Faeries") },
            { SrAuraCast("Wild Growth", c1), SrAuraCast("Fertile Ground", c0), SrAuraCast("Trace of Abundance", c0), cast("Peregrine Drake"), cast("Cloud of Faeries") },
            { SrAuraCast("Wild Growth", c0), SrAuraCast("Wild Growth", c0), blink() },
            { SrAuraCast("Wild Growth", c0), SrAuraCast("Overgrowth", c0), blink() },
            { SrAuraCast("Wild Growth", c0), blink() },
            { SrAuraCast("Wild Growth", c0), SrAuraCast("Wild Growth", c1), cast("Training Grounds"), blink() },
            { SrAuraCast("Wild Growth", c0), SrAuraCast("Wild Growth", c0), SrAuraCast("Overgrowth", c0), SrAuraCast("Fertile Ground", c1), SrAuraCast("Overgrowth", c0) },
            { SrAuraCast("Wild Growth", c0), SrAuraCast("Wild Growth", c0), SrAuraCast("Wild Growth", c0), SrAuraCast("Wild Growth", c0), SrAuraCast("Overgrowth", c0) },
            { SrAuraCast("Overgrowth", c0), SrAuraCast("Overgrowth", c0), SrAuraCast("Overgrowth", c1), SrAuraCast("Fertile Ground", c0), SrAuraCast("Trace of Abundance", c1), blink() },
        };
        for (const std::vector<Action>& line : lines)
        {
            std::vector<int> ord;
            for (std::size_t k = 0; k < line.size(); ++k) { ord.push_back(static_cast<int>(k)); }
            do
            {
                bool on = false, off = false;
                { SrArm a(heurarm::AURA_LINE_BOUND, 0); TurnSolver::ClearPerGameCaches(); off = FilterWalkPaysForTest(s, line, ord); }
                { SrArm a(heurarm::AURA_LINE_BOUND, 1); TurnSolver::ClearPerGameCaches(); on = FilterWalkPaysForTest(s, line, ord); }
                CHECK(on == off);
                (off ? pays : fails) += 1;
                // The fixed-order walk credits the untap (it takes casts only).
                if (std::any_of(line.begin(), line.end(), [](const Action& x) { return x.kind != Action::Kind::CastFromHand; })) { continue; }
                { SrArm a(heurarm::AURA_LINE_BOUND, 0); TurnSolver::ClearPerGameCaches(); off = TurnSolver::OrderPaysSequentially(s, line, ord); }
                { SrArm a(heurarm::AURA_LINE_BOUND, 1); TurnSolver::ClearPerGameCaches(); on = TurnSolver::OrderPaysSequentially(s, line, ord); }
                CHECK(on == off);
            } while (std::next_permutation(ord.begin(), ord.end()));
        }
    }
    MESSAGE("lines that pay " << pays << ", that do not " << fails);
    CHECK(pays > 20);
    CHECK(fails > 50);
}

TEST_CASE("Shrines: the line bound knows the Auras resolve in some order")
{
    struct Line { std::vector<const char*> lands; std::vector<Action> casts; bool is_short, was_short; };
    const std::vector<Line> lines = {
        // No green source: each Growth could be paid only by the {G} the other adds.
        { { "Swamp", "Plains" }, { SrAuraCast("Wild Growth", 1), SrAuraCast("Wild Growth", 2) }, true, false },
        // A Forest starts the chain: it pays the Swamp's, that {G} the Plains', and that one the Sprawl.
        { { "Forest", "Swamp", "Plains" }, { SrAuraCast("Wild Growth", 2), SrAuraCast("Wild Growth", 3), SrAuraCast("Utopia Sprawl", 1, 2) }, false, false },
        // Two on the Forest, one on the Swamp: the Forest's {G} pays the Swamp's, whose {G} pays one of the others.
        { { "Forest", "Swamp", "Plains" }, { SrAuraCast("Wild Growth", 1), SrAuraCast("Wild Growth", 2), SrAuraCast("Utopia Sprawl", 1, 2) }, true, false },
    };
    for (const Line& l : lines)
    {
        const GameState s = SrBoard(l.lands);
        { SrArm a(heurarm::AURA_BOUND_ORDER, 1); CHECK(SrShort(s, l.casts) == l.is_short); }
        { SrArm a(heurarm::AURA_BOUND_ORDER, 0); CHECK(SrShort(s, l.casts) == l.was_short); }
    }
}

TEST_CASE("Shrines: the bound asked first by every payer, its order, and the payer's memo move no menu")
{
    std::vector<GameState> boards = SrMenuBoards();
    // Plenty of {W}, little {G}: what a late Serra's Sanctum board asks thousands of times.
    boards.push_back(SrBoard({ "Watery Grave", "Forest", "Swamp", "Serra's Sanctum", "Paradox Haze", "Honden of Infinite Rage", "Sterling Grove" },
                             { "Wild Growth", "Wild Growth", "Utopia Sprawl", "Sterling Grove" }));
    boards.push_back(SrBoard({ "Swamp", "Plains", "Sacred Foundry", "Serra's Sanctum", "Sanctum of Stone Fangs", "Sterling Grove" },
                             { "Wild Growth", "Wild Growth", "Paradox Haze" }));
    for (const GameState& s : boards)
    {
        for (const bool pre : { true, false })
        {
            std::vector<std::string> reference;
            {
                SrArm a(heurarm::AURA_BOUND_PAYERS, 0), b(heurarm::AURA_BOUND_ORDER, 0), c(heurarm::ASEXEC_XMEMO, 0);
                reference = SrMenu(s, pre);
            }
            CHECK(!reference.empty());
            for (const heurarm::Slot only : { heurarm::AURA_BOUND_PAYERS, heurarm::AURA_BOUND_ORDER, heurarm::ASEXEC_XMEMO })
            {
                SrArm a(heurarm::AURA_BOUND_PAYERS, only == heurarm::AURA_BOUND_PAYERS), b(heurarm::AURA_BOUND_ORDER, only == heurarm::AURA_BOUND_ORDER),
                      c(heurarm::ASEXEC_XMEMO, only == heurarm::ASEXEC_XMEMO);
                CHECK(SrMenu(s, pre) == reference);
            }
            SrArm a(heurarm::AURA_BOUND_PAYERS, 1), b(heurarm::AURA_BOUND_ORDER, 1), c(heurarm::ASEXEC_XMEMO, 1);
            CHECK(SrMenu(s, pre) == reference);
        }
    }
}

TEST_CASE("Human menu: a line in an order Serra's Sanctum cannot pay is refused before the walk, and no other line is")
{
    struct Seam { ~Seam() { linepay::t_split_force = -1; linepay::t_split_verify = false; } } seam;
    // The casts, off a board that makes them all.
    const std::set<std::string> cards = { "Sanctum of Tranquil Light", "Honden of Cleansing Fire", "Sanctum of Fruitful Harvest", "Sanctum of Shattered Heights" };
    const GameState wide = SrBoard({ "Plains", "Plains", "Plains", "Plains", "Plains", "Forest", "Forest", "Forest", "Mountain", "Mountain", "Mountain" },
                                   { "Sanctum of Tranquil Light", "Honden of Cleansing Fire", "Sanctum of Fruitful Harvest", "Sanctum of Shattered Heights" });
    TurnSolver::Plan all;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(wide, true)) { if (p.actions.size() == 4 && SrCasts(p) == cards) { all = p; break; } }
    REQUIRE(all.actions.size() == 4);
    int made = 0;
    linepay::t_split_refused = linepay::t_split_bad = 0;
    for (const std::vector<const char*>& lands : { std::vector<const char*>{ "Forest", "Mountain" }, { "Forest", "Mountain", "Plains" },
                                                   { "Forest", "Mountain", "Swamp", "Swamp" }, { "Forest", "Mountain", "Swamp", "Swamp", "Swamp" },
                                                   // Six lands make the two coloured casts first; the Sanctum then taps for six, and five are owed.
                                                   { "Forest", "Mountain", "Swamp", "Swamp", "Swamp", "Swamp" } })
    {
        std::vector<const char*> board = lands;
        for (const char* c : { "Serra's Sanctum", "Paradox Haze", "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Sterling Grove" }) { board.push_back(c); }
        const GameState s = SrBoard(board, { "Sanctum of Tranquil Light", "Honden of Cleansing Fire", "Sanctum of Fruitful Harvest", "Sanctum of Shattered Heights" });
        std::vector<int> order = { 0, 1, 2, 3 };
        do
        {
            TurnSolver::Plan p = all;
            p.searched_order = true;   // cast in the vector order, not the deck's cast order
            for (std::size_t k = 0; k < 4; ++k) { p.actions[k] = all.actions[static_cast<std::size_t>(order[k])]; }
            auto reached = [&](int force, bool verify)
            {
                linepay::t_split_force = force;
                linepay::t_split_verify = verify;
                TurnSolver::ClearPerGameCaches();
                GameState w = s;
                TurnSolver::ApplyPlan(w, p, true);
                std::set<std::string> down;
                for (const std::string& c : cards) { if (SrCount(w, c) != 0) { down.insert(c); } }
                return down;
            };
            const std::set<std::string> walked = reached(0, false);
            CHECK(reached(1, false) == walked);
            CHECK(reached(1, true) == walked);
            made += walked == cards ? 1 : 0;
        } while (std::next_permutation(order.begin(), order.end()));
    }
    MESSAGE("orders made in full " << made << ", refusals " << linepay::t_split_refused);
    CHECK(made > 0);
    CHECK(linepay::t_split_refused > 0);
    CHECK(linepay::t_split_bad == 0);
}

// ---- The rank order and Serra's Sanctum (MTG_GROWING_LAND_ORDER) ----------------------------------------------------
namespace
{
// Every plan of the search's menu, applied with the lever off and on: a plan the rank order makes in full must end alike,
// and none may put fewer of its named spells down. Returns how many plans only the moved order makes in full.
int SrOrderRescues(const GameState& s)
{
    int rescued = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const std::set<std::string> want = SrCasts(p);
        if (want.size() < 2) { continue; }
        GameState w[2] = { s, s };
        std::size_t made[2] = { 0, 0 };
        for (int on = 0; on < 2; ++on)
        {
            SrArm arm(heurarm::GROWING_LAND_ORDER, on);
            TurnSolver::ClearPerGameCaches();
            TurnSolver::ApplyPlan(w[on], p, true);
            for (const std::string& c : want) { made[on] += SrCount(w[on], c) != 0 ? 1 : 0; }
        }
        CHECK(made[1] >= made[0]);
        if (made[1] == want.size() && made[0] < want.size()) { ++rescued; continue; }
        REQUIRE(w[0].battlefield.size() == w[1].battlefield.size());
        for (std::size_t k = 0; k < w[0].battlefield.size(); ++k)
        {
            CHECK(w[0].battlefield[k].card.m_number == w[1].battlefield[k].card.m_number);
            CHECK(w[0].battlefield[k].tapped == w[1].battlefield[k].tapped);
        }
    }
    return rescued;
}
}   // namespace

TEST_CASE("A line Serra's Sanctum cannot pay in the rank order is cast in one it can")
{
    // Tranquil Light first taps the Sanctum for four, and three of the four are cast. Fruitful Harvest off the Forest first
    // lets it tap for five.
    CHECK(SrOrderRescues(SrBoard({ "Forest", "Mountain", "Swamp", "Swamp", "Swamp", "Swamp", "Serra's Sanctum", "Paradox Haze",
                                   "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Sterling Grove" },
                                 { "Sanctum of Tranquil Light", "Honden of Cleansing Fire", "Sanctum of Fruitful Harvest",
                                   "Sanctum of Shattered Heights" })) > 0);
    // Growth now precedes Sprawl by default, so this formerly rescued line needs no order reversal.
    CHECK(SrOrderRescues(SrBoard({ "Serra's Sanctum", "Overgrown Tomb", "Godless Shrine", "Honden of Infinite Rage", "Sphere of Safety" },
                                 { "Wild Growth", "Utopia Sprawl" })) == 0);
}

TEST_CASE("The rank order stays wherever it makes every cast, and without Serra's Sanctum nothing moves")
{
    const std::vector<const char*> hand = { "Sanctum of Tranquil Light", "Honden of Cleansing Fire", "Sanctum of Fruitful Harvest",
                                            "Sanctum of Shattered Heights" };
    // The same board with a Plains for the Sanctum; and the Sanctum with lands enough for the rank order.
    CHECK(SrOrderRescues(SrBoard({ "Forest", "Mountain", "Swamp", "Swamp", "Swamp", "Swamp", "Plains", "Paradox Haze",
                                   "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Sterling Grove" }, hand)) == 0);
    CHECK(SrOrderRescues(SrBoard({ "Forest", "Mountain", "Swamp", "Swamp", "Swamp", "Swamp", "Plains", "Serra's Sanctum", "Paradox Haze",
                                   "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Sterling Grove" }, hand)) == 0);
    CHECK(SrOrderRescues(SrBoard({ "Overgrown Tomb", "Godless Shrine", "Forest", "Honden of Infinite Rage" },
                                 { "Wild Growth", "Utopia Sprawl", "Sanctum of Tranquil Light" })) == 0);
}

// The cleanup buckets' worked boards (the bucket draft, section 5): the first three to go, re-asked after each.
TEST_CASE("Shrines cleanup buckets: the draft's boards, first three to go")
{
    auto sheds = [](GameState s, int n)
    {
        std::vector<std::string> out;
        for (int k = 0; k < n; ++k)
        {
            const std::vector<int> c = ResolveProvider(s).CleanupDiscardCandidates(s, nullptr);
            REQUIRE(c.size() == s.players[0].hand.size());
            out.push_back(s.players[0].hand[static_cast<std::size_t>(c.front())].m_name.str());
            s.players[0].hand.erase(s.players[0].hand.begin() + c.front());
        }
        return out;
    };
    using V = std::vector<std::string>;
    CHECK(sheds(SrBoard({ "Sanctum of All", "Sanctum of Calm Waters", "Sanctum of Stone Fangs", "Temple Garden", "Overgrown Tomb", "Breeding Pool", "Windswept Heath", "Utopia Sprawl" },
                        { "Sphere of Safety", "Honden of Cleansing Fire", "Sanctum of Calm Waters", "Sanctum of All", "Temple Garden", "Wild Growth", "Honden of Infinite Rage", "Paradox Haze" }), 3)
          == V{ "Sanctum of Calm Waters", "Sanctum of All", "Sphere of Safety" });
    CHECK(sheds(SrBoard({ "Temple Garden", "Breeding Pool", "Forest", "Utopia Sprawl", "Sanctum of Fruitful Harvest" },
                        { "Honden of Life's Web", "Honden of Cleansing Fire", "Honden of Night's Reach", "Sterling Grove", "Honden of Infinite Rage", "Sanctum of Stone Fangs", "Sanctum of Tranquil Light", "Paradox Haze" }), 3)
          == V{ "Honden of Cleansing Fire", "Honden of Night's Reach", "Honden of Life's Web" });
    CHECK(sheds(SrBoard({ "Temple Garden", "Overgrown Tomb", "Breeding Pool", "Wild Growth", "Wild Growth", "Sanctum of Stone Fangs", "Sanctum of Fruitful Harvest", "Sanctum of All" },
                        { "Mountain", "Island", "Temple Garden", "Serra's Sanctum", "Sanctum of Shattered Heights", "Honden of Life's Web", "Sphere of Safety", "Wild Growth" }), 3)
          == V{ "Sphere of Safety", "Island", "Temple Garden" });
    CHECK(sheds(SrBoard({ "Temple Garden", "Forest", "Wild Growth" },
                        { "Sanctum of All", "Honden of Infinite Rage", "Sanctum of Calm Waters", "Honden of Night's Reach", "Honden of Cleansing Fire", "Sanctum of Fruitful Harvest", "Honden of Life's Web", "Utopia Sprawl" }), 3)
          == V{ "Honden of Cleansing Fire", "Honden of Life's Web", "Honden of Night's Reach" });
    CHECK(sheds(SrBoard({ "Temple Garden", "Overgrown Tomb", "Breeding Pool", "Forest", "Wild Growth", "Sanctum of Fruitful Harvest" },
                        { "Sanctum of All", "Mountain", "Swamp", "Honden of Life's Web", "Honden of Cleansing Fire", "Honden of Night's Reach", "Paradox Haze", "Sanctum of Tranquil Light" }), 3)
          == V{ "Swamp", "Honden of Cleansing Fire", "Honden of Night's Reach" });
}
