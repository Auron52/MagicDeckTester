// Unit tests for the Planeswalkers deck, batch F (2026-12-26): the USER's rulings 5 and 6.
//   * Ruling 5: the lock-close gate extended to Kaya -1, Jace -1 (opponent permanents), Liliana -2 (the opponent) and
//     Elspeth -3; NOT to Nicol Bolas, Planeswalker -2 or Teferi, Time Raveler -3. The window lever
//     (MTG_PW_LOCK_CLOSE_WINDOW: 1 = this turn, 2 = by our next turn) and freeturn::LockReachableByNextTurn. Karn
//     Liberated -3 bounded only when "far off" (the two-turn predicate FALSE), whatever the window.
//   * Ruling 6: Nicol Bolas, Planeswalker +3 at our OWN land only with no opponent target and loyalty + 3 crossing the
//     ultimate's cost.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/FreeTurns.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "deck/DeckLoader.h"

#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace
{
constexpr const char* kBolasPw = "Nicol Bolas, Planeswalker";
constexpr int kOpp = opponentdeck::kNumberBase;   // the opponent's card band
const CardDefinition& FDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card FCard(const char* name, int number)
{
    Card c = FDef(name).card;
    c.m_number = number;
    return c;
}
int FPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = FCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int FPutWalker(GameState& s, const char* name, int number, int loyalty, bool activated = false)
{
    const int i = FPut(s, name, number);
    Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
    p.loyalty = loyalty;
    p.counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    p.loyalty_activated_this_turn = activated;
    return i;
}
int FPutBody(GameState& s, int number, int controller, int power, int toughness)
{
    Permanent p;
    p.card.m_name = "Test Body " + std::to_string(power) + "/" + std::to_string(toughness);
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState FBase()
{
    FDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 1226;
    return s;
}
GameState FArmed()
{
    GameState s = FBase();
    s.deck_has_free_turn   = true;
    s.opponent_plays_lands = true;
    return s;
}
int FAbility(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> FActs(const GameState& s, int walker_number, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}
// Actions of (walker, ability) aimed at an opponent permanent.
int FOppTargeted(const GameState& s, int walker_number, int ability)
{
    int n = 0;
    for (const Action& a : FActs(s, walker_number, ability))
    {
        for (const Permanent& q : s.battlefield)
        { if (q.card.m_number == a.enchant_target && q.controller_index == 1) { ++n; break; } }
    }
    return n;
}
const PlaneswalkersProvider& FProv()
{
    static const PlaneswalkersProvider prov;
    return prov;
}
// "Not close" (neither this turn nor next): the opponent holds two sure lands and four plain nonlands, three lands on the
// battlefield and a 1/1; we have no lands, nothing in hand or library.
GameState FFar()
{
    GameState s = FArmed();
    s.m_provider = &FProv();
    for (int i = 0; i < 3; ++i) { FPut(s, "Forest", kOpp + 1 + i, 1); }
    s.players[1].hand = { FCard("Forest", kOpp + 50), FCard("Island", kOpp + 51), FCard("Lightning Bolt", kOpp + 52),
                          FCard("Lightning Bolt", kOpp + 53), FCard("Lightning Bolt", kOpp + 54),
                          FCard("Lightning Bolt", kOpp + 55) };
    FPutBody(s, kOpp + 10, 1, 1, 1);
    return s;
}
// "Close this turn": the opponent's hand holds no nonland (the hand route is open); same board.
GameState FClose()
{
    GameState s = FFar();
    s.players[1].hand = { FCard("Forest", kOpp + 50) };
    return s;
}
// "Close by next turn, not this turn": Ajani Vengeant at 6, unactivated -- his -7 (every land) is payable only next turn
// (6 + 1); the opponent's hand holds two plain nonlands and no land.
GameState FNextTurn()
{
    GameState s = FArmed();
    s.m_provider = &FProv();
    FPutWalker(s, "Ajani Vengeant", 25, 6);
    for (int i = 0; i < 3; ++i) { FPut(s, "Forest", kOpp + 1 + i, 1); }
    s.players[1].hand = { FCard("Lightning Bolt", kOpp + 52), FCard("Lightning Bolt", kOpp + 53) };
    FPutBody(s, kOpp + 10, 1, 1, 1);
    return s;
}
struct WindowGuard
{
    explicit WindowGuard(int w) { PlaneswalkersProvider::SetLockCloseWindowForTest(w); }
    ~WindowGuard() { PlaneswalkersProvider::SetLockCloseWindowForTest(0); }
};
}  // namespace

TEST_CASE("Planeswalkers batch F: the window lever parses 1 / 2 and defaults to this turn")
{
    CHECK(PlaneswalkersProvider::LockCloseWindowOf(nullptr) == 1);
    CHECK(PlaneswalkersProvider::LockCloseWindowOf("") == 1);
    CHECK(PlaneswalkersProvider::LockCloseWindowOf("0") == 1);
    CHECK(PlaneswalkersProvider::LockCloseWindowOf("1") == 1);
    CHECK(PlaneswalkersProvider::LockCloseWindowOf("2") == 2);
    CHECK(PlaneswalkersProvider::LockCloseWindowOf("7") == 2);
    if (std::getenv("MTG_PW_LOCK_CLOSE_WINDOW") == nullptr) { CHECK(PlaneswalkersProvider::LockCloseWindow() == 1); }
    {
        WindowGuard g(2);
        CHECK(PlaneswalkersProvider::LockCloseWindow() == 2);
    }
    if (std::getenv("MTG_PW_LOCK_CLOSE_WINDOW") == nullptr) { CHECK(PlaneswalkersProvider::LockCloseWindow() == 1); }
}

TEST_CASE("freeturn::LockReachableByNextTurn: never FALSE on a next-turn lock, FALSE when far, covers this turn")
{
    GameState n = FBase();
    CHECK_FALSE(freeturn::LockReachableByNextTurn(n));   // not armed
    if (!FreeTurnsOn()) { return; }
    // Far: neither predicate (Chandra Nalaar at 6 can kill the 1/1 but strips no land or hand card).
    GameState far_s = FFar();
    FPutWalker(far_s, "Chandra Nalaar", 21, 6);
    CHECK_FALSE(freeturn::LockReachableThisTurn(far_s));
    CHECK_FALSE(freeturn::LockReachableByNextTurn(far_s));
    // Close this turn: both (window 2 covers window 1).
    GameState close = FClose();
    FPutWalker(close, "Chandra Nalaar", 21, 6);
    // (Without a creature remover the 1/1 alone keeps both FALSE: condition (2).)
    CHECK_FALSE(freeturn::LockReachableByNextTurn(FClose()));
    CHECK(freeturn::LockReachableThisTurn(close));
    CHECK(freeturn::LockReachableByNextTurn(close));
    // A walker's next activation at its loyalty after this turn's +: Ajani at 6 reaches -7 next turn only.
    GameState aj = FNextTurn();
    CHECK_FALSE(freeturn::LockReachableThisTurn(aj));
    CHECK(freeturn::LockReachableByNextTurn(aj));
    // ... but not if he already activated this turn (his loyalty is final for this turn: 6 next turn, no -7).
    GameState spent = FNextTurn();
    spent.battlefield[0].loyalty_activated_this_turn = true;
    CHECK_FALSE(freeturn::LockReachableByNextTurn(spent));
    // A GENUINE next-turn lock: seven lands of ours all tapped (this turn's mana spent), Doubling Season out, Nicol Bolas,
    // Planeswalker in hand. Next turn: 7 lands + a land drop = 8 mana, Bolas enters at 10 and -9s: the opponent discards
    // its whole hand and sacrifices all three lands -- locked at its next end step whatever it draws.
    GameState g = FArmed();
    FPut(g, "Doubling Season", 30);
    for (int i = 0; i < 7; ++i) { const int at = FPut(g, "Forest", 31 + i); g.battlefield[static_cast<std::size_t>(at)].tapped = true; }
    for (int i = 0; i < 3; ++i) { FPut(g, "Forest", kOpp + 1 + i, 1); }
    g.players[1].hand = { FCard("Forest", kOpp + 50), FCard("Island", kOpp + 51), FCard("Lightning Bolt", kOpp + 52),
                          FCard("Lightning Bolt", kOpp + 53) };
    g.players[0].hand.push_back(FCard(kBolasPw, 70));
    CHECK_FALSE(freeturn::LockReachableThisTurn(g));   // 0 untapped + 2 < 8: no Bolas this turn
    CHECK(freeturn::LockReachableByNextTurn(g));
    // Fail closed exactly like the one-turn bound: an unclassified nonland card in our hand.
    GameState fc = FFar();
    fc.players[0].hand.push_back(FCard("Lightning Bolt", 60));
    CHECK(freeturn::LockReachableByNextTurn(fc));
}

TEST_CASE("Planeswalkers batch F: Kaya -1, Jace -1, Liliana -2 and Elspeth -3 are gated like the batch E four")
{
    if (!FreeTurnsOn()) { return; }
    const int kaya1 = FAbility(FDef("Kaya, Orzhov Usurper"), "exile_target_nonland_permanent_mv_le");
    const int jace1 = FAbility(FDef("Jace, the Mind Sculptor"), "bounce_target_creature");
    const int lili2 = FAbility(FDef("Liliana of the Veil"), "target_player_sacrifices_creature");
    const int elsp3 = FAbility(FDef("Elspeth, Sun's Champion"), "destroy_creatures_power_ge");
    REQUIRE(kaya1 >= 0);
    REQUIRE(jace1 >= 0);
    REQUIRE(lili2 >= 0);
    REQUIRE(elsp3 >= 0);
    // One walker per state (their own strip capacities stay below the far case's margins).
    auto check_one = [&](const char* walker, int loyalty, int ability, bool player, int power) {
        CAPTURE(walker);
        GameState far_s = FFar();
        GameState close = FClose();
        for (GameState* s : { &far_s, &close })
        {
            FPutWalker(*s, walker, 20, loyalty);
            if (power >= 4) { FPutBody(*s, kOpp + 11, 1, power, power); }
        }
        REQUIRE_FALSE(freeturn::LockReachableThisTurn(far_s));
        REQUIRE(freeturn::LockReachableThisTurn(close));
        if (player)
        {
            CHECK_FALSE(FProv().OffersLoyaltyTargetPlayer(far_s, FDef(walker), ability, 1));
            CHECK(FProv().OffersLoyaltyTargetPlayer(close, FDef(walker), ability, 1));
            return;
        }
        if (power >= 4)
        {
            CHECK(FActs(far_s, 20, ability).empty());
            CHECK_FALSE(FActs(close, 20, ability).empty());
        }
        else
        {
            CHECK(FOppTargeted(far_s, 20, ability) == 0);
            CHECK(FOppTargeted(close, 20, ability) > 0);
        }
        // The engine still enumerates it (a provider prune).
        GameState raw = far_s;
        raw.m_provider = nullptr;
        CHECK_FALSE(FActs(raw, 20, ability).empty());
    };
    check_one("Kaya, Orzhov Usurper", 3, kaya1, false, 0);
    check_one("Jace, the Mind Sculptor", 3, jace1, false, 0);
    check_one("Liliana of the Veil", 3, lili2, true, 0);
    check_one("Elspeth, Sun's Champion", 4, elsp3, false, 4);
}

TEST_CASE("Planeswalkers batch F: the window lever opens the gate on a by-next-turn lock")
{
    if (!FreeTurnsOn()) { return; }
    const int jace1 = FAbility(FDef("Jace, the Mind Sculptor"), "bounce_target_creature");
    const int lili2 = FAbility(FDef("Liliana of the Veil"), "target_player_sacrifices_creature");
    GameState s = FNextTurn();
    FPutWalker(s, "Jace, the Mind Sculptor", 20, 3);
    REQUIRE_FALSE(freeturn::LockReachableThisTurn(s));
    REQUIRE(freeturn::LockReachableByNextTurn(s));
    {
        WindowGuard g(1);
        CHECK(FOppTargeted(s, 20, jace1) == 0);
        CHECK_FALSE(FProv().OffersLoyaltyTargetPlayer(s, FDef("Liliana of the Veil"), lili2, 1));
    }
    {
        WindowGuard g(2);
        CHECK(FOppTargeted(s, 20, jace1) > 0);
        CHECK(FProv().OffersLoyaltyTargetPlayer(s, FDef("Liliana of the Veil"), lili2, 1));
    }
    // Far stays closed at window 2.
    GameState far_s = FFar();
    FPutWalker(far_s, "Jace, the Mind Sculptor", 20, 3);
    {
        WindowGuard g(2);
        CHECK(FOppTargeted(far_s, 20, jace1) == 0);
    }
}

TEST_CASE("Planeswalkers batch F: Karn -3 is bounded only when the lock is far off, whatever the window")
{
    if (!FreeTurnsOn()) { return; }
    const int karn3 = FAbility(FDef("Karn Liberated"), "exile_target_permanent");
    REQUIRE(karn3 >= 0);
    // Far: Karn at 6 (+4 twice and -3 once still leave the opponent a sure land and a nonland, three lands).
    GameState far_s = FFar();
    FPutWalker(far_s, "Karn Liberated", 20, 6);
    REQUIRE_FALSE(freeturn::LockReachableByNextTurn(far_s));
    {
        WindowGuard g(2);
        CHECK(FOppTargeted(far_s, 20, karn3) == 0);
    }
    GameState raw = far_s;
    raw.m_provider = nullptr;
    CHECK(FOppTargeted(raw, 20, karn3) > 0);   // the engine enumerates it
    // By next turn (not this turn): offered at window 1 too.
    GameState nt = FNextTurn();
    FPutWalker(nt, "Karn Liberated", 20, 6);
    REQUIRE_FALSE(freeturn::LockReachableThisTurn(nt));
    REQUIRE(freeturn::LockReachableByNextTurn(nt));
    {
        WindowGuard g(1);
        CHECK(FOppTargeted(nt, 20, karn3) > 0);
    }
}

TEST_CASE("Planeswalkers batch F: Bolas, Planeswalker -2 and Teferi, Time Raveler -3 are NOT gated")
{
    if (!FreeTurnsOn()) { return; }
    const int bolas2 = FAbility(FDef(kBolasPw), "gain_control_target_creature");
    const int tef3 = FAbility(FDef("Teferi, Time Raveler"), "bounce_up_to_one_art_cre_ench_draw");
    GameState b = FFar();
    FPutWalker(b, kBolasPw, 20, 5);
    REQUIRE_FALSE(freeturn::LockReachableByNextTurn(b));
    CHECK(FOppTargeted(b, 20, bolas2) > 0);
    GameState t = FFar();
    FPutWalker(t, "Teferi, Time Raveler", 20, 4);
    REQUIRE_FALSE(freeturn::LockReachableByNextTurn(t));
    CHECK(FOppTargeted(t, 20, tef3) > 0);
}

namespace
{
// The +3's targets, in emission (search) order.
std::vector<int> FPlusTargets(const GameState& s, int ability)
{
    std::vector<int> out;
    for (const Action& a : FActs(s, 20, ability)) { out.push_back(a.enchant_target); }
    return out;
}
GameState FBolasBoard(int loyalty)
{
    GameState s = FBase();
    s.m_provider = &FProv();
    FPutWalker(s, kBolasPw, 20, loyalty);
    FPutBody(s, kOpp + 10, 1, 1, 1);   // an opponent CREATURE is no +3 target
    return s;
}
}  // namespace

TEST_CASE("Planeswalkers batch F: Bolas, Planeswalker +3 at our own permanent only to reach the ultimate next turn")
{
    const CardDefinition& bolas = FDef(kBolasPw);
    const int plus3 = FAbility(bolas, "destroy_target_noncreature_permanent");
    REQUIRE(plus3 >= 0);
    auto board = [&](int loyalty) {
        GameState s = FBolasBoard(loyalty);
        FPut(s, "Forest", 31);
        FPut(s, "Forest", 32);   // the same class as 31
        FPut(s, "Island", 33);
        return s;
    };
    // Loyalty 6, 7, 8: +3 reaches 9 -> own classes: the covered Forest first (tier 0), then the Island (its blue is ours
    // alone: tier 1). Two kept, searched.
    for (int l : { 6, 7, 8 })
    {
        CAPTURE(l);
        const std::vector<int> t = FPlusTargets(board(l), plus3);
        REQUIRE(t.size() == 2);
        CHECK((t[0] == 31 || t[0] == 32));
        CHECK(t[1] == 33);
    }
    // Loyalty 5 (+3 = 8) and 9 (already there): no own target, so no +3 at all.
    CHECK(FActs(board(5), 20, plus3).empty());
    CHECK(FActs(board(9), 20, plus3).empty());
    // An opponent noncreature permanent exists: only it (no own target), whatever the loyalty.
    GameState o = board(6);
    FPut(o, "Forest", kOpp + 1, 1);
    const std::vector<int> to = FPlusTargets(o, plus3);
    REQUIRE(to.size() == 1);
    CHECK(to[0] == kOpp + 1);
    // Without the provider (the generic default): own targets stay human play only.
    GameState raw = board(6);
    raw.m_provider = nullptr;
    CHECK(FActs(raw, 20, plus3).empty());
    // The other abilities never qualify.
    CHECK(FProv().OwnPermanentLoyaltyTargets(board(6), bolas, FAbility(bolas, "gain_control_target_creature"), 6, { 31 }).empty());
    // Five Colour (runs Bolas, Planeswalker) is not routed to this provider: its +3 is unchanged.
    const Decklist five = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Five Colour/Five Colour.cod"));
    const DecisionProvider& fp = DetectDecisionProvider(five);
    CHECK(std::string(fp.Name()) != "Planeswalkers");
    CHECK(fp.OwnPermanentLoyaltyTargets(board(6), bolas, plus3, 6, { 31, 33 }).empty());
}

TEST_CASE("Planeswalkers batch F: the own +3 target order -- not needed first, fewer colours, a needed colour kept")
{
    const int plus3 = FAbility(FDef(kBolasPw), "destroy_target_noncreature_permanent");
    // Fewer colours first: Selesnya Sanctuary (G/W, both covered) ranks after the covered Forest and Plains.
    GameState a = FBolasBoard(6);
    FPut(a, "Selesnya Sanctuary", 30);
    FPut(a, "Forest", 31);
    FPut(a, "Island", 33);
    FPut(a, "Plains", 34);
    CHECK(FPlusTargets(a, plus3) == std::vector<int>{ 31, 34 });
    // A held walker's colour is protected: Jace ({2}{U}{U}) in hand and the Island our only blue -> the Island is pruned.
    GameState b = FBolasBoard(6);
    FPut(b, "Forest", 31);
    FPut(b, "Forest", 32);
    FPut(b, "Island", 33);
    b.players[0].hand.push_back(FCard("Jace, the Mind Sculptor", 60));
    const std::vector<int> tb = FPlusTargets(b, plus3);
    REQUIRE(tb.size() == 1);
    CHECK((tb[0] == 31 || tb[0] == 32));
    // ... and when EVERY candidate strands a needed colour, the cheapest to lose still stays (one option).
    GameState c = FBolasBoard(6);
    FPut(c, "Island", 33);
    c.players[0].hand.push_back(FCard("Jace, the Mind Sculptor", 60));
    CHECK(FPlusTargets(c, plus3) == std::vector<int>{ 33 });
    // A permanent we need (Doubling Season) is not offered beside a land.
    GameState d = FBolasBoard(6);
    FPut(d, "Doubling Season", 35);
    FPut(d, "Forest", 31);
    CHECK(FPlusTargets(d, plus3) == std::vector<int>{ 31 });
    // ... but it is the one option when it is all there is.
    GameState d2 = FBolasBoard(6);
    FPut(d2, "Doubling Season", 35);
    CHECK(FPlusTargets(d2, plus3) == std::vector<int>{ 35 });
}

TEST_CASE("Planeswalkers batch F: Oath of Nissa as an own +3 target -- the general rule; a copy in hand is not enough")
{
    const int plus3 = FAbility(FDef(kBolasPw), "destroy_target_noncreature_permanent");
    // Jace ({2}{U}{U}) in hand and NO blue source but the Oath's any-colour mana: the on-board Oath is needed -> kept, a
    // Forest goes.
    GameState c = FBolasBoard(6);
    FPut(c, "Forest", 31);
    FPut(c, "Forest", 32);
    FPut(c, "Oath of Nissa", 36);
    c.players[0].hand.push_back(FCard("Jace, the Mind Sculptor", 60));
    const std::vector<int> tc = FPlusTargets(c, plus3);
    REQUIRE(tc.size() == 1);
    CHECK((tc[0] == 31 || tc[0] == 32));
    // A second Oath of Nissa in HAND (USER 2026-12-26: "extra Oath of Nissa go after Bolas' ability"): a plan that casts
    // it runs the cast after the +3, so the on-board Oath class is PREPENDED (searched first); the general rule's class
    // stays behind it (a plan that does not recast the Oath is still composed and scored).
    GameState e = c;
    e.players[0].hand.push_back(FCard("Oath of Nissa", 61));
    const std::vector<int> te = FPlusTargets(e, plus3);
    REQUIRE(te.size() == 2);
    CHECK(te[0] == 36);
    CHECK(te[1] == tc[0]);
    // Not needed (Jace's blue paid by our Island): a permanent we don't need (tier 0) producing no colour, so it leads
    // the covered Forest by the fewer-colours rule.
    GameState b = c;
    FPut(b, "Island", 33);
    const std::vector<int> tb = FPlusTargets(b, plus3);
    REQUIRE(tb.size() == 2);
    CHECK(tb[0] == 36);
    CHECK((tb[1] == 31 || tb[1] == 32));
}

extern thread_local std::vector<std::string>* g_line_order_capture;

namespace
{
// The candidate actions of `s` matching a predicate (the first match).
Action FFindAct(const GameState& s, const std::function<bool(const Action&)>& pred)
{
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true)) { if (pred(a)) { return a; } }
    FAIL("no such candidate action");
    return Action{};
}
// The executed line order of `plan` applied to `s` (TurnSolver::ApplyPlan, the one applier).
std::vector<std::string> FApplyOrder(GameState& s, const TurnSolver::Plan& plan)
{
    std::vector<std::string> order;
    g_line_order_capture = &order;
    TurnSolver::ApplyPlan(s, plan, true);
    g_line_order_capture = nullptr;
    return order;
}
int FIndexOf(const std::vector<std::string>& v, const std::string& prefix)
{
    for (std::size_t i = 0; i < v.size(); ++i) { if (v[i].rfind(prefix, 0) == 0) { return static_cast<int>(i); } }
    return -1;
}
int FCountOnBoard(const GameState& s, const char* name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name == name) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("Planeswalkers batch F: the extra Oath of Nissa is cast after Bolas' +3; the first Oath before the activations")
{
    const CardDefinition& bolas = FDef(kBolasPw);
    const int plus3 = FAbility(bolas, "destroy_target_noncreature_permanent");
    REQUIRE(plus3 >= 0);
    REQUIRE(FProv().DefersCastsPastActivations());
    auto lib = [](GameState& s) {
        for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(FCard("Forest", 80 + i)); }
    };
    // EXTRA: an Oath of Nissa (36) on board, a copy (61) in hand, Bolas at 6 with no opponent noncreature permanent.
    {
        GameState s = FBolasBoard(6);
        FPut(s, "Forest", 31);
        FPut(s, "Island", 33);
        FPut(s, "Oath of Nissa", 36);
        s.players[0].hand.push_back(FCard("Oath of Nissa", 61));
        lib(s);
        const Action cast = FFindAct(s, [](const Action& a) {
            return a.kind == Action::Kind::CastFromHand && a.card_name == "Oath of Nissa"; });
        const Action act = FFindAct(s, [&](const Action& a) {
            return a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 20 && a.loyalty_ability == plus3
                && a.enchant_target == 36; });
        CHECK(FProv().CastFollowsActivation(s, FDef("Oath of Nissa"), act));
        TurnSolver::Plan plan;
        plan.actions = { cast, act };   // the cast section's order: the cast first
        const std::vector<std::string> order = FApplyOrder(s, plan);
        std::string tr;
        for (const std::string& o : order) { tr += o + "; "; }
        INFO("order=" << tr);
        const int ia = FIndexOf(order, "activate Nicol Bolas"), ic = FIndexOf(order, "cast Oath of Nissa");
        REQUIRE(ia >= 0);
        REQUIRE(ic >= 0);
        CHECK(ia < ic);                                   // the +3 first, then the cast
        CHECK(FIndexOf(order, "cast Oath of Nissa") == static_cast<int>(order.size()) - 1);   // noted once, where it ran
        int bolas_loyalty = -1;
        bool old_gone = true, new_in = false;
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number == 20) { bolas_loyalty = p.loyalty; }
            if (p.card.m_number == 36) { old_gone = false; }
            if (p.card.m_number == 61) { new_in = true; }
        }
        CHECK(bolas_loyalty == 9);
        CHECK(old_gone);                                  // the +3 took the on-board Oath ...
        CHECK(new_in);                                    // ... and the cast copy replaced it (no legend-rule loss)
        CHECK(FCountOnBoard(s, "Oath of Nissa") == 1);
    }
    // FIRST: no Oath on board; the same plan shape with the +3 at a Forest -> the cast stays before the activation.
    {
        GameState s = FBolasBoard(6);
        FPut(s, "Forest", 31);
        FPut(s, "Forest", 32);
        FPut(s, "Island", 33);
        s.players[0].hand.push_back(FCard("Oath of Nissa", 61));
        lib(s);
        const Action cast = FFindAct(s, [](const Action& a) {
            return a.kind == Action::Kind::CastFromHand && a.card_name == "Oath of Nissa"; });
        const Action act = FFindAct(s, [&](const Action& a) {
            return a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 20 && a.loyalty_ability == plus3; });
        CHECK_FALSE(FProv().CastFollowsActivation(s, FDef("Oath of Nissa"), act));
        TurnSolver::Plan plan;
        plan.actions = { cast, act };
        const std::vector<std::string> order = FApplyOrder(s, plan);
        std::string tr;
        for (const std::string& o : order) { tr += o + "; "; }
        INFO("order=" << tr);
        const int ia = FIndexOf(order, "activate Nicol Bolas"), ic = FIndexOf(order, "cast Oath of Nissa");
        REQUIRE(ia >= 0);
        REQUIRE(ic >= 0);
        CHECK(ic < ia);
        CHECK(FCountOnBoard(s, "Oath of Nissa") == 1);
    }
    // Inert elsewhere: the generic provider and Five Colour (which runs Bolas, Planeswalker) defer nothing.
    const Decklist five = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Five Colour/Five Colour.cod"));
    const DecisionProvider& fp = DetectDecisionProvider(five);
    CHECK_FALSE(fp.DefersCastsPastActivations());
    GameState g = FBolasBoard(6);
    FPut(g, "Oath of Nissa", 36);
    Action loy;
    loy.kind = Action::Kind::ActivateLoyalty;
    loy.sac_source_id = 20;
    CHECK_FALSE(fp.CastFollowsActivation(g, FDef("Oath of Nissa"), loy));
}

TEST_CASE("Planeswalkers batch G: the window lever's per-job override (pooled A/B arms)")
{
    PlaneswalkersProvider::SetLockCloseWindowForTest(0);   // the flag path, not the test override
    const std::int8_t saved = heurarm::t_arm[heurarm::PW_LOCK_CLOSE_WINDOW];
    const int env_window = PlaneswalkersProvider::LockCloseWindow();
    heurarm::t_arm[heurarm::PW_LOCK_CLOSE_WINDOW] = 1;
    CHECK(PlaneswalkersProvider::LockCloseWindow() == 2);
    heurarm::t_arm[heurarm::PW_LOCK_CLOSE_WINDOW] = 0;
    CHECK(PlaneswalkersProvider::LockCloseWindow() == 1);
    heurarm::t_arm[heurarm::PW_LOCK_CLOSE_WINDOW] = -1;
    CHECK(PlaneswalkersProvider::LockCloseWindow() == env_window);
    heurarm::t_arm[heurarm::PW_LOCK_CLOSE_WINDOW] = saved;
    CHECK(heurarm::SlotOf("MTG_PW_LOCK_CLOSE_WINDOW") == heurarm::PW_LOCK_CLOSE_WINDOW);
    CHECK(heurarm::SlotOf("MTG_PW_EXTRA_OATH_LATE") == heurarm::PW_EXTRA_OATH_LATE);
}
