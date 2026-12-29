// SET8 FIX GROUP "wwh" (logs/duel/s8fix-wwh.md): World War Hulk chapter I's freed creature is a real CAST.
//   * wwh-1 (S8__Cyclone__Stompy__02 seq 28-30, S8__Stompy__Cyclone__02 seq 51-52): the freed creature used to be PUT
//     inside the Saga's resolution, so the other side never got a window to counter it. Now CastSagaFreedCreature runs
//     the cast bookkeeping in every world and, on a duel side's REAL state (duelhook::t_real), opens the other side's
//     AfterCast window (and the EtbTrigger window for a creature with its own enters trigger) before it resolves. A
//     counter moves the card and the creature never enters; the permission is spent with it.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& WDef(const std::string& name)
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
Card WCard(const std::string& name, int number)
{
    Card c = WDef(name).card;
    c.m_number = number;
    return c;
}
// Our main phase with World War Hulk on the battlefield and one red/green creature in hand (Fyndhorn Elves: no enters
// trigger, so only the AfterCast window opens for it).
GameState HulkBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(WCard("Forest", 900 + k)); }
    for (int k = 0; k < 6; ++k) { s.players[1].library.push_back(WCard("Island", 100900 + k)); }
    Permanent hulk;
    hulk.card = WCard("World War Hulk", 60);
    hulk.controller_index = hulk.owner_index = 0;
    hulk.lore_counters = 1;
    s.battlefield.push_back(hulk);
    s.players[0].hand.push_back(WCard("Fyndhorn Elves", 70));
    return s;
}
bool OnBattlefield(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [number](const Permanent& p) { return p.card.m_number == number; });
}
bool InHand(const GameState& s, int number)
{
    return std::any_of(s.players[0].hand.begin(), s.players[0].hand.end(),
                       [number](const Card& c) { return c.m_number == number; });
}

// The window recorder: what the engine opened, and whether to counter (Remand: the spell back to its owner's hand).
std::vector<duelhook::Window> g_windows;
std::vector<std::string> g_spells;
bool g_counter = false;
bool g_hand_had_spell = false;   // at the window, the cast card was already out of the hand (it is on the stack)
bool Recorder(GameState& s, duelhook::PrioritySite& site)
{
    g_windows.push_back(site.window);
    if (site.spell != nullptr)
    {
        g_spells.push_back(site.spell->source.m_name.str());
        g_hand_had_spell = g_hand_had_spell || InHand(s, site.spell->source.m_number);
    }
    if (g_counter && site.window == duelhook::Window::AfterCast && site.spell != nullptr)
    {
        (void)ctrlinject::MoveCounteredSpell(s, *site.spell, /*dest=*/1);   // Remand: to its owner's hand
        site.countered = true;
        return true;
    }
    return false;
}
struct HookScope
{
    explicit HookScope(const GameState* real, bool counter)
    {
        g_windows.clear();
        g_spells.clear();
        g_counter = counter;
        g_hand_had_spell = false;
        duelhook::t_priority = &Recorder;
        duelhook::t_real = real;
        duelhook::t_resolution_changed = false;
    }
    ~HookScope()
    {
        duelhook::t_priority = nullptr;
        duelhook::t_real = nullptr;
        duelhook::t_resolution_changed = false;
        duelhook::t_turn_over = false;
        g_counter = false;
    }
};
}  // namespace

TEST_CASE("s8fix wwh-1: outside a duel the freed creature is cast (counted) and enters")
{
    GameState s = HulkBoard();
    const int cast0 = s.spells_cast_this_turn;
    const int mv0 = s.mv_cast_this_turn;
    FireSagaChapter(s, 0, WDef("World War Hulk"), 1);
    CHECK(OnBattlefield(s, 70));
    CHECK_FALSE(InHand(s, 70));
    CHECK(s.spells_cast_this_turn == cast0 + 1);   // a free cast IS a cast (CR 601.2)
    CHECK(s.mv_cast_this_turn == mv0 + WDef("Fyndhorn Elves").card.m_mana_cost.ManaValue());
}

TEST_CASE("s8fix wwh-1: on a duel side's real state the other side gets the AfterCast window and may counter it")
{
    GameState s = HulkBoard();
    {
        HookScope hook(&s, /*counter=*/true);
        FireSagaChapter(s, 0, WDef("World War Hulk"), 1);
        REQUIRE(g_windows.size() == 1);
        CHECK(g_windows[0] == duelhook::Window::AfterCast);
        CHECK(g_spells[0] == "Fyndhorn Elves");
        CHECK_FALSE(g_hand_had_spell);                 // on the stack, not in the hand, while the window is open
        CHECK(duelhook::t_resolution_changed);          // the executor's committed line is stale
        CHECK_FALSE(OnBattlefield(s, 70));              // countered: it never enters
        CHECK(InHand(s, 70));                           // Remand returned it
        CHECK(std::count_if(s.players[0].hand.begin(), s.players[0].hand.end(),
                            [](const Card& c) { return c.m_number == 70; }) == 1);
        CHECK(s.spells_cast_this_turn == 1);            // it was cast: the chapter-I permission is spent with it
    }
}

TEST_CASE("s8fix wwh-1: an unanswered window lets the freed creature resolve")
{
    GameState s = HulkBoard();
    HookScope hook(&s, /*counter=*/false);
    FireSagaChapter(s, 0, WDef("World War Hulk"), 1);
    REQUIRE(g_windows.size() == 1);
    CHECK(g_windows[0] == duelhook::Window::AfterCast);
    CHECK_FALSE(duelhook::t_resolution_changed);
    CHECK(OnBattlefield(s, 70));
    CHECK_FALSE(InHand(s, 70));
}

TEST_CASE("s8fix wwh-1: a search or rollout copy never opens the window (t_real is another state)")
{
    GameState real = HulkBoard();
    GameState copy = real;
    HookScope hook(&real, /*counter=*/true);
    FireSagaChapter(copy, 0, WDef("World War Hulk"), 1);
    CHECK(g_windows.empty());
    CHECK(OnBattlefield(copy, 70));
    CHECK(copy.spells_cast_this_turn == 1);   // the bookkeeping is lockstep in every world
}

TEST_CASE("s8fix wwh-1: a creature that cannot be cast is not cast free (the permission goes unused)")
{
    GameState s = HulkBoard();
    s.casts_remaining_this_turn = 0;   // a spent cast allowance
    FireSagaChapter(s, 0, WDef("World War Hulk"), 1);
    CHECK_FALSE(OnBattlefield(s, 70));
    CHECK(InHand(s, 70));
    CHECK(s.spells_cast_this_turn == 0);
}
