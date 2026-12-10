// THE MANA-SOLVER SPIKE'S CERTIFICATE CHECKER (src/ai/manasolve/Certificate.h; docs/design/unified-mana-payment-solver.md
// §9.1 H4) and the null prototype (H6, "engine").
//
// Board: test/scenarios/aa_arbor_sprawl_retap_stroke.json -- Forest A enchanted with a BLUE Utopia Sprawl, Forest B
// tapped, Arbor Elf, Stroke of Genius in hand, the opponent's library one card. Arbor's re-tap of Forest A fires the
// Sprawl again: {G}{U} + {G}{U} = 4 mana = Stroke at the opponent for X = 1. The ORACLE's payment of that cast (a
// PayOption from manaoracle::MinimalPayments on the board the payment is asked on) must replay through the checker;
// the same taps as a per-step certificate must too; and a certificate that does not pay is caught -- without the oracle.
#include <doctest/doctest.h>

#include "ai/ManaOracle.h"
#include "ai/TurnSolver.h"
#include "ai/manasolve/Certificate.h"
#include "ai/manasolve/LineQuery.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void EnsureCertCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

int g_cert_num = 9100;

int PutCert(GameState& s, const std::string& name, bool tapped = false)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card             = d->card;
    p.card.m_number    = g_cert_num++;
    p.controller_index = 0;
    p.owner_index      = 0;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

Card CardOf(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = g_cert_num++;
    return c;
}

GameState ArborSprawlBoard()
{
    EnsureCertCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 2;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.deck_has_land_aura  = true;
    const int forest = PutCert(s, "Forest");
    const int sprawl = PutCert(s, "Utopia Sprawl");
    for (Permanent& p : s.battlefield)
    {
        if (p.card.m_number != sprawl) { continue; }
        p.aura_attached_to = forest;
        p.chosen_color     = static_cast<int8_t>(Color::Blue);
    }
    PutCert(s, "Forest", /*tapped=*/true);
    PutCert(s, "Arbor Elf");
    s.players[0].hand.push_back(CardOf("Stroke of Genius"));
    for (int k = 0; k < 30; ++k) { s.players[0].library.push_back(CardOf("Forest")); }
    s.players[1].library.push_back(CardOf("Forest"));
    return s;
}

// The Stroke of Genius plan with the largest X (the opponent's variant preferred: X = 1 decks a 1-card library).
bool StrokePlan(const GameState& s, TurnSolver::Plan& out)
{
    bool found = false;
    int best = -1;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Stroke of Genius") { continue; }
        const int key = p.actions[0].chosen_x * 2 + (p.actions[0].draw_target != 0 ? 1 : 0);
        if (key > best) { best = key; out = p; found = true; }
    }
    return found;
}

// The board and bill of the plan's first payment: an apply with an EMPTY script stops at its frontier.
bool FirstFrontier(const GameState& s, const TurnSolver::Plan& plan, GameState& at, ManaCost& bill, bool& for_creature)
{
    GameState out = s;
    manaoracle::Hook h;
    h.target  = &out;
    h.f_state = &at;
    manaoracle::Hook* const saved = manaoracle::t_hook;
    manaoracle::t_hook = &h;
    TurnSolver::ApplyPlan(out, plan, /*is_pre_combat=*/true);
    manaoracle::t_hook = saved;
    bill         = h.f_cost;
    for_creature = h.f_for_creature;
    return h.frontier && h.f_tapahead == 0;
}
}  // namespace

TEST_CASE("certificate checker: an oracle PayOption script replays (Arbor re-tap + blue Sprawl pays Stroke X=1)")
{
    const GameState s = ArborSprawlBoard();
    TurnSolver::Plan plan;
    REQUIRE(StrokePlan(s, plan));
    CHECK(plan.actions[0].chosen_x >= 1);
    const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, plan, /*pre_combat=*/true);
    REQUIRE(q.steps.size() == 1);

    // The engine's own payments (the null prototype's empty certificate): the search pays this line.
    const manasolve::CertCheck eng = manasolve::CheckCertificate(q, manasolve::Certificate{});
    CHECK(eng.engine_payments);
    CHECK_MESSAGE(eng.ok(), manasolve::CertResultName(eng.result), " ", eng.why);

    // The oracle's form: every minimal payment of the frontier bill; at least one replays, and every one that
    // replays realises the whole line.
    GameState at;
    ManaCost bill;
    bool for_creature = false;
    REQUIRE(FirstFrontier(s, plan, at, bill, for_creature));
    CHECK(bill.ManaValue() == 3 + plan.actions[0].chosen_x - 1 + 1);   // {X}{2}{U}: 3 + X
    const std::vector<manaoracle::PayOption> opts = manaoracle::MinimalPayments(at, bill, for_creature, nullptr);
    REQUIRE_FALSE(opts.empty());
    const manaoracle::PayOption* good = nullptr;
    for (const manaoracle::PayOption& o : opts)
    {
        manasolve::Certificate c;
        c.script = { o };
        const manasolve::CertCheck r = manasolve::CheckCertificate(q, c);
        CHECK_FALSE(r.derived);
        if (r.ok() && good == nullptr) { good = &o; }
    }
    REQUIRE(good != nullptr);
    bool arbor = false;
    for (const TurnSolver::PreTap& t : good->taps) { arbor |= t.name == "Arbor Elf"; }
    CHECK(arbor);   // 4 mana needs the re-tap

    // The same payment as a MODEL's per-step certificate (one cast = one payment): derived, replayed, passes.
    {
        manasolve::Certificate c;
        c.order = { 0 };
        manasolve::StepPayment sp;
        for (std::size_t i = 0; i < good->taps.size(); ++i)
        {
            manasolve::Tap t;
            t.tap            = good->taps[i];
            t.creature_route = i < good->creature_route.size() && good->creature_route[i] != 0;
            sp.taps.push_back(t);
        }
        sp.stash       = good->stash;
        sp.stash_haste = good->stash_haste;
        c.per_step     = { sp };
        const manasolve::CertCheck r = manasolve::CheckCertificate(q, c);
        CHECK(r.derived);
        CHECK_MESSAGE(r.ok(), manasolve::CertResultName(r.result), " ", r.why);
        // ...declared as two payments: the replay never asks for the second -- a SHAPE failure, not a false payable.
        c.per_step[0].payments = 2;
        const manasolve::CertCheck two = manasolve::CheckCertificate(q, c);
        CHECK(two.result == manasolve::CertCheck::ScriptLong);
        CHECK(two.ShapeOnly());
    }

    // A FALSE PAYABLE is caught without the oracle: the bill from the floating pool alone (no taps) cannot pay.
    {
        manasolve::Certificate c;
        c.script = { manaoracle::PayOption{} };
        const manasolve::CertCheck r = manasolve::CheckCertificate(q, c);
        CHECK(r.result == manasolve::CertCheck::PayFailed);
        CHECK(r.fail_entry == 0);
        CHECK_FALSE(r.ShapeOnly());
    }
    // ...and a tap of a source that is already tapped is refused.
    {
        manaoracle::PayOption o = *good;
        for (const Permanent& p : s.battlefield)
        {
            if (p.tapped && p.card.m_name.str() == "Forest") { o.taps[0].name = "Forest"; o.taps[0].num = p.card.m_number; }
        }
        manasolve::Certificate c;
        c.script = { o };
        const manasolve::CertCheck r = manasolve::CheckCertificate(q, c);
        CHECK_FALSE(r.ok());
    }
    // A script with no entry at all reaches the payment past its end: ScriptShort.
    {
        const manasolve::CertCheck r = manasolve::CheckScript(s, plan, true, {}, /*engine_payments=*/false);
        CHECK(r.result == manasolve::CertCheck::ScriptShort);
    }
}

TEST_CASE("null prototype (engine): registered; pays what the engine's apply pays; the empty line is payable")
{
    const GameState s = ArborSprawlBoard();
    std::unique_ptr<manasolve::IPaySolver> e = manasolve::MakeSolver("engine");
    REQUIRE(e != nullptr);
    CHECK(std::string(e->Name()) == "engine");
    TurnSolver::Plan plan;
    REQUIRE(StrokePlan(s, plan));
    const manasolve::LineQuery q = manasolve::LineQueryFromPlan(s, plan, true);
    const manasolve::Verdict v = manasolve::SolveChecked(*e, q);
    CHECK(v.kind == manasolve::Verdict::Payable);
    CHECK(v.cert.Empty());   // "the engine's own payments"
    manasolve::LineQuery empty;
    empty.board = &s;
    CHECK(manasolve::SolveChecked(*e, empty).kind == manasolve::Verdict::Payable);
    // At a site shadow it returns the site's own answer.
    manasolve::LineQuery site = q;
    site.engine_site = [](std::vector<int>* o) { if (o != nullptr) { *o = { 0 }; } return false; };
    CHECK(manasolve::SolveChecked(*e, site).kind == manasolve::Verdict::Unpayable);
}
