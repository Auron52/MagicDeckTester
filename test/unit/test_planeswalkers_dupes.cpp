// Unit tests for the Planeswalkers deck, 2026-12-27: the USER's rulings on duplicates.
//   * Ruling 17 (MTG_PW_OATH_REPLACE_LATE): the extra Oath of Nissa waits for Nicol Bolas, Planeswalker's +3 only, and with
//     no +3 in the plan it is cast LAST in the cast section ("we do most of the casting with the existing Oath and then
//     replace it later in the line whether or not Bolas chooses to take advantage").
//   * Duplicate walkers (MTG_PW_DUP_WALKER_LATE): "Duplicates should be played after the first ones have used their
//     ability." The legend-rule keep stays SEARCHED; a Doubling Season entry that ultimates on landing stays findable; the
//     old copy's abilities are ORDERED largest affordable minus first while a copy is in hand ("Usually when you are
//     replacing a walker with a new one from hand you want to use the most impactful ability you can, often a minus
//     ability of some sort. This is because their counters don't matter anymore."); the playout keep prefers the copy
//     that can still activate. The list's duplicates: "It is just Ral, Teferi, Oko and Ajani."
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{
constexpr const char* kBolas = "Nicol Bolas, Planeswalker";
constexpr int kOpp = opponentdeck::kNumberBase;
const CardDefinition& DDef(const char* name)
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
Card DCard(const char* name, int number)
{
    Card c = DDef(name).card;
    c.m_number = number;
    return c;
}
int DPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = DCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int DPutWalker(GameState& s, const char* name, int number, int loyalty, bool activated = false)
{
    const int i = DPut(s, name, number);
    Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
    p.loyalty = loyalty;
    p.counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    p.loyalty_activated_this_turn = activated;
    return i;
}
void DPutBody(GameState& s, int number, int controller, int power, int toughness)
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
}
const PlaneswalkersProvider& DProv()
{
    static const PlaneswalkersProvider prov;
    return prov;
}
GameState DBase()
{
    DDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 1227;
    s.m_provider          = &DProv();
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(DCard("Forest", 80 + i)); }
    return s;
}
int DAbility(const CardDefinition& d, int delta)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].delta == delta) { return i; } }
    return -1;
}
int DAbilityByEffect(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
struct DArm   // a per-job lever override for the scope of a block
{
    heurarm::Slot slot;
    std::int8_t saved;
    DArm(heurarm::Slot s, int on) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = static_cast<std::int8_t>(on); }
    ~DArm() { heurarm::t_arm[slot] = saved; }
};
struct DSearched
{
    bool saved;
    DSearched() : saved(g_searched_play) { TurnSolver::SetSearchedPlay(true); }
    ~DSearched() { TurnSolver::SetSearchedPlay(saved); }
};
std::vector<Action> DCollect(const GameState& s, const std::function<bool(const Action&)>& pred)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true)) { if (pred(a)) { out.push_back(a); } }
    return out;
}
Action DFind(const GameState& s, const std::function<bool(const Action&)>& pred)
{
    const std::vector<Action> v = DCollect(s, pred);
    REQUIRE_MESSAGE(!v.empty(), "no such candidate action");
    return v.front();
}
std::vector<std::string> DApplyOrder(GameState& s, const TurnSolver::Plan& plan)
{
    std::vector<std::string> order;
    g_line_order_capture = &order;
    TurnSolver::ApplyPlan(s, plan, true);
    g_line_order_capture = nullptr;
    return order;
}
int DIndexOf(const std::vector<std::string>& v, const std::string& prefix)
{
    for (std::size_t i = 0; i < v.size(); ++i) { if (v[i].rfind(prefix, 0) == 0) { return static_cast<int>(i); } }
    return -1;
}
std::string DJoin(const std::vector<std::string>& v)
{
    std::string t;
    for (const std::string& o : v) { t += o + "; "; }
    return t;
}
const Permanent* DFindPerm(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int DCount(const GameState& s, const char* name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name == name) { ++n; } }
    return n;
}
// Ral Zarek (20, loyalty `loyalty`) on board, a second Ral (61) in hand, Islands + Mountains to cast it.
GameState DRalBoard(int loyalty, bool doubling_season = false)
{
    GameState s = DBase();
    DPutWalker(s, "Ral Zarek", 20, loyalty);
    DPut(s, "Island", 31);
    DPut(s, "Island", 32);
    DPut(s, "Mountain", 33);
    DPut(s, "Mountain", 34);
    if (doubling_season)
    {
        for (int i = 0; i < 5; ++i) { DPut(s, "Forest", 40 + i); }
        DPut(s, "Doubling Season", 50);
    }
    s.players[0].hand.push_back(DCard("Ral Zarek", 61));
    return s;
}
}  // namespace

TEST_CASE("Planeswalkers dupes: a duplicate walker is cast after the on-board copy's activation; the keep stays searched")
{
    const CardDefinition& ral = DDef("Ral Zarek");
    const int minus2 = DAbility(ral, -2);
    REQUIRE(minus2 >= 0);
    REQUIRE(PlaneswalkersProvider::DupWalkerLateOn());
    REQUIRE(DProv().DefersCastsPastActivations());
    GameState s = DRalBoard(4);
    // The legend-rule keep is SEARCHED (CollectActions' LEGEND-KEEP pass): both answers are on the menu.
    {
        DSearched on;
        const std::vector<Action> casts = DCollect(s, [](const Action& a) {
            return a.kind == Action::Kind::CastFromHand && a.card_name == "Ral Zarek"; });
        bool keep_old = false, keep_new = false;
        for (const Action& a : casts) { keep_old |= a.legend_keep == 1; keep_new |= a.legend_keep == 2; }
        CHECK(keep_old);
        CHECK(keep_new);
    }
    const Action act = DFind(s, [&](const Action& a) {
        return a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 20 && a.loyalty_ability == minus2
            && a.player_target == 1; });
    CHECK(DProv().CastFollowsActivation(s, ral, act));
    // Another walker's activation is no anchor; a different walker in hand is no duplicate.
    {
        GameState t = s;
        DPutWalker(t, "Teferi, Time Raveler", 22, 4);
        Action other = act;
        other.sac_source_id = 22;
        CHECK_FALSE(DProv().CastFollowsActivation(t, ral, other));
        CHECK_FALSE(DProv().CastFollowsActivation(t, DDef("Teferi, Time Raveler"), act));
    }
    Action cast;
    {
        DSearched on;
        cast = DFind(s, [](const Action& a) {
            return a.kind == Action::Kind::CastFromHand && a.card_name == "Ral Zarek" && a.legend_keep == 2
                && a.loyalty_ability < 0; });
    }
    // Lever ON: the old Ral's -2 first, then the new Ral, which survives the legend rule (keep newest) fresh.
    {
        GameState g = s;
        TurnSolver::Plan plan;
        plan.actions = { cast, act };   // the cast section's order: the cast first
        const std::vector<std::string> order = DApplyOrder(g, plan);
        INFO("order=" << DJoin(order));
        const int ia = DIndexOf(order, "activate Ral Zarek"), ic = DIndexOf(order, "cast Ral Zarek");
        REQUIRE(ia >= 0);
        REQUIRE(ic >= 0);
        CHECK(ia < ic);
        CHECK(g.players[1].life == 17);           // the old copy's -2 hit the opponent
        CHECK(DCount(g, "Ral Zarek") == 1);
        const Permanent* fresh = DFindPerm(g, 61);
        REQUIRE(fresh != nullptr);                // the new copy was kept ...
        CHECK(fresh->loyalty == 4);
        CHECK_FALSE(fresh->loyalty_activated_this_turn);   // ... and is a new object: it may still activate
        CHECK(DFindPerm(g, 20) == nullptr);
    }
    // Lever OFF: the cast stays in the cast section; keeping the newest bins the old copy before it can activate.
    {
        DArm off(heurarm::PW_DUP_WALKER_LATE, 0);
        CHECK_FALSE(DProv().CastFollowsActivation(s, ral, act));
        GameState g = s;
        TurnSolver::Plan plan;
        plan.actions = { cast, act };
        const std::vector<std::string> order = DApplyOrder(g, plan);
        INFO("order=" << DJoin(order));
        const int ic = DIndexOf(order, "cast Ral Zarek");
        REQUIRE(ic >= 0);
        const int ia = DIndexOf(order, "activate Ral Zarek");
        CHECK((ia < 0 || ic < ia));
        CHECK(g.players[1].life == 20);           // the old copy never got its -2
    }
}

TEST_CASE("Planeswalkers dupes: under Doubling Season the new copy's ultimate on landing stays findable, after the old copy")
{
    const CardDefinition& ral = DDef("Ral Zarek");
    const int minus7 = DAbility(ral, -7);
    const int minus2 = DAbility(ral, -2);
    REQUIRE(minus7 >= 0);
    GameState s = DRalBoard(4, /*doubling_season=*/true);
    DSearched on;
    const std::vector<Action> ult = DCollect(s, [&](const Action& a) {
        return a.kind == Action::Kind::CastFromHand && a.card_name == "Ral Zarek" && a.loyalty_ability == minus7; });
    REQUIRE_FALSE(ult.empty());                   // the cast + ultimate variant (Ral enters at 8 under one Season)
    bool keep_new = false;
    for (const Action& a : ult) { keep_new |= a.legend_keep == 2; }
    REQUIRE(keep_new);
    Action cast;
    for (const Action& a : ult) { if (a.legend_keep == 2) { cast = a; break; } }
    const Action act = DFind(s, [&](const Action& a) {
        return a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 20 && a.loyalty_ability == minus2
            && a.player_target == 1; });
    GameState g = s;
    TurnSolver::Plan plan;
    plan.actions = { cast, act };
    const std::vector<std::string> order = DApplyOrder(g, plan);
    INFO("order=" << DJoin(order));
    const int ia = DIndexOf(order, "activate Ral Zarek"), ic = DIndexOf(order, "cast Ral Zarek");
    REQUIRE(ia >= 0);
    REQUIRE(ic >= 0);
    CHECK(ia < ic);
    CHECK(g.players[1].life == 17);
    CHECK(DFindPerm(g, 20) == nullptr);           // the old copy gave way to the new one
    const Permanent* fresh = DFindPerm(g, 61);
    if (fresh != nullptr)
    {
        CHECK(fresh->loyalty == 1);               // entered at 8 (doubled), paid 7
        CHECK(fresh->loyalty_activated_this_turn);
    }
}

TEST_CASE("Planeswalkers dupes: the old copy orders its largest affordable minus first while a copy is in hand (Ral, Teferi, Oko, Ajani)")
{
    REQUIRE(DProv().OrdersCollectedActions());
    // (walker, loyalty) for the list's four duplicates. Ajani at 7 can afford his ultimate.
    const std::vector<std::pair<const char*, int>> walkers = {
        { "Ral Zarek", 4 }, { "Teferi, Time Raveler", 4 }, { "Oko, Thief of Crowns", 4 }, { "Ajani Vengeant", 7 } };
    for (const auto& w : walkers)
    {
        const std::string wname = w.first;
        CAPTURE(wname);
        const CardDefinition& d = DDef(w.first);
        GameState s = DBase();
        DPutWalker(s, w.first, 20, w.second);
        DPut(s, "Island", 31);
        s.battlefield.back().tapped = true;       // Ral +1's untap target
        DPutBody(s, kOpp + 10, 1, 2, 2);          // an opponent creature (Teferi -3's target)
        DPutBody(s, 70, 0, 1, 1);                 // our 1/1 (Oko +1's Elk target)
        DPut(s, "Forest", kOpp + 11, 1);
        auto opts = [&](const GameState& g) {
            return DCollect(g, [](const Action& a) { return a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 20; }); };
        // No copy in hand: the generic scores (the baseline).
        const std::vector<Action> base = opts(s);
        std::string menu;
        for (const Action& a : base) { menu += std::to_string(a.loyalty_ability) + "/" + std::to_string(a.eval) + " "; }
        INFO("menu=" << menu);
        REQUIRE(base.size() >= 2);
        // A copy in hand: every option is still there (an ORDER, never a removal) ...
        GameState h = s;
        h.players[0].hand.push_back(DCard(w.first, 61));
        const std::vector<Action> ordered = opts(h);
        CHECK(ordered.size() == base.size());
        // ... and every option of a more negative loyalty cost scores above every option of a less negative one.
        for (const Action& x : ordered)
        {
            for (const Action& y : ordered)
            {
                const int dx = d.params.loyalty_abilities[static_cast<std::size_t>(x.loyalty_ability)].delta;
                const int dy = d.params.loyalty_abilities[static_cast<std::size_t>(y.loyalty_ability)].delta;
                if (dx < dy) { CHECK(x.eval > y.eval); }
            }
        }
        // Lever OFF: the generic scores, unchanged by the copy in hand.
        {
            DArm off(heurarm::PW_DUP_WALKER_LATE, 0);
            const std::vector<Action> plain = opts(h);
            REQUIRE(plain.size() == base.size());
            for (std::size_t i = 0; i < plain.size(); ++i) { CHECK(plain[i].eval == base[i].eval); }
        }
    }
    // Ajani at 7: the ultimate leads, then -2, then +1.
    {
        const CardDefinition& aj = DDef("Ajani Vengeant");
        GameState s = DBase();
        DPutWalker(s, "Ajani Vengeant", 20, 7);
        DPut(s, "Forest", kOpp + 11, 1);
        s.players[0].hand.push_back(DCard("Ajani Vengeant", 61));
        int best_ult = -1, best_m2 = -1, best_p1 = -1;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind != Action::Kind::ActivateLoyalty || a.sac_source_id != 20) { continue; }
            const int dl = aj.params.loyalty_abilities[static_cast<std::size_t>(a.loyalty_ability)].delta;
            int& slot = dl == -7 ? best_ult : dl == -2 ? best_m2 : best_p1;
            slot = std::max(slot, a.eval);
        }
        REQUIRE(best_ult > 0);
        REQUIRE(best_m2 > 0);
        REQUIRE(best_p1 > 0);
        CHECK(best_ult > best_m2);
        CHECK(best_m2 > best_p1);
    }
}

TEST_CASE("Planeswalkers dupes: the playout legend keep prefers the copy that can still activate, then loyalty")
{
    GameState s = DBase();
    const int old_i = DPutWalker(s, "Teferi, Time Raveler", 20, 5, /*activated=*/true);
    const int new_i = DPutWalker(s, "Teferi, Time Raveler", 61, 4);
    const std::vector<int> dup = { old_i, new_i };
    CHECK(DProv().LegendKeepIndex(s, 0, dup) == new_i);      // the old one spent its ability this turn
    s.battlefield[static_cast<std::size_t>(old_i)].loyalty_activated_this_turn = false;
    CHECK(DProv().LegendKeepIndex(s, 0, dup) == old_i);      // neither spent: the most loyalty
    s.battlefield[static_cast<std::size_t>(old_i)].loyalty = 4;
    CHECK(DProv().LegendKeepIndex(s, 0, dup) == old_i);      // a tie: the oldest
    s.battlefield[static_cast<std::size_t>(old_i)].loyalty_activated_this_turn = true;
    {
        DArm off(heurarm::PW_DUP_WALKER_LATE, 0);
        CHECK(DProv().LegendKeepIndex(s, 0, dup) == old_i);  // lever off: the base rule (oldest)
    }
    // Oath of Nissa copies (interchangeable): the oldest.
    GameState o = DBase();
    const int o1 = DPut(o, "Oath of Nissa", 36);
    const int o2 = DPut(o, "Oath of Nissa", 61);
    CHECK(DProv().LegendKeepIndex(o, 0, { o1, o2 }) == o1);
}

TEST_CASE("Planeswalkers ruling 17: the extra Oath of Nissa waits for Bolas' +3 only; otherwise it is cast last in the cast section")
{
    const CardDefinition& bolas = DDef(kBolas);
    const CardDefinition& oath = DDef("Oath of Nissa");
    const int plus3 = DAbilityByEffect(bolas, "destroy_target_noncreature_permanent");
    const int minus2 = DAbilityByEffect(bolas, "gain_control_target_creature");
    REQUIRE(plus3 >= 0);
    REQUIRE(minus2 >= 0);
    REQUIRE(PlaneswalkersProvider::OathReplaceLateOn());
    // Bolas at 6 with an opponent creature (the -2's target), an Oath on board, a copy in hand.
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 6);
    DPutBody(s, kOpp + 10, 1, 1, 1);
    DPut(s, "Forest", 31);
    DPut(s, "Island", 33);
    DPut(s, "Oath of Nissa", 36);
    s.players[0].hand.push_back(DCard("Oath of Nissa", 61));
    Action m2;
    m2.kind = Action::Kind::ActivateLoyalty;
    m2.card_name = bolas.card.m_name;
    m2.sac_source_id = 20;
    m2.loyalty_ability = minus2;
    Action p3 = m2;
    p3.loyalty_ability = plus3;
    CHECK(DProv().CastFollowsActivation(s, oath, p3));        // the +3: the hold
    CHECK_FALSE(DProv().CastFollowsActivation(s, oath, m2));  // the -2: no longer an anchor
    CHECK(DProv().CastGoesLastInCastSection(s, oath));        // ... the cast goes last in the cast section instead
    {
        DArm off(heurarm::PW_OATH_REPLACE_LATE, 0);           // batch G: any of Bolas' abilities, no section-end hold
        CHECK(DProv().CastFollowsActivation(s, oath, m2));
        CHECK_FALSE(DProv().CastGoesLastInCastSection(s, oath));
    }
    {
        DArm off(heurarm::PW_EXTRA_OATH_LATE, 0);             // the parent lever off: neither
        CHECK_FALSE(DProv().CastFollowsActivation(s, oath, p3));
        CHECK_FALSE(DProv().CastGoesLastInCastSection(s, oath));
    }
    // The first Oath (none on board) is never held.
    {
        GameState f = s;
        f.battlefield.erase(std::remove_if(f.battlefield.begin(), f.battlefield.end(),
                                           [](const Permanent& p) { return p.card.m_number == 36; }), f.battlefield.end());
        CHECK_FALSE(DProv().CastFollowsActivation(f, oath, p3));
        CHECK_FALSE(DProv().CastGoesLastInCastSection(f, oath));
    }
    // Applied, with the -2 in the plan: the Oath is cast in the cast section (before the -2), not after it.
    {
        const Action cast = DFind(s, [](const Action& a) {
            return a.kind == Action::Kind::CastFromHand && a.card_name == "Oath of Nissa"; });
        const Action act = DFind(s, [&](const Action& a) {
            return a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 20 && a.loyalty_ability == minus2; });
        for (int arm : { 1, 0 })
        {
            CAPTURE(arm);
            DArm lever(heurarm::PW_OATH_REPLACE_LATE, arm);
            GameState g = s;
            TurnSolver::Plan plan;
            plan.actions = { cast, act };
            const std::vector<std::string> order = DApplyOrder(g, plan);
            INFO("order=" << DJoin(order));
            const int ia = DIndexOf(order, "activate Nicol Bolas"), ic = DIndexOf(order, "cast Oath of Nissa");
            REQUIRE(ia >= 0);
            REQUIRE(ic >= 0);
            if (arm == 1) { CHECK(ic < ia); } else { CHECK(ia < ic); }
            CHECK(DCount(g, "Oath of Nissa") == 1);
        }
    }
}

TEST_CASE("Planeswalkers ruling 17: with no Bolas the extra Oath is cast after the walker its on-board copy pays for")
{
    // Oath of Nissa on board, a copy and Teferi, Time Raveler ({1}{W}{U}) in hand, four Forests: Teferi is payable only
    // through the on-board Oath's any-colour mana.
    GameState s = DBase();
    for (int i = 0; i < 4; ++i) { DPut(s, "Forest", 31 + i); }
    DPut(s, "Oath of Nissa", 36);
    s.players[0].hand.push_back(DCard("Oath of Nissa", 61));
    s.players[0].hand.push_back(DCard("Teferi, Time Raveler", 62));
    const Action oath = DFind(s, [](const Action& a) {
        return a.kind == Action::Kind::CastFromHand && a.card_name == "Oath of Nissa"; });
    const Action tef = DFind(s, [](const Action& a) {
        return a.kind == Action::Kind::CastFromHand && a.card_name == "Teferi, Time Raveler" && a.loyalty_ability < 0; });
    for (int arm : { 1, 0 })
    {
        CAPTURE(arm);
        DArm lever(heurarm::PW_OATH_REPLACE_LATE, arm);
        GameState g = s;
        TurnSolver::Plan plan;
        plan.actions = { oath, tef };   // the Oath listed first
        const std::vector<std::string> order = DApplyOrder(g, plan);
        INFO("order=" << DJoin(order));
        const int io = DIndexOf(order, "cast Oath of Nissa"), it = DIndexOf(order, "cast Teferi");
        REQUIRE(io >= 0);
        REQUIRE(it >= 0);
        if (arm == 1) { CHECK(it < io); }   // the walker first, then the Oath replaces the on-board one
        CHECK(DCount(g, "Oath of Nissa") == 1);
        CHECK(DCount(g, "Teferi, Time Raveler") == 1);
        CHECK(order.back() == (arm == 1 ? std::string("cast Oath of Nissa") : order.back()));
    }
}

TEST_CASE("Planeswalkers dupes: the levers' per-job slots")
{
    CHECK(heurarm::SlotOf("MTG_PW_OATH_REPLACE_LATE") == heurarm::PW_OATH_REPLACE_LATE);
    CHECK(heurarm::SlotOf("MTG_PW_DUP_WALKER_LATE") == heurarm::PW_DUP_WALKER_LATE);
    {
        DArm off(heurarm::PW_DUP_WALKER_LATE, 0);
        CHECK_FALSE(PlaneswalkersProvider::DupWalkerLateOn());
        CHECK_FALSE(DProv().OrdersCollectedActions());
    }
    {
        DArm off(heurarm::PW_EXTRA_OATH_LATE, 0);
        CHECK_FALSE(PlaneswalkersProvider::OathReplaceLateOn());   // the child needs its parent
        CHECK(DProv().DefersCastsPastActivations());               // the duplicate-walker order still rides the hold
    }
}
