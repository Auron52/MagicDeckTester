// LINE-PAYER STEP 1b (MTG_LINE_PAYER, src/ai/LinePayProbe.h): the live line backtracker inside the one applier.
// docs/design/line-payer-plan-2026-12-24.md, logs/line-payer/step1b-report.md.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/LinePayProbe.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
void EnsureCardsLP()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefLP(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
void PutLP(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = DefLP(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
// The probe's worked Remote Farm strand (test_angels_cast_order.cpp's MTG_LINE_SPARE_TIGHT case): Remote Farm ({T},
// remove a depletion counter: {W}{W}) + Seraph Sanctuary ({C}), the line Sol Ring > Righteous Valkyrie {2}{W} >
// Lightstall Inquisitor {W}. With the three rungs that patch it pinned OFF, the per-cast payer pays Righteous's {2} off
// the Farm's second {W} and Lightstall is dropped for mana.
GameState FarmBoard(const AngelsProvider& prov)
{
    EnsureCardsLP();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.m_provider = &prov;
    PutLP(s, "Seraph Sanctuary", 1);
    PutLP(s, "Remote Farm", 9);
    Counter dep; dep.type = Counter::Type::Depletion; dep.count = 2;
    s.battlefield.back().counters.Add(dep);
    int h = 20;
    for (const char* n : { "Lightstall Inquisitor", "Righteous Valkyrie", "Sol Ring" })
    {
        Card c = DefLP(n).card;
        c.m_number = h++;
        s.players[0].hand.push_back(c);
    }
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefLP("Plains").card;
        c.m_number = 100 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
TurnSolver::Plan FarmPlan(const GameState& s)
{
    TurnSolver::Plan plan;
    plan.land_decided = true;
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    {
        const std::string n = s.players[0].hand[i].m_name.str();
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = n;
        a.def = &DefLP(n);
        a.cost = EffectiveSpellCost(DefLP(n), s);
        a.hand_index = i;
        plan.actions.push_back(a);
    }
    return plan;
}
// Pins the rungs off and the live flag for one test; restores both on exit.
struct ArmLP
{
    explicit ArmLP(int live)
    {
        heurarm::t_arm[heurarm::ANGELS_ORDER] = 1;
        heurarm::t_arm[heurarm::ANGELS_GIADA_M2] = 0;
        heurarm::t_arm[heurarm::LINE_SPARE_TIGHT] = 0;
        heurarm::t_arm[heurarm::LINE_KEEP_ROCK] = 0;
        heurarm::t_arm[heurarm::LINE_KEEP_CRIT] = 0;
        linepay::t_live_force = live;
    }
    ~ArmLP()
    {
        for (int k : { heurarm::ANGELS_ORDER, heurarm::ANGELS_GIADA_M2, heurarm::LINE_SPARE_TIGHT, heurarm::LINE_KEEP_ROCK,
                       heurarm::LINE_KEEP_CRIT })
        { heurarm::t_arm[k] = -1; }
        linepay::t_live_force = -1;
    }
};
std::vector<int> BoardNums(const GameState& s)
{
    std::vector<int> v;
    for (const Permanent& p : s.battlefield) { v.push_back(p.card.m_number); v.push_back(p.tapped ? 1 : 0); }
    return v;
}
}   // namespace

TEST_CASE("Line payer: a stranded Remote Farm line is realised in the search's apply and in the real apply")
{
    static const AngelsProvider prov;
    // Flag OFF: the defect the backtracker fixes, pinned (the per-cast payer strands Lightstall Inquisitor).
    {
        ArmLP arm(0);
        GameState s = FarmBoard(prov);
        TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
        REQUIRE(s.players[0].hand.size() == 1);
        CHECK(s.players[0].hand[0].m_name == "Lightstall Inquisitor");
    }
    // Flag ON, the search's apply (a copy, no decision context): the whole line is cast, in the plan's order.
    GameState searched;
    {
        ArmLP arm(1);
        searched = FarmBoard(prov);
        TurnSolver::ApplyPlan(searched, FarmPlan(searched), /*is_pre_combat=*/true);
        CHECK(searched.players[0].hand.empty());
        CHECK(searched.spells_cast_this_turn == 3);
    }
    // Flag ON, the REAL apply (AIEngine::TakeTurn's board, context 2): the same applier realises the same line, so the
    // real game ends on the board the search scored.
    {
        ArmLP arm(1);
        GameState real = FarmBoard(prov);
        linepay::CtxScope ctx(real, 2);
        TurnSolver::ApplyPlanLive(real, FarmPlan(real), /*is_pre_combat=*/true, nullptr, false, 0, false, nullptr,
                                  nullptr);
        CHECK(real.players[0].hand.empty());
        CHECK(BoardNums(real) == BoardNums(searched));
        CHECK(real.floating_mana.Total() == searched.floating_mana.Total());
    }
}

TEST_CASE("Line payer: a line no payment pays in the given order is still dropped (no permuted order)")
{
    static const AngelsProvider prov;
    ArmLP arm(1);
    GameState s = FarmBoard(prov);
    // Remove the Sanctuary: Sol Ring cannot be paid by anything but the Farm, and the rest of the line cannot follow.
    s.battlefield.erase(s.battlefield.begin());
    TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
    CHECK(!s.players[0].hand.empty());
}

// STEP 1c A: the payability walks run the same backtracker (LinePayProbe.h, WalkLinePay). OrderPaysSequentially is the
// enumeration's sequential walk (SeqWalkFixedOrder) over the line in the applier's order (Sol Ring > Righteous Valkyrie
// > Lightstall Inquisitor): flag off it strands the line exactly as the per-cast payer does in the apply; flag on it
// agrees with the live apply above.
TEST_CASE("Line payer: the sequential payability walk agrees with the live apply on the stranded Remote Farm line")
{
    static const AngelsProvider prov;
    const std::vector<int> order = { 2, 1, 0 };   // the hand is Lightstall, Righteous, Sol Ring
    {
        ArmLP arm(0);
        GameState s = FarmBoard(prov);
        const TurnSolver::Plan plan = FarmPlan(s);
        CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, plan.actions, order));
    }
    {
        ArmLP arm(1);
        GameState s = FarmBoard(prov);
        const TurnSolver::Plan plan = FarmPlan(s);
        CHECK(TurnSolver::OrderPaysSequentially(s, plan.actions, order));
        // Without the Sanctuary nothing pays the line in this order: the walk still refuses it.
        GameState t = FarmBoard(prov);
        t.battlefield.erase(t.battlefield.begin());
        CHECK_FALSE(TurnSolver::OrderPaysSequentially(t, FarmPlan(t).actions, order));
    }
}
