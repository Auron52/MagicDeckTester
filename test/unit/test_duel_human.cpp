// HUMAN DUEL SIDE (src/duel/DuelHuman.h; docs/design/duel-viewer-protocol.md; duel-references.md stage 1c).
// A scripted HumanSide stands in for the viewer: it answers every opponent's-turn decision the driver routes to it
// (blocks, Parallax Wave exiles, Force of Vigor, the Vexing Devil, the fetch crack, the sweep window, the WP10 windows)
// from a fixed policy and records what it was asked. Its own turns stay on its engine (the claude-play choosers live in
// main.cpp's harness and are exercised by the end-to-end check, not here).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfile.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelHuman.h"
#include "duel/DuelProc.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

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

// Policy: act whenever possible (the LAST option: block, exile, cast, take the damage, crack, sweep), or always pass.
class ScriptedHuman final : public duel::HumanSide
{
public:
    explicit ScriptedHuman(bool act) : m_act(act) {}
    void InstallOnThread(AIEngine&, GameState&) override { ++installs; }
    void Bind(const GameState* own, const GameState* opp) override
    {
        bound = own != nullptr && opp != nullptr;
        if (opp != nullptr)
        {
            pub += "bind:" + Public(*opp) + ";";
            for (const Card& c : opp->players[0].hand) { bound_hand.push_back(c.m_number); }
        }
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
    std::vector<int> bound_hand;
    int installs = 0;
    bool bound = false;
    std::vector<std::string> asked;
    std::set<std::string> first_labels;
    std::string log;

private:
    bool m_act;
};

// int13i-split: set by the split test for its duels (both sides, both routes; side flags travel over the split).
bool g_afford_pin = false;

duel::DuelConfig HumanConfig(ScriptedHuman& h, const Decklist& ee, const Decklist& opp, std::uint64_t ee_seed,
                             std::uint64_t opp_seed, bool telepathy_fixture = false)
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
    if (g_afford_pin)
    {
        c.a.flags[heurarm::DUEL_FC_ADD_CF_AFFORD] = 1;
        c.b.flags[heurarm::DUEL_FC_ADD_CF_AFFORD] = 1;
    }
    if (telepathy_fixture)
    {
        c.a.nc = c.b.nc = true;
        c.a.start_perms = { "Telepathy" };
        c.max_turns = 1;
    }
    // The viewer's per-half-turn record (main.cpp OnHalfTurn): the opponent's public zones and both REAL-state digests.
    c.on_half_turn = [&h](int round, bool a_moved, const GameState&, const GameState& b, const std::string& ad,
                          const std::string& bd)
    { h.pub += "half" + std::to_string(round) + (a_moved ? "a" : "b") + ":" + ScriptedHuman::Public(b) + " " + ad + " " + bd + ";"; };
    return c;
}
duel::DuelResult RunHuman(ScriptedHuman& h, const Decklist& ee, const Decklist& opp, std::uint64_t ee_seed,
                          std::uint64_t opp_seed, bool telepathy_fixture = false)
{
    return duel::RunDuel(HumanConfig(h, ee, opp, ee_seed, opp_seed, telepathy_fixture));
}
}  // namespace

TEST_CASE("Duel human side: the defender's decisions are asked, pass is always option 0, and the duel replays exactly")
{
    Load();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist opp = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod"));
    // The do-nothing label every first option must carry (duel-viewer-protocol.md 2.1).
    const std::set<std::string> pass_labels{ "No block", "Don't use Parallax Wave", "Done", "Don't cast Force of Vigor",
                                             "Let Vexing Devil stay (take no damage)", "Hold (no sweep)", "Pass",
                                             "Don't attack" };   // duel_attack (sweep 2: the human declares its attacks)
    const auto check_first_labels = [&](const ScriptedHuman& h)
    {
        for (const std::string& l : h.first_labels)
        {
            const bool known = pass_labels.count(l) != 0 || l.rfind("Hold ", 0) == 0 || l.rfind("Only ", 0) == 0
                            || l.rfind("Exile ", 0) == 0;   // duel_fov_pitch has no pass (a committed cast)
            CHECK_MESSAGE(known, "first option is not a do-nothing option: " << l);
        }
    };
    for (std::uint64_t s = 11; s < 15; ++s)
    {
        ScriptedHuman h1(/*act=*/true);
        const duel::DuelResult r1 = RunHuman(h1, ee, opp, s, s + 100);
        CHECK(h1.installs == 1);
        CHECK(h1.bound);
        check_first_labels(h1);
        // EE N3 (sweep 2): a pitched Force's green card is chosen AT THE CAST, right after its targets -- never later in
        // the half (it used to be asked when the opponent's half ended).
        for (std::size_t k = 0; k < h1.asked.size(); ++k)
        {
            if (h1.asked[k] != "duel_fov_pitch") { continue; }
            REQUIRE(k > 0);
            CHECK((h1.asked[k - 1] == "duel_fov" || h1.asked[k - 1] == "duel_fov_second"));
        }
        // Deterministic: the same picks give the same questions and the same game.
        ScriptedHuman h2(/*act=*/true);
        const duel::DuelResult r2 = RunHuman(h2, ee, opp, s, s + 100);
        CHECK(h2.log == h1.log);
        CHECK(r2.a_digest == r1.a_digest);
        CHECK(r2.b_digest == r1.b_digest);
        CHECK(r2.winner == r1.winner);
        CHECK(r2.round == r1.round);
    }
    // The natural seeds above test replay and pass-first labels. Put a durable blocker opposite a Giant from the
    // opening state to test the block prompt without depending on either deck drawing a suitable creature. Kitchen
    // Finks returns if removed once; Sunrise Sovereign can attack profitably through it with trample.
    auto forced_combat = [&](ScriptedHuman& h)
    {
        duel::DuelConfig c = HumanConfig(h, ee, opp, 11, 111);
        c.a.start_perms = { "Kitchen Finks" };
        c.b.start_perms = { "Sunrise Sovereign" };
        c.max_turns = 1;
        return duel::RunDuel(c);
    };
    ScriptedHuman forced1(/*act=*/true), forced2(/*act=*/true);
    const duel::DuelResult f1 = forced_combat(forced1);
    const duel::DuelResult f2 = forced_combat(forced2);
    bool saw_block = false;
    for (const std::string& t : forced1.asked) { saw_block = saw_block || t == "duel_block"; }
    CHECK_MESSAGE(saw_block, "the opening Kitchen Finks was not asked to block Sunrise Sovereign");
    check_first_labels(forced1);
    CHECK(forced1.installs == 1);
    CHECK(forced1.bound);
    CHECK(forced2.log == forced1.log);
    CHECK(f2.a_digest == f1.a_digest);
    CHECK(f2.b_digest == f1.b_digest);
    CHECK(f2.winner == f1.winner);
    CHECK(f2.round == f1.round);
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
                               const Decklist& opp, std::uint64_t ee_seed, std::uint64_t opp_seed,
                               bool telepathy_fixture = false)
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
    const duel::DuelConfig c = HumanConfig(h, ee, opp, ee_seed, opp_seed, telepathy_fixture);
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
    // int13i-split: this is a PROTOCOL test (the split must equal in-process), run at d1 b5. There the addition
    // counterfactual (MTG_DUEL_FC_ADD_CF) plays a whole uncharged forecast game for every distinct addition set Enchanted
    // Evening's lines reach -- 91 games for Cyclone vs EE seed 21 alone, 1,031 s against 73 s, and 10+ h for the test --
    // so its duels run with the affordability admission (MTG_DUEL_FC_ADD_CF_AFFORD) armed on both sides. At b5 no
    // addition game is affordable, so they read what MTG_DUEL_FC_ADD_CF=0 reads, and the test also checks that the
    // admission decides alike in-process and over the split. Remove the pin if the lever's default becomes ON.
    struct AffordPin
    {
        AffordPin() { g_afford_pin = true; }
        ~AffordPin() { g_afford_pin = false; }
    } afford_pin;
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
                // W3-R9: the response exchange asks duel_priority (and its choice prompts) at every human node; the
                // Force of Vigor counter step (cap 2, R5-FOV) still asks duel_answer.
                for (const std::string& t : h2.asked) { answers += t == "duel_answer" || t == "duel_priority"; }
            }
        }
    }
    MESSAGE("duel_answer / duel_priority asks over the split: " << answers);
}

TEST_CASE("Duel human split mirror shows the opponent's Telepathy-revealed hand at bind")
{
    Load();
    const std::string ap = ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod");
    const std::string bp = ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod");
    const Decklist a = DeckLoader::LoadFromFile(ap);
    const Decklist b = DeckLoader::LoadFromFile(bp);
    ScriptedHuman inproc(false), split(false);
    (void)RunHuman(inproc, a, b, 11, 111, true);
    (void)RunHumanSplit(split, ap, a, bp, b, 11, 111, true);
    REQUIRE(!inproc.bound_hand.empty());
    CHECK(split.bound_hand == inproc.bound_hand);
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
