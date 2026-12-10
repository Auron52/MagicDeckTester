// THE MANA-SOLVER SPIKE'S QUERY INTERFACE (src/ai/manasolve/LineQuery.h; docs/design/unified-mana-payment-solver.md
// §9.1 H1): the DO NOTHING rule for every registered solver, the registry, and LineQueryFromPlan's steps and pins.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "ai/manasolve/LineQuery.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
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

// Battlefield permanents get m_number 1, 2, ...; hand cards 100, 101, ...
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

// A solver that refuses everything, the empty line included: what SolveChecked must override.
class RefuseAll final : public manasolve::IPaySolver
{
public:
    const char* Name() const override { return "refuse-all"; }
    manasolve::Verdict Solve(const manasolve::LineQuery&) override
    {
        manasolve::Verdict v;
        v.kind = manasolve::Verdict::Unpayable;
        v.fail_step = 0;
        return v;
    }
};
}  // namespace

TEST_CASE("manasolve: the empty line is payable for every registered solver (DO NOTHING rule)")
{
    EnsureCards();
    const GameState s = Board({ "Forest" }, { "Llanowar Elves" });
    TurnSolver::Plan idle;   // no actions, no land
    const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, idle, true);
    REQUIRE(q.steps.empty());
    CHECK(q.board == &s);
    CHECK(q.plan != nullptr);

    const std::vector<std::string> names = manasolve::RegisteredSolverNames();
    REQUIRE(!names.empty());
    for (const std::string& n : names)
    {
        CAPTURE(n);
        std::unique_ptr<manasolve::IPaySolver> solver = manasolve::MakeSolver(n);
        REQUIRE(solver != nullptr);
        CHECK(std::string(solver->Name()) == n);
        // The raw answer, not just the checked one: a prototype must get this right by itself.
        const manasolve::Verdict raw = solver->Solve(q);
        CHECK(raw.kind == manasolve::Verdict::Payable);
        CHECK(solver->Relaxed(q));
        const long long before = manasolve::DoNothingViolations();
        const manasolve::Verdict v = manasolve::SolveChecked(*solver, q);
        CHECK(v.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::DoNothingViolations() == before);
    }

    // A solver that refuses the idle pass is overridden, and counted.
    RefuseAll bad;
    const long long before = manasolve::DoNothingViolations();
    const manasolve::Verdict v = manasolve::SolveChecked(bad, q);
    CHECK(v.kind == manasolve::Verdict::Payable);
    CHECK(v.fail_step == -1);
    CHECK(manasolve::DoNothingViolations() == before + 1);
    CHECK(v.stats.ns >= 0);
}

TEST_CASE("manasolve: registry")
{
    const std::vector<std::string> names = manasolve::RegisteredSolverNames();
    CHECK(std::find(names.begin(), names.end(), "unmodeled") != names.end());
    CHECK(manasolve::MakeSolver("no-such-solver") == nullptr);
    CHECK_FALSE(manasolve::RegisterSolver("unmodeled", [] { return std::unique_ptr<manasolve::IPaySolver>(); }));
    // Off unless MTG_MANA_SHADOW names a solver (the test environment leaves it unset).
    if (!manasolve::ShadowOn()) { CHECK(manasolve::ShadowSolver() == nullptr); }
    // A non-empty line is Unmodeled for the smoke solver, never refused.
    EnsureCards();
    const GameState s = Board({ "Forest" }, { "Llanowar Elves" });
    TurnSolver::Plan p;
    p.actions.push_back(Cast(s, "Llanowar Elves"));
    std::unique_ptr<manasolve::IPaySolver> u = manasolve::MakeSolver("unmodeled");
    REQUIRE(u != nullptr);
    const manasolve::Verdict v = manasolve::SolveChecked(*u, manasolve::LineQueryFromPlan(s, p, true));
    CHECK(v.kind == manasolve::Verdict::Unmodeled);
    CHECK(std::string(manasolve::KindName(v.kind)) == "unmodeled");
}

TEST_CASE("manasolve: LineQueryFromPlan carries the land, the order and every pin")
{
    EnsureCards();
    // Forest (#1) on the battlefield; Utopia Sprawl, Llanowar Elves, Forest, Stroke of Genius in hand.
    GameState s = Board({ "Forest", "Lotus Bloom" }, { "Utopia Sprawl", "Llanowar Elves", "Forest", "Stroke of Genius" });
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Forest";
    Action elves  = Cast(s, "Llanowar Elves");
    Action sprawl = Cast(s, "Utopia Sprawl");
    sprawl.enchant_target = 1;                                   // the Aura host: the battlefield Forest
    sprawl.chosen_x       = static_cast<int>(Color::Green) + 1;  // the ETB colour pin (EtbChoiceCandidates: colour + 1)
    Action stroke = Cast(s, "Stroke of Genius");
    stroke.chosen_x = 3;
    Action lotus;
    lotus.kind               = Action::Kind::SacForMana;
    lotus.card_name          = "Lotus Bloom";
    lotus.sac_source_id      = 2;
    lotus.chosen_float_color = "R";
    p.actions = { elves, sprawl, stroke, lotus };

    SUBCASE("searched order: the plan's vector order, land first, the mana pre-pass before the casts")
    {
        p.searched_order = true;
        const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
        REQUIRE(q.steps.size() == 5);
        CHECK(manasolve::StepActionOrder(q) == std::vector<int>{ -1, 3, 0, 1, 2 });
        CHECK(q.pre_combat);
        CHECK(q.phase == Phase::PreCombatMain);
        CHECK(q.order == manasolve::OrderPolicy::NearestPayable);
        CHECK_FALSE(q.has_continuation);
        REQUIRE(q.plan != nullptr);
        CHECK(q.plan->actions.size() == 4);
        for (const manasolve::Step& st : q.steps) { CHECK_FALSE(st.anchor_approx); }

        const manasolve::Step& land = q.steps[0];
        CHECK(land.kind == manasolve::StepKind::Land);
        CHECK(land.pins.land_name == "Forest");
        CHECK_FALSE(land.pins.karoo);
        CHECK(land.def != nullptr);

        const manasolve::Step& sac = q.steps[1];
        CHECK(sac.kind == manasolve::StepKind::ManaAction);
        CHECK(sac.pins.chosen_colour == static_cast<int>(Color::Red));
        CHECK(sac.pins.source_id == 2);

        const manasolve::Step& e = q.steps[2];
        CHECK(e.kind == manasolve::StepKind::Cast);
        CHECK(e.action.card_name.str() == "Llanowar Elves");
        CHECK(e.pins.cost.green == 1);
        CHECK(e.pins.x == 0);
        CHECK(e.pins.aura_host == 0);

        const manasolve::Step& sp = q.steps[3];
        CHECK(sp.action.card_name.str() == "Utopia Sprawl");
        CHECK(sp.pins.aura_host == 1);
        CHECK(sp.pins.chosen_colour == static_cast<int>(Color::Green));
        CHECK(sp.pins.etb_choice == static_cast<int>(Color::Green) + 1);
        CHECK(sp.pins.x == 0);

        const manasolve::Step& st = q.steps[4];
        CHECK(st.action.card_name.str() == "Stroke of Genius");
        CHECK(st.pins.x == 3);
        CHECK(st.pins.etb_choice == 0);
        CHECK(st.pins.chosen_colour == -1);
    }

    SUBCASE("canonical order: every action exactly once, land first, the casts after the pre-pass")
    {
        const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, false);
        CHECK_FALSE(q.pre_combat);
        CHECK(q.phase == Phase::PostCombatMain);
        const std::vector<int> ord = manasolve::StepActionOrder(q);
        REQUIRE(ord.size() == 5);
        CHECK(ord[0] == -1);
        CHECK(ord[1] == 3);
        std::vector<int> casts(ord.begin() + 2, ord.end());
        std::sort(casts.begin(), casts.end());
        CHECK(casts == std::vector<int>{ 0, 1, 2 });
    }

    SUBCASE("a Karoo is played after the casts")
    {
        GameState k = Board({ "Forest" }, { "Simic Growth Chamber", "Llanowar Elves" });
        TurnSolver::Plan kp;
        kp.land_decided = true;
        kp.land_to_play = "Simic Growth Chamber";
        kp.actions      = { Cast(k, "Llanowar Elves") };
        const manasolve::LineQuery q = manasolve::LineQueryFromPlan(k, kp, true);
        CHECK(manasolve::StepActionOrder(q) == std::vector<int>{ 0, -1 });
        CHECK(q.steps[1].pins.karoo);
    }

    SUBCASE("a land played after the casts (land_slot -1)")
    {
        p.searched_order = true;
        p.land_slot      = TurnSolver::kLandSlotAfterCasts;
        const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
        CHECK(manasolve::StepActionOrder(q) == std::vector<int>{ 3, 0, 1, 2, -1 });
        CHECK(q.steps.back().pins.land_slot == -1);
    }
}
