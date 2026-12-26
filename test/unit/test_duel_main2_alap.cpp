// DUEL SEARCHED MAIN 2 + the USER's AS-LATE-AS-POSSIBLE main-1 prune (docs/design/duel-main2-alap.md).
//   * MTG_DUEL_SECOND_MAIN (DEFAULT ON): every duel side plays a searched post-combat main after its mulligan.
//   * MTG_DUEL_ALAP_M1 (DEFAULT OFF): a hand cast's main-1 timing is removed when the premise check (AlapM1KeepReason)
//     finds no early benefit; main 2 keeps it.
// Covers the card-data bits, each premise item, the provider hook, the engine's pre-combat filter, and a whole duel.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "ai/duel/AlapM1.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "ai/MulliganProfile.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace
{
using CD = CardDefinition;

void LoadCardsAlap()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefA(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CardA(const std::string& name, int number)
{
    Card c = DefA(name).card;
    c.m_number = number;
    return c;
}
// A permanent on `ctrl`'s side; `settled` = under its control since the turn began (no summoning sickness).
void Perm(GameState& s, const std::string& name, int number, int ctrl, bool settled = true)
{
    Permanent p;
    p.card = CardA(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.entered_this_turn = !settled;
    s.battlefield.push_back(p);
}
struct ArmScope
{
    heurarm::Arm saved;
    ArmScope() : saved(heurarm::t_arm) {}
    void Set(heurarm::Slot slot, bool on) { heurarm::t_arm[slot] = on ? 1 : 0; }
    ~ArmScope() { heurarm::t_arm = saved; }
};
GameState Base()
{
    LoadCardsAlap();
    static const GenericProvider gp;
    GameState s;
    s.m_provider          = &gp;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.uses_second_main    = true;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
const char* Why(const GameState& s, const std::string& card) { return duelprov::AlapM1KeepReason(s, DefA(card)); }
std::string WhyS(const GameState& s, const std::string& card) { const char* w = Why(s, card); return w ? w : "prune"; }
}  // namespace

TEST_CASE("duel ALAP: the card-data bits are read off the audited raw-key whitelists")
{
    LoadCardsAlap();
    CHECK(DefA("Kumena's Speaker").alap_m1 == 0);                     // a sick body's self-pump: no early benefit
    CHECK(DefA("Lightning Bolt").alap_m1 == 0);                       // damage + targeting: decided on the board
    CHECK((DefA("Lord of Atlantis").alap_m1 & CD::kAlapAttack) != 0);
    CHECK((DefA("Brainstorm").alap_m1 & CD::kAlapDig) != 0);
    CHECK((DefA("Monastery Swiftspear").alap_m1 & CD::kAlapHaste) != 0);
    CHECK((DefA("Parallax Wave").alap_m1 & CD::kAlapInteract) != 0);
    CHECK((DefA("Sol Ring").alap_m1 & CD::kAlapMana) != 0);
    CHECK((DefA("Llanowar Elves").alap_m1 & CD::kAlapMana) == 0);    // a sick dork makes no mana this turn
    CHECK((DefA("Chandra, Torch of Defiance").alap_m1 & CD::kAlapActivate) != 0);
    CHECK((DefA("Opalescence").alap_m1 & CD::kAlapAnimate) != 0);
    CHECK((DefA("Sterling Grove").alap_m1 & CD::kAlapProtect) != 0);
    CHECK((DefA("Enchantress's Presence").alap_m1 & CD::kAlapWatch) != 0);
    CHECK((DefA("Goblin Guide").alap_m1 & CD::kAlapUnlisted) != 0);  // an unaudited key keeps main 1 (fail-safe)
}

TEST_CASE("duel ALAP: each premise item keeps the main-1 timing, and only then")
{
    GameState s = Base();
    // Nothing on board, nothing to attack with: a sick body, a lord, a bolt and a rock all wait for main 2.
    CHECK(WhyS(s, "Kumena's Speaker") == "prune");
    CHECK(WhyS(s, "Lord of Atlantis") == "prune");                    // USER: a lord with no board = Kumena's Speaker
    CHECK(WhyS(s, "Lightning Bolt") == "prune");                      // face burn waits (X-1)
    CHECK(WhyS(s, "Sol Ring") == "prune");                            // nothing else to cast with it
    // Always-keep items.
    CHECK(WhyS(s, "Brainstorm") == "dig");
    CHECK(WhyS(s, "Chandra, Torch of Defiance") == "activate");
    CHECK(WhyS(s, "Monastery Swiftspear") == "haste");
    CHECK(WhyS(s, "Goblin Guide") == "unlisted");
    CHECK(WhyS(s, "Sterling Grove") == "dig");                         // its sac-tutor reads as a dig first
    // Mana: another nonland waits in hand.
    s.players[0].hand.push_back(CardA("Kumena's Speaker", 50));
    CHECK(WhyS(s, "Sol Ring") == "mana");
    s.players[0].hand.clear();
    // Floating mana empties at the end of the phase.
    s.floating_mana.green = 1;
    CHECK(WhyS(s, "Kumena's Speaker") == "mana-now");
    s.floating_mana = ManaPool{};
    // One of ours can attack: the lord now pumps this combat.
    Perm(s, "Kumena's Speaker", 10, 0, /*settled=*/true);
    CHECK(WhyS(s, "Lord of Atlantis") == "attack");
    CHECK(WhyS(s, "Kumena's Speaker") == "prune");                    // another body still cannot attack
    CHECK(WhyS(s, "Lightning Bolt") == "prune");                      // no blocker to remove
    // ...and the opponent has a would-be blocker: removal and interaction change this combat.
    Perm(s, "Kumena's Speaker", 900, 1, /*settled=*/true);
    CHECK(WhyS(s, "Lightning Bolt") == "removal");
    CHECK(WhyS(s, "Parallax Wave") == "interact");
    // A sick attacker does not count.
    GameState t = Base();
    Perm(t, "Kumena's Speaker", 10, 0, /*settled=*/false);
    Perm(t, "Kumena's Speaker", 900, 1, /*settled=*/true);
    CHECK(WhyS(t, "Lord of Atlantis") == "prune");
    CHECK(WhyS(t, "Lightning Bolt") == "prune");
    // ...unless a haste creature in hand would attack beside it.
    t.players[0].hand.push_back(CardA("Monastery Swiftspear", 51));
    CHECK(WhyS(t, "Lord of Atlantis") == "attack");
    // Haste access: a haste equipment on our board.
    GameState h = Base();
    Perm(h, "Lightning Greaves", 20, 0);
    CHECK(WhyS(h, "Kumena's Speaker") == "haste");
    // A cast-watcher on our board: every cast triggers it now.
    GameState w = Base();
    Perm(w, "Enchantress's Presence", 21, 0);
    CHECK(WhyS(w, "Kumena's Speaker") == "board-watch");
    // Animation: a settled non-creature permanent of ours could attack.
    GameState a = Base();
    CHECK(WhyS(a, "Opalescence") == "prune");
    Perm(a, "Sterling Grove", 22, 0, /*settled=*/true);
    CHECK(WhyS(a, "Opalescence") == "animate");
    // Side-agnostic: the same question from the other seat (active player 1) reads player 1's board.
    GameState o = Base();
    o.active_player_index = 1;
    Perm(o, "Kumena's Speaker", 30, 1, true);
    Perm(o, "Kumena's Speaker", 31, 0, true);
    CHECK(WhyS(o, "Lightning Bolt") == "removal");
    CHECK(WhyS(o, "Lord of Atlantis") == "attack");
}

TEST_CASE("duel ALAP: the flag readers -- main 2 DEFAULT ON, ALAP DEFAULT OFF, both per-job levers")
{
    ArmScope arm;
    CHECK(DuelSecondMainOn());
    CHECK_FALSE(DuelAlapM1On());
    arm.Set(heurarm::DUEL_SECOND_MAIN, false);
    arm.Set(heurarm::DUEL_ALAP_M1, true);
    CHECK_FALSE(DuelSecondMainOn());
    CHECK(DuelAlapM1On());
    CHECK(std::string(heurarm::Name(heurarm::DUEL_SECOND_MAIN)) == "MTG_DUEL_SECOND_MAIN");
    CHECK(std::string(heurarm::Name(heurarm::DUEL_ALAP_M1)) == "MTG_DUEL_ALAP_M1");
}

TEST_CASE("duel main 2: PrepareDuelState opens the post-combat main on every duel state; =0 keeps the goldfish answer")
{
    ArmScope arm;
    GameState s = Base();
    s.uses_second_main = false;
    duel::PrepareDuelState(s);
    CHECK(s.uses_second_main);
    GameState t = Base();
    t.uses_second_main = false;
    arm.Set(heurarm::DUEL_SECOND_MAIN, false);
    duel::PrepareDuelState(t);
    CHECK_FALSE(t.uses_second_main);
}

namespace
{
// A Generic duel side: Forests and Kumena's Speakers (a {G} body with only a self-pump: no early benefit).
Decklist SpeakerDeck()
{
    Decklist d;
    for (int i = 0; i < 24; ++i) { d.mainboard.push_back(DefA("Forest").card); }
    for (int i = 0; i < 36; ++i) { d.mainboard.push_back(DefA("Kumena's Speaker").card); }
    return d;
}
}  // namespace

TEST_CASE("duel ALAP: the provider hook answers Main2 only under the lever, with main 2 open, for a premise-free cast")
{
    LoadCardsAlap();
    ArmScope arm;
    const Decklist da = SpeakerDeck();
    const DecisionProvider& ga = DetectDecisionProvider(da);
    const DecisionProvider& pa = duelprov::SelectDuelProvider(ga, da, ga);
    REQUIRE(pa.IsDuelProvider());
    GameState s = Base();
    s.m_provider = &pa;
    using MP = DecisionProvider::MainPhase;
    const bool base_classifies = ga.ClassifiesMainPhases();
    // Lever off: the goldfish answers.
    CHECK(pa.ClassifiesMainPhases() == base_classifies);
    CHECK(pa.MainPhaseOverride(s, DefA("Kumena's Speaker")) == ga.MainPhaseOverride(s, DefA("Kumena's Speaker")));
    arm.Set(heurarm::DUEL_ALAP_M1, true);
    CHECK(pa.ClassifiesMainPhases());
    CHECK(pa.MainPhaseOverride(s, DefA("Kumena's Speaker")) == std::optional<MP>(MP::Main2));
    if (!base_classifies) { CHECK(pa.MainPhaseOverride(s, DefA("Brainstorm")) == std::optional<MP>(MP::Both)); }
    // No main 2 on this state: the lever is inert (deferring would delete the cast).
    s.uses_second_main = false;
    CHECK(pa.MainPhaseOverride(s, DefA("Kumena's Speaker")) == ga.MainPhaseOverride(s, DefA("Kumena's Speaker")));
}

TEST_CASE("duel ALAP: the engine's pre-combat collect drops the pruned main-1 cast; main 2 still offers it")
{
    LoadCardsAlap();
    ArmScope arm;
    const Decklist da = SpeakerDeck();
    const DecisionProvider& ga = DetectDecisionProvider(da);
    const DecisionProvider& pa = duelprov::SelectDuelProvider(ga, da, ga);
    REQUIRE(pa.IsDuelProvider());
    TurnSolver::SetSearchedPlay(true);
    GameState s = Base();
    s.m_provider = &pa;
    Perm(s, "Forest", 1, 0);
    Perm(s, "Forest", 2, 0);
    s.players[0].hand.push_back(CardA("Kumena's Speaker", 40));
    s.players[0].hand.push_back(CardA("Lord of Atlantis", 41));
    auto has = [](const std::vector<Action>& v, const char* name)
    {
        for (const Action& a : v) { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { return true; } }
        return false;
    };
    // Lever off: both are offered pre-combat.
    {
        const std::vector<Action> pre = TurnSolver::CollectActionsForTest(s, true);
        CHECK(has(pre, "Kumena's Speaker"));
    }
    arm.Set(heurarm::DUEL_ALAP_M1, true);
    {
        const std::vector<Action> pre = TurnSolver::CollectActionsForTest(s, true);
        CHECK_FALSE(has(pre, "Kumena's Speaker"));
        GameState post = s;
        post.phase = Phase::PostCombatMain;
        const std::vector<Action> m2 = TurnSolver::CollectActionsForTest(post, false);
        CHECK(has(m2, "Kumena's Speaker"));   // main 2 always keeps it
    }
    // No main 2 (MTG_DUEL_SECOND_MAIN=0 on a single-main deck): the filter's structural gate keeps main 1 whole.
    {
        GameState n = s;
        n.uses_second_main = false;
        const std::vector<Action> pre = TurnSolver::CollectActionsForTest(n, true);
        CHECK(has(pre, "Kumena's Speaker"));
    }
    TurnSolver::SetSearchedPlay(false);
}

namespace
{
struct CastCount { int m1 = 0, m2 = 0; };
CastCount CountCasts(const std::filesystem::path& file)
{
    CastCount c;
    std::ifstream in(file);
    REQUIRE_MESSAGE(in.good(), "missing duel trace: ", file.string());
    const nlohmann::json j = nlohmann::json::parse(in);
    for (const nlohmann::json& t : j.at("turns"))
    {
        const std::string ph = t.value("phase", std::string());   // MAIN_2 is logged every turn; its CASTS are the test
        if (!t.contains("actions")) { continue; }
        for (const nlohmann::json& a : t["actions"])
        {
            if (a.value("type", std::string()) != "CAST_SPELL") { continue; }
            if (ph == "MAIN_1") { ++c.m1; }
            if (ph == "MAIN_2") { ++c.m2; }
        }
    }
    return c;
}
}  // namespace

TEST_CASE("duel main 2 + ALAP: a whole duel -- main 2 is played, and the pruned casts move there")
{
    LoadCardsAlap();
    const Decklist da = SpeakerDeck();
    const Decklist db = SpeakerDeck();
    const DecisionProvider& ga = DetectDecisionProvider(da);
    const DecisionProvider& pa = duelprov::SelectDuelProvider(ga, db, ga);
    const DecisionProvider& pb = duelprov::SelectDuelProvider(ga, da, ga);
    REQUIRE(pa.IsDuelProvider());
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "mtg_unit_duel_m2_alap";
    std::filesystem::create_directories(dir);
    auto run = [&](const char* job, int m2, int alap) -> std::pair<CastCount, CastCount>
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 100;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 203;
        c.a.provider = &pa;
        c.b.provider = &pb;
        for (duel::SideConfig* sc : { &c.a, &c.b })
        {
            if (m2 >= 0) { sc->flags[heurarm::DUEL_SECOND_MAIN] = static_cast<std::int8_t>(m2); }
            if (alap >= 0) { sc->flags[heurarm::DUEL_ALAP_M1] = static_cast<std::int8_t>(alap); }
        }
        c.game_index = 0;
        c.max_turns = 8;
        c.job = job;
        c.trace_dir = dir.string();
        const duel::DuelResult r = duel::RunDuel(c);
        (void)r;
        return { CountCasts(dir / (std::string(job) + "_gi0_A.json")), CountCasts(dir / (std::string(job) + "_gi0_B.json")) };
    };
    // MTG_DUEL_SECOND_MAIN=0: the single main this deck played before (nothing is ever cast after combat).
    const auto off = run("unit-m2-off", 0, 0);
    CHECK(off.first.m2 == 0);
    CHECK(off.first.m1 > 0);
    CHECK(off.second.m2 == 0);
    // Default (main 2 on, ALAP off): the deck casts (either main is the search's choice).
    const auto on = run("unit-m2-on", -1, -1);
    CHECK(on.first.m1 + on.first.m2 > 0);
    // ALAP on: a Kumena's Speaker has no early benefit, so it is never cast in main 1; it is cast in main 2.
    const auto alap = run("unit-m2-alap", -1, 1);
    CHECK(alap.first.m1 == 0);
    CHECK(alap.first.m2 > 0);
    CHECK(alap.second.m1 == 0);
    CHECK(alap.second.m2 > 0);
}
