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
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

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
    void Bind(const GameState* own, const GameState* opp) override { bound = own != nullptr && opp != nullptr; }
    int Ask(const duel::HumanAsk& a) override
    {
        REQUIRE(!a.options.empty());
        asked.push_back(a.type);
        first_labels.insert(a.options[0].label);
        const int pick = (m_act || std::string(a.type) == "duel_fov_pitch") ? static_cast<int>(a.options.size()) - 1 : 0;
        log += std::string(a.type) + ":" + std::to_string(a.options.size()) + ":" + std::to_string(pick) + ";";
        return pick;
    }
    int installs = 0;
    bool bound = false;
    std::vector<std::string> asked;
    std::set<std::string> first_labels;
    std::string log;

private:
    bool m_act;
};

duel::DuelResult RunHuman(ScriptedHuman& h, const Decklist& ee, const Decklist& opp, std::uint64_t ee_seed,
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
    return duel::RunDuel(c);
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
