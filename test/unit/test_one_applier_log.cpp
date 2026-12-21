// ONE-APPLIER STEP 1: the in-apply logger (g_apply_logger, GameLogger.h).
//
// The executor (AIEngine::TakeTurn + GameEngine::ResolveStack) and the search's applier (TurnSolver::ApplyPlan)
// must emit the SAME game-log event stream for the same plan when the applier's logger is bound, so that step 2
// (the executor applies through ApplyPlan) keeps every play digest. Golden test: for every enumerated plan of a few
// representative boards whose two applies end in the same state, the two tapped streams and digests are equal.
// Also: the hook is null by default and inside a search scope (RevealLogPause), so no existing apply logs.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsOal()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardOal(const std::string& name, int number)
{
    EnsureCardsOal();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

GameState BoardOal(const std::vector<std::string>& lands, const std::vector<std::string>& hand,
                   const std::vector<std::string>& library, int turn)
{
    EnsureCardsOal();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.game_seed           = 7321;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    int n = 1;
    for (const std::string& l : lands)
    {
        Permanent p;
        p.card = CardOal(l, n++);
        p.controller_index = 0;
        p.owner_index      = 0;
        s.battlefield.push_back(p);
    }
    int h = 20;
    for (const std::string& c : hand) { s.players[0].hand.push_back(CardOal(c, h++)); }
    int k = 100;
    for (const std::string& c : library) { s.players[0].library.push_back(CardOal(c, k++)); }
    return s;
}

struct Run
{
    GameState end;
    std::vector<std::string> events;
    uint64_t digest = 0;
};

// The executor: TakeTurn on a committed plan, every stack resolution through GameEngine::ResolveStack with the
// game's logger, and g_reveal_logger bound as GameEngine::PlayOut binds it.
Run RunExecutor(const GameState& s, const TurnSolver::Plan& plan)
{
    Run r;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    GameLogger log(true);
    log.StartPhase(s.turn_number, "MAIN_1");
    log.SetTap(&r.events);
    eng.SetLogger(&log);
    GameLogger* const saved = g_reveal_logger;
    g_reveal_logger = &log;
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    r.end = s;
    auto resolver = [&](GameState& st) { GameEngine g(eng); g.SetLogger(&log); MtgTestSeam::GeResolveStack(g, st); };
    eng.TakeTurn(r.end, true, resolver);
    resolver(r.end);
    g_reveal_logger = saved;
    log.SetTap(nullptr);
    r.digest = log.Digest();
    return r;
}

// The search's applier with the step-1 hook bound (and g_reveal_logger, as on the real state).
Run RunApplier(const GameState& s, const TurnSolver::Plan& plan)
{
    Run r;
    GameLogger log(true);
    log.StartPhase(s.turn_number, "MAIN_1");
    log.SetTap(&r.events);
    GameLogger* const saved = g_reveal_logger;
    g_reveal_logger = &log;
    r.end = s;
    {
        ApplyLogScope bind(&log);
        TurnSolver::ApplyPlan(r.end, plan, true);
    }
    g_reveal_logger = saved;
    log.SetTap(nullptr);
    r.digest = log.Digest();
    return r;
}

std::string Zones(const GameState& s)
{
    std::string o;
    auto nums = [&](const std::vector<Card>& v)
    {
        std::vector<int> x;
        for (const Card& c : v) { x.push_back(c.m_number); }
        std::sort(x.begin(), x.end());
        for (int i : x) { o += std::to_string(i) + ","; }
        o += "|";
    };
    nums(s.players[0].hand);
    nums(s.players[0].graveyard);
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { o += std::to_string(s.players[0].library[i].m_number) + ","; }
    o += "|";
    std::vector<std::string> bf;
    for (const Permanent& p : s.battlefield) { bf.push_back(std::to_string(p.card.m_number) + (p.tapped ? "t" : "u")); }
    std::sort(bf.begin(), bf.end());
    for (const std::string& b : bf) { o += b + ","; }
    o += "|" + std::to_string(s.players[0].life) + "/" + std::to_string(s.players[1].life);
    return o;
}

std::string PlanText(const TurnSolver::Plan& p)
{
    std::string o = "land=" + p.land_to_play + " acts=";
    for (const Action& a : p.actions) { o += std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str() + " "; }
    return o;
}

std::string Joined(const std::vector<std::string>& v)
{
    std::string o;
    for (const std::string& e : v) { o += "\n    " + e; }
    return o;
}

struct Tally { int equal_state = 0, with_events = 0, with_land = 0, with_cast = 0, with_draw = 0, with_reveal = 0; };

// Every enumerated first-main plan of `s`: where both appliers reach the same zones, the streams must match.
Tally CheckBoard(const GameState& s)
{
    Tally t;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    REQUIRE(!plans.empty());
    for (const TurnSolver::Plan& p : plans)
    {
        const Run e = RunExecutor(s, p);
        const Run a = RunApplier(s, p);
        if (Zones(e.end) != Zones(a.end)) { continue; }   // a play difference is the census's business, not this test's
        ++t.equal_state;
        INFO("plan: " << PlanText(p) << "\n  executor:" << Joined(e.events) << "\n  applier:" << Joined(a.events));
        CHECK(e.events == a.events);
        CHECK(e.digest == a.digest);
        if (!e.events.empty()) { ++t.with_events; }
        for (const std::string& ev : e.events)
        {
            t.with_land   += ev.rfind("L ", 0) == 0;
            t.with_cast   += ev.rfind("C ", 0) == 0;
            t.with_draw   += ev.rfind("D ", 0) == 0;
            t.with_reveal += ev.rfind("R ", 0) == 0;
        }
    }
    return t;
}

}   // namespace

TEST_CASE("one-applier log: the in-apply logger is null by default and inside a search scope")
{
    CHECK(g_apply_logger == nullptr);
    GameLogger log(true);
    {
        ApplyLogScope bind(&log);
        CHECK(g_apply_logger == &log);
        {
            RevealLogPause quiet;
            CHECK(g_apply_logger == nullptr);   // every search / rollout scope nulls it
        }
        CHECK(g_apply_logger == &log);
    }
    CHECK(g_apply_logger == nullptr);
}

TEST_CASE("one-applier log: an unbound apply logs nothing new (play and digest unchanged)")
{
    const GameState s = BoardOal({ "Mountain", "Mountain" }, { "Mountain", "Lightning Bolt", "Goblin Guide" },
                                 { "Mountain", "Mountain", "Mountain" }, 3);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    REQUIRE(!plans.empty());
    for (const TurnSolver::Plan& p : plans)
    {
        GameLogger log(true);
        log.StartPhase(s.turn_number, "MAIN_1");
        std::vector<std::string> ev;
        log.SetTap(&ev);
        GameLogger* const saved = g_reveal_logger;
        g_reveal_logger = &log;
        GameState c = s;
        TurnSolver::ApplyPlan(c, p, true);   // no ApplyLogScope: the applier's own lines stay silent
        g_reveal_logger = saved;
        for (const std::string& e : ev) { CHECK_MESSAGE(e.rfind("C ", 0) != 0, e); CHECK_MESSAGE(e.rfind("L ", 0) != 0, e); }
    }
}

TEST_CASE("one-applier log: burn -- land drop, a burn spell at the face, a creature (golden)")
{
    const GameState s = BoardOal({ "Mountain", "Mountain" },
                                 { "Mountain", "Lightning Bolt", "Lava Spike", "Goblin Guide", "Monastery Swiftspear" },
                                 { "Mountain", "Mountain", "Mountain", "Mountain" }, 3);
    const Tally t = CheckBoard(s);
    CHECK(t.equal_state > 0);
    CHECK(t.with_land > 0);
    CHECK(t.with_cast > 0);
}

TEST_CASE("one-applier log: cantrips -- Preordain (scry + draw), Brainstorm (draw 3 + put back), Ponder (golden)")
{
    const GameState s = BoardOal({ "Island", "Island" }, { "Island", "Preordain", "Brainstorm", "Ponder" },
                                 { "Island", "Island", "Preordain", "Island", "Island", "Island", "Island", "Island" }, 3);
    const Tally t = CheckBoard(s);
    CHECK(t.equal_state > 0);
    CHECK(t.with_cast > 0);
    CHECK(t.with_draw > 0);
    CHECK(t.with_reveal > 0);
}

TEST_CASE("one-applier log: a fetch land and a mana creature (golden)")
{
    const GameState s = BoardOal({ "Forest" }, { "Scalding Tarn", "Llanowar Elves", "Goblin Guide" },
                                 { "Forest", "Mountain", "Island", "Forest", "Mountain" }, 2);
    const Tally t = CheckBoard(s);
    CHECK(t.equal_state > 0);
    CHECK(t.with_land > 0);
}
