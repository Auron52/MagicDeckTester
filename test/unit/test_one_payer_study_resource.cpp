// The first isolated A-core port: a real engine certificate, an impossible line,
// and supply created during a line. No prototype play or augment integration.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "ai/manasolve/Certificate.h"
#include "ai/manasolve/LineQuery.h"
#include "ai/manasolve/ResourceSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void EnsureCards()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Board(const std::vector<std::string>& field, const std::vector<std::string>& hand)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    int num = 1;
    for (const std::string& name : field)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Permanent p;
        p.card = def->card;
        p.card.m_number = num++;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    int hand_num = 100;
    for (const std::string& name : hand)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Card card = def->card;
        card.m_number = hand_num++;
        s.players[0].hand.push_back(card);
    }
    return s;
}

Action Cast(const GameState& s, const char* name)
{
    const CardDefinition* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = def->card.m_name;
    a.def = def;
    a.cost = def->card.m_mana_cost;
    a.is_noncreature = !def->card.IsCreature();
    a.card_mv = a.cost.ManaValue();
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == name) { a.hand_index = i; break; } }
    return a;
}

manasolve::Verdict Run(const GameState& state, const std::vector<Action>& actions)
{
    TurnSolver::Plan plan;
    plan.actions = actions;
    plan.searched_order = true;
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(state, plan, true);
    q.order = manasolve::OrderPolicy::Fixed;
    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeResourceSolver();
    const manasolve::Verdict result = manasolve::SolveChecked(*solver, q);
    if (result.kind == manasolve::Verdict::Payable)
    {
        const manasolve::CertCheck check = manasolve::CheckCertificate(q, result.cert);
        CHECK_MESSAGE(check.ok(), "certificate replay failed: ", check.why);
    }
    return result;
}
}

TEST_CASE("one-payer study: isolated resource core pays a legal line and refuses an impossible one")
{
    EnsureCards();
    const GameState state = Board({"Forest", "Forest", "Island"}, {"Muscle Sliver", "Lord of Atlantis"});
    CHECK(Run(state, {Cast(state, "Muscle Sliver")}).kind == manasolve::Verdict::Payable);
    const auto refused = Run(state, {Cast(state, "Muscle Sliver"), Cast(state, "Lord of Atlantis")});
    CHECK(refused.kind == manasolve::Verdict::Unpayable);
    CHECK(refused.fail_step == 1);
    CHECK(Run(state, {}).kind == manasolve::Verdict::Payable);
}

TEST_CASE("one-payer study: isolated resource core spends a spell-created Treasure")
{
    EnsureCards();
    const GameState state = Board({"Forest", "Ignoble Hierarch"}, {"Gold Rush", "Elvish Mystic"});
    CHECK(Run(state, {Cast(state, "Gold Rush"), Cast(state, "Elvish Mystic")}).kind
          == manasolve::Verdict::Payable);
}
