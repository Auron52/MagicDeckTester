// Enchanted Evening review set 1 (USER 2026-12-20), two COMPLETENESS items (wip/duel-ee-lockmana):
//   * THE LOCK MANA FLOAT. *"if we kill the lands by casting an enchantment we must pull mana out of them first. So for
//     example, Enchanted Evening + Calming Verse should be allowed even if Opalescence is out, since we can float the
//     mana."* With Opalescence out, Enchanted Evening kills every land (ours too) as it resolves; the lands not spent on
//     it float first (PrefloatLandsAtTypeStaticsLock), and Calming Verse is then cast off the float -- with no land of
//     ours left, clause 2 is moot and clause 1 destroys every opposing permanent (all enchantments under EE).
//   * THE GROVE UPKEEP TUTOR. *"we need to allow tutoring in the upkeep with Sterling Grove if we didn't have extra mana
//     last turn."* The activation in our upkeep (before the draw) is a searched option of the turn-boundary crossing.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace
{
const char* const kLmEE    = "Enchanted Evening";
const char* const kLmOpal  = "Opalescence";
const char* const kLmVerse = "Calming Verse";

const CardDefinition& LmDef(const std::string& name)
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

Card LmCard(const std::string& name, int number)
{
    Card c = LmDef(name).card;
    c.m_number = number;
    return c;
}

int LmPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = LmCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent* LmFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int LmCount(const GameState& s, int controller, bool lands_only = false)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && (!lands_only || p.card.IsLand())) { ++n; } }
    return n;
}

bool LmInGy(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard)
    { if (c.m_number == number) { return true; } }
    return false;
}

// Opalescence out (ours), nine untapped lands (5 Forest, 4 Plains): Enchanted Evening ({3}{W/U}{W/U}) + Calming
// Verse ({3}{G}) is exactly nine. The opponent holds two lands and a Llanowar Elves (mana value 1: a 1/1 under the
// lock, so it survives the toughness SBA and only the Verse removes it).
GameState LmBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    s.deck_has_type_statics = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(LmCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(LmCard("Plains", 100900 + k)); }
    LmPut(s, kLmOpal, 51);
    for (int k = 0; k < 5; ++k) { LmPut(s, "Forest", 101 + k); }
    for (int k = 0; k < 4; ++k) { LmPut(s, "Plains", 110 + k); }
    LmPut(s, "Forest", 100001, 1);
    LmPut(s, "Forest", 100002, 1);
    LmPut(s, "Llanowar Elves", 100003, 1);
    RefreshTypeStatics(s);
    s.players[0].hand.push_back(LmCard(kLmEE, 30));
    s.players[0].hand.push_back(LmCard(kLmVerse, 31));
    return s;
}

// The hand casts of a plan, in order (pins ignored), as "A > B".
std::string LmCasts(const TurnSolver::Plan& p)
{
    std::string o;
    for (const Action& a : p.actions)
    {
        if (!o.empty()) { o += " > "; }
        o += a.card_name.str();
        if (!a.tutor_target.str().empty()) { o += "[" + a.tutor_target.str() + "]"; }
    }
    return o;
}

// The plan casting exactly these cards in exactly this order (any pins).
std::optional<TurnSolver::Plan> LmOrdered(const std::vector<TurnSolver::Plan>& plans,
                                          std::initializer_list<const char*> names)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != names.size() || !p.land_to_play.empty()) { continue; }
        bool ok = true;
        std::size_t i = 0;
        for (const char* n : names)
        {
            const Action& a = p.actions[i++];
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != n) { ok = false; break; }
        }
        if (ok) { return p; }
    }
    return std::nullopt;
}

std::string LmDump(const std::vector<TurnSolver::Plan>& plans)
{
    std::ostringstream o;
    for (const TurnSolver::Plan& p : plans) { o << "  {" << LmCasts(p) << "}\n"; }
    return o.str();
}

struct LmWorlds
{
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  roll;
    GameState  exec;
    void Run(const GameState& s, const TurnSolver::Plan& plan)
    {
        roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        exec = s;
        eng.TakeTurn(exec, true, [this](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    }
};

void LmCheckLockThenVerse(const GameState& s)
{
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    INFO("plans:\n" << LmDump(plans));
    const std::optional<TurnSolver::Plan> line = LmOrdered(plans, { kLmEE, kLmVerse });
    REQUIRE(line.has_value());
    LmWorlds w;
    w.Run(s, *line);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK(LmFind(*g, 30) != nullptr);                 // Enchanted Evening resolved...
        CHECK(LmFind(*g, 51) != nullptr);                 // ...Opalescence stays
        CHECK(LmCount(*g, 0, /*lands_only=*/true) == 0);  // every land of ours died to the lock
        CHECK(LmInGy(*g, 0, 31));                         // Calming Verse resolved off the float
        CHECK(LmCount(*g, 1) == 0);                       // every opposing permanent is gone
        CHECK(LmInGy(*g, 1, 100003));                     // the Elves (a 1/1 under the lock) died to the Verse
        CHECK(LmCount(*g, 0) == 2);                       // ours: EE + Opalescence
    }
}
}   // namespace

TEST_CASE("Lock mana float: Opalescence out, Enchanted Evening then Calming Verse off the float (generic provider)")
{
    GameState s = LmBoard();
    s.m_provider = nullptr;
    LmCheckLockThenVerse(s);
}

TEST_CASE("Lock mana float: Opalescence out, Enchanted Evening then Calming Verse off the float (EE provider)")
{
    static const EnchantedEveningProvider ee_prov;
    GameState s = LmBoard();
    s.m_provider = &ee_prov;
    LmCheckLockThenVerse(s);
    // The provider's no-op fold still holds where it is sound: a Verse cast before Enchanted Evening (or with no
    // Enchanted Evening in the line) destroys nothing of theirs here and is not offered.
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    INFO("plans:\n" << LmDump(plans));
    CHECK_FALSE(LmOrdered(plans, { kLmVerse }).has_value());
    CHECK_FALSE(LmOrdered(plans, { kLmVerse, kLmEE }).has_value());
    CHECK(LmOrdered(plans, { kLmEE }).has_value());
}

// THE GROVE UPKEEP TUTOR, goldfish search. Turn 1's mana is spent (every land tapped), Sterling Grove is out and
// Atsushi (4/4) is in hand; the opponent is at 4. Next turn: Grove in the UPKEEP puts Concordant Crossroads (all
// creatures have haste) on top, the draw takes it, and Crossroads + Atsushi attack for the win THIS turn (6 mana:
// {1} + {G} + {2}{R}{R}). A main-phase activation instead only puts it on top for the turn after (win on turn 3).
// The search's turn-boundary crossing must offer the Grove's upkeep activation and pick it (pin > 0, keyed on the
// battlefield Grove).
TEST_CASE("Grove upkeep tutor (goldfish search): the upkeep activation is a searched option and wins a turn earlier")
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 1;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = 20;
    s.players[1].life = 4;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 4; ++k) { LmPut(s, "Mountain", 1 + k, 0, /*tapped=*/true); }
    for (int k = 0; k < 2; ++k) { LmPut(s, "Forest", 5 + k, 0, /*tapped=*/true); }
    LmPut(s, "Sterling Grove", 42);
    s.players[0].hand.push_back(LmCard("Atsushi, the Blazing Sky", 20));
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(LmCard("Mountain", 60 + k)); }
    s.players[0].library.push_back(LmCard("Concordant Crossroads", 70));
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(LmCard("Mountain", 80 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(LmCard("Plains", 100900 + k)); }

    // The menu at the next upkeep (the Grove untapped-land payable): hold, then the Grove's candidates.
    GameState up = s;
    for (Permanent& p : up.battlefield) { p.tapped = false; }
    const auto opts = GameEngine::UpkeepTutorOptions(up);
    int crossroads = -1;
    for (std::size_t i = 0; i < opts.size(); ++i)
    { if (opts[i].first == 42 && opts[i].second == "Concordant Crossroads") { crossroads = static_cast<int>(i); } }
    REQUIRE(crossroads > 0);

    const auto line = TurnSolver::FullSearchLine(s, 2, 5, /*second_main=*/false, nullptr, nullptr);
    CHECK(line.win_turn == 2);
    REQUIRE_FALSE(line.phases.empty());
    const int pin = line.phases.front().plan.upkeep_tutor_choice;
    CHECK(pin == crossroads);
    GameState applied = s;
    TurnSolver::ApplyPlan(applied, line.phases.front().plan, true);
    CHECK(applied.scripted_upkeep_tutor == pin);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(applied));
    CHECK(std::any_of(applied.players[0].hand.begin(), applied.players[0].hand.end(),
                      [](const Card& c) { return c.m_name.str() == "Concordant Crossroads"; }));
    CHECK(LmFind(applied, 42) == nullptr);   // the Grove was sacrificed
}

// The executor's crossing node for the same window (TurnSolver::ChooseRealCrossingUpkeepTutor). When the committed
// line did not cross into the next upkeep (a small per-turn budget, every duel), no pin covers it and the real upkeep
// used to hold unsearched. The node searches that crossing at the end of the real turn: here the Grove fetching
// Concordant Crossroads (haste for Atsushi) wins on turn 2, so it must be picked and left on the state. A covered
// upkeep (pin already set) and a board without a tutor have nothing to decide.
TEST_CASE("Grove upkeep tutor (executor crossing node): an uncovered upkeep is searched at the end of the turn")
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 1;
    s.phase = Phase::PostCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = 20;
    s.players[1].life = 4;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 4; ++k) { LmPut(s, "Mountain", 1 + k, 0, /*tapped=*/true); }
    for (int k = 0; k < 2; ++k) { LmPut(s, "Forest", 5 + k, 0, /*tapped=*/true); }
    LmPut(s, "Sterling Grove", 42);
    s.players[0].hand.push_back(LmCard("Atsushi, the Blazing Sky", 20));
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(LmCard("Mountain", 60 + k)); }
    s.players[0].library.push_back(LmCard("Concordant Crossroads", 70));
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(LmCard("Mountain", 80 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(LmCard("Plains", 100900 + k)); }
    REQUIRE(s.scripted_upkeep_tutor < 0);

    GameState up = s;
    for (Permanent& p : up.battlefield) { p.tapped = false; }
    const auto opts = GameEngine::UpkeepTutorOptions(up);
    int crossroads = -1;
    for (std::size_t i = 0; i < opts.size(); ++i)
    { if (opts[i].first == 42 && opts[i].second == "Concordant Crossroads") { crossroads = static_cast<int>(i); } }
    REQUIRE(crossroads > 0);

    GameState node = s;
    const int pin = TurnSolver::ChooseRealCrossingUpkeepTutor(node, 2, 5, nullptr, /*second_main=*/false);
    CHECK(pin == crossroads);
    CHECK(node.scripted_upkeep_tutor == crossroads);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(node));
    CHECK(std::any_of(node.players[0].hand.begin(), node.players[0].hand.end(),
                      [](const Card& c) { return c.m_name.str() == "Concordant Crossroads"; }));
    CHECK(LmFind(node, 42) == nullptr);   // the Grove was sacrificed at the upkeep

    GameState covered = s;
    covered.scripted_upkeep_tutor = 0;     // the committed line already decided this upkeep (hold)
    CHECK(TurnSolver::ChooseRealCrossingUpkeepTutor(covered, 2, 5, nullptr, false) == -2);
    CHECK(covered.scripted_upkeep_tutor == 0);

    GameState no_grove = s;
    no_grove.battlefield.erase(std::remove_if(no_grove.battlefield.begin(), no_grove.battlefield.end(),
                                              [](const Permanent& p) { return p.card.m_number == 42; }),
                               no_grove.battlefield.end());
    CHECK(TurnSolver::ChooseRealCrossingUpkeepTutor(no_grove, 2, 5, nullptr, false) == -2);
    CHECK(no_grove.scripted_upkeep_tutor < 0);
}

// The same lock with Force of Vigor hard cast after Enchanted Evening (USER 2026-12-20: *"we should be using it to
// destroy the best permanents when those are cast together"*): Llanowar Elves is no enchantment on the emission board,
// so before this change no target set could name it; after Evening it is one, and with Opalescence out the lands are
// gone, so only the SAME phase's float can pay the Force. The set naming the Elves must be on the menu, and the line
// must resolve. Without Evening in the line that set is folded (it would resolve on the emission board: nothing).
TEST_CASE("Lock mana float: Opalescence out, Enchanted Evening then Force of Vigor on a creature (EE provider)")
{
    static const EnchantedEveningProvider ee_prov;
    GameState s = LmBoard();
    s.m_provider = &ee_prov;
    s.players[0].hand.back() = LmCard("Force of Vigor", 31);   // EE + Force of Vigor (4 + 5 = 9)
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    INFO("plans:\n" << LmDump(plans));
    const std::string elves_pin = DestroyUpToArtEnchPin({ 100003 });
    std::optional<TurnSolver::Plan> line;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 2 || !p.land_to_play.empty()) { continue; }
        if (p.actions[0].card_name.str() == kLmEE && p.actions[1].card_name.str() == "Force of Vigor"
            && p.actions[1].tutor_target.str() == elves_pin) { line = p; }
    }
    for (const TurnSolver::Plan& p : plans)   // the folded shape: the Elves' set with no Evening in the line
    { CHECK_FALSE((p.actions.size() == 1 && p.actions[0].tutor_target.str() == elves_pin)); }
    REQUIRE(line.has_value());
    LmWorlds w;
    w.Run(s, *line);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK(LmFind(*g, 30) != nullptr);                 // Enchanted Evening resolved
        CHECK(LmCount(*g, 0, /*lands_only=*/true) == 0);  // our lands died to the lock
        CHECK(LmInGy(*g, 0, 31));                         // Force of Vigor resolved off the float
        CHECK(LmInGy(*g, 1, 100003));                     // ...and destroyed the Elves
        CHECK(LmCount(*g, 1) == 0);                       // their lands died to the lock
    }
}
