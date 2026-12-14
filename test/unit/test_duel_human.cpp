// HUMAN DUEL SIDE (src/duel/DuelHuman.h; docs/design/duel-viewer-protocol.md; duel-references.md stage 1c).
// A scripted HumanSide stands in for the viewer: it answers every opponent's-turn decision the driver routes to it
// (blocks, Parallax Wave exiles, Force of Vigor, the Vexing Devil, the fetch crack, the sweep window, the WP10 windows)
// from a fixed policy and records what it was asked. Its own turns stay on its engine (the claude-play choosers live in
// main.cpp's harness and are exercised by the end-to-end check, not here).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelHuman.h"
#include "duel/DuelProc.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace
{
void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    (void)loaded;
}

bool t_unit_nc = false;   // TEMP DIAG (c16)
// Policy: act whenever possible (the LAST option: block, exile, cast, take the damage, crack, sweep), or always pass.
class ScriptedHuman final : public duel::HumanSide
{
public:
    explicit ScriptedHuman(bool act) : m_act(act) {}
    void InstallOnThread(AIEngine&, GameState&) override { ++installs; }
    void Bind(const GameState* own, const GameState* opp) override
    {
        bound = own != nullptr && opp != nullptr;
        if (opp != nullptr) { pub += "bind:" + Public(*opp) + ";"; }
    }
    int Ask(const duel::HumanAsk& a) override
    {
        REQUIRE(!a.options.empty());
        asked.push_back(a.type);
        if (a.active != nullptr) { pub += std::string(a.type) + ":" + Public(*a.active) + ";"; }
        first_labels.insert(a.options[0].label);
        const int pick = (m_act || std::string(a.type) == "duel_fov_pitch") ? static_cast<int>(a.options.size()) - 1 : 0;
        log += std::string(a.type) + ":" + std::to_string(a.options.size()) + ":" + std::to_string(pick) + ";";
        return pick;
    }
    // The opponent's PUBLIC zones as the viewer's frames read them (main.cpp SnapPublic): what a frame may show.
    static std::string Public(const GameState& o)
    {
        std::string s = std::to_string(o.players[0].life) + "/" + std::to_string(o.players[0].poison_counters) + " h"
                      + std::to_string(o.players[0].hand.size()) + " l" + std::to_string(o.players[0].library.size()) + " bf";
        for (const Permanent& q : o.battlefield)
        {
            if (q.controller_index == 0 && q.card.m_number < duel::kProjBase)
            { s += "," + std::to_string(q.card.m_number) + (q.tapped ? "t" : ""); }
        }
        s += " gy";
        for (const Card& c : o.players[0].graveyard) { s += "," + std::to_string(c.m_number); }
        s += " ex";
        for (const Card& c : o.exile) { if (c.m_number < duel::kProjBase) { s += "," + std::to_string(c.m_number); } }
        return s;
    }
    std::string pub;   // every public read of the opponent (bind, asks with an active state, half-turn ends)
    int installs = 0;
    bool bound = false;
    std::vector<std::string> asked;
    std::set<std::string> first_labels;
    std::string log;

private:
    bool m_act;
};

duel::DuelConfig HumanConfig(ScriptedHuman& h, const Decklist& ee, const Decklist& opp, std::uint64_t ee_seed,
                             std::uint64_t opp_seed)
{
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    duel::DuelConfig c;
    c.a.name = "A"; c.a.deck = &ee; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = ee_seed;
    c.b.name = "B"; c.b.deck = &opp; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = opp_seed;
    c.a.human = &h;
    c.a.develop = false;
    c.game_index = 0;
    c.max_turns = 15;
    c.job = "unit-duel-human";
    c.log = std::getenv("MTG_UNIT_DUEL_LOG") != nullptr;   // TEMP DIAG (c16)
    if (t_unit_nc) { c.a.nc = true; c.b.nc = true; }   // TEMP DIAG (c16)
    // The viewer's per-half-turn record (main.cpp OnHalfTurn): the opponent's public zones and both REAL-state digests.
    c.on_half_turn = [&h](int round, bool a_moved, const GameState&, const GameState& b, const std::string& ad,
                          const std::string& bd)
    { h.pub += "half" + std::to_string(round) + (a_moved ? "a" : "b") + ":" + ScriptedHuman::Public(b) + " " + ad + " " + bd + ";"; };
    return c;
}
duel::DuelResult RunHuman(ScriptedHuman& h, const Decklist& ee, const Decklist& opp, std::uint64_t ee_seed,
                          std::uint64_t opp_seed)
{
    return duel::RunDuel(HumanConfig(h, ee, opp, ee_seed, opp_seed));
}
}  // namespace

TEST_CASE("Duel human side: the defender's decisions are asked, pass is always option 0, and the duel replays exactly")
{
    Load();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist opp = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod"));
    // The do-nothing label every first option must carry (duel-viewer-protocol.md 2.1).
    const std::set<std::string> pass_labels{ "No block", "Don't use Parallax Wave", "Done", "Don't cast Force of Vigor",
                                             "Let Vexing Devil stay (take no damage)", "Hold (no sweep)", "Pass" };
    bool saw_block = false;
    for (std::uint64_t s = 11; s < 15 && !saw_block; ++s)
    {
        ScriptedHuman h1(/*act=*/true);
        const duel::DuelResult r1 = RunHuman(h1, ee, opp, s, s + 100);
        CHECK(h1.installs == 1);
        CHECK(h1.bound);
        for (const std::string& l : h1.first_labels)
        {
            const bool known = pass_labels.count(l) != 0 || l.rfind("Hold ", 0) == 0 || l.rfind("Only ", 0) == 0
                            || l.rfind("Exile ", 0) == 0;   // duel_fov_pitch has no pass (a committed cast)
            CHECK_MESSAGE(known, "first option is not a do-nothing option: " << l);
        }
        for (const std::string& t : h1.asked) { saw_block = saw_block || t == "duel_block"; }
        // Deterministic: the same picks give the same questions and the same game.
        ScriptedHuman h2(/*act=*/true);
        const duel::DuelResult r2 = RunHuman(h2, ee, opp, s, s + 100);
        CHECK(h2.log == h1.log);
        CHECK(r2.a_digest == r1.a_digest);
        CHECK(r2.b_digest == r1.b_digest);
        CHECK(r2.winner == r1.winner);
        CHECK(r2.round == r1.round);
    }
    CHECK_MESSAGE(saw_block, "no seed in 11..14 asked the human EE side to block a Giants attack");
}

TEST_CASE("Duel human side: an all-pass human is asked the same first question as an acting one, and never blocks")
{
    Load();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist opp = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod"));
    ScriptedHuman act(/*act=*/true), pass(/*act=*/false);
    (void)RunHuman(act, ee, opp, 12, 112);
    (void)RunHuman(pass, ee, opp, 12, 112);
    // The games may part after the first answer, but the first question is the same one.
    if (!act.asked.empty() && !pass.asked.empty()) { CHECK(act.asked[0] == pass.asked[0]); }
    for (const std::string& t : pass.asked) { CHECK(t != "duel_fov_second"); }   // a second target follows only a cast
}

#ifndef _WIN32
// THE HUMAN ROUTE OVER THE SPLIT (the viewer's two-process duel; DuelSplit.inc RemotePeer::Mirror, RemoteHuman): side B
// in an opponent server (here on a thread, over a pipe pair), the scripted human on side A. The human is asked the same
// questions, reads the same PUBLIC opponent (bind, asks, half-turn ends), gets the same real-state digests, and plays the
// same game as in-process.
namespace
{
duel::DuelResult RunHumanSplit(ScriptedHuman& h, const std::string& ee_path, const Decklist& ee, const std::string& opp_path,
                               const Decklist& opp, std::uint64_t ee_seed, std::uint64_t opp_seed)
{
    int a2b[2], b2a[2];
    REQUIRE(::pipe(a2b) == 0);
    REQUIRE(::pipe(b2a) == 0);
    duel::proc::FrameChannel driver(b2a[0], a2b[1]);
    duel::proc::FrameChannel server(a2b[0], b2a[1]);
    driver.Start();
    server.Start();
    duel::SideBuilder sb;
    sb.provenance = [] { return std::string("{}"); };
    sb.side = [](const duel::SplitSide& self, const std::string&, bool)
    {
        duel::BuiltSide out;
        out.deck = std::make_shared<const Decklist>(DeckLoader::LoadFromFile(self.deck));
        out.cfg.deck = out.deck.get();
        out.cfg.profile = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
        return out;
    };
    std::thread srv([&] { duel::ServeOpponent(server, sb); });
    const duel::DuelConfig c = HumanConfig(h, ee, opp, ee_seed, opp_seed);
    duel::SplitPaths sp;
    sp.a.deck = ee_path;
    sp.a.duel_provider = false;
    sp.b.deck = opp_path;
    sp.b.duel_provider = false;
    const duel::DuelResult r = duel::RunDuelSplit(c, sp, driver);
    driver.CloseOutput();
    srv.join();
    server.CloseOutput();
    return r;
}
}  // namespace

TEST_CASE("Duel human side over the split: same questions, same public opponent, same digests, same game as in-process")
{
    Load();
    struct Pair { const char* a; const char* b; std::uint64_t s0, s1; };
    const Pair pairs[] = {
        { "decks/Enchanted Evening/Enchanted Evening.cod", "decks/Giants/Giants.cod", 11, 13 },
        { "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod", "decks/Enchanted Evening/Enchanted Evening.cod", 21, 23 },
    };
    int answers = 0;
    for (const Pair& p : pairs)
    {
        const std::string ap = ResolveHeuristicDefaultsPath(p.a), bp = ResolveHeuristicDefaultsPath(p.b);
        const Decklist a = DeckLoader::LoadFromFile(ap);
        const Decklist b = DeckLoader::LoadFromFile(bp);
        for (std::uint64_t s = p.s0; s < p.s1; ++s)
        {
            for (bool act : { true, false })
            {
                if (const char* f = std::getenv("MTG_UNIT_DUEL_SEED"); f != nullptr && std::to_string(s) != f) { continue; }   // TEMP DIAG (c16)
                if (std::getenv("MTG_UNIT_DUEL_SEED") != nullptr && !act) { continue; }
                ScriptedHuman h1(act), h2(act);
                const duel::DuelResult r1 = RunHuman(h1, a, b, s, s + 100);
                const duel::DuelResult r2 = RunHumanSplit(h2, ap, a, bp, b, s, s + 100);
                INFO(p.a << " vs " << p.b << " seed " << s << " act " << act);
                CHECK(r2.proc_gaps == 0);
                CHECK(h2.bound);
                CHECK(h2.log == h1.log);
                CHECK(h2.pub == h1.pub);
                CHECK(r2.a_digest == r1.a_digest);
                CHECK(r2.b_digest == r1.b_digest);
                CHECK(r2.winner == r1.winner);
                CHECK(r2.round == r1.round);
                CHECK(r2.a_life == r1.a_life);
                CHECK(r2.b_life == r1.b_life);
                for (const std::string& t : h2.asked) { answers += t == "duel_answer"; }
            }
        }
    }
    MESSAGE("duel_answer asks over the split: " << answers);
}

// TEMP DIAG (c16): attribute the seed-12 inproc != split difference. Runs only with MTG_UNIT_DUEL_ATTR set.
TEST_CASE("Duel human side: DIAG attribution inproc vs peer vs split (EE vs Giants seed 12)")
{
    if (std::getenv("MTG_UNIT_DUEL_ATTR") == nullptr) { return; }
    Load();
    const std::string ap = ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod");
    const std::string bp = ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod");
    const Decklist a = DeckLoader::LoadFromFile(ap);
    const Decklist b = DeckLoader::LoadFromFile(bp);
    const bool nc = std::getenv("MTG_UNIT_DUEL_NC") != nullptr;   // the viewer's setting: nc on, K = 4
    auto show = [nc](const char* what, const ScriptedHuman& h, const duel::DuelResult& r)
    { MESSAGE((nc ? "NC " : "") << what << " b_digest=" << r.b_digest << " a_life=" << r.a_life << " round=" << r.round << " pub=" << h.pub); };
    t_unit_nc = nc;
    { ScriptedHuman h(true); const auto r = RunHuman(h, a, b, 12, 112); show("inproc", h, r); }
    { ScriptedHuman h(true); const auto r = RunHumanSplit(h, ap, a, bp, b, 12, 112); show("split", h, r); }
    struct Arm { const char* n; bool ef, eb; int diag; };
    const Arm arms[] = { { "peer", false, false, 0 }, { "peer_f", true, false, 0 }, { "peer_f_liveeng", true, false, 2 },
                         { "peer_f_realhidden", true, false, 1 }, { "peer_f_both", true, false, 3 },
                         { "peer_f_realstate_liveeng", true, false, 6 }, { "peer_fb", true, true, 0 } };
    for (const Arm& m : arms)
    {
        ScriptedHuman h(true);
        duel::t_fc_diag = m.diag;
        const auto r = duel::RunDuelPeer(HumanConfig(h, a, b, 12, 112), m.ef, m.eb);
        duel::t_fc_diag = 0;
        show(m.n, h, r);
    }
    t_unit_nc = false;
}
#endif

// THE LONDON PROCEDURE ENDS AT AN EMPTY HAND (AIEngine::HandleMulligan). A viewer-protocol driver whose answer to every
// mulligan frame was "mulligan again" ran one game 8 h (2026-12-13, mulligan_count past 12,000): after 7 mulligans the
// kept hand is empty and another mulligan deals the same nothing, so the chooser is not asked again and the hand is kept.
TEST_CASE("Mulligan: an external chooser that always mulligans is asked 7 times and keeps the empty hand")
{
    Load();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    GameState s = GoldFishRunner::SetupGame(ee, 11, 0);
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    int asked = 0;
    ai.SetExternalMulliganChooser([&asked](const std::vector<Card>&, int count, bool, bool)
    {
        CHECK(count == asked);
        ++asked;
        return false;
    });
    ai.HandleMulligan(s, 15);
    CHECK(asked == 7);
    CHECK(ai.LastMulliganCount() == 7);
    CHECK(s.players[s.active_player_index].hand.empty());
}

// A PROBE NEVER ASKS THE HUMAN (AIEngine::DetachExternalControl). The duel's forecasts and window / pitch / boundary
// scorers play a COPY of a side's real engine; a copy of the human side's engine kept the viewer's choosers, so the
// in-process viewer duel asked the human main-phase decisions on determinised forecast states (a resampled hand) and
// fed them answers meant for the real game (2026-12-13; the split route never did). Here the human's engine chooser
// passes every main phase and records which state it was called on: only side A's REAL state may ever be asked.
namespace
{
class EngineChooserHuman final : public duel::HumanSide
{
public:
    void InstallOnThread(AIEngine& ai, GameState& own) override
    {
        m_own = &own;
        ai.SetExternalChooser([this](const GameState& s, std::vector<TurnSolver::Plan>&, bool) -> int
        {
            ++calls;
            if (&s != m_own) { ++foreign; }
            return -1;   // pass
        });
    }
    void Bind(const GameState*, const GameState*) override {}
    int Ask(const duel::HumanAsk&) override { ++asks; return 0; }
    int calls = 0, foreign = 0, asks = 0;

private:
    const GameState* m_own = nullptr;
};
}  // namespace

TEST_CASE("Duel human side: the engine copies the probes play never call the human's choosers")
{
    Load();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist opp = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    int calls = 0;
    for (std::uint64_t s = 11; s < 14; ++s)
    {
        EngineChooserHuman h;
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &ee; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = s;
        c.b.name = "B"; c.b.deck = &opp; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = s + 100;
        c.a.human = &h;
        c.a.develop = false;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-duel-human-probe";
        (void)duel::RunDuel(c);
        INFO("seed " << s);
        CHECK(h.foreign == 0);
        calls += h.calls;
    }
    CHECK(calls > 0);
}
