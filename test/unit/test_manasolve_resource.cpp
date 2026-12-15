// PROTOTYPE A (src/ai/manasolve/ResourceSolver.cpp): the resource-time solver on hand-built boards.
// docs/design/unified-mana-payment-solver.md §6, §9.2. Reporting only: nothing here touches play.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/ManaOracle.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "ai/manasolve/Certificate.h"
#include "ai/manasolve/LineQuery.h"
#include "ai/manasolve/Play.h"
#include "ai/manasolve/ResourceSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"
#include "runner/GoldFishRunner.h"
#include "ai/MulliganProfileIO.h"
#include "ai/GameWorkMeter.h"
#include "ai/ValueArm.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <string>
#include <thread>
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
    s.deck_has_land_aura = true;   // the trait GoldFishRunner stamps for a deck holding a land Aura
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

manasolve::Verdict Run(const GameState& s, const std::vector<Action>& acts, manasolve::OrderPolicy pol = manasolve::OrderPolicy::Fixed)
{
    TurnSolver::Plan p;
    p.actions = acts;
    p.searched_order = true;
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = pol;
    manasolve::ResourceMemoClear();
    std::unique_ptr<manasolve::IPaySolver> solver = manasolve::MakeSolver("resource");
    REQUIRE(solver != nullptr);
    const manasolve::Verdict v = manasolve::SolveChecked(*solver, q);
    if (v.kind == manasolve::Verdict::Payable)
    {
        // H4: the certificate replayed by the engine (ApplyPlan + scripted payments) must resolve every step.
        const manasolve::CertCheck cc = manasolve::CheckCertificate(q, v.cert);
        CHECK_MESSAGE(cc.ok(), "H4 certificate: ", manasolve::CertResultName(cc.result), " step ", cc.fail_step,
                      " entry ", cc.fail_entry, " (", cc.why, ")");
    }
    return v;
}

manasolve::LineQuery LifeQuery(const GameState& state, const std::vector<Action>& actions)
{
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.dig_choice = 0; // an authored complete line, without an optional post-plan draw chain
    plan.searched_order = true;
    plan.actions = actions;
    auto query = manasolve::LineQueryFromPlan(state, plan, true);
    query.order = manasolve::OrderPolicy::Fixed;
    return query;
}

manasolve::Verdict RunLifePrototype(const manasolve::LineQuery& query)
{
    auto result = manasolve::ResourceLifeBudgetPrototype(query);
    MESSAGE("life-prototype verdict=" << static_cast<int>(result.kind)
            << " steps=" << query.steps.size() << " flows=" << result.stats.units
            << " branches=" << (result.stats.uses.empty() ? 0 : result.stats.uses.front().fires)
            << " flow_ns=" << (result.stats.uses.empty() ? 0 : result.stats.uses.front().ns));
    return result;
}

// Replay a certificate's taps through the engine's own pre-tap route (ApplyEnginePreTap) and check, step by step,
// that the float the taps made pays the step's bill with the stash held back. Lines whose steps add supply of their
// own (a rock, a ritual, an Aura) are checked only up to the first such step.
void CheckCertificateTaps(const GameState& s0, const std::vector<Action>& acts, const manasolve::Verdict& v)
{
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    REQUIRE(v.cert.order.size() == v.cert.per_step.size());
    GameState s = s0;
    for (std::size_t k = 0; k < v.cert.order.size(); ++k)
    {
        const manasolve::StepPayment& sp = v.cert.per_step[k];
        for (const manasolve::Tap& t : sp.taps)
        {
            const std::string why = ApplyEnginePreTap(s, t.tap);
            CHECK_MESSAGE(why.empty(), "tap refused: ", t.tap.name, " (", why, ")");
        }
        ManaPool spend = s.floating_mana;
        spend.white -= sp.stash.white; spend.blue -= sp.stash.blue; spend.black -= sp.stash.black;
        spend.red -= sp.stash.red; spend.green -= sp.stash.green; spend.colorless -= sp.stash.colorless;
        CHECK(spend.white >= 0); CHECK(spend.blue >= 0); CHECK(spend.black >= 0);
        CHECK(spend.red >= 0); CHECK(spend.green >= 0); CHECK(spend.colorless >= 0);
        const Action& a = acts[static_cast<std::size_t>(v.cert.order[k])];
        CHECK_MESSAGE(spend.CanPay(a.cost), "step ", k, " (", a.card_name.str(), ") not paid by its taps");
        s.floating_mana = sp.stash;
        const CardDefinition* d = a.def;
        if (d != nullptr && (d->params.mana_rock || d->params.is_land_aura || d->params.ritual_floating_mana > 0)) { break; }
    }
}
}  // namespace

TEST_CASE("mana prototype life: shared activation fees and complete witnesses")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    SUBCASE("three life-payment lands cannot spend more life than is available")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon" }, { "Staff of Domination" });
        state.players[0].life = 2;
        const auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        const auto result = RunLifePrototype(query);
        CHECK(result.kind == manasolve::Verdict::Unmodeled);
        CHECK(result.unmodeled_reason.find("exhausted fixed choices") != std::string::npos);
        CHECK(result.stats.units > 1);
        CHECK(state.players[0].life == 2);
        CHECK(std::none_of(state.battlefield.begin(), state.battlefield.end(), [](const Permanent& p) { return p.tapped; }));
    }
    SUBCASE("the funded life-payment control still pays")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon" }, { "Staff of Domination" });
        state.players[0].life = 4;
        const auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(result.obj.life == 3);
        CHECK(result.stats.units == 1); // a funded ordinary witness needs no refinement
        CHECK(manasolve::CheckSafeScript(state, *query.plan, true, result.cert.script));
        CHECK(manasolve::CheckSafeScript(state, *query.plan, true, result.cert.script, nullptr, true));
    }
    SUBCASE("a damaging activation fee is paid once even with surplus mana")
    {
        GameState state = Board({ "Ancient Tomb", "Ancient Tomb" }, { "Staff of Domination" });
        const auto actions = std::vector<Action>{ Cast(state, "Staff of Domination") };
        state.players[0].life = 3;
        const auto refused = RunLifePrototype(LifeQuery(state, actions));
        CHECK(refused.kind == manasolve::Verdict::Unmodeled);
        state.players[0].life = 5;
        const auto query = LifeQuery(state, actions);
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(end.floating_mana.Total() == 1);
        CHECK(result.obj.life == 4); // two activations, not three spent units times two
        CHECK(result.stats.units == 1);
    }
    SUBCASE("a feasible payment can require tapping the creature")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon", "Elvish Mystic" },
                                { "Staff of Domination" });
        state.players[0].life = 3;
        const auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(end.battlefield[3].tapped);
        CHECK(result.obj.life == 2);
    }
    SUBCASE("a painless face remains available after its painful face is excluded")
    {
        GameState state = Board({ "Brushland", "Brushland", "Brushland", "Elvish Mystic" }, { "Brindle Boar" });
        state.players[0].life = 1;
        const auto query = LifeQuery(state, { Cast(state, "Brindle Boar") });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(result.obj.life == 0);
    }
    SUBCASE("spending only an Aura bonus still pays the host activation fee")
    {
        GameState state = Board({ "Sunbaked Canyon", "Wild Growth" }, { "Birds of Paradise" });
        state.battlefield[1].aura_attached_to = 1;
        state.players[0].life = 3;
        const auto query = LifeQuery(state, { Cast(state, "Birds of Paradise") });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 2);
        CHECK(result.obj.life == 1);
        CHECK(result.stats.units == 1);
    }
    SUBCASE("an Island replacement does not retain the printed damaging ability")
    {
        GameState state = Board({ "Ancient Tomb", "Forest", "Spreading Seas" }, { "Mind Stone" });
        state.deck_has_islandize = true;
        state.battlefield[2].aura_attached_to = state.battlefield[2].islandize_target = 1;
        state.players[0].life = 1;
        const auto query = LifeQuery(state, { Cast(state, "Mind Stone") });
        CHECK(manasolve::CheckCertificate(query, {}).ok()); // the canonical payer uses U + G
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(result.obj.life == 0);
        CHECK(result.stats.units == 1);
    }
    SUBCASE("a suppressed tap trigger does not charge the printed City fee")
    {
        GameState state = Board({ "City of Brass", "Forest", "Blood Sun" }, { "Mind Stone" });
        state.deck_has_land_ability_loss = true;
        state.players[0].life = 1;
        const auto query = LifeQuery(state, { Cast(state, "Mind Stone") });
        CHECK(manasolve::CheckCertificate(query, {}).ok());
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(result.obj.life == 0);
        CHECK(result.stats.units == 1);
    }
}

TEST_CASE("mana prototype life: prefix gains, repeated taps and budget exhaustion")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    SUBCASE("earlier life gain can fund later taps, but cannot fund an earlier bill")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon", "Forest", "Forest" },
                                { "Nourish", "Staff of Domination" });
        state.players[0].life = 2;
        const Action gain = Cast(state, "Nourish"), staff = Cast(state, "Staff of Domination");
        const auto query = LifeQuery(state, { gain, staff });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 5);
        CHECK(result.obj.life == 3);
        const auto reversed = RunLifePrototype(LifeQuery(state, { staff, gain }));
        CHECK(reversed.kind == manasolve::Verdict::Unmodeled);
    }
    SUBCASE("postponing a required tap can succeed when excluding its source cannot")
    {
        GameState state = Board({ "Ancient Tomb", "Forest", "Forest", "Elvish Mystic" },
                                { "Sol Ring", "Nourish", "Staff of Domination" });
        state.players[0].life = 2;
        const auto query = LifeQuery(state, { Cast(state, "Sol Ring"), Cast(state, "Nourish"),
                                              Cast(state, "Staff of Domination") });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 6);
        CHECK(result.obj.life == 2);
        CHECK(result.stats.units > 1);
    }
    SUBCASE("two physical taps of one Tomb incur two fees")
    {
        GameState state = Board({ "Island", "Ancient Tomb" }, { "Cloud of Faeries", "Worn Powerstone" });
        state.players[0].life = 5;
        const auto query = LifeQuery(state, { Cast(state, "Cloud of Faeries"), Cast(state, "Worn Powerstone") });
        const auto result = RunLifePrototype(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        CHECK(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(result.obj.life == 4);
        state.players[0].life = 3;
        CHECK(RunLifePrototype(LifeQuery(state, query.plan->actions)).kind == manasolve::Verdict::Unmodeled);
    }
    SUBCASE("an exhausted search budget is not an impossibility proof")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon", "Elvish Mystic" },
                                { "Staff of Domination" });
        state.players[0].life = 3;
        auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        SearchBudget budget(1);
        query.budget = &budget;
        const auto result = RunLifePrototype(query);
        CHECK(result.kind == manasolve::Verdict::Capped);
        CHECK(result.stats.units == 1);
    }
}

TEST_CASE("resource solver: a chosen rad entry mode controls the land's first tap")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    auto query = [](const GameState& state, int mode)
    {
        TurnSolver::Plan plan;
        plan.land_decided = plan.searched_order = true;
        plan.dig_choice = 0;
        plan.land_to_play = "Mariposa Military Base";
        plan.rad_mode = mode;
        plan.actions.push_back(Cast(state, "Sol Ring"));
        auto q = manasolve::LineQueryFromPlan(state, plan, true);
        q.order = manasolve::OrderPolicy::Fixed;
        return q;
    };
    auto solver = manasolve::MakeSolver("resource");
    {
        GameState state = Board({}, { "Mariposa Military Base", "Sol Ring" });
        manasolve::ResourceMemoClear();
        const auto open = query(state, 0);
        auto funded = manasolve::SolveChecked(*solver, open);
        REQUIRE(funded.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCompleteCertificate(open, funded.cert));
        const std::string open_key = manasolve::ResourceLastModelKey();
        const auto tapped = query(state, 1);
        const auto refused = manasolve::SolveChecked(*solver, tapped);
        CHECK(refused.kind != manasolve::Verdict::Payable);
        CHECK(manasolve::ResourceLastModelKey() != open_key);
        auto again = manasolve::SolveChecked(*solver, open);
        CHECK(again.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCertificate(open, again.cert).ok());
    }
    SUBCASE("ability loss removes the optional entry replacement")
    {
        GameState state = Board({ "Blood Sun" }, { "Mariposa Military Base", "Sol Ring" });
        state.deck_has_land_ability_loss = true;
        const auto q = query(state, 1);
        auto funded = manasolve::SolveChecked(*solver, q);
        REQUIRE(funded.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCompleteCertificate(q, funded.cert));
    }
    SUBCASE("a declared untap can return the tapped entrant later in the line")
    {
        GameState state = Board({ "Yavimaya Coast", "Wild Growth" },
                                { "Mariposa Military Base", "Cloud of Faeries", "Sol Ring" });
        state.battlefield[1].aura_attached_to = 1;
        TurnSolver::Plan plan;
        plan.land_decided = plan.searched_order = true;
        plan.land_to_play = "Mariposa Military Base";
        plan.rad_mode = 1;
        plan.dig_choice = 0;
        plan.actions = { Cast(state, "Cloud of Faeries"), Cast(state, "Sol Ring") };
        auto q = manasolve::LineQueryFromPlan(state, plan, true);
        q.order = manasolve::OrderPolicy::Fixed;
        auto funded = manasolve::SolveChecked(*solver, q);
        REQUIRE(funded.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCompleteCertificate(q, funded.cert));
    }
}

TEST_CASE("mana live life: repair a conflicting certificate without changing cast order")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    auto solve = [](const manasolve::LineQuery& query)
    {
        auto solver = manasolve::MakeSolver("resource");
        return manasolve::SolveChecked(*solver, query);
    };
    SUBCASE("use the creature when the preferred land payment spends too much life")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon", "Elvish Mystic" },
                                { "Staff of Domination" });
        state.players[0].life = 3;
        const auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        manasolve::ResourceMemoClear();
        for (int trial = 0; trial < 2; ++trial)
        {
            auto result = solve(query);
            REQUIRE(result.kind == manasolve::Verdict::Payable);
            GameState end;
            REQUIRE(manasolve::CheckCertificate(query, result.cert, &end).ok());
            CHECK(end.players[0].life == 1);
            CHECK(end.battlefield[3].tapped);
            CHECK(manasolve::CheckCompleteCertificate(query, result.cert));
        }
        CHECK(state.players[0].life == 3);
        CHECK_FALSE(state.battlefield[3].tapped);
    }
    SUBCASE("a model memo hit is rechecked against the actual life total")
    {
        GameState state = Board({ "Ancient Tomb", "Ancient Tomb" }, { "Staff of Domination" });
        state.players[0].life = 5;
        auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        manasolve::ResourceMemoClear();
        const auto funded = solve(query);
        REQUIRE(funded.kind == manasolve::Verdict::Payable);
        REQUIRE(manasolve::CheckCertificate(query, funded.cert).ok());
        state.players[0].life = 3;
        const auto low = solve(query);
        CHECK(low.kind == manasolve::Verdict::Unmodeled);
        state.players[0].life = 5;
        const auto restored = solve(query);
        CHECK(restored.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCertificate(query, restored.cert).ok());
    }
    SUBCASE("life gain funds a later tap rather than an earlier payment")
    {
        GameState state = Board({ "Ancient Tomb", "Forest", "Forest", "Elvish Mystic" },
                                { "Sol Ring", "Nourish", "Staff of Domination" });
        state.players[0].life = 2;
        const auto query = LifeQuery(state, { Cast(state, "Sol Ring"), Cast(state, "Nourish"),
                                              Cast(state, "Staff of Domination") });
        manasolve::ResourceMemoClear();
        auto result = solve(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        GameState end;
        REQUIRE(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 6);
        CHECK(manasolve::CheckCompleteCertificate(query, result.cert));
    }
    SUBCASE("a conservative damage bound does not reject a prevented-damage witness")
    {
        GameState state = Board({ "Ancient Tomb", "Ancient Tomb", "Purity" }, { "Staff of Domination" });
        state.dmg_events_armed = true;
        state.players[0].life = 3;
        const auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        manasolve::ResourceMemoClear();
        auto result = solve(query);
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCertificate(query, result.cert).ok());
    }
    SUBCASE("a repaired witness maps the existing ideal order back to the query")
    {
        struct RestoreArm { heurarm::Arm old = heurarm::t_arm; ~RestoreArm() { heurarm::t_arm = old; } } restore;
        heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
        GameState state = Board({ "Ancient Tomb", "Elvish Mystic" }, { "Mind Stone", "Sol Ring" });
        state.players[0].life = 2;
        auto query = LifeQuery(state, { Cast(state, "Mind Stone"), Cast(state, "Sol Ring") });
        query.order = manasolve::OrderPolicy::NearestPayable;
        manasolve::ResourceMemoClear();
        auto result = solve(query);
        REQUIRE_MESSAGE(result.kind == manasolve::Verdict::Payable, result.unmodeled_reason);
        CHECK(result.cert.order == std::vector<int>{1, 0});
        GameState end;
        REQUIRE(manasolve::CheckCertificate(query, result.cert, &end).ok());
        CHECK(end.players[0].life == 2);
        CHECK(end.players[0].hand.empty());
        CHECK(manasolve::CheckCompleteCertificate(query, result.cert));
    }
    SUBCASE("a limited refinement is capped and does not poison the model memo")
    {
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon", "Elvish Mystic" },
                                { "Staff of Domination" });
        state.players[0].life = 3;
        auto query = LifeQuery(state, { Cast(state, "Staff of Domination") });
        query.augment = true;
        SearchBudget budget(1);
        query.budget = &budget;
        manasolve::ResourceMemoClear();
        const auto capped = solve(query);
        CHECK(capped.kind == manasolve::Verdict::Capped);
        CHECK(capped.stats.units == 1);
        query.budget = nullptr;
        auto repaired = solve(query);
        REQUIRE(repaired.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCompleteCertificate(query, repaired.cert));
    }
    SUBCASE("the final-plan caller installs the repaired payment in both apply contexts")
    {
        struct RestoreArm { heurarm::Arm old = heurarm::t_arm; ~RestoreArm() { heurarm::t_arm = old; } } restore;
        heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
        heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
        GameState state = Board({ "Sunbaked Canyon", "Sunbaked Canyon", "Sunbaked Canyon", "Elvish Mystic" },
                                { "Staff of Domination" });
        state.players[0].life = 3;
        auto plan = *LifeQuery(state, { Cast(state, "Staff of Domination") }).plan;
        plan.mana_solver_added = true;
        manasolve::ResourceMemoClear();
        std::vector<manaoracle::PayOption> script;
        REQUIRE(manasolve::play::PlanCertificateScript(state, plan, true, script));
        CHECK_FALSE(script.empty());
        CHECK(manasolve::CheckSafeScript(state, plan, true, script));
        CHECK(manasolve::CheckSafeScript(state, plan, true, script, nullptr, true));
        GameState end;
        REQUIRE(manasolve::CheckScript(state, plan, true, script, false, &end).ok());
        CHECK(end.players[0].life == 1);
        CHECK(end.battlefield[3].tapped);
    }
}

TEST_CASE("mana payment: the native payer funds Nykthos after a devotion-growing cast")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    BeastsProvider provider;
    GameState s = Board({ "Stomping Ground", "Forest", "Forest", "Utopia Sprawl", "Wild Growth", "Thragtusk" },
                        { "Nykthos, Shrine to Nyx", "Kaheera, the Orphanguard", "Garruk's Packleader" });
    s.m_provider = &provider;
    s.players[0].life = 22;
    s.players[1].life = 18;
    s.battlefield[3].aura_attached_to = 1;
    s.battlefield[3].chosen_color = static_cast<int>(Color::Green);
    s.battlefield[4].aura_attached_to = 1;
    REQUIRE(DevotionTo(s, 0, "G") == 3);
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Nykthos, Shrine to Nyx";
    p.searched_order = true;
    p.actions = { Cast(s, "Kaheera, the Orphanguard"), Cast(s, "Garruk's Packleader") };

    // Reduced Beasts30012002 T4 witness. The enchanted land pays Kaheera;
    // both Forests then fund Nykthos's {2} mode, now yielding GGGGG.
    // Preserve this existing engine behavior before extending the resource model.
    GameState paid;
    const auto proof = manasolve::CheckScript(s, p, true, {}, true, &paid);
    REQUIRE_MESSAGE(proof.ok(), proof.why);
    CHECK(paid.players[0].hand.empty());
    CHECK(paid.spells_cast_this_turn - s.spells_cast_this_turn == 2);
    CHECK(paid.battlefield.size() == s.battlefield.size() + 3);
    CHECK(DevotionTo(paid, 0, "G") == 6);
    CHECK(paid.floating_mana.Total() == 0);
    CHECK(std::count_if(paid.battlefield.begin(), paid.battlefield.end(), [](const Permanent& permanent)
          { return permanent.controller_index == 0 && permanent.card.IsLand() && permanent.tapped; }) == 4);
    for (bool augment : { false, true })
    {
        auto q = manasolve::LineQueryFromPlan(s, p, true);
        q.order = manasolve::OrderPolicy::Fixed;
        q.augment = augment;
        q.augment_ext = false;
        manasolve::ResourceMemoClear();
        auto solver = manasolve::MakeSolver("resource");
        auto result = manasolve::SolveChecked(*solver, q);
        CHECK_MESSAGE(result.kind == manasolve::Verdict::Payable,
                      "augment=", augment, " ", result.unmodeled_reason);
        if (result.kind == manasolve::Verdict::Payable)
        { CHECK(manasolve::CheckCompleteCertificate(q, result.cert)); }
    }
}

TEST_CASE("mana tail policy: nested forecast scopes retain configuration and restore generation")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    GameState state = Board({ "Forest" }, {});
    const auto normal_midturn = TurnSolver::MidTurnStateKeyOf(state);
    const auto normal_dedup = TurnSolver::DedupKeyOf(state);
    CHECK(manasolve::play::AugmentGenerationOn());
    {
        manasolve::play::NativeManaTailScope outer(true);
        CHECK_FALSE(manasolve::play::AugmentGenerationOn());
        CHECK(manasolve::play::AugmentOn());
        CHECK(manasolve::play::PlanCertificateOn());
        CHECK(TurnSolver::MidTurnStateKeyOf(state) != normal_midturn);
        CHECK(TurnSolver::DedupKeyOf(state) != normal_dedup);
        {
            manasolve::play::NativeManaTailScope inner(false);
            CHECK_FALSE(manasolve::play::AugmentGenerationOn());
        }
        CHECK_FALSE(manasolve::play::AugmentGenerationOn());
    }
    CHECK(manasolve::play::AugmentGenerationOn());
    CHECK(TurnSolver::MidTurnStateKeyOf(state) == normal_midturn);
    CHECK(TurnSolver::DedupKeyOf(state) == normal_dedup);
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 0;
    const auto disabled_key = TurnSolver::MidTurnStateKeyOf(state);
    manasolve::play::NativeManaTailScope inactive(true);
    CHECK_FALSE(manasolve::play::NativeManaTailActive());
    CHECK(TurnSolver::MidTurnStateKeyOf(state) == disabled_key);
}

TEST_CASE("resource solver: added ideal order survives breakpoint ranks and recorded continuations")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    AccomplishedAlchemistProvider provider;
    GameState s = Board({ "Forest", "Forest", "Forest", "Arbor Elf", "Elvish Harbinger", "Accomplished Alchemist" },
                        { "Stroke of Genius", "Feed the Clan", "Weather the Storm", "Living Wish", "Nourish" });
    s.m_provider = &provider;
    TurnSolver::Plan original;
    original.land_decided = true;
    original.mana_solver_added = true;
    original.actions = { Cast(s, "Stroke of Genius"), Cast(s, "Feed the Clan"),
                         Cast(s, "Weather the Storm"), Cast(s, "Living Wish") };
    original.actions[0].chosen_x = 3;
    TurnSolver::Plan base = original;
    REQUIRE(manasolve::RealiseAddedManaOrder(s, base, true));
    // A captured prefix's continuation ranks and a committed record refer to this same
    // main cast order. Adding either piece of continuation metadata must preserve it.
    for (bool recorded : { false, true })
    {
        TurnSolver::Plan child = original;
        child.bp_choice = 0;
        if (recorded) { child.breakpoint_actions = { Cast(s, "Nourish") }; }
        CHECK(manasolve::RealiseAddedManaOrder(s, child, true));
        REQUIRE(child.actions.size() == base.actions.size());
        CHECK(child.searched_order == base.searched_order);
        for (std::size_t i = 0; i < base.actions.size(); ++i)
        { CHECK(child.actions[i].card_name == base.actions[i].card_name); }
    }
    s.deck_reads_lifegain_in_play = true;
    int number = 200;
    for (const char* name : { "Wild Growth", "Forest", "Living Wish", "Nourish", "Forest", "Forest", "Forest" })
    {
        Card c = CardDatabase::Instance().Lookup(name)->card;
        c.m_number = number++;
        s.players[0].library.push_back(c);
    }
    Card side = CardDatabase::Instance().Lookup("Galvanic Alchemist")->card;
    side.m_number = 300;
    s.players[0].sideboard.push_back(side);
    ManaCost captured_hold, resumed_hold;
    GameState whole, resumed;
    REQUIRE(TurnSolver::BpResumeLineHoldForTest(s, original, true, captured_hold, resumed_hold,
                                               &whole, &resumed));
    CHECK(whole.players[0].life_gained_this_turn == resumed.players[0].life_gained_this_turn);
    CHECK(TurnSolver::MidTurnStateKeyOf(whole) == TurnSolver::MidTurnStateKeyOf(resumed));
}

TEST_CASE("mana tail policy: direct horizon Solve uses native collection and actual D0 retains augment")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_NATIVE_TAIL] = 1;
    struct Probe : AccomplishedAlchemistProvider
    {
        mutable std::vector<bool> augmented;
        bool RestrictsCollectedActions() const override { return true; }
        bool CollectedActionAllowed(const GameState&, const Action&, bool) const override
        { augmented.push_back(manasolve::play::AugmentGenerationOn()); return true; }
    } provider;
    GameState state = Board({ "Forest" }, { "Sol Ring" });
    state.m_provider = &provider;
    auto expect_collection = [&](bool augmented)
    {
        REQUIRE_FALSE(provider.augmented.empty());
        CHECK(std::all_of(provider.augmented.begin(), provider.augmented.end(),
                          [&](bool observed) { return observed == augmented; }));
        provider.augmented.clear();
        CHECK(manasolve::play::AugmentGenerationOn()); // generation context restored at return
    };
    (void)TurnSolver::Solve(state, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
    expect_collection(false);
    {
        const TurnSolver::GreedyPermit actual(TurnSolver::GreedySite::D0Runner, 0);
        (void)TurnSolver::Solve(state, true, actual);
        expect_collection(true);
        // An actual D0 turn may itself ask a depth-zero helper; it is still the actual decision.
        (void)TurnSolver::Solve(state, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
        expect_collection(true);
    }
}

TEST_CASE("Alchemist fuel policy: actual collection holds early life and keeps untap-ready fuel")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    AccomplishedAlchemistProvider provider;
    GameState s = Board({ "Forest", "Forest", "Forest", "Forest" },
                        { "Nourish", "Feed the Clan", "Weather the Storm", "Sol Ring" });
    s.m_provider = &provider;
    auto fuel = [&]()
    {
        const auto actions = TurnSolver::CollectActionsForTest(s, true);
        return std::count_if(actions.begin(), actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && (a.card_name == "Nourish"
            || a.card_name == "Feed the Clan" || a.card_name == "Weather the Storm"); });
    };
    heurarm::t_arm[heurarm::AA_HOLD_EARLY_LIFE] = 0;
    REQUIRE(fuel() == 3);
    heurarm::t_arm[heurarm::AA_HOLD_EARLY_LIFE] = 1;
    if (DecisionUnpruned())
    {
        // Run this audit branch in a fresh MTG_UNPRUNED=1 process; the flag is cached.
        CHECK(fuel() == 3);
        {
            ExecutorMenuScope shipped;
            CHECK(fuel() == 0);
        }
        CHECK(fuel() == 3);
        return;
    }
    CHECK(fuel() == 0);
    const auto other = TurnSolver::CollectActionsForTest(s, true);
    CHECK(std::any_of(other.begin(), other.end(), [](const Action& a) { return a.card_name == "Sol Ring"; }));
    Permanent alchemist;
    alchemist.card = CardDatabase::Instance().Lookup("Accomplished Alchemist")->card;
    alchemist.card.m_number = 20;
    alchemist.controller_index = alchemist.owner_index = 0;
    alchemist.entered_this_turn = true;
    s.battlefield.push_back(alchemist);
    CHECK(fuel() == 0);
    s.battlefield.back().entered_this_turn = false;
    s.battlefield.back().tapped = true; // untapping it can still convert life gained this turn
    CHECK(fuel() == 3);
    s.battlefield.back().entered_this_turn = true;
    s.battlefield.back().temp_haste = true;
    CHECK(fuel() == 3);
}

TEST_CASE("EDF untapper policy: actual collection holds neutral payloads and keeps mana or loop uses")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    EldraziFlickerProvider provider;
    auto payloads = [&](GameState& s)
    {
        s.m_provider = &provider;
        const auto actions = TurnSolver::CollectActionsForTest(s, true);
        return std::count_if(actions.begin(), actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.def && a.def->params.etb_untap_lands > 0; });
    };
    auto aura = [](GameState& s, const char* name, int id, int host)
    {
        Permanent p;
        p.card = CardDatabase::Instance().Lookup(name)->card;
        p.card.m_number = id;
        p.controller_index = p.owner_index = 0;
        p.aura_attached_to = host;
        s.battlefield.push_back(p);
    };
    GameState cloud = Board({ "Yavimaya Coast", "Conservatory" },
                            { "Cloud of Faeries", "Emiel the Blessed", "Eladamri's Call" });
    cloud.players[0].lands_played_this_turn = 1;
    heurarm::t_arm[heurarm::EDF_HOLD_EARLY_UNTAPPERS] = 0;
    REQUIRE(payloads(cloud) > 0);
    heurarm::t_arm[heurarm::EDF_HOLD_EARLY_UNTAPPERS] = 1;
    if (DecisionUnpruned())
    {
        CHECK(payloads(cloud) > 0);
        { ExecutorMenuScope shipped; CHECK(payloads(cloud) == 0); }
        CHECK(payloads(cloud) > 0);
        return;
    }
    CHECK(payloads(cloud) == 0);
    if (EnvOn("MTG_HUMAN_PLAY"))
    {
        g_human_play_suppressed = false;
        CHECK(HumanPlayActive());
        CHECK(payloads(cloud) > 0);
        g_human_play_suppressed = true;
    }
    Action discounted = Cast(cloud, "Cloud of Faeries");
    discounted.cost.generic = 0;
    CHECK(provider.CollectedActionAllowed(cloud, discounted, true));
    GameState unknown = cloud;
    unknown.players[0].hand.push_back(CardDatabase::Instance().Lookup("Sol Ring")->card);
    CHECK(payloads(unknown) > 0);
    GameState drakes = Board({ "Yavimaya Coast", "Conservatory" },
                             { "Peregrine Drake", "Peregrine Drake" });
    drakes.players[0].lands_played_this_turn = 1;
    aura(drakes, "Wild Growth", 10, 1);
    aura(drakes, "Fertile Ground", 11, 1);
    aura(drakes, "Trace of Abundance", 12, 2);
    heurarm::t_arm[heurarm::EDF_HOLD_EARLY_UNTAPPERS] = 0;
    REQUIRE(payloads(drakes) > 0);
    heurarm::t_arm[heurarm::EDF_HOLD_EARLY_UNTAPPERS] = 1;
    CHECK(payloads(drakes) == 0);
    drakes.players[0].hand.push_back(CardDatabase::Instance().Lookup("Emiel the Blessed")->card);
    CHECK(payloads(drakes) > 0); // zero initial profit can still start a profitable blink loop
    Permanent outlet;
    outlet.card = drakes.players[0].hand.back();
    outlet.card.m_number = 20;
    outlet.controller_index = outlet.owner_index = 0;
    drakes.players[0].hand.pop_back();
    drakes.battlefield.push_back(outlet);
    CHECK(payloads(drakes) > 0);

    GameState profit = Board({ "Yavimaya Coast", "Conservatory" }, { "Cloud of Faeries" });
    profit.players[0].lands_played_this_turn = 1;
    aura(profit, "Wild Growth", 10, 1);
    CHECK(payloads(profit) > 0);
    profit.battlefield.back().card = CardDatabase::Instance().Lookup("Overgrowth")->card;
    profit.battlefield[0].tapped = profit.battlefield[1].tapped = true;
    profit.floating_mana.blue = 1;
    profit.floating_mana.colorless = 1;
    CHECK(payloads(profit) > 0); // initial tappedness does not erase the refund

    GameState improve = Board({ "Yavimaya Coast", "Conservatory" }, { "Cloud of Faeries", "Overgrowth" });
    improve.players[0].lands_played_this_turn = 1;
    CHECK(payloads(improve) > 0);
    improve.players[0].hand.back() = CardDatabase::Instance().Lookup("Training Grounds")->card;
    CHECK(payloads(improve) > 0);
    improve.players[0].hand.back() = CardDatabase::Instance().Lookup("Yavimaya Coast")->card;
    improve.players[0].lands_played_this_turn = 0;
    CHECK(payloads(improve) > 0);

    GameState reduced = Board({ "Yavimaya Coast", "Conservatory", "Emiel the Blessed", "Training Grounds" },
                              { "Cloud of Faeries" });
    reduced.players[0].lands_played_this_turn = 1;
    CHECK(payloads(reduced) > 0);
}

TEST_CASE("resource solver: declared flashback uses the graveyard bill and physical copies")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    auto flashback = [](const GameState& state)
    {
        Action a = Cast(state, "Faithless Looting");
        a.kind = Action::Kind::CastFromGraveyard;
        a.hand_index = -1;
        a.cost = GraveyardCastSpellCost(*a.def, state);
        return a;
    };
    auto add_copy = [](GameState& state, int number)
    {
        Card c = CardDatabase::Instance().Lookup("Faithless Looting")->card;
        c.m_number = number;
        state.players[0].graveyard.push_back(c);
    };
    SUBCASE("a rock funds the more expensive flashback")
    {
        GameState s = Board({ "Mountain", "Mountain" }, { "Sol Ring" });
        add_copy(s, 200);
        TurnSolver::Plan p;
        p.land_decided = true;
        p.searched_order = true;
        p.actions = { Cast(s, "Sol Ring"), flashback(s) };
        CHECK(p.actions.back().cost.ToString() == "{2}{R}");
        GameState end;
        REQUIRE(manasolve::CheckScript(s, p, true, {}, true, &end).ok());
        CHECK(end.spells_cast_this_turn == 2);
        CHECK(end.players[0].graveyard.empty());
        CHECK(Run(s, p.actions).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("a declared graveyard reducer discounts only the later flashback")
    {
        GameState s = Board({ "Island", "Island", "Mountain", "Mountain", "Mountain" }, { "Patrician Geist" });
        add_copy(s, 200);
        const std::vector<Action> acts{ Cast(s, "Patrician Geist"), flashback(s) };
        CHECK(Run(s, acts).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("a hand cast supplies exactly one later flashback copy")
    {
        GameState s = Board({ "Mountain", "Mountain", "Mountain", "Mountain" }, { "Faithless Looting" });
        TurnSolver::Plan p;
        p.land_decided = true;
        p.searched_order = true;
        p.actions = { Cast(s, "Faithless Looting"), flashback(s) };
        GameState end;
        REQUIRE(manasolve::CheckScript(s, p, true, {}, true, &end).ok());
        CHECK(end.spells_cast_this_turn == 2);
        CHECK(end.players[0].graveyard.empty());
        const auto v = Run(s, p.actions);
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckSafeScript(s, p, true, v.cert.script));
        CHECK(manasolve::CheckSafeScript(s, p, true, v.cert.script, nullptr, true));
        p.actions.push_back(flashback(s));
        CHECK(Run(s, p.actions).kind == manasolve::Verdict::Unmodeled);
    }
    SUBCASE("the cheaper printed bill cannot pay the flashback")
    {
        GameState s = Board({ "Mountain" }, {});
        add_copy(s, 200);
        CHECK(Run(s, { flashback(s) }).kind == manasolve::Verdict::Unpayable);
    }
    SUBCASE("one copy cannot fund two declared casts, including after a warm memo")
    {
        GameState s = Board({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, {});
        add_copy(s, 200);
        TurnSolver::Plan p;
        p.land_decided = true;
        p.searched_order = true;
        p.actions = { flashback(s), flashback(s) };
        manasolve::ResourceMemoClear();
        auto solver = manasolve::MakeSolver("resource");
        auto solve = [&]() { return manasolve::SolveChecked(*solver, manasolve::LineQueryFromPlan(s, p, true)); };
        CHECK(solve().kind == manasolve::Verdict::Unmodeled);
        add_copy(s, 201);
        auto v = solve();
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCertificate(manasolve::LineQueryFromPlan(s, p, true), v.cert).ok());
        s.players[0].graveyard.pop_back();
        CHECK(solve().kind == manasolve::Verdict::Unmodeled);
    }
}

TEST_CASE("resource solver: the devotion-growing land line reaches the real menu")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    heurarm::t_arm[heurarm::MANA_NATIVE_TAIL] = 1;
    BeastsProvider provider;
    GameState s = Board({ "Stomping Ground", "Forest", "Forest", "Utopia Sprawl", "Wild Growth", "Thragtusk" },
                        { "Krosan Warchief", "Nykthos, Shrine to Nyx", "Kaheera, the Orphanguard", "Contested Cliffs", "Garruk's Packleader" });
    s.m_provider = &provider;
    s.battlefield[3].aura_attached_to = 1;
    s.battlefield[3].chosen_color = static_cast<int>(Color::Green);
    s.battlefield[4].aura_attached_to = 1;
    REQUIRE(provider.NativeManaTailPolicy(s));
    REQUIRE(manasolve::play::AugmentGenerationOn()); // the provider flag alone cannot narrow the real window
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto found = std::find_if(plans.begin(), plans.end(), [](const auto& plan)
    {
        if (plan.land_to_play != "Nykthos, Shrine to Nyx" || plan.actions.size() != 2) { return false; }
        bool kaheera = false, packleader = false;
        for (const auto& action : plan.actions)
        {
            if (action.kind != Action::Kind::CastFromHand) { return false; }
            kaheera |= action.card_name == "Kaheera, the Orphanguard";
            packleader |= action.card_name == "Garruk's Packleader";
        }
        return kaheera && packleader;
    });
    REQUIRE(found != plans.end());
    {
        manasolve::play::NativeManaTailScope tail(provider.NativeManaTailPolicy(s));
        const auto tail_plans = TurnSolver::EnumerateMainPlans(s, true);
        CHECK(std::none_of(tail_plans.begin(), tail_plans.end(), [&](const auto& plan)
        { return plan.land_to_play == found->land_to_play && plan.actions.size() == 2
            && std::any_of(plan.actions.begin(), plan.actions.end(), [](const auto& action)
               { return action.card_name == "Kaheera, the Orphanguard"; })
            && std::any_of(plan.actions.begin(), plan.actions.end(), [](const auto& action)
               { return action.card_name == "Garruk's Packleader"; }); }));
        // A searched plan can still be paid even while a forecast uses native generation.
        auto marked = *found;
        marked.mana_solver_added = true;
        std::vector<manaoracle::PayOption> script;
        REQUIRE(manasolve::play::PlanCertificateScript(s, marked, true, script));
        CHECK(manasolve::CheckSafeScript(s, marked, true, script));
        CHECK(manasolve::CheckSafeScript(s, marked, true, script, nullptr, true));
    }
    REQUIRE(manasolve::play::AugmentGenerationOn());
    const auto restored = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(std::any_of(restored.begin(), restored.end(), [&](const auto& plan)
    { return plan.land_to_play == found->land_to_play && plan.actions.size() == 2
        && std::any_of(plan.actions.begin(), plan.actions.end(), [](const auto& action)
           { return action.card_name == "Kaheera, the Orphanguard"; })
        && std::any_of(plan.actions.begin(), plan.actions.end(), [](const auto& action)
           { return action.card_name == "Garruk's Packleader"; }); }));
    GameState end;
    REQUIRE(manasolve::CheckScript(s, *found, true, {}, true, &end).ok());
    CHECK(end.spells_cast_this_turn - s.spells_cast_this_turn == 2);
}

TEST_CASE("mana payment: a conversion receipt preserves the other floating colours")
{
    EnsureCards();
    GameState s = Board({ "Nykthos, Shrine to Nyx", "Questing Beast", "Thragtusk" }, {});
    s.floating_mana.blue = s.floating_mana.red = s.floating_mana.green = 1;
    REQUIRE(DevotionTo(s, 0, "G") == 3);
    TurnSolver::PreTap tap;
    tap.name = "Nykthos, Shrine to Nyx";
    tap.num = 1;
    tap.color = static_cast<int>(Color::Green);
    tap.feed_colors = { static_cast<int>(Color::Red), static_cast<int>(Color::Green) };

    SUBCASE("the mixed feed leaves blue for the next payment")
    {
        REQUIRE(ApplyEnginePreTap(s, tap).empty());
        CHECK(s.floating_mana.blue == 1);
        CHECK(s.floating_mana.red == 0);
        CHECK(s.floating_mana.green == 3);
        CHECK(s.battlefield[0].tapped);
        ManaCost next;
        next.blue = 1;
        CHECK(PayCostFromFloat(s, next));
    }
    SUBCASE("a missing named unit does not substitute another colour")
    {
        tap.feed_colors = { static_cast<int>(Color::Red), static_cast<int>(Color::Red) };
        CHECK_FALSE(ApplyEnginePreTap(s, tap).empty());
        CHECK(s.floating_mana.blue == 1);
        CHECK(s.floating_mana.red == 1);
        CHECK(s.floating_mana.green == 1);
        CHECK_FALSE(s.battlefield[0].tapped);
    }
    SUBCASE("a short receipt cannot discount the activation fee")
    {
        tap.feed_colors.resize(1);
        CHECK_FALSE(ApplyEnginePreTap(s, tap).empty());
        CHECK(s.floating_mana.Total() == 3);
        CHECK_FALSE(s.battlefield[0].tapped);
    }
    SUBCASE("an invalid colour is refused before changing the pool")
    {
        tap.feed_colors[0] = 6;
        CHECK_FALSE(ApplyEnginePreTap(s, tap).empty());
        CHECK(s.floating_mana.Total() == 3);
        CHECK_FALSE(s.battlefield[0].tapped);
    }
    SUBCASE("the free face cannot carry an activation receipt")
    {
        tap.color = static_cast<int>(Color::Colorless);
        CHECK_FALSE(ApplyEnginePreTap(s, tap).empty());
        CHECK(s.floating_mana.Total() == 3);
        CHECK_FALSE(s.battlefield[0].tapped);
    }
}

TEST_CASE("resource solver: scaled generic feeds retain colour profiles and subtype choices")
{
    EnsureCards();
    SUBCASE("a smaller red devotion cannot borrow the largest green yield")
    {
        GameState red = Board({ "Nykthos, Shrine to Nyx", "Forest", "Forest", "Questing Beast", "Herald of Ilharg" },
                              { "Lightning Bolt" });
        REQUIRE(DevotionTo(red, 0, "G") == 3);
        REQUIRE(DevotionTo(red, 0, "R") == 1);
        auto result = Run(red, { Cast(red, "Lightning Bolt") });
        REQUIRE(result.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::ResourceMemoSize() == 0); // a complete-engine proof is not a model-key memo
        GameState green = Board({ "Nykthos, Shrine to Nyx", "Forest", "Forest", "Questing Beast", "Thragtusk" },
                                { "Lightning Bolt" });
        REQUIRE(DevotionTo(green, 0, "G") == 3);
        REQUIRE(DevotionTo(green, 0, "R") == 0);
        CHECK(Run(green, { Cast(green, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
    }
    SUBCASE("Baldur counts the other Gates even when they are tapped")
    {
        GameState s = Board({ "Baldur's Gate", "Forest", "Forest", "Boros Guildgate", "Boros Guildgate", "Boros Guildgate" },
                            { "Lightning Bolt" });
        for (std::size_t i = 3; i < s.battlefield.size(); ++i) { s.battlefield[i].tapped = true; }
        REQUIRE(ScaledManaYieldFor(s, &s.battlefield[0], Color::Red) == 3);
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("Three Tree City reads the stored type instead of the definition fallback")
    {
        GameState s = Board({ "Three Tree City", "Forest", "Forest", "Tidal Warrior", "Tidal Warrior", "Tidal Warrior" },
                            { "Lightning Bolt" });
        s.battlefield[0].chosen_subtype_id = SubtypeRegistry::Instance().Id("Merfolk");
        REQUIRE(ScaledManaYieldFor(s, &s.battlefield[0], Color::Red) == 3);
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
        s.battlefield[0].chosen_subtype_id = SubtypeRegistry::Instance().Id("Goblin");
        REQUIRE(ScaledManaYieldFor(s, &s.battlefield[0], Color::Red) == 0);
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
    }
}

TEST_CASE("resource solver: scaled board cache follows temporary credit and linked Island effects")
{
    EnsureCards();
    struct RestoreCredit
    {
        bool old = ScaledEntrantCreditArmed();
        ~RestoreCredit() { ScaledEntrantCreditArmed() = old; }
    } restore;
    ScaledEntrantCreditArmed() = false;
    GameState s = Board({ "Three Tree City", "Forest", "Forest", "Tide Shaper", "Tidal Warrior", "Tidal Warrior" },
                        { "Lightning Bolt" });
    s.battlefield[0].chosen_subtype_id = SubtypeRegistry::Instance().Id("Merfolk");
    REQUIRE(ScaledManaYieldFor(s, &s.battlefield[0], Color::Red) == 3);
    // Run clears the line memo, but intentionally retains the board-part cache.
    REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    SUBCASE("temporary future-entrant credit makes the source unmodeled")
    {
        ScaledEntrantCreditArmed() = true;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        ScaledEntrantCreditArmed() = false;
    }
    SUBCASE("a linked Tide Shaper replaces the source's mana abilities")
    {
        s.battlefield[3].islandize_target = 1;
        REQUIRE(LandTypeChangedToIsland(s, s.battlefield[0]));
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.battlefield[3].islandize_target = -1;
        REQUIRE_FALSE(LandTypeChangedToIsland(s, s.battlefield[0]));
    }
    CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: board cache follows graveyard land fuel in both directions")
{
    EnsureCards();
    GameState s = Board({ "Deathrite Shaman" }, { "Lightning Bolt" });
    Card fuel;
    fuel.m_name = "Forest";
    fuel.RehashName();
    fuel.m_number = 600;
    Card spent = fuel;
    spent.m_name = "Lightning Bolt";
    spent.RehashName();

    SUBCASE("a newly available land makes the previously inactive source usable")
    {
        s.players[0].graveyard.push_back(spent);
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.players[0].graveyard[0] = fuel;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("consuming the last land removes the previously usable source")
    {
        s.players[0].graveyard.push_back(fuel);
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
        s.players[0].graveyard[0] = spent;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        // The current engine uses the controller's own graveyard only.
        s.players[1].graveyard.push_back(fuel);
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.players[0].graveyard[0] = fuel;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    }
}

TEST_CASE("resource solver: board cache follows equipment granting a new mana creature haste")
{
    EnsureCards();
    GameState s = Board({ "Birds of Paradise", "Lightning Greaves" }, { "Lightning Bolt" });
    s.battlefield[0].entered_this_turn = true;
    SUBCASE("equipping makes the previously sick source usable")
    {
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.battlefield[1].equipped_to = 1;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("moving the equipment removes the haste permission")
    {
        s.battlefield[1].equipped_to = 1;
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
        s.battlefield[1].equipped_to = 0;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.battlefield[0].entered_this_turn = false;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("derived haste also changes the tap permission")
    {
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.battlefield[0].cond_haste = true;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
        s.battlefield[0].cond_haste = false;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
    }
}

TEST_CASE("resource solver: board cache follows a charge land's coloured mana availability")
{
    EnsureCards();
    GameState s = Board({ "Tendo Ice Bridge" }, { "Lightning Bolt", "Sol Ring" });
    SUBCASE("adding a charge restores the coloured face")
    {
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.battlefield[0].charge_counters = 1;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("spending the last charge leaves only the colourless face")
    {
        s.battlefield[0].charge_counters = 1;
        REQUIRE(Run(s, { Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
        s.battlefield[0].charge_counters = 0;
        CHECK(Run(s, { Cast(s, "Lightning Bolt") }).kind != manasolve::Verdict::Payable);
        s.floating_mana.colorless = 1;
        CHECK(Run(s, { Cast(s, "Sol Ring") }).kind == manasolve::Verdict::Payable);
    }
}

TEST_CASE("resource solver: board cache follows a power-scaled source's temporary pump")
{
    EnsureCards();
    GameState s = Board({ "Marwyn, the Nurturer" }, { "Elvish Archdruid" });
    SUBCASE("the pump makes the same source fund the spell")
    {
        REQUIRE(Run(s, { Cast(s, "Elvish Archdruid") }).kind != manasolve::Verdict::Payable);
        s.battlefield[0].temp_power_bonus = 2;
        REQUIRE(ScaledDorkCount(s, 0, *CardDatabase::Instance().Lookup("Marwyn, the Nurturer")) == 3);
        CHECK(Run(s, { Cast(s, "Elvish Archdruid") }).kind == manasolve::Verdict::Payable);
    }
    SUBCASE("an expired pump cannot keep funding the spell")
    {
        s.battlefield[0].temp_power_bonus = 2;
        REQUIRE(Run(s, { Cast(s, "Elvish Archdruid") }).kind == manasolve::Verdict::Payable);
        s.battlefield[0].temp_power_bonus = 0;
        CHECK(Run(s, { Cast(s, "Elvish Archdruid") }).kind != manasolve::Verdict::Payable);
    }
}

TEST_CASE("resource solver: scaled yields arrive after the growing permanent")
{
    EnsureCards();
    GameState s = Board({ "Three Tree City", "Island", "Forest", "Forest" }, { "Tidal Warrior", "Lightning Bolt" });
    s.battlefield[0].chosen_subtype_id = SubtypeRegistry::Instance().Id("Merfolk");
    REQUIRE(ScaledManaYieldFor(s, &s.battlefield[0], Color::Red) == 0);
    CHECK(Run(s, { Cast(s, "Tidal Warrior"), Cast(s, "Lightning Bolt") }).kind == manasolve::Verdict::Payable);
    CHECK(Run(s, { Cast(s, "Lightning Bolt"), Cast(s, "Tidal Warrior") }).kind != manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: a land Aura accompanies a scaled fed tap")
{
    EnsureCards();
    GameState s = Board({ "Nykthos, Shrine to Nyx", "Forest", "Forest", "Questing Beast", "Wild Growth" },
                        { "Tree of Redemption" });
    s.battlefield[4].aura_attached_to = 1;
    REQUIRE(DevotionTo(s, 0, "G") == 3);
    auto result = Run(s, { Cast(s, "Tree of Redemption") });
    REQUIRE(result.kind == manasolve::Verdict::Payable);
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true;
    plan.actions = { Cast(s, "Tree of Redemption") };
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    GameState end;
    REQUIRE(manasolve::CheckCertificate(q, result.cert, &end).ok());
    CHECK(end.players[0].hand.empty());
    CHECK(end.floating_mana.Total() == 0);
}

TEST_CASE("resource solver: a scaled board keeps legal fresh-mint inspection separate from autonomous admission")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Nykthos, Shrine to Nyx", "Forest", "Forest", "Questing Beast", "Thragtusk" },
                        { "Gold Rush", "Elvish Mystic", "Elvish Mystic" });
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true;
    plan.actions = { Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic"), Cast(s, "Elvish Mystic") };
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.order = manasolve::OrderPolicy::Fixed;
    auto solver = manasolve::MakeSolver("resource");
    auto legal = manasolve::SolveChecked(*solver, q);
    CHECK(legal.kind == manasolve::Verdict::Payable);
    if (legal.kind == manasolve::Verdict::Payable)
    {
        CHECK(manasolve::CheckCertificate(q, legal.cert).ok());
        CHECK_FALSE(manasolve::CheckCompleteCertificate(q, legal.cert));
    }
    q.augment = true; q.augment_ext = false;
    CHECK(manasolve::SolveChecked(*solver, q).kind != manasolve::Verdict::Payable);
}

TEST_CASE("mana payment: a conversion receipt survives complete certificate replay")
{
    EnsureCards();
    GameState s = Board({ "Nykthos, Shrine to Nyx", "Questing Beast", "Thragtusk" },
                        { "Elvish Clancaller", "Supreme Phantom" });
    s.floating_mana.blue = s.floating_mana.red = s.floating_mana.green = 1;
    TurnSolver::Plan p;
    p.land_decided = true;
    p.searched_order = true;
    p.actions = { Cast(s, "Elvish Clancaller"), Cast(s, "Supreme Phantom") };
    const auto q = manasolve::LineQueryFromPlan(s, p, true);
    manasolve::Certificate cert;
    cert.order = { 0, 1 };
    cert.per_step.resize(2);
    manasolve::Tap tap;
    tap.tap.name = "Nykthos, Shrine to Nyx";
    tap.tap.num = 1;
    tap.tap.color = static_cast<int>(Color::Green);
    tap.tap.feed_colors = { static_cast<int>(Color::Red), static_cast<int>(Color::Green) };
    tap.units = 3;
    cert.per_step[0].taps.push_back(tap);
    cert.per_step[0].stash.blue = cert.per_step[0].stash.green = 1;
    std::string why;
    REQUIRE_MESSAGE(manasolve::CheckCompleteCertificate(q, cert, &why), why);

    // Without the receipt, the generic fee consumes blue. The two casts cost
    // four in total, so the original three floating units alone cannot pay them.
    auto missing = cert;
    missing.script.clear();
    missing.per_step[0].taps[0].tap.feed_colors.clear();
    CHECK_FALSE(manasolve::CheckCompleteCertificate(q, missing));

    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeSolver("resource");
    auto result = manasolve::SolveChecked(*solver, q);
    CHECK_MESSAGE(result.kind == manasolve::Verdict::Payable, result.unmodeled_reason);
    if (result.kind == manasolve::Verdict::Payable)
    {
        CHECK(manasolve::CheckCompleteCertificate(q, result.cert));
        bool receipt = false;
        for (const auto& payment : manasolve::ScriptFromSteps(q, result.cert))
        for (const auto& source : payment.taps)
        { receipt |= source.name == "Nykthos, Shrine to Nyx" && source.feed_colors.size() == 2; }
        CHECK(receipt);
    }
}

TEST_CASE("mana engine: global bonuses reach a Forest untapper without a land Aura")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    auto s = Board({ "Forest", "Arbor Elf", "Vernal Bloom" },
                   { "Scavenging Ooze", "Melira, Sylvok Outcast" });
    s.deck_has_land_tap_bonus = s.deck_has_land_aura = true;
    UntapLandHosts hosts;
    CHECK(UntapLandHostsOfUncached(s, s.battlefield[1], hosts) == 1);
    if (hosts.n > 0) { CHECK(hosts.bonus[0].green == 1); }
    CHECK(LandAuraBonus(s, s.battlefield[1]) == 1);
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true;
    p.actions = { Cast(s, "Scavenging Ooze"), Cast(s, "Melira, Sylvok Outcast") };
    const auto proof = manasolve::CheckScript(s, p, true, {}, true);
    CHECK_MESSAGE(proof.ok(), proof.why);
    s.battlefield[2].controller_index = 1; // Bloom is symmetric
    CHECK(UntapLandHostsOfUncached(s, s.battlefield[1], hosts) == 1);
    s.battlefield[2].card = CardDatabase::Instance().Lookup("Nissa, Who Shakes the World")->card;
    s.battlefield[2].card.m_number = 3;
    CHECK(UntapLandHostsOfUncached(s, s.battlefield[1], hosts) == 0); // opponent's Nissa is not ours

    s = Board({ "Forest", "Arbor Elf", "Gauntlet of Power", "Forest", "Spreading Seas" }, {});
    s.deck_has_land_tap_bonus = s.deck_has_land_aura = s.deck_has_islandize = true;
    s.battlefield[2].chosen_color = static_cast<int>(Color::Blue);
    s.battlefield[4].aura_attached_to = s.battlefield[4].islandize_target = 1;
    CHECK_FALSE(LandHasSubtypeNow(s, s.battlefield[0], "Forest"));
    CHECK(UntapLandHostsOfUncached(s, s.battlefield[1], hosts) == 0); // the enhanced Island is ineligible
}

TEST_CASE("resource solver: global land-tap bonuses follow physical taps and arrivals")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    auto check = [](GameState& s, const std::vector<const char*>& names,
                    manasolve::Verdict::Kind expected, const char* land = "", int colour = -1, int land_slot = 0)
    {
        s.deck_has_land_tap_bonus = s.deck_has_land_aura = true;
        TurnSolver::Plan p;
        p.land_decided = true;
        p.searched_order = true;
        p.land_to_play = land;
        p.land_slot = static_cast<int8_t>(land_slot);
        for (const char* name : names)
        {
            Action a = Cast(s, name);
            if (colour >= 0 && a.def->params.etb_choose_color) { a.chosen_x = colour + 1; }
            p.actions.push_back(a);
        }
        if (land_slot > 0)
        {
            // Native positive land slots count watcher casts. This timing fixture declares a
            // literal human sequence and supplies its exact step order below; it adds no live order.
            p.land_slot = 0;
            p.human_sequence = p.human_action_order = true;
            p.human_seq_len = static_cast<std::uint8_t>(p.actions.size());
            p.human_land_step = static_cast<std::int8_t>(land_slot);
        }
        if (expected == manasolve::Verdict::Payable)
        {
            const auto proof = manasolve::CheckScript(s, p, true, {}, true);
            REQUIRE_MESSAGE(proof.ok(), proof.why);
        }
        auto q = manasolve::LineQueryFromPlan(s, p, true);
        q.order = manasolve::OrderPolicy::Fixed;
        if (land_slot > 0)
        { std::rotate(q.steps.begin(), q.steps.begin() + 1, q.steps.begin() + land_slot + 1); }
        auto solver = manasolve::MakeSolver("resource");
        auto v = manasolve::SolveChecked(*solver, q);
        CHECK_MESSAGE(v.kind == expected, v.unmodeled_reason);
        if (v.kind == manasolve::Verdict::Payable)
        {
            CHECK(manasolve::CheckCompleteCertificate(q, v.cert));
            if (p.land_to_play.empty())
            {
                std::vector<int> order;
                for (int i = 0; i < static_cast<int>(p.actions.size()); ++i) { order.push_back(i); }
                static std::uint64_t next = 0x474c4f42414c0000ULL;
                const auto tag = ++next;
                REQUIRE(manasolve::ResourceAugmentMayPay(s, p.actions, order, false, true, tag));
                CHECK(manasolve::ResourceAugmentMemoProbe(s, p.actions, order, false, tag, false) != 0);
            }
        }
    };
    SUBCASE("existing symmetric bonus also works from the opponent's Bloom")
    {
        auto s = Board({ "Forest", "Vernal Bloom" }, { "Scavenging Ooze" });
        s.battlefield[1].controller_index = 1;
        check(s, { "Scavenging Ooze" }, manasolve::Verdict::Payable);
    }
    SUBCASE("an amplifier cannot pay its own cast")
    {
        auto s = Board({ "Forest", "Forest", "Forest" }, { "Vernal Bloom" });
        check(s, { "Vernal Bloom" }, manasolve::Verdict::Unpayable);
    }
    SUBCASE("declared amplifier grows only later taps")
    {
        auto s = Board({ "Forest", "Forest", "Forest", "Forest", "Forest" },
                       { "Vernal Bloom", "Scavenging Ooze" });
        check(s, { "Vernal Bloom", "Scavenging Ooze" }, manasolve::Verdict::Payable);
    }
    SUBCASE("a later land drop receives an existing bonus")
    {
        auto s = Board({ "Vernal Bloom" }, { "Forest", "Scavenging Ooze" });
        check(s, { "Scavenging Ooze" }, manasolve::Verdict::Payable, "Forest");
    }
    SUBCASE("a land after a declared amplifier receives the prefix bonus")
    {
        auto s = Board({ "Forest", "Forest", "Forest", "Forest" },
                       { "Vernal Bloom", "Forest", "Scavenging Ooze" });
        check(s, { "Vernal Bloom", "Scavenging Ooze" }, manasolve::Verdict::Payable, "Forest", -1, 1);
    }
    SUBCASE("a declared chooser uses its pinned colour")
    {
        auto s = Board({ "Forest", "Forest", "Forest", "Forest", "Forest", "Island" },
                       { "Gauntlet of Power", "Counterspell" });
        check(s, { "Gauntlet of Power", "Counterspell" }, manasolve::Verdict::Payable, "", static_cast<int>(Color::Blue));
    }
    SUBCASE("a future land's bonus depends on the locked amplifier even without board lands")
    {
        auto s = Board({ "Gauntlet of Power" }, { "Island", "Counterspell" });
        s.battlefield[0].chosen_color = static_cast<int>(Color::Blue);
        check(s, { "Counterspell" }, manasolve::Verdict::Payable, "Island");
        s.battlefield[0].chosen_color = static_cast<int>(Color::Green);
        check(s, { "Counterspell" }, manasolve::Verdict::Unpayable, "Island");
    }
    SUBCASE("ETB untaps return amplified initially tapped lands")
    {
        auto s = Board({ "Forest", "Island", "Vernal Bloom" }, { "Cloud of Faeries", "Scavenging Ooze" });
        s.battlefield[0].tapped = s.battlefield[1].tapped = true;
        s.floating_mana.blue = s.floating_mana.colorless = 1;
        check(s, { "Cloud of Faeries", "Scavenging Ooze" }, manasolve::Verdict::Payable);
    }
    SUBCASE("existing untapper re-taps a doubled Forest")
    {
        auto s = Board({ "Forest", "Arbor Elf", "Vernal Bloom" }, { "Scavenging Ooze", "Melira, Sylvok Outcast" });
        check(s, { "Scavenging Ooze", "Melira, Sylvok Outcast" }, manasolve::Verdict::Payable);
    }
    SUBCASE("declared amplifier also grows a preserved untapper")
    {
        auto s = Board({ "Forest", "Arbor Elf" }, { "Vernal Bloom", "Scavenging Ooze" });
        s.battlefield[0].tapped = true;
        s.floating_mana.green = 4;
        check(s, { "Vernal Bloom", "Scavenging Ooze" }, manasolve::Verdict::Payable);
    }
    SUBCASE("a hasted untapper born after the amplifier receives its grown host profile")
    {
        auto s = Board({ "Forest", "Concordant Crossroads" },
                       { "Vernal Bloom", "Arbor Elf", "Scavenging Ooze" });
        s.battlefield[0].tapped = true;
        s.floating_mana.green = 5;
        check(s, { "Vernal Bloom", "Arbor Elf", "Scavenging Ooze" }, manasolve::Verdict::Payable);
    }
    SUBCASE("a fixed green bonus cannot become a second blue")
    {
        auto s = Board({ "Breeding Pool", "Vernal Bloom" }, { "Counterspell" });
        check(s, { "Counterspell" }, manasolve::Verdict::Unpayable);
    }
    SUBCASE("legendary replacement is explicit rather than counted twice")
    {
        auto s = Board({ "Forest", "Forest", "Forest", "Forest", "Forest", "Nissa, Who Shakes the World" },
                       { "Nissa, Who Shakes the World", "Jumbo Cactuar" });
        s.battlefield.back().loyalty = 5;
        check(s, { "Nissa, Who Shakes the World", "Jumbo Cactuar" }, manasolve::Verdict::Unmodeled);
    }
    SUBCASE("chosen-colour bonus is basic-only and controller-qualified")
    {
        auto s = Board({ "Island", "Gauntlet of Power" }, { "Counterspell" });
        s.battlefield[1].chosen_color = static_cast<int>(Color::Blue);
        check(s, { "Counterspell" }, manasolve::Verdict::Payable);
        s.battlefield[0].card = CardDatabase::Instance().Lookup("Breeding Pool")->card;
        s.battlefield[0].card.m_number = 1;
        check(s, { "Counterspell" }, manasolve::Verdict::Unpayable);
        s = Board({ "Forest", "Nissa, Who Shakes the World" }, { "Scavenging Ooze" });
        s.battlefield[1].controller_index = 1;
        check(s, { "Scavenging Ooze" }, manasolve::Verdict::Unpayable);
    }
}

TEST_CASE("resource solver: global bonus mana retains its snow source")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    auto s = Board({ "Snow-Covered Forest", "Vernal Bloom" }, {});
    s.deck_has_land_tap_bonus = s.deck_has_land_aura = true;
    int snow_bonus = 0;
    ForEachLandTapBonus(s, 0, *CardDatabase::Instance().Lookup("Snow-Covered Forest"), &s.battlefield[0],
        [&](Color, int n, bool snow) { if (snow) { snow_bonus += n; } });
    CHECK(snow_bonus == 0);
    Action bill;
    bill.kind = Action::Kind::CastFromHand; // the resource API's bare-payment query
    bill.is_noncreature = true;
    bill.cost.generic = bill.cost.snow_pips = 2;
    TurnSolver::Plan plan;
    plan.land_decided = plan.searched_order = true;
    plan.actions = { bill };
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.want_cert = false;
    auto solver = manasolve::MakeSolver("resource");
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Unpayable);
    s.battlefield[1].card.AddSupertype(Supertype::Snow);
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Payable);

    s = Board({ "Swamp" }, {});
    s.deck_has_land_tap_bonus = s.deck_has_land_aura = true;
    s.players[0].swamp_bbbb_emblem = true;
    q = manasolve::LineQueryFromPlan(s, plan, true);
    q.want_cert = false;
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Unpayable);
    s.battlefield[0].card.AddSupertype(Supertype::Snow);
    snow_bonus = 0;
    ForEachLandTapBonus(s, 0, *CardDatabase::Instance().Lookup("Swamp"), &s.battlefield[0],
        [&](Color, int n, bool snow) { if (snow) { snow_bonus += n; } });
    CHECK(snow_bonus == 3); // the emblem grants the ability to the land itself
    q = manasolve::LineQueryFromPlan(s, plan, true);
    q.want_cert = false;
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Payable);

    // The virtual G-only untapper still omits host colour/snow faces. Failure must remain
    // Unknown rather than claiming that the second physical Snow Forest tap cannot pay {S}.
    s = Board({ "Snow-Covered Forest", "Arbor Elf", "Vernal Bloom" }, {});
    s.deck_has_land_tap_bonus = s.deck_has_land_aura = true;
    q = manasolve::LineQueryFromPlan(s, plan, true);
    q.want_cert = false;
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Unmodeled);
}

TEST_CASE("mana ideal order: cached one-step effects retain whole-line haste relationships")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest", "Forest", "Forest" },
                        { "Melira, Sylvok Outcast", "Elvish Mystic", "Concordant Crossroads" });
    auto order = [&](std::vector<Action> actions)
    {
        TurnSolver::Plan p;
        p.land_decided = p.searched_order = true; p.actions = std::move(actions);
        const auto q = manasolve::LineQueryFromPlan(s, p, true);
        return manasolve::ResourceIdealOrder(q);
    };
    const auto melira = Cast(s, "Melira, Sylvok Outcast");
    const auto dork = Cast(s, "Elvish Mystic");
    const auto haste = Cast(s, "Concordant Crossroads");
    // With no haste, both are consumers and retain their supplied order.
    CHECK(order({ melira, dork }) == std::vector<int>{ 0, 1 });
    // The dork's cached one-step effect is still false, but the pair makes both
    // mana enablers. Crossroads precedes it even after the earlier query warmed the cache.
    CHECK(order({ dork, haste }) == std::vector<int>{ 1, 0 });
    CHECK(order({ melira, dork }) == std::vector<int>{ 0, 1 });
    // A board haste grant changes the step's canonical inputs, even though
    // the board's initial mana sources still consist of the same four Forests.
    Permanent p;
    p.card = CardDatabase::Instance().Lookup("Concordant Crossroads")->card;
    p.card.m_number = 50; p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
    CHECK(order({ melira, dork }) == std::vector<int>{ 1, 0 });
    s.battlefield.pop_back();
    CHECK(order({ melira, dork }) == std::vector<int>{ 0, 1 });
}

TEST_CASE("resource solver: a hard board obstruction is a cached non-answer")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Gauntlet of Power" }, { "Elvish Mystic" });
    s.battlefield[1].chosen_color = -1; // this obstruction is genuinely unresolved, rather than a modeled Bloom
    s.deck_has_land_tap_bonus = true;
    const std::vector<Action> actions{ Cast(s, "Elvish Mystic") };
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true; plan.actions = actions;
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.order = manasolve::OrderPolicy::NearestPayable;
    q.augment = true; q.augment_ext = false; q.want_cert = false;
    auto solver = manasolve::MakeSolver("resource");
    const auto full = manasolve::SolveChecked(*solver, q);
    REQUIRE(full.kind == manasolve::Verdict::Unmodeled);
    REQUIRE(full.unmodeled_reason.find("land-tap amplifier") != std::string::npos);
    manasolve::ResourceMemoClear(); // A board fact must not require a whole-line memo entry.
    constexpr std::uint64_t tag = 0x48617264426f6172;
    REQUIRE(manasolve::ResourceAugmentMayPay(s, actions, { 0 }, false, true, tag));
    CHECK(manasolve::ResourceAugmentMemoProbe(s, actions, { 0 }, false, tag, false) == -1);
    CHECK(manasolve::ResourceAugmentFastKey().empty());
    CHECK(manasolve::ResourceAugmentMemoProbeOn(s, actions, { 0 }, tag + 1, true, false) == -1);
    // An empty line is always payable, even on an unsupported board.
    CHECK(manasolve::ResourceAugmentMemoProbe(s, actions, {}, false, tag, false) != -1);
    q.steps.clear();
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Payable);

    GameState plain = Board({ "Forest" }, { "Elvish Mystic" });
    REQUIRE(manasolve::ResourceAugmentMayPay(plain, actions, { 0 }, false, true, tag + 2));
    CHECK(manasolve::ResourceAugmentMemoProbe(plain, actions, { 0 }, false, tag + 2, false) != -1);
}

TEST_CASE("resource solver: earlier damage determines later canonical cast bills")
{
    EnsureCards();
    GameState s = Board({ "Mountain", "Mountain", "Mountain" },
                        { "Chain Lightning", "Skewer the Critics", "Chandra's Incinerator" });
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    s.deck_tracks_noncombat_damage = true;
    TurnSolver::Plan p;
    p.land_decided = true;
    p.searched_order = true;
    p.actions = { Cast(s, "Chain Lightning"), Cast(s, "Skewer the Critics"), Cast(s, "Chandra's Incinerator") };
    p.actions[1].has_spectacle = true;
    GameState ordinary;
    REQUIRE(manasolve::CheckScript(s, p, true, {}, true, &ordinary).ok());
    REQUIRE(ordinary.players[0].hand.empty());
    CHECK(ordinary.noncombat_damage_received_this_turn[1] == 6);
    auto solver = manasolve::MakeSolver("resource");
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    q.augment = true;
    q.augment_ext = false;
    q.want_cert = false;   // gates normally omit certificates; conditional bills still require one
    const auto gate = manasolve::SolveChecked(*solver, q);
    REQUIRE(gate.kind == manasolve::Verdict::Payable);
    REQUIRE(gate.cert.script.size() == 3);
    for (const auto& entry : gate.cert.script) { CHECK(entry.what == "{R}"); }
    CHECK(manasolve::CheckSafeScript(s, p, true, gate.cert.script));
    CHECK(manasolve::CheckSafeScript(s, p, true, gate.cert.script, nullptr, true));
    CHECK(manasolve::ResourceAugmentMayPay(s, p.actions, { 0, 1, 2 }, false, true, 0x42696c6c));
    auto names_only = p.actions;
    for (Action& action : names_only) { action.def = nullptr; }
    CHECK(manasolve::ResourceAugmentMayPay(s, names_only, { 0, 1, 2 }, false, true, 0x42696c6d));
}

TEST_CASE("resource solver: the subset gate compiles the existing provider cast order")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    static const MidrangeBurnProvider provider;
    GameState s = Board({ "Mountain", "Fiery Islet", "Mountain" },
                        { "Chandra's Incinerator", "Skewer the Critics", "Lightning Bolt" });
    s.m_provider = &provider;
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    s.deck_tracks_noncombat_damage = true;
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions = { Cast(s, "Chandra's Incinerator"), Cast(s, "Skewer the Critics"), Cast(s, "Lightning Bolt") };
    p.actions[1].has_spectacle = true;
    REQUIRE(manasolve::CheckScript(s, p, true, {}, true).ok());
    auto solver = manasolve::MakeSolver("resource");
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    REQUIRE(q.steps.front().action.card_name.str() == "Lightning Bolt");
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Payable);
    // A literal order remains literal. The subset gate is asking about the
    // ordinary plan, whose provider already places the damage before Incinerator.
    p.searched_order = true;
    q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Unmodeled);
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    manasolve::play::AugScope scope;
    CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, p.actions, { 0, 1, 2 }, false));
    CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Consider, s, p.actions, { 0, 1, 2 }, true));
}

TEST_CASE("resource solver: an already priced spectacle cast keeps the ordinary route")
{
    EnsureCards();
    GameState s = Board({ "Mountain" }, { "Skewer the Critics" });
    s.opponent_lost_life_this_turn = true;
    Action skewer = Cast(s, "Skewer the Critics");
    skewer.cost.generic = 0;
    skewer.has_spectacle = true;
    const auto v = Run(s, { skewer });
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(std::none_of(v.stats.uses.begin(), v.stats.uses.end(), [](const auto& use)
        { return use.kind == "bill-proof" || use.kind == "bill-relaxation"; }));
}

TEST_CASE("resource solver: a conditional bill retains a complete nominal payment")
{
    EnsureCards();
    GameState s = Board({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" },
                        { "Chandra's Incinerator" });
    s.deck_tracks_noncombat_damage = true;
    const auto v = Run(s, { Cast(s, "Chandra's Incinerator") });
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    REQUIRE(v.cert.script.size() == 1);
    CHECK(v.cert.script.front().what == "{5}{R}");
    CHECK(std::none_of(v.stats.uses.begin(), v.stats.uses.end(), [](const auto& use)
        { return use.kind == "bill-relaxation"; }));
}

TEST_CASE("resource solver: conditional bills are proved on the actual engine board")
{
    EnsureCards();
    GameState s = Board({ "Mountain", "Mountain", "Mountain" },
                        { "Skewer the Critics", "Chandra's Incinerator" });
    s.players[0].life = 20; s.players[1].life = 16;
    s.deck_tracks_noncombat_damage = true;
    s.opponent_lost_life_this_turn = true;
    s.noncombat_damage_received_this_turn[1] = 4;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true;
    p.actions = { Cast(s, "Skewer the Critics"), Cast(s, "Chandra's Incinerator") };
    p.actions[0].has_spectacle = true;
    SUBCASE("nominal pinned bills") {}
    SUBCASE("optimistically discounted pinned bills")
    {
        for (Action& action : p.actions) { action.cost = ManaCost{}; action.cost.red = 1; }
    }
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    q.augment = true; q.augment_ext = false; q.want_cert = false;
    auto solver = manasolve::MakeSolver("resource");
    REQUIRE(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Payable);
    // The mana sources and pinned nominal bills are identical. These engine
    // counters are beyond the resource memo key; the first proof must not be reused.
    s.players[1].life = 20;
    s.opponent_lost_life_this_turn = false;
    s.noncombat_damage_received_this_turn[1] = 0;
    const auto refused = manasolve::SolveChecked(*solver, q);
    CHECK(refused.kind == manasolve::Verdict::Unmodeled);
    CHECK_FALSE(refused.stats.memo_hit);
    CHECK(refused.cert.Empty());
    CHECK_FALSE(manasolve::CheckScript(s, p, true, {}, true).ok());
}

TEST_CASE("resource solver: plain lands, colours and a refusal")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest", "Island" }, { "Muscle Sliver", "Lord of Atlantis" });
    const manasolve::Verdict ok = Run(s, { Cast(s, "Muscle Sliver") });
    CHECK(ok.kind == manasolve::Verdict::Payable);
    CheckCertificateTaps(s, { Cast(s, "Muscle Sliver") }, ok);

    const manasolve::Verdict no = Run(s, { Cast(s, "Muscle Sliver"), Cast(s, "Lord of Atlantis") });
    CHECK(no.kind == manasolve::Verdict::Unpayable);
    CHECK(no.fail_step == 1);
    // the empty line is payable (DO NOTHING)
    CHECK(Run(s, {}).kind == manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: a spell-created Treasure pays a later cast")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" });
    const manasolve::Verdict v = Run(s, { Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") });
    CHECK(v.kind == manasolve::Verdict::Payable);
}

TEST_CASE("mana admission: an autonomous mint query respects the existing fresh hold")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    GameState s = Board({ "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" });
    s.players[0].lands_played_this_turn = 1;
    const std::vector<Action> acts{ Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") };
    REQUIRE(FreshHoldActive());
    REQUIRE_FALSE(FreshMintSpendableNow(s, 0));
    // The legal resource question still has a payment. Autonomous admission
    // cannot promise a spend that the existing payer deliberately holds.
    CHECK(Run(s, acts).kind == manasolve::Verdict::Payable);
    manasolve::play::AugScope scope;
    CHECK_FALSE(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1 }, false));
    CHECK_FALSE(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1 }, false));
    CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1 }, false, 1));
    // The same legal-model memo must not leak the released policy into a held ask.
    CHECK_FALSE(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1 }, false));
}

TEST_CASE("mana admission: copy engines and exempt Treasure preserve their existing releases")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    SUBCASE("live copy magnet")
    {
        GameState s = Board({ "Forest", "Ignoble Hierarch", "Zada, Hedron Grinder" }, { "Gold Rush", "Elvish Mystic" });
        s.players[0].lands_played_this_turn = 1;
        const std::vector<Action> acts{ Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") };
        REQUIRE(FreshMintSpendableNow(s, 0));
        CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1 }, false));
    }
    SUBCASE("copy engine enters earlier in the line")
    {
        GameState s = Board({ "Forest", "Forest", "Forest", "Forest", "Forest" },
                            { "Frontline Heroism", "Gold Rush", "Elvish Mystic" });
        s.players[0].lands_played_this_turn = 1;
        const std::vector<Action> acts{ Cast(s, "Frontline Heroism"), Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") };
        // Heroism needs red; retain four Forests and replace the first source.
        s.battlefield[0].card = CardDatabase::Instance().Lookup("Mountain")->card;
        s.battlefield[0].card.m_number = 1;
        REQUIRE(HeroismFreshHoldOn());
        CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1, 2 }, false));
    }
    SUBCASE("held, exempt and banked board Treasure")
    {
        GameState s = Board({ "Forest", "Treasure Token" }, { "Muscle Sliver" });
        s.players[0].lands_played_this_turn = 1;
        s.battlefield[1].entered_this_turn = true;
        const std::vector<Action> acts{ Cast(s, "Muscle Sliver") };
        CHECK_FALSE(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0 }, false));
        s.battlefield[1].fresh_hold_exempt = true;
        CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0 }, false));
        s.battlefield[1].fresh_hold_exempt = false;
        s.battlefield[1].entered_this_turn = false;
        CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0 }, false));
    }
    SUBCASE("ETB mint remains exempt")
    {
        GameState s = Board({ "Island", "Island", "Island" }, { "Corsair Captain", "Elvish Mystic" });
        s.players[0].lands_played_this_turn = 1;
        REQUIRE(EtbTreasureSpendOn());
        const std::vector<Action> acts{ Cast(s, "Corsair Captain"), Cast(s, "Elvish Mystic") };
        CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, acts, { 0, 1 }, false));
    }
}

TEST_CASE("mana admission: a rejected mint certificate does not discard a complete ordinary payment")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    std::string native_source = "Nykthos, Shrine to Nyx";
    bool modeled = true;
    SUBCASE("the new model preserves the native colourless face") {}
    SUBCASE("an omitted domain source still preserves the native payment")
    { native_source = "Bloom Tender"; modeled = false; }
    GameState s = Board({ "Forest", "Forest", native_source }, { "Gold Rush", "Ignoble Hierarch" });
    s.players[0].lands_played_this_turn = 1;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true;
    p.actions = { Cast(s, "Gold Rush"), Cast(s, "Ignoble Hierarch") };
    GameState ordinary;
    REQUIRE(manasolve::CheckScript(s, p, true, {}, true, &ordinary).ok());
    REQUIRE(ordinary.players[0].hand.empty());
    REQUIRE(ordinary.spells_cast_this_turn - s.spells_cast_this_turn == 2);
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    auto solver = manasolve::MakeSolver("resource");
    auto payment = manasolve::SolveChecked(*solver, q);
    REQUIRE(payment.kind == manasolve::Verdict::Payable);
    // Nykthos's free face is now modeled. Bloom Tender remains a native-only
    // source: the candidate uses the mint, while the ordinary payer retains it.
    if (modeled) { REQUIRE(manasolve::CheckCompleteCertificate(q, payment.cert)); }
    else { REQUIRE_FALSE(manasolve::CheckCompleteCertificate(q, payment.cert)); }
    CHECK(manasolve::play::AugmentAdmits(manasolve::shadow::Site::Gate, s, p.actions, { 0, 1 }, false));
}

TEST_CASE("resource solver: spending an untargeted Treasure on an already payable dork retains fewer resources")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    // Mirrorwing950363's turn-two branch after holding the dork on turn one.
    // Gold Rush allows zero targets; this is legal, rather than a target defect.
    GameState s = Board({ "Forest", "Rootbound Crag" }, { "Gold Rush", "Ignoble Hierarch" });
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    auto paid = [&](const std::vector<Action>& actions)
    {
        TurnSolver::Plan p;
        p.land_decided = true; p.searched_order = true; p.actions = actions;
        auto q = manasolve::LineQueryFromPlan(s, p, true);
        q.order = manasolve::OrderPolicy::Fixed; q.want_cert = true;
        manasolve::ResourceMemoClear();
        auto solver = manasolve::MakeSolver("resource");
        const auto v = manasolve::SolveChecked(*solver, q);
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        GameState out;
        const auto proof = manasolve::CheckCertificate(q, v.cert, &out);
        REQUIRE_MESSAGE(proof.ok(), proof.why);
        return out;
    };
    const GameState spent = paid({ Cast(s, "Gold Rush"), Cast(s, "Ignoble Hierarch") });
    const GameState held = paid({ Cast(s, "Ignoble Hierarch") });
    auto count = [](const GameState& b, const char* name, bool untapped)
    {
        return std::count_if(b.battlefield.begin(), b.battlefield.end(), [&](const Permanent& p)
        { return p.controller_index == 0 && p.card.m_name == name && (!untapped || !p.tapped); });
    };
    CHECK(count(spent, "Ignoble Hierarch", false) == 1);
    CHECK(count(held, "Ignoble Hierarch", false) == 1);
    CHECK(count(spent, "Treasure Token", false) == 0);
    CHECK(count(held, "Treasure Token", false) == 0);
    CHECK(spent.players[0].hand.empty());
    REQUIRE(held.players[0].hand.size() == 1);
    CHECK(held.players[0].hand.front().m_name == "Gold Rush");
    const auto ready_lands = [](const GameState& b)
    { return std::count_if(b.battlefield.begin(), b.battlefield.end(), [](const Permanent& p)
      { return p.controller_index == 0 && p.card.IsLand() && !p.tapped; }); };
    CHECK(ready_lands(spent) == 0);
    CHECK(ready_lands(held) == 1);
    CHECK(spent.players[0].life == held.players[0].life);
    // Legal resource payment and the autonomous source policy are different contracts.
    // The existing hold banks a spell-minted Treasure on this board; a certificate
    // must not silently release it while this plan's freshmode pin is zero.
    REQUIRE(FreshHoldActive());
    CHECK_FALSE(FreshMintSpendableNow(s, 0));
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true; p.mana_solver_added = true;
    p.actions = { Cast(s, "Gold Rush"), Cast(s, "Ignoble Hierarch") };
    std::vector<manaoracle::PayOption> script;
    CHECK_FALSE(manasolve::play::PlanCertificateScript(s, p, true, script));
    p.freshmode_choice = 1;
    CHECK(manasolve::play::PlanCertificateScript(s, p, true, script));
    // The host's existing realized-win check decides whether a released plan is worth
    // searching. Its payment remains expressible; no new policy or cast-order branch.
}

TEST_CASE("resource solver: reviewed literal Gold Rush orders use existing mint arrivals")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s;
    std::vector<std::string> names;
    std::string land;
    int target = 2;
    SUBCASE("Forest and Hierarch fund a mint before Mystic")
    {
        s = Board({ "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" });
        names = { "Gold Rush", "Elvish Mystic" };
    }
    SUBCASE("Forest and Mystic fund a mint before Hierarch")
    {
        s = Board({ "Forest", "Elvish Mystic" }, { "Gold Rush", "Ignoble Hierarch" });
        names = { "Gold Rush", "Ignoble Hierarch" };
    }
    SUBCASE("the mint funds Heroism before its own token arrives")
    {
        s = Board({ "Gruul Turf", "Ignoble Hierarch", "Elvish Mystic" },
                  { "Gold Rush", "Frontline Heroism" });
        names = { "Gold Rush", "Frontline Heroism" };
        target = 3;
    }
    SUBCASE("a declared land and consecutive mints fund Mystic")
    {
        s = Board({ "Game Trail", "Ignoble Hierarch" },
                  { "Gold Rush", "Gold Rush", "Elvish Mystic", "Mountain" });
        names = { "Gold Rush", "Gold Rush", "Elvish Mystic" };
        land = "Mountain";
    }
    s.players[0].life = s.players[1].life = 20;
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = land;
    p.searched_order = true;
    p.freshmode_choice = 1; // legal inspection, not a new autonomous order or spending rule
    int mint = 0;
    for (const std::string& name : names)
    {
        Action a = Cast(s, name.c_str());
        if (name == "Gold Rush") { a.enchant_target = target; a.hand_index = mint++; }
        p.actions.push_back(a);
    }
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeSolver("resource");
    auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE_MESSAGE(v.kind == manasolve::Verdict::Payable, v.unmodeled_reason);
    CHECK(manasolve::CheckCompleteCertificate(q, v.cert));
}

TEST_CASE("resource solver: ignored extra copies do not unbound the walk")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" });
    const std::vector<Action> acts{ Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") };
    // A models the guaranteed Treasure; possible copies remain ignored supply. They cannot make
    // A's own modeled capacity infinite, even though they keep the old prefilter conservative.
    const int extra = manasolve::ResourceAugmentWalkExtra(s, acts, true, 0);
    CHECK(extra >= 1);
    CHECK(extra < std::numeric_limits<int>::max());
}

TEST_CASE("resource solver: reused candidate slots cannot retain earlier ritual supply")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    for (int lazy : { 0, 1 })
    {
        heurarm::t_arm[heurarm::AUGMENT_LAZY_CAND_RESET] = static_cast<std::int8_t>(lazy);
        GameState s = Board({ "Swamp", "Swamp" }, { "Dark Ritual", "Phyrexian Obliterator" });
        // Distinct physical boards force fresh summaries in each mode. A cached
        // complete summary would overwrite stale payload and mask a missing reset.
        for (Permanent& permanent : s.battlefield) { permanent.card.m_number += 7000 + 20 * lazy; }
        const auto ritual = Cast(s, "Dark Ritual");
        const auto creature = Cast(s, "Phyrexian Obliterator");
        std::uint64_t tag = 0x4C617A790000ULL + static_cast<unsigned>(lazy) * 16;
        long long asks = 0, refused = 0, rebuilds = 0, before = 0, after_ritual = 0, after_creature = 0;
        manasolve::ResourceAugmentPrefilterStats(asks, refused, rebuilds, before);
        CHECK(manasolve::ResourceAugmentMayPay(s, { ritual }, { 0 }, false, true, ++tag));
        manasolve::ResourceAugmentPrefilterStats(asks, refused, rebuilds, after_ritual);
        CHECK_MESSAGE(after_ritual > before, "Ritual must exercise a fresh summary build");
        // Replacing slot0 must lose Ritual's three units; two Swamps cannot pay BBBB.
        CHECK_FALSE(manasolve::ResourceAugmentMayPay(s, { creature }, { 0 }, false, true, ++tag));
        manasolve::ResourceAugmentPrefilterStats(asks, refused, rebuilds, after_creature);
        CHECK_MESSAGE(after_creature > after_ritual, "The replacement must not be satisfied by a cached summary");
        CHECK(manasolve::ResourceAugmentMayPay(s, { ritual, creature }, { 0, 1 }, false, true, ++tag));
        CHECK_FALSE(manasolve::ResourceAugmentMayPay(s, { creature }, { 0 }, false, true, ++tag));
        CHECK(manasolve::ResourceAugmentMayPay(s, { ritual }, { 0 }, false, true, ++tag));
        s.battlefield[0].tapped = true;
        CHECK_FALSE(manasolve::ResourceAugmentMayPay(s, { ritual, creature }, { 0, 1 }, false, true, ++tag));
    }
}

TEST_CASE("resource solver: fixed land arrivals do not need life-growth slack")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest", "Forest", "Forest", "Sol Ring" },
                        { "Vernal Bloom", "Scavenging Ooze", "Jumbo Cactuar" });
    s.deck_has_land_tap_bonus = true;
    s.players[0].lands_played_this_turn = 1;
    const auto bloom = Cast(s, "Vernal Bloom");
    const auto ooze = Cast(s, "Scavenging Ooze");
    const auto jumbo = Cast(s, "Jumbo Cactuar");
    // Four fixed +G arrivals add at most four units across the four land taps.
    // They cannot acquire the +1 slack needed by a floored life-scaled creature.
    CHECK(manasolve::ResourceAugmentWalkExtra(s, { bloom, ooze }, true, 0x46697865644c616e, 6) == 4);
    TurnSolver::Plan p;
    p.land_decided = p.searched_order = true; p.actions = { bloom, ooze };
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    auto solver = manasolve::MakeSolver("resource");
    auto witness = manasolve::SolveChecked(*solver, q);
    REQUIRE(witness.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCompleteCertificate(q, witness.cert));
    CHECK(manasolve::ResourceAugmentMayPay(s, p.actions, { 0, 1 }, false, true, 0x46697865644c616f));
    // Even the relaxed total is only ten: Bloom + Jumbo asks for eleven.
    p.actions = { bloom, jumbo };
    q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::NearestPayable;
    q.augment = true; q.augment_ext = false; q.want_cert = false;
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Unpayable);
    CHECK_FALSE(manasolve::ResourceAugmentMayPay(s, p.actions, { 0, 1 }, false, true, 0x46697865644c6170));
}

TEST_CASE("resource solver: walk credits retain payable subsets without duplicating the old bound")
{
    EnsureCards();
    const std::vector<std::pair<std::vector<std::string>, std::vector<std::string>>> fixtures{
        { { "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" } },
        { { "Swamp", "Swamp" }, { "Dark Ritual", "Phyrexian Obliterator" } },
        { { "Forest", "Island" }, { "Sol Ring", "Muscle Sliver" } },
        { { "Island", "Forest", "Forest" }, { "Cloud of Faeries", "Muscle Sliver" } },
        { { "Forest", "Arbor Elf" }, { "Wild Growth", "Elvish Mystic" } },
        { { "Forest", "Forest", "Accomplished Alchemist" }, { "Nourish", "Feed the Clan", "Elvish Mystic" } },
    };
    for (std::size_t fi = 0; fi < fixtures.size(); ++fi)
    {
        GameState s = Board(fixtures[fi].first, fixtures[fi].second);
        s.players[0].lands_played_this_turn = 1;
        s.players[0].life_gained_this_turn = 1;
        std::vector<Action> acts;
        for (const auto& name : fixtures[fi].second) { acts.push_back(Cast(s, name.c_str())); }
        for (Action& action : acts)
        { if (action.def->params.is_land_aura) { action.enchant_target = 1; } }
        auto solver = manasolve::MakeSolver("resource");
        const std::uint64_t tag = 0x426f756e6400ULL + fi;
        for (unsigned subset = 1; subset < (1u << acts.size()); ++subset)
        {
            TurnSolver::Plan p;
            p.land_decided = true; p.searched_order = true;
            int charged = 0;
            for (std::size_t j = 0; j < acts.size(); ++j)
            { if (subset & (1u << j)) { p.actions.push_back(acts[j]); charged += acts[j].cost.ManaValue(); } }
            auto q = manasolve::LineQueryFromPlan(s, p, true);
            q.order = manasolve::OrderPolicy::NearestPayable;
            q.augment = true; q.augment_ext = false; q.want_cert = false;
            if (manasolve::SolveChecked(*solver, q).kind != manasolve::Verdict::Payable) { continue; }
            for (int credited = 0; credited <= 12; ++credited)
            {
                const int extra = manasolve::ResourceAugmentWalkExtra(s, acts, true, tag, credited);
                CHECK_MESSAGE(static_cast<long long>(credited) + extra >= charged,
                              "fixture ", fi, " subset ", subset, " lost at old bound ", credited);
            }
        }
    }
    GameState s = Board({ "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" });
    const std::vector<Action> acts{ Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") };
    // Three already credited units cover the complete legal two-cast witness;
    // the same Treasure must not enlarge that walk a second time.
    CHECK(Run(s, acts).kind == manasolve::Verdict::Payable);
    CHECK(manasolve::ResourceAugmentWalkExtra(s, acts, true, 0x426f756e64ffULL, 3) == 0);
}

TEST_CASE("resource solver: a verified Treasure certificate is served by the live safe payer")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Ignoble Hierarch" }, { "Gold Rush", "Elvish Mystic" });
    TurnSolver::Plan p;
    p.land_decided = true;
    p.mana_solver_added = true;
    p.freshmode_choice = 1;   // this payment test explicitly releases the spell's fresh mint
    p.actions = { Cast(s, "Gold Rush"), Cast(s, "Elvish Mystic") };
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    REQUIRE(script.size() == 2);
    GameState out = s;
    {
        manaoracle::RealPayScope pay(out, script);
        TurnSolver::ApplyPlan(out, p, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == pay.h.script.size());
    }
    CHECK(out.players[0].hand.empty());
}

TEST_CASE("resource solver: recorded search preserves the same complete payment as a committed plan")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    // Mirror955118: the old payer spends the copied Treasures and leaves the dorks
    // ready. A's certificate preserves more Treasures, tapping those attackers.
    // Both payments are legal; preserve the complete old payment in both applies.
    GameState start = Board({ "Forest", "Forest", "Mountain", "Ignoble Hierarch",
                              "Elvish Mystic", "Zada, Hedron Grinder" },
                            { "Gold Rush", "Zada, Hedron Grinder" });
    start.turn_number = 4;
    start.players[0].life = start.players[1].life = 20;
    start.players[0].lands_played_this_turn = 1;
    Action rush = Cast(start, "Gold Rush");
    rush.enchant_target = 6;
    rush.mint_gain = 3;
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.searched_order = true;
    plan.mana_solver_added = true;
    plan.actions = { rush, Cast(start, "Zada, Hedron Grinder") };
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(start, plan, true, script));
    CHECK_FALSE(manasolve::play::AddedPlanPaymentScript(start, plan, true, script));
    CHECK(script.empty());
    GameState committed = start;
    TurnSolver::ApplyPlan(committed, plan, true);
    GameState recorded = start;
    TurnSolver::Plan recorded_plan = plan;
    TurnSolver::ApplyPlanWithRecordsForTest(recorded, recorded_plan, true);
    REQUIRE(committed.players[0].hand.empty());
    REQUIRE(recorded.players[0].hand.empty());
    REQUIRE(committed.battlefield.size() == recorded.battlefield.size());
    for (std::size_t i = 0; i < committed.battlefield.size(); ++i)
    {
        const Permanent& a = committed.battlefield[i];
        const Permanent& b = recorded.battlefield[i];
        CHECK(a.card.m_number == b.card.m_number);
        CHECK(a.tapped == b.tapped);
        CHECK(a.temp_power_bonus == b.temp_power_bonus);
    }
}

TEST_CASE("resource solver: recorded land-only tail retains the main payment certificate")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    heurarm::t_arm[heurarm::MANA_NATIVE_TAIL] = 0;
    EldraziFlickerProvider provider;
    GameState start = Board({ "Conservatory", "Yavimaya Coast", "Fertile Ground" },
                            { "Cloud of Faeries", "Living Wish", "Eladamri's Call", "Emiel the Blessed", "Peregrine Drake" });
    start.m_provider = &provider;
    start.turn_number = 4;
    start.players[0].life = start.players[1].life = 20;
    start.battlefield[2].aura_attached_to = 1;
    Card land = CardDatabase::Instance().Lookup("Azorius Chancery")->card;
    land.m_number = 200000;
    start.players[0].sideboard.push_back(land);
    int number = 200;
    for (const char* name : { "Cloud of Faeries", "Forest", "Forest", "Forest" })
    {
        Card c = CardDatabase::Instance().Lookup(name)->card;
        c.m_number = number++;
        start.players[0].library.push_back(c);
    }
    TurnSolver::Plan plan;
    plan.searched_order = true;
    plan.mana_solver_added = true;
    plan.actions = { Cast(start, "Cloud of Faeries"), Cast(start, "Living Wish"), Cast(start, "Eladamri's Call") };
    plan.actions[1].tutor_target = "Azorius Chancery";
    plan.actions[2].tutor_target = "Cloud of Faeries";
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::AddedPlanPaymentScript(start, plan, true, script));
    GameState searched = start;
    TurnSolver::Plan recorded = plan;
    TurnSolver::ApplyPlanWithRecordsForTest(searched, recorded, true);
    REQUIRE(recorded.breakpoint_actions.size() == 1);
    REQUIRE(recorded.breakpoint_actions[0].kind == Action::Kind::PlayLand);
    REQUIRE(recorded.breakpoint_actions[0].card_name == "Azorius Chancery");
    CHECK(manasolve::play::AddedPlanPaymentScript(start, recorded, true, script));
    GameState live = start;
    AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(engine, recorded, true);
    engine.TakeTurn(live, true, [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry entry = st.stack.back(); st.stack.pop_back();
            const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
            if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
        }
    });
    auto held_calls = [](const GameState& st)
    { return std::count_if(st.players[0].hand.begin(), st.players[0].hand.end(),
                          [](const Card& c) { return c.m_name == "Eladamri's Call"; }); };
    CHECK(held_calls(searched) == 0);
    CHECK(held_calls(live) == 0);
    CHECK(live.players[0].library.size() == searched.players[0].library.size());
    TurnSolver::Plan unknown = recorded;
    unknown.bp_choice = 0;
    // This used to be outside the land-only port. The completed-prefix port
    // now proves this selected child and matches its exact land record too.
    REQUIRE(manasolve::play::AddedPlanPaymentScript(start, unknown, true, script));
    CHECK(manasolve::CheckScript(start, unknown, true, script).ok());
    GameState child_live = start;
    AIEngine child_engine(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(child_engine, unknown, true);
    child_engine.TakeTurn(child_live, true, [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry entry = st.stack.back(); st.stack.pop_back();
            const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
            if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
        }
    });
    CHECK(held_calls(child_live) == 0);
    CHECK(child_live.players[0].library.size() == live.players[0].library.size());
    CHECK(child_live.players[0].life == live.players[0].life);
    TurnSolver::Plan different_land = recorded;
    different_land.breakpoint_actions[0].card_name = "Forest";
    CHECK_FALSE(manasolve::play::AddedPlanPaymentScript(start, different_land, true, script));
}

TEST_CASE("resource solver: the live executor serves a certified tap ahead before an untapper")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState start = Board({ "Yavimaya Coast", "Mariposa Military Base", "Fertile Ground" },
                            { "Cloud of Faeries", "Emiel the Blessed" });
    start.players[0].life = start.players[1].life = 20;
    start.players[0].lands_played_this_turn = 1;
    start.battlefield[2].aura_attached_to = 2;
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true; plan.mana_solver_added = true;
    plan.actions = { Cast(start, "Cloud of Faeries"), Cast(start, "Emiel the Blessed") };
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::AddedPlanPaymentScript(start, plan, true, script));
    REQUIRE_FALSE(script.empty());
    CHECK(script.front().what == "tap-ahead");
    GameState recorded = start;
    std::vector<Action> records;
    TurnSolver::ApplyPlan(recorded, plan, true, &records);
    REQUIRE(recorded.players[0].hand.empty());
    GameState live = start;
    AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(engine, plan, true);
    engine.TakeTurn(live, true, [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry entry = st.stack.back(); st.stack.pop_back();
            const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
            if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
        }
    });
    CHECK(live.players[0].hand.empty());
    CHECK(std::count_if(live.battlefield.begin(), live.battlefield.end(), [](const Permanent& p)
        { return p.card.m_name == "Emiel the Blessed"; }) == 1);
}

TEST_CASE("resource solver: a draw plan needs a certificate for its complete apply")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Elvish Mystic" }, { "Ancestral Anger", "Gold Rush" });
    s.players[0].library.push_back(CardDatabase::Instance().Lookup("Forest")->card);
    TurnSolver::Plan p;
    p.land_decided = true;
    p.mana_solver_added = true;
    p.actions = { Cast(s, "Ancestral Anger"), Cast(s, "Gold Rush") };
    REQUIRE(TurnSolver::PlanOpensBreakpointForPayment(s, p));
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    // A payable reordered certificate cannot silently reorder this generic plan's actual cast walk.
    CHECK_FALSE(manasolve::play::PlanCertificateScript(s, p, true, script));
    p.searched_order = true;
    p.freshmode_choice = 1;   // the declared colour-fixing payment spends this spell's fresh mint
    p.actions = { Cast(s, "Gold Rush"), Cast(s, "Ancestral Anger") };
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    REQUIRE(script.size() == 2);
    // Exercise the shared ApplyPlan wrapper, which used to reject every draw plan before asking A.
    GameState out = s;
    TurnSolver::ApplyPlan(out, p, true);
    CHECK(std::none_of(out.players[0].hand.begin(), out.players[0].hand.end(), [](const Card& c)
        { return c.m_name.str() == "Ancestral Anger" || c.m_name.str() == "Gold Rush"; }));
    CHECK(out.players[0].library.empty());
    // This continuation draws only a Forest and adds no payment. The complete strict
    // and SAFE replays can certify it even with a continuation rank attached.
    p.bp_choice = 0;
    script.clear();
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    CHECK(script.size() == 2);
    CHECK(manasolve::CheckSafeScript(s, p, true, script));
    CHECK(manasolve::CheckSafeScript(s, p, true, script, nullptr, true));
}

TEST_CASE("mana ideal order: approved Aura rock untapper and life-gain constraints")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest", "Island" },
                        { "Utopia Sprawl", "Wild Growth", "Sol Ring", "Overgrowth", "Ancient Cornucopia",
                          "Cloud of Faeries", "Eldrazi Displacer", "Nourish" });
    auto aura = [&](const char* name, int host) { Action a = Cast(s, name); a.enchant_target = host; return a; };
    auto ordered = [&](std::vector<Action> acts)
    {
        std::vector<int> order;
        for (int i = 0; i < static_cast<int>(acts.size()); ++i) { order.push_back(i); }
        int conflicts = 0;
        ApplyManaIdealCastArrangement(s, acts, order, &conflicts);
        CHECK(conflicts == 0);
        std::vector<std::string> names;
        for (int i : order) { names.push_back(acts[static_cast<std::size_t>(i)].card_name.str()); }
        return names;
    };
    CHECK(ordered({ aura("Utopia Sprawl", 1), aura("Wild Growth", 2) })
          == std::vector<std::string>{ "Wild Growth", "Utopia Sprawl" });
    CHECK(ordered({ Cast(s, "Sol Ring"), aura("Overgrowth", 1), aura("Wild Growth", 1) })
          == std::vector<std::string>{ "Wild Growth", "Sol Ring", "Overgrowth" });
    CHECK(ordered({ aura("Wild Growth", 1), Cast(s, "Ancient Cornucopia") })
          == std::vector<std::string>{ "Ancient Cornucopia", "Wild Growth" });
    CHECK(ordered({ Cast(s, "Eldrazi Displacer"), Cast(s, "Cloud of Faeries"), aura("Wild Growth", 1) })
          == std::vector<std::string>{ "Wild Growth", "Cloud of Faeries", "Eldrazi Displacer" });
    CHECK(ordered({ Cast(s, "Nourish"), aura("Wild Growth", 1) })
          == std::vector<std::string>{ "Wild Growth", "Nourish" });
    s.battlefield[1].tapped = true;
    CHECK(ordered({ aura("Wild Growth", 2), aura("Utopia Sprawl", 1) })
          == std::vector<std::string>{ "Utopia Sprawl", "Wild Growth" });

    // USER's compound C/E ruling: the tapped Aura cannot help fund the productive enablers.
    const std::vector<Action> conflict{ aura("Wild Growth", 2), aura("Overgrowth", 1), Cast(s, "Sol Ring") };
    std::vector<int> order{ 0, 1, 2 };
    int conflicts = 0;
    CHECK(ApplyManaIdealCastArrangement(s, conflict, order, &conflicts));
    CHECK(conflicts == 0);
    CHECK(order == std::vector<int>{ 2, 1, 0 });
    Action barrier;
    barrier.kind = Action::Kind::ActivateVial;
    CHECK(ordered({ aura("Utopia Sprawl", 1), barrier, aura("Wild Growth", 1) })
          == std::vector<std::string>{ "Utopia Sprawl", "", "Wild Growth" });
}

// 2026-12-13: the ideal order's Weather placement reads the late arm and this turn's spell count; the memo (which
// outlives the game and is shared by pooled arms) must key both where the placement can run (a pay-per-life source).
TEST_CASE("mana ideal order: the solver memo keys the Weather arm and the spell count on an Alchemist board")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    auto key = [](GameState s, int spells, bool late)
    {
        heurarm::t_arm[heurarm::MANA_IDEAL_WEATHER_LATE] = late ? 1 : 0;
        s.spells_cast_this_turn = spells;
        TurnSolver::Plan plan;
        plan.land_decided = true;
        plan.actions = { Cast(s, "Weather the Storm"), Cast(s, "Muscle Sliver") };
        const auto q = manasolve::LineQueryFromPlan(s, plan, true);
        auto solver = manasolve::MakeSolver("resource");
        manasolve::ResourceMemoClear();
        (void)manasolve::SolveChecked(*solver, q);
        return manasolve::ResourceLastModelKey();
    };
    GameState aa = Board({ "Forest", "Forest", "Forest", "Forest", "Accomplished Alchemist" },
                         { "Weather the Storm", "Muscle Sliver" });
    CHECK(key(aa, 0, false) != key(aa, 1, false));
    CHECK(key(aa, 1, false) != key(aa, 1, true));
    CHECK(key(aa, 1, false) == key(aa, 1, false));
    // No pay-per-life source: the placement cannot run, so neither fact splits the memo.
    GameState plain = Board({ "Forest", "Forest", "Forest", "Forest" }, { "Weather the Storm", "Muscle Sliver" });
    CHECK(key(plain, 0, false) == key(plain, 1, true));
}

TEST_CASE("mana ideal order: shared apply order and per-arm solver memo")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    GameState s = Board({ "Forest", "Forest", "Accomplished Alchemist" },
                        { "Nourish", "Wild Growth", "Muscle Sliver" });
    Action wg = Cast(s, "Wild Growth"); wg.enchant_target = 2;
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.actions = { Cast(s, "Nourish"), Cast(s, "Muscle Sliver"), wg };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    const auto q = manasolve::LineQueryFromPlan(s, plan, true);
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 0;
    const auto off = manasolve::SolveChecked(*solver, q);
    const std::string off_key = manasolve::ResourceLastModelKey();
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    const auto ideal = manasolve::SolveChecked(*solver, q);
    CHECK_FALSE(ideal.stats.memo_hit);
    CHECK(manasolve::ResourceLastModelKey() != off_key);
    REQUIRE(ideal.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, ideal.cert).ok());
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    plan.mana_solver_added = true;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, plan, true, script));
    GameState paid = s;
    {
        manaoracle::RealPayScope pay(paid, script);
        TurnSolver::ApplyPlan(paid, plan, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == pay.h.script.size());
    }
    CHECK(paid.players[0].hand.empty());
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 0;
    const auto restored = manasolve::SolveChecked(*solver, q);
    CHECK(restored.stats.memo_hit);
    CHECK(restored.kind == off.kind);
}

TEST_CASE("mana ideal order: a concrete early-untapper fallback remains unencoded")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 0;
    GameState s = Board({ "Forest", "Mountain", "Yavimaya Coast" }, { "Trace of Abundance", "Cloud of Faeries" });
    s.battlefield[0].tapped = true;
    Action trace = Cast(s, "Trace of Abundance"); trace.enchant_target = 3;
    // Cloud uses Coast U + Mountain, then untaps Forest and Mountain to pay Trace. Trace first
    // uses both initially live lands and strands Cloud. This needs one untapper, not a chain of two.
    CHECK(Run(s, { Cast(s, "Cloud of Faeries"), trace }).kind == manasolve::Verdict::Payable);
    CHECK(Run(s, { trace, Cast(s, "Cloud of Faeries") }).kind == manasolve::Verdict::Unpayable);
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true;
    plan.actions = { Cast(s, "Cloud of Faeries"), trace };
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.order = manasolve::OrderPolicy::NearestPayable;
    auto ideal = manasolve::MakeSolver("resource-ideal");
    REQUIRE(ideal != nullptr);
    manasolve::ResourceMemoClear();
    const auto refused = manasolve::SolveChecked(*ideal, q);
    CHECK(heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] == 0);
    CHECK(refused.kind == manasolve::Verdict::Unpayable); // approved ideal fails; no fallback yet
}

TEST_CASE("mana ideal order: outside-host funds prioritize the stronger Aura")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    GameState s = Board({ "Forest", "Forest", "Wild Growth" },
                        { "Sol Ring", "Overgrowth", "Wild Growth", "Muscle Sliver" });
    s.players[0].life = 20; s.players[1].life = 20; s.players[0].lands_played_this_turn = 1;
    s.battlefield[2].aura_attached_to = 1;
    Action over = Cast(s, "Overgrowth"); over.enchant_target = 2;
    Action growth = Cast(s, "Wild Growth"); growth.enchant_target = 1;
    const std::vector<Action> efficient{ Cast(s, "Sol Ring"), over, growth, Cast(s, "Muscle Sliver") };
    TurnSolver::Plan legacy; legacy.land_decided = true; legacy.searched_order = true; legacy.actions = efficient;
    CHECK(manasolve::CheckScript(s, legacy, true, {}, true).ok()); // existing engine executes this order
    // Enchanted Forest gives GG: Ring costs G, leaving G. Ring's CC plus that G pays
    // Overgrowth without tapping its bare host. That host's GGG then pays Growth and Sliver.
    CHECK(Run(s, efficient).kind == manasolve::Verdict::Payable);
    CHECK(Run(s, { growth, Cast(s, "Sol Ring"), over, Cast(s, "Muscle Sliver") }).kind
          == manasolve::Verdict::Unpayable);
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    const auto ideal = Run(s, efficient, manasolve::OrderPolicy::NearestPayable);
    REQUIRE(ideal.kind == manasolve::Verdict::Payable);
    CHECK(ideal.cert.order == std::vector<int>{ 0, 1, 2, 3 });
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    TurnSolver::Plan p; p.land_decided = true; p.mana_solver_added = true;
    p.actions = { growth, Cast(s, "Sol Ring"), over, Cast(s, "Muscle Sliver") };
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    GameState live = s;
    TurnSolver::ApplyPlan(live, p, true);
    CHECK(live.players[0].hand.empty());
}

TEST_CASE("mana ideal order: preserve the grown tap of one enchanted land")
{
    EnsureCards(); HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    for (int setup : { 0, 1, 2 })
    {
        CAPTURE(setup);
        const bool tapped = setup != 0;
        std::vector<std::string> field{ "Forest", "Wild Growth", "Utopia Sprawl", "Arbor Elf" };
        if (setup == 1) { field.push_back("Arbor Elf"); }
        GameState s = Board(field, { "Wild Growth", "Overgrowth", "Muscle Sliver", "Muscle Sliver" });
        s.players[0].life = 20; s.players[1].life = 20; s.players[0].lands_played_this_turn = 1;
        if (setup == 2) { s.floating_mana.green = 3; }
        s.battlefield[0].tapped = tapped;
        s.battlefield[1].aura_attached_to = 1;
        s.battlefield[2].aura_attached_to = 1;
        s.battlefield[2].chosen_color = static_cast<int8_t>(Color::Green);
        Action growth = Cast(s, "Wild Growth"); growth.enchant_target = 1;
        Action over = Cast(s, "Overgrowth"); over.enchant_target = 1;
        Action first = Cast(s, "Muscle Sliver"), second = first; second.hand_index = 3;
        const std::vector<Action> efficient{ over, growth, first, second };
        // Funding is the host tap, one of two Elves, or stored GGG. Preserve the
        // remaining Elf: after Overgrowth its host yields GGGGG for Growth + two Slivers.
        TurnSolver::Plan legacy; legacy.land_decided = true; legacy.searched_order = true; legacy.actions = efficient;
        CHECK(manasolve::CheckScript(s, legacy, true, {}, true).ok());
        const auto fixed = Run(s, efficient);
        REQUIRE(fixed.kind == manasolve::Verdict::Payable);
        CHECK(Run(s, { growth, over, first, second }).kind == manasolve::Verdict::Unpayable);
        const auto ideal = Run(s, efficient, manasolve::OrderPolicy::NearestPayable);
        REQUIRE(ideal.kind == manasolve::Verdict::Payable);
        CHECK(ideal.cert.order == std::vector<int>{ 0, 1, 2, 3 });
        heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
        heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
        TurnSolver::Plan added; added.land_decided = true; added.mana_solver_added = true;
        added.actions = { growth, over, first, second };
        std::vector<manaoracle::PayOption> script;
        REQUIRE(manasolve::play::PlanCertificateScript(s, added, true, script));
        GameState live = s;
        TurnSolver::ApplyPlan(live, added, true);
        CHECK(live.players[0].hand.empty());
    }
}

TEST_CASE("mana ideal order: funding receipt preserves a prefix's fixed colour")
{
    EnsureCards(); HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    GameState s = Board({ "Forest", "Accomplished Alchemist", "Island", "Island" },
                        { "Wild Growth", "Overgrowth", "Lord of Atlantis" });
    s.players[0].life = 20; s.players[1].life = 20;
    s.players[0].life_gained_this_turn = 3; s.players[0].lands_played_this_turn = 1;
    Action growth = Cast(s, "Wild Growth"); growth.enchant_target = 1;
    Action over = Cast(s, "Overgrowth"); over.enchant_target = 1;
    // The prefix fixes Alchemist to GGG for Overgrowth, preserving Forest's later tap.
    // The full line's UU bill must not recolour that already-allocated tap to blue.
    TurnSolver::Plan p; p.land_decided = true; p.mana_solver_added = true;
    p.actions = { growth, over, Cast(s, "Lord of Atlantis") };
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    GameState live = s;
    TurnSolver::ApplyPlan(live, p, true);
    CHECK(live.players[0].hand.empty());
}

TEST_CASE("mana ideal order: a tapped host without a return stays behind a productive Aura")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    GameState s = Board({ "Forest", "Forest" }, { "Overgrowth", "Wild Growth" });
    s.battlefield[1].tapped = true; s.floating_mana.green = 3;
    Action over = Cast(s, "Overgrowth"); over.enchant_target = 2;
    Action growth = Cast(s, "Wild Growth"); growth.enchant_target = 1;
    const auto v = Run(s, { over, growth }, manasolve::OrderPolicy::NearestPayable);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(v.cert.order == std::vector<int>{ 1, 0 });
}

TEST_CASE("mana ideal order: preserve blue Sprawl when stronger-first loses its colour")
{
    EnsureCards(); HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    GameState s = Board({ "Forest", "Forest", "Sol Ring" },
                        { "Utopia Sprawl", "Overgrowth", "Ponder" });
    s.players[0].life = 20; s.players[1].life = 20; s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 10; ++i) { s.players[0].library.push_back(CardDatabase::Instance().Lookup("Forest")->card); }
    Action sprawl = Cast(s, "Utopia Sprawl"); sprawl.enchant_target = 1;
    sprawl.chosen_x = static_cast<int>(Color::Blue) + 1;
    Action over = Cast(s, "Overgrowth"); over.enchant_target = 1;
    const std::vector<Action> useful{ sprawl, over, Cast(s, "Ponder") };
    TurnSolver::Plan legacy; legacy.land_decided = true; legacy.searched_order = true; legacy.actions = useful;
    CHECK(manasolve::CheckScript(s, legacy, true, {}, true).ok());
    REQUIRE(Run(s, useful).kind == manasolve::Verdict::Payable);
    CHECK(Run(s, { over, sprawl, Cast(s, "Ponder") }).kind == manasolve::Verdict::Unpayable);
    // Ring + the other Forest funds Overgrowth, but its host then has to tap before Sprawl.
    // Prefix funding alone must not replace this paying order with an unpayable one.
    CHECK(Run(s, useful, manasolve::OrderPolicy::NearestPayable).kind == manasolve::Verdict::Payable);
}

TEST_CASE("mana strategy: holding the early Cloud preserves next-turn ramp")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Forest", "Mountain", "Yavimaya Coast" },
                        { "Trace of Abundance", "Cloud of Faeries", "Peregrine Drake" });
    s.players[0].life = 20; s.players[1].life = 20; s.players[0].lands_played_this_turn = 1;
    s.battlefield[0].tapped = true;
    Action trace = Cast(s, "Trace of Abundance"); trace.enchant_target = 3;
    auto apply = [&](const std::vector<Action>& actions)
    {
        TurnSolver::Plan p; p.land_decided = true; p.searched_order = true; p.actions = actions;
        auto q = manasolve::LineQueryFromPlan(s, p, true); q.order = manasolve::OrderPolicy::Fixed;
        auto solver = manasolve::MakeSolver("resource"); manasolve::ResourceMemoClear();
        const auto v = manasolve::SolveChecked(*solver, q);
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        GameState out;
        REQUIRE(manasolve::CheckCertificate(q, v.cert, &out).ok());
        return out;
    };
    GameState early = apply({ Cast(s, "Cloud of Faeries"), trace });
    GameState held = apply({ trace });
    auto holds_cloud = [](const GameState& b)
    { return std::any_of(b.players[0].hand.begin(), b.players[0].hand.end(), [](const Card& c)
      { return c.m_name.str() == "Cloud of Faeries"; }); };
    CHECK_FALSE(holds_cloud(early)); CHECK(holds_cloud(held));
    // Compare the next main phase after the same untap, with no draw, land drop or combat.
    // Early Cloud supplied no net ramp this turn. Held Cloud can now retap the enchanted land.
    for (GameState* b : { &early, &held })
    {
        ++b->turn_number; b->floating_mana = ManaPool{};
        for (Permanent& p : b->battlefield) { p.tapped = false; p.entered_this_turn = false; }
    }
    CHECK(Run(early, { Cast(early, "Peregrine Drake") }).kind == manasolve::Verdict::Unpayable);
    const auto ramp = Run(held, { Cast(held, "Cloud of Faeries"), Cast(held, "Peregrine Drake") });
    CHECK(ramp.kind == manasolve::Verdict::Payable);
}

TEST_CASE("mana ideal order: inexpensive resource enablers precede the bills they fund")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    {
        GameState s = Board({ "Forest" }, { "Lightning Greaves", "Sol Ring" });
        const std::vector<Action> acts{ Cast(s, "Lightning Greaves"), Cast(s, "Sol Ring") };
        CHECK(Run(s, acts).kind == manasolve::Verdict::Unpayable);
        const auto v = Run(s, acts, manasolve::OrderPolicy::NearestPayable);
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        CHECK(v.cert.order == std::vector<int>{ 1, 0 });
    }
    {
        GameState s = Board({ "Forest", "Forest", "Forest" }, { "Overgrowth", "Utopia Sprawl" });
        Action overgrowth = Cast(s, "Overgrowth"); overgrowth.enchant_target = 2;
        Action sprawl = Cast(s, "Utopia Sprawl"); sprawl.enchant_target = 2;
        const std::vector<Action> acts{ overgrowth, sprawl };
        CHECK(Run(s, acts).kind == manasolve::Verdict::Unpayable);
        const auto v = Run(s, acts, manasolve::OrderPolicy::NearestPayable);
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        CHECK(v.cert.order == std::vector<int>{ 1, 0 });
    }
    {
        GameState s = Board({ "Forest" }, { "Llanowar Elves", "Concordant Crossroads" });
        TurnSolver::Plan p;
        p.land_decided = true; p.searched_order = true;
        p.actions = { Cast(s, "Llanowar Elves"), Cast(s, "Concordant Crossroads") };
        auto q = manasolve::LineQueryFromPlan(s, p, true);
        int conflicts = 0;
        CHECK(manasolve::ResourceIdealOrder(q, &conflicts) == std::vector<int>{ 1, 0 });
        CHECK(conflicts == 0);
    }
}

TEST_CASE("mana ideal order: only A-admitted plans realise a new order")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    GameState s = Board({ "Forest", "Forest" }, { "Utopia Sprawl", "Wild Growth" });
    Action sprawl = Cast(s, "Utopia Sprawl"); sprawl.enchant_target = 1;
    Action growth = Cast(s, "Wild Growth"); growth.enchant_target = 2;
    TurnSolver::Plan original;
    original.land_decided = true; original.actions = { sprawl, growth };
    std::vector<int> ordinary_order{ 0, 1 };
    ApplyDeckCastArrangement(s, original.actions, ordinary_order);
    CHECK(ordinary_order == std::vector<int>{ 0, 1 }); // no global change to an old accepted plan
    CHECK_FALSE(manasolve::RealiseAddedManaOrder(s, original, true));
    CHECK(original.actions.front().card_name.str() == "Utopia Sprawl");
    TurnSolver::Plan added = original;
    added.mana_solver_added = true;
    const auto q = manasolve::LineQueryFromPlan(s, added, true);
    CHECK(q.plan->searched_order);
    CHECK(q.plan->actions.front().card_name.str() == "Wild Growth");
    CHECK(added.actions.front().card_name.str() == "Utopia Sprawl"); // query owns its realised copy
    CHECK(manasolve::RealiseAddedManaOrder(s, added, true));
    CHECK(added.searched_order);
    CHECK(added.actions.front().card_name.str() == "Wild Growth");
    CHECK_FALSE(manasolve::RealiseAddedManaOrder(s, added, true)); // explicit orders stay explicit
}

TEST_CASE("resource solver: an Aura enlarged land is eligible for a later ETB untap")
{
    EnsureCards();
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    GameState s = Board({ "Yavimaya Coast", "Mountain", "Forest" },
                        { "Trace of Abundance", "Cloud of Faeries", "Eldrazi Displacer" });
    Action trace = Cast(s, "Trace of Abundance"); trace.enchant_target = 1;
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.mana_solver_added = true;
    plan.actions = { trace, Cast(s, "Eldrazi Displacer"), Cast(s, "Cloud of Faeries") };
    const auto q = manasolve::LineQueryFromPlan(s, plan, true);
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    const auto untap = std::find_if(v.cert.script.begin(), v.cert.script.end(),
        [](const auto& event) { return event.what == "untap-lands"; });
    REQUIRE(untap != v.cert.script.end());
    CHECK(std::any_of(untap->taps.begin(), untap->taps.end(), [](const auto& tap) { return tap.num == 1; }));
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, plan, true, script));
    {
        manaoracle::RealPayScope pay(s, script);
        TurnSolver::ApplyPlan(s, plan, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == script.size());
    }
    CHECK(s.players[0].hand.empty());

    // An Aura arriving AFTER an untap must not enlarge that untap's supply early enough to
    // pay its own bill. Two lands return only two mana; Overgrowth still costs three.
    GameState future = Board({ "Island", "Forest" }, { "Cloud of Faeries", "Overgrowth" });
    Action overgrowth = Cast(future, "Overgrowth"); overgrowth.enchant_target = 2;
    CHECK(Run(future, { Cast(future, "Cloud of Faeries"), overgrowth }).kind == manasolve::Verdict::Unpayable);

    // Both receipts can select the enlarged host. Every intervening tap must happen before the
    // next Cloud, including taps whose mana the flow can bank or leave unused.
    GameState chain = Board({ "Yavimaya Coast", "Brushland", "Forest" },
                            { "Fertile Ground", "Cloud of Faeries", "Cloud of Faeries" });
    Action fertile = Cast(chain, "Fertile Ground"); fertile.enchant_target = 1;
    CHECK(Run(chain, { fertile, Cast(chain, "Cloud of Faeries"), Cast(chain, "Cloud of Faeries") }).kind
          == manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: a repeated untap can fund its next activation")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Forest", "Forest", "Island", "Accomplished Alchemist", "Galvanic Alchemist" }, {});
    s.players[0].life_gained_this_turn = 6;
    s.battlefield[3].tapped = true;
    s.battlefield[3].paired_with = 5;
    s.battlefield[4].paired_with = 4;
    const auto unit = UntapUnitCost(s, 0, kUntapSoulbondSelf, s.battlefield[3], s.battlefield[3]);
    REQUIRE(unit.has_value());
    CHECK(unit->ToString() == "{2}{U}");
    Action untap;
    untap.kind = Action::Kind::ActivateUntap;
    untap.card_name = "Accomplished Alchemist";
    untap.def = CardDatabase::Instance().Lookup(untap.card_name);
    untap.sac_source_id = 4;
    untap.sac_victim_id = 4;
    untap.gy_exile_mode = kUntapSoulbondSelf;
    untap.chosen_x = 2;
    untap.cost = *unit;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true; p.actions = { untap };

    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    for (int count : { 1, 2, 3, 2 })
    {
        CAPTURE(count);
        p.actions.front().chosen_x = count;
        const int expected = 3 * (count - 1);
        // Three lands pay the first untap. Each following invocation can use the
        // previous untap's six mana, pay three, and leave the target untapped again.
        GameState paid;
        const auto engine = manasolve::CheckScript(s, p, true, {}, true, &paid);
        REQUIRE_MESSAGE(engine.ok(), engine.why);
        CHECK(paid.floating_mana.Total() == expected);
        CHECK_FALSE(paid.battlefield[3].tapped);

        auto q = manasolve::LineQueryFromPlan(s, p, true);
        q.order = manasolve::OrderPolicy::Fixed;
        const auto v = manasolve::SolveChecked(*solver, q);
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        CHECK(manasolve::CheckCertificate(q, v.cert).ok());
        REQUIRE(v.cert.script.size() == static_cast<std::size_t>(2 * count - 1));
        for (std::size_t i = 1; i < v.cert.script.size(); i += 2)
        {
            CHECK(v.cert.script[i].what == "tap-ahead");
            REQUIRE(v.cert.script[i].taps.size() == 1);
            CHECK(v.cert.script[i].taps.front().num == 4);
        }
        GameState safe = s;
        {
            manaoracle::RealPayScope hook(safe, v.cert.script);
            TurnSolver::ApplyPlan(safe, p, true);
            CHECK_FALSE(hook.h.abandoned);
            CHECK(hook.h.next == v.cert.script.size());
        }
        CHECK(safe.floating_mana.blue == expected);
        CHECK(safe.floating_mana.Total() == expected);
        CHECK(v.cert.floats_after.Total() == expected);
        CHECK_FALSE(safe.battlefield[3].tapped);
    }
    // Exceeding the existing finite model capacity is explicit, never a truncated K.
    p.actions.front().chosen_x = 251;
    auto large = manasolve::LineQueryFromPlan(s, p, true);
    large.order = manasolve::OrderPolicy::Fixed;
    CHECK(manasolve::SolveChecked(*solver, large).kind == manasolve::Verdict::Unmodeled);

    GameState staff = Board({ "Forest", "Forest", "Island", "Accomplished Alchemist", "Staff of Domination" }, {});
    staff.players[0].life_gained_this_turn = 6;
    staff.battlefield[3].tapped = true;
    const auto staff_cost = UntapUnitCost(staff, 0, kUntapStaffTarget, staff.battlefield[4], staff.battlefield[3]);
    REQUIRE(staff_cost.has_value());
    Action compound = untap;
    compound.card_name = "Staff of Domination";
    compound.def = CardDatabase::Instance().Lookup(compound.card_name);
    compound.sac_source_id = 5; compound.gy_exile_mode = kUntapStaffTarget;
    compound.chosen_x = 2; compound.cost = *staff_cost;
    CHECK(Run(staff, { compound }).kind == manasolve::Verdict::Unmodeled);
}

TEST_CASE("resource solver: an invalid untap pre-tap cannot mutate the board")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Accomplished Alchemist" }, {});
    manaoracle::PayOption wrong;
    wrong.what = "tap-ahead";
    TurnSolver::PreTap tap;
    tap.name = "Forest"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
    wrong.taps.push_back(tap);
    manaoracle::RealPayScope hook(s, { wrong });
    CHECK_FALSE(manaoracle::ScriptedUntapTargetAhead(s, 2));
    CHECK(hook.h.abandoned);
    CHECK(hook.h.next == 0);
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK_FALSE(s.battlefield[1].tapped);
    CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("resource solver: repeated taps may choose different whole-bundle colours")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Forest", "Forest", "Island", "Accomplished Alchemist", "Galvanic Alchemist",
                          "Elvish Harbinger", "Seedcradle Witch" }, {});
    s.players[0].life_gained_this_turn = 6;
    s.battlefield[3].tapped = true;
    s.battlefield[3].paired_with = 5; s.battlefield[4].paired_with = 4;
    const auto self_cost = UntapUnitCost(s, 0, kUntapSoulbondSelf, s.battlefield[3], s.battlefield[3]);
    const auto pump_cost = UntapUnitCost(s, 0, kUntapPumpTarget, s.battlefield[6], s.battlefield[3]);
    REQUIRE(self_cost.has_value()); REQUIRE(pump_cost.has_value());
    Action self;
    self.kind = Action::Kind::ActivateUntap; self.card_name = "Accomplished Alchemist";
    self.def = CardDatabase::Instance().Lookup(self.card_name);
    self.sac_source_id = 4; self.sac_victim_id = 4; self.gy_exile_mode = kUntapSoulbondSelf;
    self.chosen_x = 2; self.cost = *self_cost;
    Action pump = self;
    pump.card_name = "Seedcradle Witch"; pump.def = CardDatabase::Instance().Lookup(pump.card_name);
    pump.sac_source_id = 7; pump.gy_exile_mode = kUntapPumpTarget;
    pump.chosen_x = 1; pump.cost = *pump_cost;
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true; plan.actions = { self, pump };
    auto tap = [](const char* name, int id, Color colour)
    {
        TurnSolver::PreTap t; t.name = name; t.num = id; t.color = static_cast<int>(colour); return t;
    };
    // An explicit engine witness: three lands buy the first self-untap, the next
    // tap makes UUUUUU, then the following tap makes GGGGGG. Harbinger supplies W.
    std::vector<manaoracle::PayOption> script(5);
    script[0].what = self_cost->ToString();
    script[0].taps = { tap("Forest", 1, Color::Green), tap("Forest", 2, Color::Green), tap("Island", 3, Color::Blue) };
    script[1].what = "tap-ahead"; script[1].taps = { tap("Accomplished Alchemist", 4, Color::Blue) };
    script[2].what = self_cost->ToString(); script[2].stash.blue = 3;
    script[3].what = "tap-ahead"; script[3].taps = { tap("Accomplished Alchemist", 4, Color::Green) };
    script[4].what = pump_cost->ToString(); script[4].taps = { tap("Elvish Harbinger", 6, Color::White) };
    script[4].stash.blue = 1; script[4].stash.green = 5;
    GameState paid;
    const auto proof = manasolve::CheckScript(s, plan, true, script, false, &paid);
    REQUIRE_MESSAGE(proof.ok(), proof.why);
    CHECK(paid.floating_mana.blue == 1); CHECK(paid.floating_mana.green == 5);
    CHECK_FALSE(paid.battlefield[3].tapped);
    GameState safe = s;
    {
        manaoracle::RealPayScope hook(safe, script);
        TurnSolver::ApplyPlan(safe, plan, true);
        CHECK_FALSE(hook.h.abandoned); CHECK(hook.h.next == script.size());
    }
    CHECK(safe.floating_mana.blue == 1); CHECK(safe.floating_mana.green == 5);

    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.order = manasolve::OrderPolicy::Fixed;
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    q.augment = true; q.augment_ext = false; q.want_cert = true;
    const auto direct = manasolve::SolveChecked(*solver, q);
    REQUIRE(direct.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, direct.cert).ok());
    GameState realised = s;
    {
        manaoracle::RealPayScope hook(realised, direct.cert.script);
        TurnSolver::ApplyPlan(realised, plan, true);
        CHECK_FALSE(hook.h.abandoned); CHECK(hook.h.next == direct.cert.script.size());
    }
    CHECK(realised.floating_mana.Total() == 6);
    CHECK_FALSE(realised.battlefield[3].tapped);

    // Independence between taps must not split the six units of one tap into G+W.
    GameState indivisible = Board({ "Accomplished Alchemist", "Seedcradle Witch" }, {});
    indivisible.players[0].life_gained_this_turn = 6;
    Action one = pump;
    one.sac_source_id = 2; one.sac_victim_id = 1;
    CHECK(Run(indivisible, { one }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: default colour follows the selected yield window")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Forest", "Forest", "Accomplished Alchemist" },
                        { "Wild Growth", "Nourish", "Galvanic Alchemist" });
    Action growth = Cast(s, "Wild Growth"); growth.enchant_target = 2;
    TurnSolver::Plan plan;
    plan.land_decided = true; plan.searched_order = true;
    plan.actions = { growth, Cast(s, "Nourish"), Cast(s, "Galvanic Alchemist") };
    auto tap = [](const char* name, int id, Color colour)
    {
        TurnSolver::PreTap t; t.name = name; t.num = id; t.color = static_cast<int>(colour); return t;
    };
    std::vector<manaoracle::PayOption> script(3);
    script[0].what = "{G}"; script[0].taps = { tap("Forest", 1, Color::Green) };
    script[1].what = "{G}{G}"; script[1].taps = { tap("Forest", 2, Color::Green) };
    script[2].what = "{2}{U}"; script[2].taps = { tap("Accomplished Alchemist", 3, Color::Blue) };
    script[2].stash.blue = 3;
    const auto proof = manasolve::CheckScript(s, plan, true, script);
    REQUIRE_MESSAGE(proof.ok(), proof.why);
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.order = manasolve::OrderPolicy::Fixed;
    q.augment = true; q.augment_ext = false; q.want_cert = true;
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    std::vector<int> entry_step;
    auto generated = v.cert.script.empty() ? manasolve::ScriptFromSteps(q, v.cert, &entry_step) : v.cert.script;
    // Use the same bill labels as the production SAFE installation.
    for (std::size_t i = 0; i < entry_step.size(); ++i)
    { generated[i].what = q.steps[static_cast<std::size_t>(entry_step[i])].pins.cost.ToString(); }
    REQUIRE(generated.size() == 3);
    GameState realised = s;
    {
        manaoracle::RealPayScope hook(realised, generated);
        TurnSolver::ApplyPlan(realised, plan, true);
        CHECK_FALSE(hook.h.abandoned); CHECK(hook.h.next == generated.size());
    }
    CHECK(realised.floating_mana.blue == 3);
}

TEST_CASE("resource solver: creature-only mana preserves one-colour bundles")
{
    EnsureCards();
    GameState mixed = Board({ "Somberwald Sage" }, { "Crystalline Sliver" });
    CHECK(Run(mixed, { Cast(mixed, "Crystalline Sliver") }).kind == manasolve::Verdict::Unpayable);
    GameState mono = Board({ "Somberwald Sage" }, { "Galvanic Alchemist" });
    CHECK(Run(mono, { Cast(mono, "Galvanic Alchemist") }).kind == manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: a declared hand cycle has its own canonical payment")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Island", "Island" }, { "Ponder", "Curator of Mysteries" });
    s.players[0].life = 20; s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 30; ++i) { s.players[0].library.push_back(CardDatabase::Instance().Lookup("Forest")->card); }
    Action cycle;
    cycle.kind = Action::Kind::DigDraw; cycle.card_name = "Curator of Mysteries";
    cycle.def = CardDatabase::Instance().Lookup("Curator of Mysteries");
    cycle.cost = EffectiveCyclingCostFor(s, *cycle.def);
    cycle.hand_index = -1; cycle.devour_count = -1; cycle.ponder_keep = -1;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true; p.dig_choice = 0;
    p.actions = { Cast(s, "Ponder"), cycle };
    std::vector<manaoracle::PayOption> script(2);
    for (int i = 0; i < 2; ++i)
    {
        script[static_cast<std::size_t>(i)].what = "{U}";
        TurnSolver::PreTap tap; tap.name = "Island"; tap.num = i + 1; tap.color = static_cast<int>(Color::Blue);
        script[static_cast<std::size_t>(i)].taps.push_back(tap);
    }
    GameState paid;
    const auto proof = manasolve::CheckScript(s, p, true, script, false, &paid);
    REQUIRE_MESSAGE(proof.ok(), proof.why);
    CHECK(std::none_of(paid.players[0].hand.begin(), paid.players[0].hand.end(), [](const Card& c)
        { return c.m_name.str() == "Curator of Mysteries"; }));
    CHECK(paid.players[0].cards_drawn_this_turn == 2);
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    q.augment = true; q.augment_ext = false; q.want_cert = true;
    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeSolver("resource");
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    REQUIRE(v.cert.script.size() == 2);
    GameState live = s;
    {
        manaoracle::RealPayScope pay(live, v.cert.script);
        TurnSolver::ApplyPlan(live, p, true);
        CHECK_FALSE(pay.h.abandoned); CHECK(pay.h.next == 2);
    }
    CHECK(live.players[0].cards_drawn_this_turn == 2);
}

TEST_CASE("resource solver: an earlier cycling reducer changes the paid bill to zero")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({ "Forest", "Forest" }, { "Fluctuator", "Drifting Meadow" });
    s.players[0].life = 20; s.players[1].life = 20; s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 30; ++i) { s.players[0].library.push_back(CardDatabase::Instance().Lookup("Forest")->card); }
    Action cycle;
    cycle.kind = Action::Kind::DigDraw; cycle.card_name = "Drifting Meadow";
    cycle.def = CardDatabase::Instance().Lookup("Drifting Meadow"); cycle.hand_index = -1;
    cycle.cost.generic = 9; // canonical cost must not trust a stale enumeration hint
    cycle.devour_count = -1; cycle.ponder_keep = -1;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true; p.dig_choice = 0;
    p.actions = { Cast(s, "Fluctuator"), cycle };
    std::vector<manaoracle::PayOption> script(2);
    script[0].what = "{2}"; script[1].what = ManaCost{}.ToString();
    for (int id : { 1, 2 })
    { TurnSolver::PreTap t; t.name = "Forest"; t.num = id; t.color = static_cast<int>(Color::Green); script[0].taps.push_back(t); }
    GameState paid;
    const auto proof = manasolve::CheckScript(s, p, true, script, false, &paid);
    REQUIRE_MESSAGE(proof.ok(), proof.why);
    CHECK(paid.players[0].cards_drawn_this_turn == 1);
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    REQUIRE(q.steps.size() == 2);
    CHECK(q.steps[1].pins.cost.generic == 2);
    q.order = manasolve::OrderPolicy::Fixed; q.augment = true; q.augment_ext = false; q.want_cert = true;
    manasolve::ResourceMemoClear(); auto solver = manasolve::MakeSolver("resource");
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    REQUIRE(v.cert.script.size() == 2);
    CHECK(v.cert.script[1].what == ManaCost{}.ToString());
    GameState live = s;
    {
        manaoracle::RealPayScope pay(live, v.cert.script);
        TurnSolver::ApplyPlan(live, p, true);
        CHECK_FALSE(pay.h.abandoned); CHECK(pay.h.next == 2);
    }
    CHECK(live.players[0].cards_drawn_this_turn == 1);
}

TEST_CASE("resource solver: a cycle refused before payment is a dropped action")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    GameState s = Board({}, { "Street Wraith" });
    s.players[0].life = 2; s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    s.players[0].library.push_back(CardDatabase::Instance().Lookup("Forest")->card);
    Action cycle;
    cycle.kind = Action::Kind::DigDraw; cycle.card_name = "Street Wraith";
    cycle.def = CardDatabase::Instance().Lookup("Street Wraith");
    cycle.cost = EffectiveCyclingCostFor(s, *cycle.def); cycle.hand_index = -1;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true; p.dig_choice = 0; p.actions = { cycle };
    GameState out;
    const auto proof = manasolve::CheckScript(s, p, true, {}, true, &out);
    CHECK(out.players[0].life == 2);
    CHECK(out.players[0].hand.size() == 1);
    CHECK(proof.result == manasolve::CertCheck::Dropped);
}

TEST_CASE("resource solver: prefix spell reducers preserve actual payment counts and labels")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    SUBCASE("a generic equipment spell becomes free")
    {
        GameState s = Board({ "Plains", "Forest" }, { "Cid, Freeflier Pilot", "Colossus Hammer" });
        s.players[0].lands_played_this_turn = 1;
        const auto v = Run(s, { Cast(s, "Cid, Freeflier Pilot"), Cast(s, "Colossus Hammer") });
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        // The engine still enters the payer for this cast after its bill becomes zero.
        REQUIRE(v.cert.script.size() == 2);
        CHECK(v.cert.script[1].what == ManaCost{}.ToString());
    }
    SUBCASE("a red spell retains its coloured pip")
    {
        GameState s = Board({ "Forest", "Forest", "Mountain", "Mountain" },
                            { "Ruby Medallion", "Seething Song" });
        s.players[0].lands_played_this_turn = 1;
        const auto v = Run(s, { Cast(s, "Ruby Medallion"), Cast(s, "Seething Song") });
        REQUIRE(v.kind == manasolve::Verdict::Payable);
        REQUIRE(v.cert.script.size() == 2);
        CHECK(v.cert.script[1].what == "{1}{R}");
    }
}

TEST_CASE("resource solver: a prefix reducer matches either subtype once")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    std::vector<std::string> lands;
    const char* spell = nullptr;
    bool expected = true;
    SUBCASE("Merfolk only") { lands.assign(4, "Island"); spell = "Merfolk Sovereign"; }
    SUBCASE("Wizard only") { lands.assign(3, "Island"); spell = "Magus of the Bazaar"; }
    SUBCASE("both types receive one discount") { lands.assign(7, "Island"); spell = "Wanderwine Prophets"; }
    SUBCASE("both types do not receive two discounts")
    { lands.assign(6, "Island"); spell = "Wanderwine Prophets"; expected = false; }
    SUBCASE("neither type receives no discount")
    { lands.assign(5, "Island"); lands.push_back("Forest"); spell = "Garruk's Packleader"; expected = false; }
    REQUIRE(spell != nullptr);
    GameState s = Board(lands, { "Stonybrook Banneret", spell });
    s.players[0].lands_played_this_turn = 1;
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true;
    p.actions = { Cast(s, "Stonybrook Banneret"), Cast(s, spell) };
    CHECK(manasolve::CheckScript(s, p, true, {}, true).ok() == expected);
    const auto v = Run(s, p.actions);
    CHECK(v.kind == (expected ? manasolve::Verdict::Payable : manasolve::Verdict::Unpayable));
    if (expected)
    {
        auto q = manasolve::LineQueryFromPlan(s, p, true);
        auto c = v.cert;
        std::string why;
        CHECK_MESSAGE(manasolve::CheckCompleteCertificate(q, c, &why), why);
    }
}

TEST_CASE("resource solver: the recorded late Alchemist subset reaches the menu")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    // c8/run.1.err, seed 30005001 T4: the old gate omitted Staff + Nourish + two Arbors.
    GameState s = Board({ "Forest", "Arbor Elf", "Forest", "Elvish Harbinger", "Accomplished Alchemist" },
                        { "Staff of Domination", "Nourish", "Feed the Clan", "Arbor Elf", "Arbor Elf", "Stroke of Genius" });
    const int ids[] = { 20, 4, 21, 11, 1 };
    for (std::size_t i = 0; i < s.battlefield.size(); ++i) { s.battlefield[i].card.m_number = ids[i]; }
    s.turn_number = 4; s.players[0].life = 20; s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 30; ++i) { s.players[0].library.push_back(CardDatabase::Instance().Lookup("Forest")->card); }
    TurnSolver::Plan p;
    p.land_decided = true; p.mana_solver_added = true;
    Action first = Cast(s, "Arbor Elf"), second = first; second.hand_index = 4;
    p.actions = { Cast(s, "Staff of Domination"), Cast(s, "Nourish"), first, second };
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto found = std::find_if(plans.begin(), plans.end(), [](const auto& plan)
    {
        std::vector<std::string> names;
        for (const auto& a : plan.actions) { names.push_back(a.card_name.str()); }
        std::sort(names.begin(), names.end());
        return names == std::vector<std::string>{ "Arbor Elf", "Arbor Elf", "Nourish", "Staff of Domination" };
    });
    REQUIRE(found != plans.end());
    // Recoverability includes the generated plan's actual payment path, with its real provenance flag.
    GameState realised = s;
    TurnSolver::ApplyPlan(realised, *found, true);
    std::vector<std::string> remaining;
    for (const Card& c : realised.players[0].hand) { remaining.push_back(c.m_name.str()); }
    std::sort(remaining.begin(), remaining.end());
    CHECK(remaining == std::vector<std::string>{ "Feed the Clan", "Stroke of Genius" });
    CHECK(realised.players[0].life == 26);
}

TEST_CASE("mana strategy: the retained three-Elf line already wins the following turn")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_PLAY] = 0;
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 0;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 0;
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 0;
    ElvesProvider provider;
    GameState s = Board({ "Forest", "Allosaurus Shepherd", "Forest", "Priest of Titania" },
                        { "Elvish Archdruid", "Elvish Clancaller", "Llanowar Elves", "Elvish Clancaller", "Joraga Warcaller" });
    s.m_provider = &provider;
    s.players[0].lands_played_this_turn = 1;
    const int ids[] = {27, 1, 17, 58};
    for (std::size_t k = 0; k < s.battlefield.size(); ++k) { s.battlefield[k].card.m_number = ids[k]; }
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto retained = std::find_if(plans.begin(), plans.end(), [](const auto& p)
    {
        if (!p.land_to_play.empty() || p.actions.size() != 3) { return false; }
        std::vector<std::string> names;
        for (const auto& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { return false; }
            names.push_back(a.card_name.str());
        }
        std::sort(names.begin(), names.end());
        return names == std::vector<std::string>{ "Elvish Clancaller", "Elvish Clancaller", "Llanowar Elves" };
    });
    REQUIRE(retained != plans.end());
    GameState developed;
    REQUIRE(manasolve::CheckScript(s, *retained, true, {}, true, &developed).ok());
    CHECK(developed.battlefield.size() == 7);
    CHECK(developed.players[0].hand.size() == 2);
    GameState same_turn = developed;
    RolloutSimulateCombat(same_turn);
    CHECK(same_turn.players[1].life > 0);
    // No draw or land drop: the same five Elves and two Forests after the normal untap.
    developed.turn_number = 4;
    developed.phase = Phase::PreCombatMain;
    for (Permanent& p : developed.battlefield) { p.tapped = false; p.entered_this_turn = false; }
    const auto next = TurnSolver::EnumerateMainPlans(developed, true);
    const auto pump = std::find_if(next.begin(), next.end(), [](const auto& p)
    {
        return p.land_to_play.empty() && p.actions.size() == 1
            && p.actions.front().kind == Action::Kind::ActivatePermAbility
            && p.actions.front().ability_mode == Action::AbilityMode::TeamBasePT;
    });
    REQUIRE(pump != next.end());
    GameState lethal;
    REQUIRE(manasolve::CheckScript(developed, *pump, true, {}, true, &lethal).ok());
    CHECK(lethal.players[0].hand.size() == 2);
    RolloutSimulateCombat(lethal);
    CHECK(lethal.players[1].life <= 0);
}

TEST_CASE("resource solver: a live outlet consumes old and newly cast sacrifice fodder")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::SAC_OUTLET_PAY] = 1;
    GameState s = Board({ "Skirk Prospector", "Muxus, Goblin Grandee", "Goblin Piledriver", "Goblin Lackey", "Mountain" },
                        { "Lightning Bolt", "Stingscourger", "Twinshot Sniper" });
    s.phase = Phase::PostCombatMain;
    s.deck_has_sac_mana_outlet = true;
    s.deck_has_endstep_reanimate = false; s.deck_has_upkeep_reanimate = false;
    REQUIRE(LiveSacPayOutlet(s, 0).valid());
    s.battlefield[3].tapped = true;
    s.battlefield[4].tapped = true;
    for (Permanent& p : s.battlefield) { p.entered_this_turn = true; }
    // Real runner hand instances can be skeletal; the cast permanent gets its types from the definition.
    const int sting_id = s.players[0].hand[1].m_number;
    Card skeletal;
    skeletal.m_name = s.players[0].hand[1].m_name; skeletal.m_number = sting_id;
    s.players[0].hand[1] = skeletal;
    Action channel = Cast(s, "Twinshot Sniper");
    channel.kind = Action::Kind::Channel;
    channel.cost = channel.def->params.channel_cost.value();
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true; p.mana_solver_added = true;
    p.actions = { Cast(s, "Stingscourger"), Cast(s, "Lightning Bolt"), channel };
    auto q = manasolve::LineQueryFromPlan(s, p, false);
    q.order = manasolve::OrderPolicy::Fixed;
    q.augment = true; q.augment_ext = false;
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    bool saw_new_body = false;
    for (const auto& step : v.cert.per_step)
    { for (const auto& t : step.taps) { if (t.tap.name == "Stingscourger") { saw_new_body = t.tap.sac_fodder; } } }
    CHECK(saw_new_body);
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, false, script));
    {
        manaoracle::RealPayScope pay(s, script);
        TurnSolver::ApplyPlan(s, p, false);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == script.size());
    }
    CHECK(s.players[0].hand.empty());
    CHECK(s.battlefield.size() == 1);
    CHECK(s.battlefield.front().card.m_name.str() == "Mountain");
}

TEST_CASE("resource solver: outlet retirement can launch a ritual but cannot spend later bodies")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::SAC_OUTLET_PAY] = 1;
    GameState s = Board({ "Skirk Prospector" }, { "Rite of Flame", "Lightning Bolt" });
    s.deck_has_sac_mana_outlet = true;
    s.deck_has_endstep_reanimate = false; s.deck_has_upkeep_reanimate = false;
    REQUIRE(LiveSacPayOutlet(s, 0).valid());
    TurnSolver::Plan p;
    p.land_decided = true; p.searched_order = true;
    p.actions = { Cast(s, "Rite of Flame"), Cast(s, "Lightning Bolt") };
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    q.augment = true; q.augment_ext = false;
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    CHECK(std::any_of(v.stats.uses.begin(), v.stats.uses.end(), [](const manasolve::ChoiceUse& u)
        { return u.kind == "outlet-retire" && u.leaves > 0; }));

    GameState bad = Board({ "Skirk Prospector" }, { "Goblin Lackey", "Lightning Bolt" });
    bad.deck_has_sac_mana_outlet = true;
    bad.deck_has_endstep_reanimate = false; bad.deck_has_upkeep_reanimate = false;
    p.actions = { Cast(bad, "Goblin Lackey"), Cast(bad, "Lightning Bolt") };
    q = manasolve::LineQueryFromPlan(bad, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    q.augment = true; q.augment_ext = false;
    CHECK(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Unpayable);
    CHECK_FALSE(manasolve::CheckScript(bad, p, true, {}, true).ok());
}

TEST_CASE("resource solver: fodder memo follows reserved bodies and death-payoff gates")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::SAC_OUTLET_PAY] = 1;
    GameState s = Board({ "Skirk Prospector" }, { "Lightning Bolt" });
    s.deck_has_sac_mana_outlet = true;
    s.deck_has_endstep_reanimate = false; s.deck_has_upkeep_reanimate = false;
    TurnSolver::Plan p;
    p.land_decided = true; p.actions = { Cast(s, "Lightning Bolt") };
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    REQUIRE(manasolve::SolveChecked(*solver, q).kind == manasolve::Verdict::Payable);
    {
        PaySacSpareScope spare(1, 0);
        const auto blocked = manasolve::SolveChecked(*solver, q);
        CHECK_FALSE(blocked.stats.memo_hit);
        CHECK(blocked.kind == manasolve::Verdict::Unpayable);
    }
    const auto restored = manasolve::SolveChecked(*solver, q);
    CHECK(restored.kind == manasolve::Verdict::Payable);
    CHECK(restored.stats.memo_hit);
    s.deck_has_endstep_reanimate = true;
    const auto payoff = manasolve::SolveChecked(*solver, q);
    CHECK_FALSE(payoff.stats.memo_hit);
    CHECK(payoff.kind == manasolve::Verdict::Unpayable);

    // Unsupported interactions must not erase a proof that needs only ordinary lands.
    GameState ordinary = Board({ "Skirk Prospector", "Forest", "Forest", "Mountain" },
                               { "Priest of Titania", "Lightning Bolt" });
    ordinary.deck_has_sac_mana_outlet = true;
    ordinary.deck_has_endstep_reanimate = false; ordinary.deck_has_upkeep_reanimate = false;
    CHECK(Run(ordinary, { Cast(ordinary, "Priest of Titania"), Cast(ordinary, "Lightning Bolt") }).kind
          == manasolve::Verdict::Payable);

    // A body whose own tap makes restricted mana still yields ordinary R when Skirk eats it.
    GameState changed_type = Board({ "Skirk Prospector", "Somberwald Sage" },
                                  { "Lightning Bolt", "Lightning Bolt" });
    changed_type.deck_has_sac_mana_outlet = true;
    changed_type.deck_has_endstep_reanimate = false; changed_type.deck_has_upkeep_reanimate = false;
    changed_type.battlefield[1].card.m_subtypes.push_back("Goblin");
    changed_type.battlefield[1].tapped = true;
    CHECK(Run(changed_type, { Cast(changed_type, "Lightning Bolt"), Cast(changed_type, "Lightning Bolt") }).kind
          == manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: investigate has ordered composite bills and can still bank a Clue")
{
    EnsureCards();
    const CardDefinition* investigator = CardDatabase::Instance().Lookup("Conservatory");
    const CardDefinition* clue = CardDatabase::Instance().Lookup("Clue Token");
    REQUIRE(investigator != nullptr);
    REQUIRE(clue != nullptr);
    Action investigate;
    investigate.kind = Action::Kind::ActivatePermAbility;
    investigate.card_name = investigator->card.m_name;
    investigate.def = investigator;
    investigate.ability_mode = Action::AbilityMode::TapInvestigate;
    investigate.sac_source_id = 1;
    investigate.cost = investigator->params.tap_investigate_cost.value();
    Action crack;
    crack.kind = Action::Kind::ActivatePermAbility;
    crack.card_name = clue->card.m_name;
    crack.def = clue;
    crack.ability_mode = Action::AbilityMode::SacDraw;
    crack.sac_source_id = 2;
    crack.cost = clue->params.sac_draw_cost.value();
    auto library = [](GameState& s, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            Card c = CardDatabase::Instance().Lookup("Forest")->card;
            c.m_number = 200 + i;
            s.players[0].library.push_back(c);
        }
    };
    GameState s = Board({ "Conservatory", "Clue Token", "Forest", "Forest", "Forest", "Forest",
                          "Forest", "Forest", "Forest", "Forest" }, {});
    library(s, 4);
    const GameState initial = s;
    const auto v = Run(s, { investigate, crack });
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    REQUIRE(v.cert.script.size() == 3);
    CHECK(v.cert.script[0].what == "{4}");
    CHECK(v.cert.script[1].what == "{2}");
    CHECK(v.cert.script[2].what == "{2}");
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions = { investigate, crack };
    {
        manaoracle::RealPayScope pay(s, v.cert.script);
        TurnSolver::ApplyPlan(s, p, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == 3);
    }
    CHECK(s.players[0].library.size() == 2);
    CHECK(std::none_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& x)
        { return x.card.m_name.str() == "Clue Token"; }));

    // Four mana can investigate and bank its new token. The optional second bill must not create
    // an Unpayable answer or an unsound order-free/prefilter refusal for that legal operation.
    GameState bank = Board({ "Conservatory", "Forest", "Forest", "Forest", "Forest" }, {});
    library(bank, 4);
    CHECK(Run(bank, { investigate }).kind == manasolve::Verdict::Unmodeled);
    CHECK(manasolve::ResourceAugmentMayPay(bank, { investigate }, { 0 }, false, true, 0x436c7565));
    auto solver = manasolve::MakeSolver("resource");
    TurnSolver::Plan single;
    single.land_decided = true;
    single.actions = { investigate };
    auto bq = manasolve::LineQueryFromPlan(bank, single, true);
    bq.order = manasolve::OrderPolicy::Fixed;
    CHECK(solver->Relaxed(bq));
    bq.augment = true;
    bq.augment_ext = false;
    CHECK(manasolve::SolveChecked(*solver, bq).kind == manasolve::Verdict::Unmodeled);
    const auto own = manasolve::CheckScript(bank, TurnSolver::Plan{ .actions = { investigate } }, true,
                                           {}, true, &s);
    CHECK(own.ok());
    CHECK(s.players[0].library.size() == 4);
    CHECK(std::any_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& x)
        { return x.card.m_name.str() == "Clue Token"; }));

    // The library guard is part of the model/memo identity. With one card left there is no fused
    // payment; reusing the earlier two-bill answer would produce a script-long failure.
    manasolve::ResourceMemoClear();
    auto q = manasolve::LineQueryFromPlan(initial, single, true);
    q.order = manasolve::OrderPolicy::Fixed;
    const auto with_fuse = manasolve::SolveChecked(*solver, q);
    REQUIRE(with_fuse.kind == manasolve::Verdict::Payable);
    REQUIRE(with_fuse.cert.script.size() == 2);
    GameState last_card = initial;
    const Card remaining = last_card.players[0].library.front();
    last_card.players[0].library = Library{};
    last_card.players[0].library.push_back(remaining);
    q = manasolve::LineQueryFromPlan(last_card, single, true);
    q.order = manasolve::OrderPolicy::Fixed;
    const auto without_fuse = manasolve::SolveChecked(*solver, q);
    REQUIRE(without_fuse.kind == manasolve::Verdict::Payable);
    CHECK_FALSE(without_fuse.stats.memo_hit);
    CHECK(manasolve::CheckCertificate(q, without_fuse.cert).ok());
}

TEST_CASE("resource solver: the safe certificate bill reflects the haste mana already consumed")
{
    EnsureCards();
    GameState s = Board({ "Mountain" }, { "Generator Servant" });
    s.floating_mana.colorless = 1;
    s.floating_haste_c = 1;
    TurnSolver::Plan p;
    p.land_decided = true;
    p.mana_solver_added = true;
    p.actions = { Cast(s, "Generator Servant") };
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    REQUIRE(script.size() == 1);
    CHECK(script.front().what == "{R}");
    {
        manaoracle::RealPayScope pay(s, script);
        TurnSolver::ApplyPlan(s, p, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == script.size());
    }
    CHECK(s.players[0].hand.empty());
    CHECK(s.floating_haste_c == 0);
    const auto servant = std::find_if(s.battlefield.begin(), s.battlefield.end(),
        [](const Permanent& permanent) { return permanent.card.m_name.str() == "Generator Servant"; });
    REQUIRE(servant != s.battlefield.end());
    CHECK(servant->temp_haste);
}

TEST_CASE("resource solver: an in-line haste grant brings mana dorks before their payoff")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest", "Llanowar Elves" },
                        { "Priest of Titania", "Galadhrim Brigade", "Concordant Crossroads", "Llanowar Elves" });
    TurnSolver::Plan p;
    for (const char* nm : { "Priest of Titania", "Galadhrim Brigade", "Concordant Crossroads", "Llanowar Elves" })
    { p.actions.push_back(Cast(s, nm)); }
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::NearestPayable;
    manasolve::ResourceMemoClear();
    std::unique_ptr<manasolve::IPaySolver> solver = manasolve::MakeSolver("resource");
    REQUIRE(solver != nullptr);
    const manasolve::Verdict v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
}

TEST_CASE("resource solver: a dual pays either colour, and the flow assigns it where it is needed")
{
    EnsureCards();
    GameState s = Board({ "Yavimaya Coast", "Island" }, { "Lord of Atlantis" });
    const std::vector<Action> line{ Cast(s, "Lord of Atlantis") };
    const manasolve::Verdict v = Run(s, line);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(v.obj.life == 1);   // Yavimaya Coast's {U} hurts
    CheckCertificateTaps(s, line, v);
}

TEST_CASE("resource solver: a rock cast in the line pays a later step; order matters")
{
    EnsureCards();
    GameState s = Board({ "Forest" }, { "Sol Ring", "Lightning Greaves" });
    const std::vector<Action> good{ Cast(s, "Sol Ring"), Cast(s, "Lightning Greaves") };
    const manasolve::Verdict v = Run(s, good);
    CHECK(v.kind == manasolve::Verdict::Payable);
    CheckCertificateTaps(s, good, v);
    const std::vector<Action> bad{ Cast(s, "Lightning Greaves"), Cast(s, "Sol Ring") };
    CHECK(Run(s, bad).kind == manasolve::Verdict::Unpayable);
    const manasolve::Verdict reordered = Run(s, bad, manasolve::OrderPolicy::NearestPayable);
    REQUIRE(reordered.kind == manasolve::Verdict::Payable);
    CHECK(reordered.cert.order == std::vector<int>{ 1, 0 });
}

TEST_CASE("resource solver: repeated source casts bind physical copies in engine order")
{
    EnsureCards();
    GameState s = Board({ "Island", "Island", "Mountain", "Mountain" },
                        { "Izzet Signet", "Izzet Signet", "Izzet Signet" });
    int first = 100;
    SUBCASE("ordinary copies") {}
    SUBCASE("earliest-expiring staged copy first")
    {
        s.players[0].hand[1].m_is_staged = true;
        s.players[0].hand[1].m_staged_expiry = s.turn_number + 1;
        s.players[0].hand[2].m_is_staged = true;
        s.players[0].hand[2].m_staged_expiry = s.turn_number;
        first = 102;
    }
    TurnSolver::Plan p;
    p.land_decided = true;
    p.searched_order = true;
    p.mana_solver_added = true;
    p.actions = { Cast(s, "Izzet Signet"), Cast(s, "Izzet Signet"), Cast(s, "Izzet Signet") };
    // All three enumeration indices point at the same initial copy. The executor selects by name at each cast.
    for (Action& action : p.actions) { action.hand_index = 0; }
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    auto q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    bool tapped_first = false;
    for (const auto& step : v.cert.per_step)
    { for (const auto& tap : step.taps) { tapped_first |= tap.tap.name == "Izzet Signet" && tap.tap.num == first; } }
    CHECK(tapped_first);
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::PlanCertificateScript(s, p, true, script));
    GameState out = s;
    {
        manaoracle::RealPayScope pay(out, script);
        TurnSolver::ApplyPlan(out, p, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == script.size());
    }
    CHECK(out.players[0].hand.empty());

    // The later copy's physical id is part of the certificate answer even though every hand_index is still zero.
    s.players[0].hand[1].m_number = 777;
    q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    const auto changed = manasolve::SolveChecked(*solver, q);
    REQUIRE(changed.kind == manasolve::Verdict::Payable);
    CHECK_FALSE(changed.stats.memo_hit);
    CHECK(manasolve::CheckCertificate(q, changed.cert).ok());
}

TEST_CASE("resource solver: land Aura window (Wild Growth): the host taps after its Aura")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest" }, { "Wild Growth", "Muscle Sliver" });
    Action wg = Cast(s, "Wild Growth");
    wg.enchant_target = 1;
    const manasolve::Verdict v = Run(s, { wg, Cast(s, "Muscle Sliver") });
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    bool used = false;
    for (const manasolve::ChoiceUse& u : v.stats.uses) { if (u.kind == "aura-window") { used = true; } }
    CHECK(used);
    // Forest #2 pays Wild Growth; Forest #1 (the host) taps afterwards for {G}{G}.
    REQUIRE(v.cert.per_step.size() == 2);
    REQUIRE(v.cert.per_step[0].taps.size() == 1);
    CHECK(v.cert.per_step[0].taps[0].tap.num == 2);
    REQUIRE(v.cert.per_step[1].taps.size() == 1);
    CHECK(v.cert.per_step[1].taps[0].tap.num == 1);
    // Overgrowth ({2}{G}, +{G}{G}) cannot be paid off two Forests.
    GameState s2 = Board({ "Forest", "Forest" }, { "Overgrowth" });
    Action og = Cast(s2, "Overgrowth");
    og.enchant_target = 1;
    CHECK(Run(s2, { og }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: Utopia Sprawl's pinned colour is all its bonus can make")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest" }, { "Utopia Sprawl", "Lord of Atlantis" });
    Action sp = Cast(s, "Utopia Sprawl");
    sp.enchant_target = 1;
    sp.chosen_x = static_cast<int>(Color::Blue) + 1;
    // Sprawl (G from Forest #2), then Forest #1 taps for {G}+{U}: one {U} -- Lord needs two.
    CHECK(Run(s, { sp, Cast(s, "Lord of Atlantis") }).kind == manasolve::Verdict::Unpayable);
    GameState s3 = Board({ "Forest", "Forest", "Island" }, { "Utopia Sprawl", "Lord of Atlantis" });
    Action sp3 = Cast(s3, "Utopia Sprawl");
    sp3.enchant_target = 1;
    sp3.chosen_x = static_cast<int>(Color::Blue) + 1;
    CHECK(Run(s3, { sp3, Cast(s3, "Lord of Atlantis") }).kind == manasolve::Verdict::Payable);
    sp3.chosen_x = static_cast<int>(Color::Red) + 1;
    CHECK(Run(s3, { sp3, Cast(s3, "Lord of Atlantis") }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: a filter land converts a fed unit into two")
{
    EnsureCards();
    GameState s = Board({ "Flooded Grove", "Forest" }, { "Lord of Atlantis", "Seahunter" });
    const std::vector<Action> line{ Cast(s, "Lord of Atlantis") };
    const manasolve::Verdict v = Run(s, line);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    bool used = false;
    for (const manasolve::ChoiceUse& u : v.stats.uses) { if (u.kind == "filter-mode") { used = true; } }
    CHECK(used);
    CheckCertificateTaps(s, line, v);
    CHECK(Run(s, { Cast(s, "Seahunter") }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: a land Aura cast on a filter land rides its free tap")
{
    EnsureCards();
    GameState s = Board({ "Flooded Grove", "Forest", "Forest", "Forest" }, { "Overgrowth", "Muscle Sliver" });
    Action og = Cast(s, "Overgrowth");
    og.enchant_target = 1;
    // The Forests pay Overgrowth; Flooded Grove then taps for {C} + Overgrowth's {G}{G}: Muscle Sliver.
    const manasolve::Verdict v = Run(s, { og, Cast(s, "Muscle Sliver") });
    CHECK(v.kind == manasolve::Verdict::Payable);
    // Before Overgrowth the Grove alone makes one {C}.
    CHECK(Run(s, { Cast(s, "Muscle Sliver"), og }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: a ritual floats for later steps; the memo answers a repeat")
{
    EnsureCards();
    GameState s = Board({ "Swamp" }, { "Dark Ritual", "Geralf's Messenger" });
    const std::vector<Action> line{ Cast(s, "Dark Ritual"), Cast(s, "Geralf's Messenger") };
    CHECK(Run(s, line).kind == manasolve::Verdict::Payable);
    TurnSolver::Plan p; p.actions = line; p.searched_order = true;
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, p, true);
    q.order = manasolve::OrderPolicy::Fixed;
    std::unique_ptr<manasolve::IPaySolver> solver = manasolve::MakeSolver("resource");
    const manasolve::Verdict hit = manasolve::SolveChecked(*solver, q);
    CHECK(hit.kind == manasolve::Verdict::Payable);
    CHECK(hit.stats.memo_hit);
}

TEST_CASE("resource solver: a Karoo yields its whole bundle")
{
    EnsureCards();
    GameState s = Board({ "Izzet Boilerworks" }, { "Lightning Greaves" });
    const std::vector<Action> line{ Cast(s, "Lightning Greaves") };
    const manasolve::Verdict v = Run(s, line);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CheckCertificateTaps(s, line, v);
}

TEST_CASE("resource solver: an untapper (Peregrine Drake) gives lands a second tap")
{
    EnsureCards();
    GameState s = Board({ "Island", "Island", "Island", "Island", "Island" }, { "Peregrine Drake", "Seahunter" });
    const manasolve::Verdict v = Run(s, { Cast(s, "Peregrine Drake"), Cast(s, "Seahunter") });
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    bool used = false;
    for (const manasolve::ChoiceUse& u : v.stats.uses) { if (u.kind == "untap-select") { used = true; } }
    CHECK(used);
    REQUIRE(v.cert.per_step.size() == 2);
    CHECK(v.cert.per_step[0].taps.size() == 5);
    CHECK(v.cert.per_step[1].taps.size() == 4);
    // Two lands tapped before the line come back too.
    GameState t = Board({ "Island", "Island", "Island", "Island", "Island", "Island", "Island" }, { "Peregrine Drake", "Seahunter" });
    t.battlefield[5].tapped = true;
    t.battlefield[6].tapped = true;
    CHECK(Run(t, { Cast(t, "Peregrine Drake"), Cast(t, "Seahunter") }).kind == manasolve::Verdict::Payable);
    // Seahunter first cannot use the untap.
    CHECK(Run(s, { Cast(s, "Seahunter"), Cast(s, "Peregrine Drake") }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: an untap witness returns the colour the continuation needs")
{
    EnsureCards();
    GameState s = Board({ "Forest", "Forest", "Island" }, { "Cloud of Faeries", "Silvergill Douser" });
    s.battlefield[1].tapped = true;
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.searched_order = true;
    plan.actions = { Cast(s, "Cloud of Faeries"), Cast(s, "Silvergill Douser") };
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, plan, true);
    auto solver = manasolve::MakeSolver("resource");
    manasolve::ResourceMemoClear();
    const manasolve::Verdict v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    const auto witness = std::find_if(v.cert.script.begin(), v.cert.script.end(),
        [](const manaoracle::PayOption& o) { return o.what == "untap-lands"; });
    REQUIRE(witness != v.cert.script.end());
    CHECK(witness->untap_count == 2);
    CHECK(std::any_of(witness->taps.begin(), witness->taps.end(),
        [](const TurnSolver::PreTap& t) { return t.num == 3; }));
    CHECK(manasolve::CheckCertificate(q, v.cert).ok());
    GameState paid = s;
    {
        manaoracle::RealPayScope pay(paid, v.cert.script);
        TurnSolver::ApplyPlan(paid, plan, true);
        CHECK_FALSE(pay.h.abandoned);
        CHECK(pay.h.next == pay.h.script.size());
    }
    CHECK(paid.players[0].hand.empty());

    // Without the witness the engine's equal-yield order untaps the two earlier Forests. It cannot serve
    // the Island's certified second tap, even though the model's whole line is payable.
    manasolve::Certificate missing = v.cert;
    missing.script.erase(missing.script.begin() + (witness - v.cert.script.begin()));
    CHECK_FALSE(manasolve::CheckCertificate(q, missing).ok());
    manasolve::Certificate invalid = v.cert;
    const std::size_t event = static_cast<std::size_t>(witness - v.cert.script.begin());
    invalid.script[event].taps.back().num = 999;
    CHECK(manasolve::CheckCertificate(q, invalid).result == manasolve::CertCheck::TapRefused);
    GameState refused = s;
    {
        manaoracle::RealPayScope pay(refused, invalid.script);
        TurnSolver::ApplyPlan(refused, plan, true);
        CHECK(pay.h.abandoned);
    }
    invalid = v.cert;
    invalid.script[event].untap_count = 3;
    CHECK(manasolve::CheckCertificate(q, invalid).result == manasolve::CertCheck::TapRefused);
    REQUIRE(witness->taps.size() == 2);
    invalid = v.cert;
    invalid.script[event].taps.back() = invalid.script[event].taps.front();
    CHECK(manasolve::CheckCertificate(q, invalid).result == manasolve::CertCheck::TapRefused);
}

TEST_CASE("resource solver: a life-scaled dork grows with life gained in the line, all of one colour (R6)")
{
    EnsureCards();
    // Accomplished Alchemist: X of any ONE colour, X = life gained this turn (floored at 1). Nourish gains 6.
    GameState s = Board({ "Forest", "Forest", "Accomplished Alchemist" }, { "Nourish", "Stroke of Genius" });
    const std::vector<Action> line{ Cast(s, "Nourish"), Cast(s, "Stroke of Genius") };
    CHECK(Run(s, line).kind == manasolve::Verdict::Payable);
    // Without the lifegain the Alchemist makes one unit: {2}{U} after Nourish is out of reach.
    const std::vector<Action> alone{ Cast(s, "Stroke of Genius"), Cast(s, "Nourish") };
    CHECK(Run(s, alone).kind == manasolve::Verdict::Unpayable);
    // Two units of ONE colour cannot pay {U} and {G} pips at once.
    GameState t = Board({ "Accomplished Alchemist" }, { "Preordain", "Llanowar Elves" });
    t.players[0].life_gained_this_turn = 2;
    CHECK(Run(t, { Cast(t, "Preordain"), Cast(t, "Llanowar Elves") }).kind == manasolve::Verdict::Unpayable);
    CHECK(Run(t, { Cast(t, "Preordain") }).kind == manasolve::Verdict::Payable);
}

TEST_CASE("resource solver: Cavern of Souls' colours pay creature spells only (R8)")
{
    EnsureCards();
    GameState s = Board({ "Cavern of Souls" }, { "Llanowar Elves", "Preordain" });
    CHECK(Run(s, { Cast(s, "Llanowar Elves") }).kind == manasolve::Verdict::Payable);
    CHECK(Run(s, { Cast(s, "Preordain") }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: Aether Hub's colour costs energy from one shared pool (R4)")
{
    EnsureCards();
    GameState s = Board({ "Aether Hub", "Aether Hub" }, { "Preordain", "Counterspell" });
    s.players[0].energy_counters = 1;
    CHECK(Run(s, { Cast(s, "Preordain") }).kind == manasolve::Verdict::Payable);
    CHECK(Run(s, { Cast(s, "Counterspell") }).kind == manasolve::Verdict::Unpayable);   // two colours, one energy
    s.players[0].energy_counters = 2;
    CHECK(Run(s, { Cast(s, "Counterspell") }).kind == manasolve::Verdict::Payable);
    s.players[0].energy_counters = 0;
    CHECK(Run(s, { Cast(s, "Preordain") }).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: R15 a dork the board hastes taps the turn it is cast (Concordant Crossroads)")
{
    EnsureCards();
    // Three Forests pay Llanowar Elves {G} and two of Elvish Archdruid's {1}{G}{G}; the third unit is the fresh Elves'
    // tap, legal only because Crossroads gives every creature haste (CR 302.6).
    GameState s = Board({ "Concordant Crossroads", "Forest", "Forest", "Forest" }, { "Llanowar Elves", "Elvish Archdruid" });
    const std::vector<Action> line{ Cast(s, "Llanowar Elves"), Cast(s, "Elvish Archdruid") };
    CHECK(Run(s, line).kind == manasolve::Verdict::Payable);
    GameState t = Board({ "Forest", "Forest", "Forest" }, { "Llanowar Elves", "Elvish Archdruid" });
    const std::vector<Action> line2{ Cast(t, "Llanowar Elves"), Cast(t, "Elvish Archdruid") };
    CHECK(Run(t, line2).kind == manasolve::Verdict::Unpayable);   // no haste: the Elves are summoning sick
}

TEST_CASE("resource solver: R15 a haste grant cast EARLIER in the line hastes the dorks after it")
{
    EnsureCards();
    // Crossroads, Llanowar Elves and Elvish Mystic take the three Forests; the two hasted dorks pay Elvish Clancaller.
    GameState s = Board({ "Forest", "Forest", "Forest" }, { "Concordant Crossroads", "Llanowar Elves", "Elvish Mystic", "Elvish Clancaller" });
    const std::vector<Action> line{ Cast(s, "Concordant Crossroads"), Cast(s, "Llanowar Elves"), Cast(s, "Elvish Mystic"),
                                    Cast(s, "Elvish Clancaller") };
    CHECK(Run(s, line).kind == manasolve::Verdict::Payable);
    // A grant AFTER the dorks would haste them from its resolution on (they could then pay Clancaller). R15 does not
    // model that (nor a board dork cast earlier this turn): an under-count, so A refuses -- sound, and the report says so.
    const std::vector<Action> late{ Cast(s, "Llanowar Elves"), Cast(s, "Elvish Mystic"), Cast(s, "Concordant Crossroads"),
                                    Cast(s, "Elvish Clancaller") };
    CHECK(Run(s, late).kind == manasolve::Verdict::Unpayable);
}

TEST_CASE("resource solver: an empty breakpoint child can reuse a complete main certificate")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1;
    EldraziFlickerProvider provider;
    GameState s = Board({ "Forest", "Forest", "Island" },
                        { "Living Wish", "Cloud of Faeries", "Living Wish", "Wild Growth" });
    s.m_provider = &provider;
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.mana_solver_added = true;
    plan.actions = { Cast(s, "Living Wish"), Cast(s, "Cloud of Faeries"),
                     Cast(s, "Living Wish"), Cast(s, "Wild Growth") };
    plan.actions[2].hand_index = 2;
    plan.actions[3].enchant_target = s.battlefield[0].card.m_number;
    std::vector<manaoracle::PayOption> base, child;
    REQUIRE(manasolve::play::PlanCertificateScript(s, plan, true, base));
    plan.bp_choice = TurnSolver::kBpEmptyChoice;
    REQUIRE(manasolve::play::PlanCertificateScript(s, plan, true, child));
    CHECK(manasolve::CheckScript(s, plan, true, child).ok());
    CHECK(manasolve::CheckSafeScript(s, plan, true, child));
    CHECK(manasolve::CheckSafeScript(s, plan, true, child, nullptr, true));
}

TEST_CASE("resource solver: a continuation bill cannot use a listed-prefix certificate")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = 1;
    heurarm::t_arm[heurarm::MANA_PLAN_CERT] = 1;
    GameState s = Board({ "Island", "Island", "Island" }, { "Preordain" });
    for (int id = 200; id < 203; ++id)
    {
        Card c = CardDatabase::Instance().Lookup("Sol Ring")->card;
        c.m_number = id;
        s.players[0].library.push_back(c);
    }
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.mana_solver_added = true;
    plan.bp_choice = 0;
    plan.actions = { Cast(s, "Preordain") };
    auto q = manasolve::LineQueryFromPlan(s, plan, true);
    q.has_continuation = false; // only the listed Preordain bill is modelled
    q.want_cert = true;
    auto solver = manasolve::MakeSolver("resource");
    const auto v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    const auto checked = manasolve::CheckCertificate(q, v.cert);
    INFO(manasolve::CertResultName(checked.result), ": ", checked.why);
    CHECK(checked.result == manasolve::CertCheck::ScriptShort);
    std::vector<manaoracle::PayOption> script;
    CHECK_FALSE(manasolve::play::PlanCertificateScript(s, plan, true, script));
}

TEST_CASE("resource solver: captured payments preserve the native EDF1199239 win")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod"));
    const auto profile_path = ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json");
    MulliganProfile profile = LoadDeckProfile(profile_path);
    AttachExhaustiveSidecar(profile, profile_path);
    AttachEvalSidecar(profile, profile_path);
    AttachValueSidecar(profile, profile_path);
    int wins[2] = {};
    for (int augment : { 0, 1 })
    {
        heurarm::t_arm[heurarm::MANA_SOLVER_PLAY] = 0;
        heurarm::t_arm[heurarm::MANA_SOLVER_AUGMENT] = augment;
        heurarm::t_arm[heurarm::MANA_PLAN_CERT] = augment;
        heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = augment;
        heurarm::t_arm[heurarm::MANA_NATIVE_TAIL] = 1;
        heurarm::t_arm[heurarm::EDF_HOLD_EARLY_UNTAPPERS] = 1;
        heurarm::t_arm[heurarm::AUGMENT_NONBINDING_BOUND] = augment;
        heurarm::t_arm[heurarm::AUGMENT_NO_PLAN_PRICE] = augment;
        heurarm::t_arm[heurarm::AUGMENT_LAZY_CAND_RESET] = augment;
        GameState state = GoldFishRunner::SetupGame(deck, 1199239, 1199239);
        GoldFishRunner::PopulateOpponentSpawns(state, 1199239);
        GoldFishRunner::AssignCardNumbers(state, GoldFishRunner::BuildCardNumbering(deck));
        AIEngine ai(profile, 5, 20);
        ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
        GameEngine engine(ai);
        gamework::Begin(0);
        wins[augment] = engine.RunGame(state, 8);
        gamework::End();
    }
    REQUIRE(wins[0] > 0);
    REQUIRE(wins[0] <= 4);
    REQUIRE(wins[1] > 0);
    CHECK(wins[1] <= wins[0]);
}

TEST_CASE("FIT: a shallow rollout cannot inherit the native EDF1199992 probe horizon")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct Restore
    {
        heurarm::Arm h = heurarm::t_arm;
        valuearm::Arm v = valuearm::t_arm;
        ~Restore() { heurarm::t_arm = h; valuearm::t_arm = v; }
    } restore;
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod"));
    const auto path = ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json");
    MulliganProfile profile = LoadDeckProfile(path);
    AttachExhaustiveSidecar(profile, path);
    AttachEvalSidecar(profile, path);
    AttachValueSidecar(profile, path);
    heurarm::t_arm[heurarm::MANA_SOLVER_PLAY] = 0;
    for (auto flag : { heurarm::MANA_SOLVER_AUGMENT, heurarm::MANA_PLAN_CERT,
                       heurarm::MANA_IDEAL_ORDER, heurarm::MANA_NATIVE_TAIL,
                       heurarm::EDF_HOLD_EARLY_UNTAPPERS, heurarm::BP_NODE,
                       heurarm::AUGMENT_NONBINDING_BOUND, heurarm::AUGMENT_NO_PLAN_PRICE,
                       heurarm::AUGMENT_LAZY_CAND_RESET }) { heurarm::t_arm[flag] = 1; }
    GameState state = GoldFishRunner::SetupGame(deck, 1199992, 1199992);
    GoldFishRunner::PopulateOpponentSpawns(state, 1199992);
    GoldFishRunner::AssignCardNumbers(state, GoldFishRunner::BuildCardNumbering(deck));
    AIEngine ai(profile, 5, 20);
    ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
    GameEngine engine(ai);
    // Stop after the real cleanup without shortening the AI's eight-turn horizon.
    engine.SetStopAfterTurn(4);
    gamework::Begin(0);
    REQUIRE(engine.RunGame(state, 8) == -1);
    REQUIRE(state.turn_number == 4);
    state.AdvanceTurnCounter();
    MtgTestSeam::GeUntapStep(engine, state);
    MtgTestSeam::GeUpkeepStep(engine, state);
    MtgTestSeam::GeDrawStep(engine, state);
    MtgTestSeam::GeBeginMainPhase(engine, state);
    REQUIRE(state.turn_number == 5);
    REQUIRE(state.m_value_model != nullptr);
    // The actual sidecar uses FIT with a constant probe. Pin a one-ply FIT ceiling
    // to test the reported proof horizon independently of the affordability estimate.
    valuearm::t_arm.value_model = 1;
    valuearm::t_arm.esc_single = 1;
    valuearm::t_arm.esc_single_reserve = 2;
    valuearm::t_arm.esc_fit_depth_cap = 1;
    valuearm::t_arm.constant_alpha_relaxed = 1;
    TurnSolver::SearchLeafDepthScope leaf(profile.search_leaf_depth, profile.search_leaf_first_turn_depth);
    SearchBudget budget = SearchBudget::FromVirtualMs(20);
    int committed = 0;
    const auto line = TurnSolver::FullSearchLineHybrid(state, 5, 8, false, nullptr,
                                                      &budget, &committed, 6, 20);
    gamework::End();
    REQUIRE(line.win_turn <= 7);
    const int searched_through = state.turn_number + committed - 1;
    // The composite search may replace the shallow FIT forecast with a
    // fully searched win. Replaying that line checks its claim directly.
    if (line.win_turn <= searched_through)
    {
        REQUIRE(line.phases.size() == static_cast<std::size_t>(committed));
        GameState replay = state;
        for (std::size_t i = 0; i < line.phases.size(); ++i)
        {
            if (i > 0) { REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(replay)); }
            REQUIRE(line.phases[i].is_pre_combat);
            TurnSolver::ApplyPlan(replay, line.phases[i].plan, true);
            if (!OpponentHasLost(replay)) { RolloutSimulateCombat(replay); }
        }
        if (!OpponentHasLost(replay))
        { REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(replay)); }
        CHECK(OpponentHasLost(replay));
        CHECK(replay.turn_number == line.win_turn);
    }
    else
    {
        // A correctly unverified FIT estimate can be superseded by the
        // existing deferred second pass. Its returned horizon must match.
        if (line.win_turn == 6)
        {
            CHECK(line.phases.size() == 1);
            CHECK(committed == 1);
        }
        else
        {
            CHECK(line.phases.size() == 2);
            CHECK(committed == 2);
        }
    }
}

TEST_CASE("search proofs: native Maze1060884 retains its turn-six win at depth eight")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct Restore
    {
        heurarm::Arm h = heurarm::t_arm;
        valuearm::Arm v = valuearm::t_arm;
        ~Restore() { heurarm::t_arm = h; valuearm::t_arm = v; }
    } restore;
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Maze's End/Maze's End.cod"));
    const auto path = ResolveHeuristicDefaultsPath("decks/Maze's End/Maze's End.profile.json");
    MulliganProfile profile = LoadDeckProfile(path);
    AttachExhaustiveSidecar(profile, path);
    AttachEvalSidecar(profile, path);
    AttachValueSidecar(profile, path);
    for (auto flag : { heurarm::MANA_SOLVER_PLAY, heurarm::MANA_SOLVER_AUGMENT,
                       heurarm::MANA_PLAN_CERT, heurarm::MANA_IDEAL_ORDER,
                       heurarm::MANA_NATIVE_TAIL, heurarm::EDF_HOLD_EARLY_UNTAPPERS,
                       heurarm::AA_HOLD_EARLY_LIFE }) { heurarm::t_arm[flag] = 0; }
    valuearm::t_arm.fs_horizon_exit = -1;   // reproduce the original, unmodified job's context
    GameState state = GoldFishRunner::SetupGame(deck, 1060884, 1060884);
    GoldFishRunner::PopulateOpponentSpawns(state, 1060884);
    GoldFishRunner::AssignCardNumbers(state, GoldFishRunner::BuildCardNumbering(deck));
    AIEngine ai(profile, 8, 0);
    ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
    GameEngine engine(ai);
    gamework::Begin(0);
    const int win = engine.RunGame(state, 8);
    gamework::End();
    REQUIRE(win > 0);
    CHECK(win <= 6);
}

TEST_CASE("search isolation: repeated native Maze1060884 games do not inherit aspiration")
{
    EnsureCards();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Maze's End/Maze's End.cod"));
    const auto path = ResolveHeuristicDefaultsPath("decks/Maze's End/Maze's End.profile.json");
    MulliganProfile profile = LoadDeckProfile(path);
    AttachExhaustiveSidecar(profile, path);
    AttachEvalSidecar(profile, path);
    AttachValueSidecar(profile, path);
    int wins[2] = {};
    long long units[2] = {};
    // A fresh worker makes the first result independent of the unit runner's history.
    // The second identical game on that worker must start with the same search state.
    std::thread worker([&]
    {
        HumanPlaySuppress autonomous;
        heurarm::t_arm[heurarm::MANA_SOLVER_PLAY] = 0;
        for (auto flag : { heurarm::MANA_SOLVER_AUGMENT, heurarm::MANA_PLAN_CERT,
                           heurarm::MANA_IDEAL_ORDER, heurarm::MANA_NATIVE_TAIL,
                           heurarm::AUGMENT_NONBINDING_BOUND, heurarm::AUGMENT_NO_PLAN_PRICE,
                           heurarm::AUGMENT_LAZY_CAND_RESET }) { heurarm::t_arm[flag] = 1; }
        heurarm::t_arm[heurarm::AA_HOLD_EARLY_LIFE] = 0;
        heurarm::t_arm[heurarm::EDF_HOLD_EARLY_UNTAPPERS] = 0;
        for (int i = 0; i < 2; ++i)
        {
            GameState state = GoldFishRunner::SetupGame(deck, 1060884, 1060884);
            GoldFishRunner::PopulateOpponentSpawns(state, 1060884);
            GoldFishRunner::AssignCardNumbers(state, GoldFishRunner::BuildCardNumbering(deck));
            AIEngine ai(profile, 5, 20);
            ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
            GameEngine engine(ai);
            gamework::Begin(0);
            wins[i] = engine.RunGame(state, 8);
            units[i] = gamework::Used();
            gamework::End();
        }
    });
    worker.join();
    REQUIRE(wins[0] > 0);
    REQUIRE(wins[0] <= 6);
    CHECK(wins[1] == wins[0]);
    CHECK(units[1] == units[0]);
}

TEST_CASE("resource solver: a verified cantrip continuation preserves filter fuel")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    const CycloneProvider provider;
    GameState state = Board({ "Steam Vents", "Steam Vents", "Cascade Bluffs",
                              "Unpredictable Cyclone", "Curator of Mysteries" },
                            { "Visions of Beyond", "Curator of Mysteries", "Emrakul, the Aeons Torn",
                              "Emrakul, the Aeons Torn", "Emrakul, the Aeons Torn",
                              "Emrakul, the Aeons Torn" });
    state.m_provider = &provider;
    state.turn_number = 6;
    state.game_seed = 160910;
    state.phase = Phase::PreCombatMain;
    state.on_the_play = true;
    state.players[0].life = 20;
    state.players[1].life = 16; // one earlier hit by the existing Curator
    state.players[0].lands_played_this_turn = 1;
    state.deck_has_land_aura = false;
    state.deck_has_cycle_draw_replacement = true;
    state.deck_has_discard_scry_watcher = true;
    state.deck_has_extra_turn = true;
    state.battlefield[0].tapped = true;
    state.battlefield[1].tapped = true;
    state.floating_mana.blue = 2;
    int number = 300;
    for (const char* name : { "Brainstorm", "Curator of Mysteries" })
    {
        Card card = CardDatabase::Instance().Lookup(name)->card;
        card.m_number = number++;
        state.players[0].library.push_back(card);
    }
    for (int i = 0; i < 24; ++i)
    {
        Card card = CardDatabase::Instance().Lookup("Island")->card;
        card.m_number = number++;
        state.players[0].library.push_back(card);
        card.m_number = number++;
        state.players[1].library.push_back(card);
    }
    // All four Eldrazi are in hand: cycling without first putting one back
    // cannot hit an Eldrazi. Visions of Beyond draws Brainstorm without a reorder choice.
    for (auto flag : { heurarm::MANA_SOLVER_PLAY, heurarm::MANA_SOLVER_AUGMENT,
                       heurarm::MANA_PLAN_CERT, heurarm::MANA_IDEAL_ORDER,
                       heurarm::MANA_NATIVE_TAIL }) { heurarm::t_arm[flag] = 0; }
    GameState funded = state;
    manaoracle::PayOption option;
    TurnSolver::PreTap tap;
    tap.name = "Cascade Bluffs";
    tap.num = 3;
    tap.feed_color = static_cast<int>(Color::Blue);
    tap.combo = { static_cast<int>(Color::Blue), static_cast<int>(Color::Blue) };
    option.taps.push_back(tap);
    REQUIRE(manaoracle::PerformPayTaps(funded, option));
    REQUIRE(funded.battlefield[2].tapped);
    REQUIRE(funded.floating_mana.blue == 3);
    TurnSolver::ClearPerGameCaches();
    SearchBudget funded_budget(0);
    const auto funded_line = TurnSolver::FullSearchLine(funded, 8, 8, false, nullptr, &funded_budget);
    REQUIRE(funded_line.win_turn == 6);
    for (int augment : { 0, 1 })
    {
        for (auto flag : { heurarm::MANA_SOLVER_AUGMENT, heurarm::MANA_PLAN_CERT,
                           heurarm::MANA_IDEAL_ORDER, heurarm::MANA_NATIVE_TAIL })
        { heurarm::t_arm[flag] = static_cast<std::int8_t>(augment); }
        TurnSolver::ClearPerGameCaches();
        SearchBudget unlimited(0);
        const auto line = TurnSolver::FullSearchLine(state, 8, 8, false, nullptr, &unlimited);
        if (!augment)
        {
            // The published original missed T6. Allow a future native improvement.
            CHECK(line.win_turn >= 6);
            CHECK(line.win_turn <= 7);
            continue;
        }
        REQUIRE(line.win_turn == 6);
        if (augment)
        {
            REQUIRE_FALSE(line.phases.empty());
            GameState live = state;
            AIEngine engine(MulliganProfile::DefaultProfile(), 8, 0);
            MtgTestSeam::CommitPhasePlan(engine, line.phases.front().plan, true);
            engine.TakeTurn(live, true, [](GameState& st)
            {
                while (!st.stack.empty())
                {
                    const StackEntry entry = st.stack.back(); st.stack.pop_back();
                    const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
                    if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
                }
            });
            CHECK(std::any_of(live.battlefield.begin(), live.battlefield.end(), [](const Permanent& p)
            { return p.card.m_name == "Emrakul, the Aeons Torn"; }));
            CHECK(live.pending_extra_turns > 0);
        }
    }
}

TEST_CASE("mana replay: explicit Aura payments can tap the host")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    for (auto flag : { heurarm::MANA_SOLVER_PLAY, heurarm::MANA_SOLVER_AUGMENT,
                       heurarm::MANA_PLAN_CERT, heurarm::MANA_IDEAL_ORDER,
                       heurarm::MANA_NATIVE_TAIL, heurarm::REAL_PAY_SCRIPT })
    { heurarm::t_arm[flag] = 0; }
    // The real EDF1060992 witness taps its twice-enchanted host before Wild
    // Growth so Cloud can return it. Isolate that payment from the future draw.
    for (int mode : {0, 1, 2}) // ordinary, scripted engine step, explicit taps
    {
        CAPTURE(mode);
        GameState state = Board({ "Kitchen", "Aether Hub", "Overgrowth", "Overgrowth" },
                                { "Wild Growth" });
        state.players[0].life = state.players[1].life = 20;
        state.floating_mana.blue = 1;
        state.battlefield[2].aura_attached_to = 2;
        state.battlefield[3].aura_attached_to = 2;
        TurnSolver::Plan plan;
        plan.land_decided = true;
        Action growth = Cast(state, "Wild Growth"); growth.enchant_target = 2;
        plan.actions = {growth};
        manaoracle::PayOption payment;
        payment.what = "{G}";
        payment.engine = mode == 1;
        if (mode == 2)
        {
            TurnSolver::PreTap tap;
            tap.name = "Aether Hub"; tap.num = 2;
            tap.color = static_cast<int>(Color::Colorless);
            payment.taps.push_back(tap);
            payment.stash.blue = 1; payment.stash.green = 3; payment.stash.colorless = 1;
        }
        std::optional<manaoracle::RealPayScope> payer;
        if (mode != 0) { payer.emplace(state, std::vector<manaoracle::PayOption>{payment}); }
        AIEngine engine(MulliganProfile::DefaultProfile(), 5, 20);
        MtgTestSeam::CommitPhasePlan(engine, plan, true);
        engine.TakeTurn(state, true, [](GameState& st)
        {
            while (!st.stack.empty())
            {
                const StackEntry entry = st.stack.back(); st.stack.pop_back();
                const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
                if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
            }
        });
        REQUIRE(state.players[0].hand.empty());
        CHECK(state.battlefield[0].tapped == (mode != 2));
        CHECK(state.battlefield[1].tapped == (mode == 2));
        CHECK(state.floating_mana.blue == 1);
        CHECK(state.floating_mana.green == (mode == 2 ? 3 : 0));
        CHECK(state.floating_mana.colorless == (mode == 2 ? 1 : 0));
        if (payer)
        {
            CHECK_FALSE(payer->h.abandoned);
            CHECK(payer->h.next == 1); // host hold and its retry are one engine step
        }
    }
}

TEST_CASE("resource solver: a recorded child keeps its repaired main payment")
{
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod"));
    const auto path = ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json");
    MulliganProfile profile = LoadDeckProfile(path);
    AttachExhaustiveSidecar(profile, path);
    AttachEvalSidecar(profile, path);
    AttachValueSidecar(profile, path);
    for (auto flag : { heurarm::MANA_SOLVER_PLAY, heurarm::EDF_HOLD_EARLY_UNTAPPERS,
                       heurarm::AA_HOLD_EARLY_LIFE }) { heurarm::t_arm[flag] = 0; }
    for (auto flag : { heurarm::MANA_SOLVER_AUGMENT, heurarm::MANA_PLAN_CERT,
                       heurarm::MANA_IDEAL_ORDER, heurarm::MANA_NATIVE_TAIL,
                       heurarm::AUGMENT_NONBINDING_BOUND, heurarm::AUGMENT_NO_PLAN_PRICE,
                       heurarm::AUGMENT_LAZY_CAND_RESET }) { heurarm::t_arm[flag] = 1; }
    GameState state = GoldFishRunner::SetupGame(deck, 1060992, 1060992);
    GoldFishRunner::PopulateOpponentSpawns(state, 1060992);
    GoldFishRunner::AssignCardNumbers(state, GoldFishRunner::BuildCardNumbering(deck));
    AIEngine ai(profile, 5, 20);
    ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
    GameEngine engine(ai);
    engine.SetStopAfterTurn(4);
    gamework::Begin(0);
    REQUIRE(engine.RunGame(state, 8) == -1);
    REQUIRE(state.turn_number == 4);
    state.AdvanceTurnCounter();
    MtgTestSeam::GeUntapStep(engine, state);
    MtgTestSeam::GeUpkeepStep(engine, state);
    MtgTestSeam::GeDrawStep(engine, state);
    MtgTestSeam::GeBeginMainPhase(engine, state);
    REQUIRE(state.turn_number == 5);
    REQUIRE(state.players[0].energy_counters == 0);
    std::vector<int> hand;
    for (const Card& c : state.players[0].hand) { hand.push_back(c.m_number); }
    REQUIRE(hand == std::vector<int>{200002, 41, 54, 8});
    TurnSolver::ClearPerGameCaches();
    SearchBudget unlimited(0);
    const auto line = TurnSolver::FullSearchLine(state, 8, 8, false, nullptr, &unlimited);
    REQUIRE(line.win_turn == 5);
    REQUIRE_FALSE(line.phases.empty());
    const auto& plan = line.phases.front().plan;
    REQUIRE(plan.mana_solver_added);
    TurnSolver::Plan prefix = plan;
    prefix.bp_choice = TurnSolver::kBpEmptyChoice;
    prefix.bp_pre.clear(); prefix.bp_all = false;
    prefix.breakpoint_actions.clear();
    for (Action& a : prefix.actions) { a.breakpoint_casts.clear(); }
    std::vector<manaoracle::PayOption> script;
    REQUIRE(manasolve::play::AddedPlanPaymentScript(state, prefix, true, script));
    REQUIRE(script.size() == 7);
    const auto prefix_script = script;
    REQUIRE(manasolve::CompletePrefixScript(state, plan, true, script));
    CHECK(script.size() == 332);
    CHECK(std::all_of(script.begin() + 7, script.end(), [](const auto& p) { return p.engine; }));
    // Replaying a different recorded child cannot certify this prefix for it.
    TurnSolver::Plan changed = plan;
    REQUIRE_FALSE(changed.breakpoint_actions.empty());
    ++changed.breakpoint_actions.front().chosen_x;
    auto rejected = prefix_script;
    CHECK_FALSE(manasolve::CompletePrefixScript(state, changed, true, rejected));
    CHECK(rejected.size() == prefix_script.size());
    changed = plan;
    auto hold = changed.breakpoint_actions.front().rec_line_hold
        ? std::make_shared<LineHoldStamp>(*changed.breakpoint_actions.front().rec_line_hold)
        : std::make_shared<LineHoldStamp>();
    ++hold->unpaid.generic;
    changed.breakpoint_actions.front().rec_line_hold = hold;
    rejected = prefix_script;
    CHECK_FALSE(manasolve::CompletePrefixScript(state, changed, true, rejected));
    changed = plan;
    const auto& original_traits = changed.breakpoint_actions.front().rec_payment_traits;
    auto traits = original_traits && *original_traits
        ? std::make_shared<PlanTraits>(**original_traits) : std::make_shared<PlanTraits>();
    ++traits->mana_casts;
    changed.breakpoint_actions.front().rec_payment_traits = traits;
    rejected = prefix_script;
    CHECK_FALSE(manasolve::CompletePrefixScript(state, changed, true, rejected));
    rejected = prefix_script;
    REQUIRE_FALSE(rejected.front().taps.empty());
    rejected.front().taps.front().num = 999999;
    CHECK_FALSE(manasolve::CompletePrefixScript(state, plan, true, rejected));
    CHECK(rejected.size() == prefix_script.size());
    std::vector<manaoracle::PayOption> installed;
    REQUIRE(manasolve::play::AddedPlanPaymentScript(state, plan, true, installed));
    CHECK(installed.size() == script.size());
    AIEngine executor(profile, 8, 0);
    MtgTestSeam::CommitPhasePlan(executor, plan, true);
    GameState live = state;
    executor.TakeTurn(live, true, [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry entry = st.stack.back(); st.stack.pop_back();
            const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
            if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
        }
    });
    REQUIRE(OpponentHasLost(live));
    gamework::End();
}

TEST_CASE("resource solver: a selected child's recorded plan keeps the certificate the search paid it with")
{
    // fd1048, EldraziDisplacerFlicker 1517114 T4. The search certifies a node's plan BEFORE its apply records the
    // continuation (bp_choice 0, no records) and scores a T4 kill: Overgrowth and Trace of Abundance on Kitchen,
    // Kitchen tapped for {U} so Cloud of Faeries untaps it, then Emiel. The committed phase carries the recorded
    // Brushland drop, which PlanCertificateScript refuses for a selected child, and the empty-child prefix bills
    // Emiel's {3} blink past its script. The executor used to fall back to the old payer, tap Kitchen for {G},
    // strand Cloud of Faeries and win on T5. It must install the search's own certificate and win this turn.
    EnsureCards();
    HumanPlaySuppress autonomous;
    struct RestoreArm { heurarm::Arm old; ~RestoreArm() { heurarm::t_arm = old; } } restore{ heurarm::t_arm };
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod"));
    const auto path = ResolveHeuristicDefaultsPath(
        "decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json");
    MulliganProfile profile = LoadDeckProfile(path);
    AttachExhaustiveSidecar(profile, path);
    AttachEvalSidecar(profile, path);
    AttachValueSidecar(profile, path);
    for (auto flag : { heurarm::MANA_SOLVER_PLAY, heurarm::EDF_HOLD_EARLY_UNTAPPERS,
                       heurarm::AA_HOLD_EARLY_LIFE }) { heurarm::t_arm[flag] = 0; }
    for (auto flag : { heurarm::MANA_SOLVER_AUGMENT, heurarm::MANA_PLAN_CERT,
                       heurarm::MANA_IDEAL_ORDER, heurarm::MANA_NATIVE_TAIL,
                       heurarm::AUGMENT_NONBINDING_BOUND, heurarm::AUGMENT_NO_PLAN_PRICE,
                       heurarm::AUGMENT_LAZY_CAND_RESET }) { heurarm::t_arm[flag] = 1; }
    GameState state = GoldFishRunner::SetupGame(deck, 1517114, 1517114);
    GoldFishRunner::PopulateOpponentSpawns(state, 1517114);
    GoldFishRunner::AssignCardNumbers(state, GoldFishRunner::BuildCardNumbering(deck));
    AIEngine ai(profile, 8, 0);
    ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
    GameEngine engine(ai);
    engine.SetStopAfterTurn(3);
    gamework::Begin(0);
    REQUIRE(engine.RunGame(state, 8) == -1);
    REQUIRE(state.turn_number == 3);
    state.AdvanceTurnCounter();
    MtgTestSeam::GeUntapStep(engine, state);
    MtgTestSeam::GeUpkeepStep(engine, state);
    MtgTestSeam::GeDrawStep(engine, state);
    MtgTestSeam::GeBeginMainPhase(engine, state);
    REQUIRE(state.turn_number == 4);
    std::vector<int> hand;
    for (const Card& c : state.players[0].hand) { hand.push_back(c.m_number); }
    REQUIRE(hand == std::vector<int>{11, 23, 39, 47});   // Cloud of Faeries, Emiel, Overgrowth, Trace of Abundance
    TurnSolver::ClearPerGameCaches();
    SearchBudget unlimited(0);
    const auto line = TurnSolver::FullSearchLine(state, 8, 8, false, nullptr, &unlimited);
    REQUIRE(line.win_turn == 4);
    REQUIRE_FALSE(line.phases.empty());
    const TurnSolver::Plan& plan = line.phases.front().plan;
    REQUIRE(plan.mana_solver_added);
    REQUIRE(plan.bp_choice == 0);
    REQUIRE(plan.breakpoint_actions.size() == 1);
    REQUIRE(plan.breakpoint_actions[0].kind == Action::Kind::PlayLand);
    TurnSolver::Plan payment = plan;
    (void)manasolve::RealiseAddedManaOrder(state, payment, true);
    // The pair the search certified: same child, no records.
    TurnSolver::Plan searched = payment;
    searched.breakpoint_actions.clear();
    std::vector<manaoracle::PayOption> searched_script;
    REQUIRE(manasolve::play::PlanCertificateScript(state, searched, true, searched_script));
    // The recorded plan installs exactly that certificate.
    std::vector<manaoracle::PayOption> installed;
    REQUIRE(manasolve::play::AddedPlanPaymentScript(state, payment, true, installed));
    CHECK(installed.size() == searched_script.size());
    // A different recorded child cannot borrow it.
    TurnSolver::Plan changed = payment;
    changed.breakpoint_actions[0].card_name = "Forest";
    std::vector<manaoracle::PayOption> rejected;
    CHECK_FALSE(manasolve::play::AddedPlanPaymentScript(state, changed, true, rejected));
    AIEngine executor(profile, 8, 0);
    MtgTestSeam::CommitPhasePlan(executor, plan, true);
    GameState live = state;
    executor.TakeTurn(live, true, [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry entry = st.stack.back(); st.stack.pop_back();
            const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
            if (def != nullptr) { EffectHandler::Resolve(st, entry, *def); }
        }
    });
    CHECK(std::none_of(live.players[0].hand.begin(), live.players[0].hand.end(),
                       [](const Card& c) { return c.m_number == 11 || c.m_number == 23; }));
    REQUIRE(OpponentHasLost(live));
    gamework::End();
}
