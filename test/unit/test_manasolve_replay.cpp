// PROTOTYPE D OF THE MANA-SOLVER SPIKE (src/ai/manasolve/ReplaySolver.cpp; docs/design/unified-mana-payment-solver.md
// §5.5): the engine's own payment first, the DO NOTHING rule, the relaxation's refusal, never Capped without a budget,
// and a certificate that replays float-only through the oracle's hook.
#include <doctest/doctest.h>

#include "ai/ManaOracle.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "ai/manasolve/LineQuery.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Board(const std::vector<std::string>& field, const std::vector<std::string>& hand)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.phase               = Phase::PreCombatMain;
    int num = 1;
    for (const std::string& n : field)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(n);
        REQUIRE_MESSAGE(def != nullptr, "card not in cards.json: ", n);
        Permanent p;
        p.card             = def->card;
        p.card.m_number    = num++;
        p.controller_index = 0;
        p.owner_index      = 0;
        s.battlefield.push_back(p);
    }
    int h = 100;
    for (const std::string& n : hand)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(n);
        REQUIRE_MESSAGE(def != nullptr, "card not in cards.json: ", n);
        Card c = def->card;
        c.m_number = h++;
        s.players[0].hand.push_back(c);
    }
    return s;
}

Action Cast(const GameState& s, const char* nm)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
    REQUIRE(d != nullptr);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = d->card.m_name;
    a.def            = d;
    a.cost           = d->card.m_mana_cost;
    a.is_noncreature = !d->card.IsCreature();
    a.card_mv        = d->card.m_mana_cost.ManaValue();
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == nm) { a.hand_index = i; break; } }
    return a;
}

std::unique_ptr<manasolve::IPaySolver> Replay()
{
    std::unique_ptr<manasolve::IPaySolver> s = manasolve::MakeSolver("replay");
    REQUIRE(s != nullptr);
    return s;
}
}  // namespace

TEST_CASE("replay solver: registered; the empty line is payable with no apply")
{
    EnsureCards();
    const GameState s = Board({ "Island" }, { "Siren Stormtamer" });
    TurnSolver::Plan idle;
    std::unique_ptr<manasolve::IPaySolver> r = Replay();
    CHECK(std::string(r->Name()) == "replay");
    const manasolve::Verdict v = r->Solve(manasolve::LineQueryFromPlan(s, idle, true));
    CHECK(v.kind == manasolve::Verdict::Payable);
    CHECK(v.stats.leaves == 0);
    CHECK(v.stats.uses.empty());
}

TEST_CASE("replay solver: the engine's own payment pays a plain line -- one apply, no extra search")
{
    EnsureCards();
    const GameState s = Board({ "Island", "Forest" }, { "Siren Stormtamer", "Gladecover Scout" });
    TurnSolver::Plan p;
    p.actions = { Cast(s, "Siren Stormtamer"), Cast(s, "Gladecover Scout") };
    std::unique_ptr<manasolve::IPaySolver> r = Replay();
    const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
    const manasolve::Verdict v = manasolve::SolveChecked(*r, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(v.stats.leaves == 1);
    CHECK(v.stats.uses.empty());
    REQUIRE(v.cert.order.size() == q.steps.size());
    // The certificate: one ENGINE entry per payment the apply made, and it replays with no engine tail.
    REQUIRE(v.cert.script.size() >= 2);   // (every outermost mana decision the apply made, not only the two casts)
    for (const manaoracle::PayOption& o : v.cert.script) { CHECK(o.engine); }
    manaoracle::ReplayLine L(s, p, true);
    const manaoracle::ReplayLine::Result rr = L.Apply(v.cert.script, /*engine_tail=*/false);
    CHECK(rr.clean);
    CHECK_FALSE(rr.frontier);
    INFO("payments=", rr.payments, " bills=", rr.bills.size());
    CHECK(rr.bill_at.size() == rr.bills.size());
}

TEST_CASE("replay solver: a line the board cannot pay is Unpayable, never Capped without a budget")
{
    EnsureCards();
    // Two lands, three mana of plain creatures: the relaxation refuses it before any apply.
    const GameState s = Board({ "Island", "Forest" }, { "Siren Stormtamer", "Shacklegeist" });
    TurnSolver::Plan p;
    p.actions = { Cast(s, "Siren Stormtamer"), Cast(s, "Shacklegeist") };
    std::unique_ptr<manasolve::IPaySolver> r = Replay();
    const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
    CHECK_FALSE(r->Relaxed(q));
    const manasolve::Verdict v = manasolve::SolveChecked(*r, q);
    CHECK(v.kind == manasolve::Verdict::Unpayable);
    CHECK(v.stats.leaves == 0);

    // A line the relaxation does not bound (Training Grounds: a cost reducer, no credit table entry): the search
    // itself proves it. With no budget it never caps.
    const GameState s2 = Board({ "Island" }, { "Training Grounds", "Shacklegeist" });
    TurnSolver::Plan p2;
    p2.actions = { Cast(s2, "Training Grounds"), Cast(s2, "Shacklegeist") };
    const manasolve::LineQuery q2 = manasolve::LineQueryFromPlan(s2, p2, true);
    CHECK(r->Relaxed(q2));
    const manasolve::Verdict v2 = manasolve::SolveChecked(*r, q2);
    CHECK(v2.kind == manasolve::Verdict::Unpayable);
    CHECK(v2.stats.leaves >= 1);

    // ...and with a budget too small for the search, Capped (priced, never a refusal).
    SearchBudget tiny(1);
    manasolve::LineQuery q3 = q2;
    q3.budget = &tiny;
    const manasolve::Verdict v3 = manasolve::SolveChecked(*r, q3);
    CHECK(v3.kind == manasolve::Verdict::Capped);
}

TEST_CASE("replay solver: the relaxation credits a land Aura and still refuses an over-cost line")
{
    EnsureCards();
    // Island + Wild Growth's extra 1 = 2 units at most; Wild Growth {G} + Shacklegeist {1}{U} = 3.
    const GameState s = Board({ "Island" }, { "Wild Growth", "Shacklegeist" });
    TurnSolver::Plan p;
    Action wg = Cast(s, "Wild Growth");
    wg.enchant_target = 1;
    p.actions = { wg, Cast(s, "Shacklegeist") };
    std::unique_ptr<manasolve::IPaySolver> r = Replay();
    const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
    CHECK_FALSE(r->Relaxed(q));
    CHECK(manasolve::SolveChecked(*r, q).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("replay solver: one payment with no plan (the tfcs site) is answered from the payment table")
{
    EnsureCards();
    const GameState s = Board({ "Island", "Forest" }, { "Shacklegeist" });
    std::unique_ptr<manasolve::IPaySolver> r = Replay();
    manasolve::LineQuery q;
    q.board = &s;
    manasolve::Step st;
    st.kind = manasolve::StepKind::Cast;
    st.action = Cast(s, "Shacklegeist");
    st.pins.cost = st.action.cost;
    q.steps.push_back(st);
    CHECK(manasolve::SolveChecked(*r, q).kind == manasolve::Verdict::Payable);
    q.steps[0].pins.cost.blue = 2;   // {1}{U}{U}: three mana from two lands
    CHECK(manasolve::SolveChecked(*r, q).kind == manasolve::Verdict::Unpayable);
}
