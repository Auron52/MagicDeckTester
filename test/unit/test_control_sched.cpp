// CONTROL-SCORING STAGE 2: the [ctrl-sched] schedule log (core/ControlSched.h; docs/design/control-inject-harness.md
// section 11). Absent -> nothing is logged and the game is unchanged; present -> one line per event of a listed card
// (an instant / sorcery resolving with what it hit, a permanent's enter / leave, a Parallax Wave fade-counter exile),
// real game only: a copy of the state (the search, a rollout) never logs.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/ControlSched.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace
{
const CardDefinition& CsDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CsCard(const std::string& name, int number)
{
    Card c = CsDef(name).card;
    c.m_number = number;
    return c;
}

void CsPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = CsCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    if (CsDef(name).params.fading_counters > 0) { p.fade_counters = CsDef(name).params.fading_counters; }
    s.battlefield.push_back(p);
}

void CsSpawn(GameState& s, int pw, int number)
{
    Card c;
    c.m_name = std::to_string(pw) + "/" + std::to_string(pw) + " Creature";
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = 1;
    s.battlefield.push_back(p);
}

GameState CsBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.on_the_play         = true;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CsCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(CsCard("Plains", 100900 + k)); }
    return s;
}

int CsCount(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == controller) { ++n; } }
    return n;
}

std::optional<TurnSolver::Plan> CsPlan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                       const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name && a.tutor_target.str() == pin) { return p; }
    }
    return std::nullopt;
}

// Captures the lines for one scope and disarms after.
struct CsArm
{
    std::vector<std::string> lines;
    CsArm(const std::vector<std::string>& cards, const GameState& s)
    {
        ctrlsched::SetSinkForTest(&lines);
        ctrlsched::Install(cards, "unit", 7, 8100007, s);
    }
    ~CsArm() { ctrlsched::Clear(); ctrlsched::SetSinkForTest(nullptr); }
    int Count(const std::string& needle) const
    {
        return static_cast<int>(std::count_if(lines.begin(), lines.end(),
                                              [&](const std::string& l) { return l.find(needle) != std::string::npos; }));
    }
    std::string All() const
    {
        std::string o;
        for (const std::string& l : lines) { o += l + "\n"; }
        return o;
    }
};

// Calming Verse (KEEP variant) under Enchanted Evening: every opposing permanent is an enchantment and dies.
GameState CsVerseBoard()
{
    GameState s = CsBoard();
    CsPut(s, "Enchanted Evening", 51);
    for (int k = 0; k < 5; ++k) { CsPut(s, "Forest", 101 + k); }
    CsPut(s, "Exploration", 40);
    CsPut(s, "Plains", 100001, 1);
    CsPut(s, "Plains", 100002, 1, /*tapped=*/true);
    CsSpawn(s, 3, 700001);
    RefreshTypeStatics(s);
    s.players[0].hand.push_back(CsCard("Calming Verse", 30));
    return s;
}

GameState CsRunVerse(const GameState& s, const std::vector<std::string>* cards, std::vector<std::string>* out)
{
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::optional<TurnSolver::Plan> keep = CsPlan(plans, "Calming Verse", "VK");
    REQUIRE(keep.has_value());
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  exec = s;
    std::optional<CsArm> arm;
    if (cards != nullptr) { arm.emplace(*cards, exec); }
    MtgTestSeam::CommitPhasePlan(eng, *keep, true);
    eng.TakeTurn(exec, true, [&](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    if (arm) { ctrlsched::FinishGame(exec); *out = arm->lines; }
    return exec;
}

// The Wave + Opalescence loop at the opponent's end step (one Grove, two opponent 3/3 tokens).
GameState CsSweepBoard()
{
    GameState s = CsBoard();
    s.phase = Phase::Ending;
    s.deck_has_wave_opal_sweep = true;
    CsPut(s, "Parallax Wave", 60);
    CsPut(s, "Opalescence", 54);
    CsPut(s, "Sterling Grove", 70);
    CsSpawn(s, 3, 700001);
    CsSpawn(s, 3, 700002);
    RefreshTypeStatics(s);
    return s;
}
}   // namespace

TEST_CASE("ctrl_sched: absent (or an empty list) logs nothing and changes nothing")
{
    const GameState s = CsVerseBoard();
    std::vector<std::string> lines;
    const GameState plain = CsRunVerse(s, nullptr, &lines);
    const std::vector<std::string> none;
    const GameState empty = CsRunVerse(s, &none, &lines);
    CHECK(lines.empty());
    const std::vector<std::string> cards = { "Calming Verse", "Enchanted Evening" };
    const GameState logged = CsRunVerse(s, &cards, &lines);
    CHECK_FALSE(lines.empty());
    // The log reads, never writes: the three runs leave the same board.
    for (const GameState* g : { &empty, &logged })
    {
        CHECK(CsCount(*g, 0) == CsCount(plain, 0));
        CHECK(CsCount(*g, 1) == CsCount(plain, 1));
        CHECK(g->players[1].graveyard.size() == plain.players[1].graveyard.size());
        CHECK(g->players[0].graveyard.size() == plain.players[0].graveyard.size());
    }
    CHECK(CsCount(plain, 1) == 0);
}

TEST_CASE("ctrl_sched: a resolving sorcery says what it hit; a listed permanent's interval is closed at game end")
{
    const GameState s = CsVerseBoard();
    const std::vector<std::string> cards = { "Calming Verse", "Enchanted Evening" };
    std::vector<std::string> lines;
    CsRunVerse(s, &cards, &lines);
    std::string all;
    for (const std::string& l : lines) { all += l + "\n"; }
    INFO(all);
    REQUIRE(lines.size() == 3);
    CHECK(lines[0] == "[ctrl-sched] job=unit gi=7 seed=8100007 otp=1 round=4 side=own card=Enchanted Evening num=51 "
                      "event=enter target=none detail=ctrl:own");
    CHECK(lines[1] == "[ctrl-sched] job=unit gi=7 seed=8100007 otp=1 round=4 side=own card=Calming Verse num=30 "
                      "event=resolve target=opp detail=opp_left:3,own_left:0,opp_tapped:0,opp_hand:0,opp_life:0");
    CHECK(lines[2] == "[ctrl-sched] job=unit gi=7 seed=8100007 otp=1 round=4 side=own card=Enchanted Evening num=51 "
                      "event=leave target=none detail=ctrl:own,why:game_end");
}

TEST_CASE("ctrl_sched: Parallax Wave's fade-counter exiles at the opponent's end step (side=opp), whose object each hit")
{
    const GameState s = CsSweepBoard();
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  exec = s;
    CsArm arm({ "Parallax Wave", "Opalescence" }, exec);
    MtgTestSeam::GeRunTurnFromEnd(ge, exec);
    INFO(arm.All());
    CHECK(CsCount(exec, 1) == 0);   // the loop ran: both tokens exiled
    // The first sync (our end step) records the presence of both listed permanents on our side.
    CHECK(arm.Count("side=own card=Parallax Wave num=60 event=enter target=none detail=ctrl:own") == 1);
    CHECK(arm.Count("side=own card=Opalescence num=54 event=enter target=none detail=ctrl:own") == 1);
    // One activate line per fade counter spent, all on the opponent's turn: the Grove (ours), two tokens (theirs),
    // then the Wave itself (it returns with five counters: no leave / enter, the interval is continuous).
    CHECK(arm.Count("event=activate") == 4);
    CHECK(arm.Count("side=opp card=Parallax Wave num=60 event=activate target=self detail=ability:fade_exile,hit:70,"
                    "hit_card:Sterling_Grove,hit_ctrl:own,hit_self:0,linked:1,token:0") == 1);
    CHECK(arm.Count("side=opp card=Parallax Wave num=60 event=activate target=opp detail=ability:fade_exile,hit:700001,") == 1);
    CHECK(arm.Count("side=opp card=Parallax Wave num=60 event=activate target=opp detail=ability:fade_exile,hit:700002,") == 1);
    CHECK(arm.Count("event=activate target=self detail=ability:fade_exile,hit:60,hit_card:Parallax_Wave,hit_ctrl:own,"
                    "hit_self:1,linked:1") == 1);
    CHECK(arm.Count("event=leave") == 0);
    // The game ends: both intervals are closed.
    ctrlsched::FinishGame(exec);
    CHECK(arm.Count("card=Parallax Wave num=60 event=leave target=none detail=ctrl:own,why:game_end") == 1);
    CHECK(arm.Count("card=Opalescence num=54 event=leave target=none detail=ctrl:own,why:game_end") == 1);
}

TEST_CASE("ctrl_sched: a copy of the real state (the search, a rollout) never logs; a real leave names its zone")
{
    const GameState s = CsSweepBoard();
    GameState exec = s;
    CsArm arm({ "Parallax Wave", "Opalescence", "Sterling Grove" }, exec);
    // The search's end-of-turn on a copy runs the same sweep: nothing is logged.
    GameState roll = exec;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    CHECK(CsCount(roll, 1) == 0);
    ResolveFadeExileCreature(roll, 0, 60, 70);
    ctrlsched::Sync(roll);
    CHECK(arm.lines.empty());
    // On the real state: the activation and the Grove's leave (to exile, linked to the Wave), in order.
    ResolveFadeExileCreature(exec, 0, 60, 70);
    ctrlsched::Sync(exec);
    INFO(arm.All());
    REQUIRE(arm.lines.size() == 5);
    CHECK(arm.Count("event=enter") == 3);
    CHECK(arm.lines[3].find("card=Parallax Wave num=60 event=activate target=self detail=ability:fade_exile,hit:70,"
                            "hit_card:Sterling_Grove,hit_ctrl:own,hit_self:0,linked:1,token:0,fade_left:4") != std::string::npos);
    CHECK(arm.lines[4].find("card=Sterling Grove num=70 event=leave target=none detail=ctrl:own,why:left,to:exile")
          != std::string::npos);
}
