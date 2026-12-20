// Panharmonicon gaps, Flicker deferral items 4-6 (USER ruling 2026-12-20: "there is no way we can just keep running
// without addressing the problem"). A situation the engine does not double correctly is a HARD STOP the moment it can
// arise (EnterDoublerHardStop, SpellEffects.h), and a pending Aether Channeler record whose source leaves mid-drain
// still resolves (item 5, implemented). The stop aborts in production; the test hook makes it throw instead.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <stdexcept>
#include <string>

namespace
{

void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = Def(name).card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

struct StopThrown : std::runtime_error { using std::runtime_error::runtime_error; };
struct StopHook
{
    StopHook() { g_enter_doubler_stop_hook = [](const std::string& m) { throw StopThrown(m); }; }
    ~StopHook() { g_enter_doubler_stop_hook = nullptr; }
};

GameState Board()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.deck_has_enter_trigger_doubler = true;
    return s;
}

}   // namespace

TEST_CASE("EnterTriggerSentence: enter triggers found, statics and bracket notes ignored")
{
    CHECK(!EnterTriggerSentence("When this creature enters, you gain 5 life.").empty());
    CHECK(!EnterTriggerSentence("Flying\nWhenever another nontoken Dragon you control enters, create a token.").empty());
    CHECK(!EnterTriggerSentence("Soulbond (You may pair this creature with another unpaired creature when either "
                                "enters.)").empty());
    CHECK(EnterTriggerSentence("If an artifact or creature entering causes a triggered ability of a permanent you "
                               "control to trigger, that ability triggers an additional time.").empty());
    CHECK(EnterTriggerSentence("This land enters tapped. [When it enters, a note.]").empty());
    CHECK(EnterTriggerSentence("As this land enters, you may pay 2 life.").empty());
}

TEST_CASE("Doubler review: the Flicker 60 is reviewed; the item-4 cards are not")
{
    EnsureCardsLoaded();
    for (const char* n : { "Panharmonicon", "Thragtusk", "Wall of Blossoms", "Wall of Omens", "Acidic Slime",
                           "Reflector Mage", "Aether Channeler", "Azorius Chancery", "Birds of Paradise",
                           "Teleportation Circle", "Thassa, Deep-Dwelling", "Soulherder", "Venser, the Sojourner",
                           "Spara's Headquarters", "Breeding Pool", "Temple Garden", "Windswept Heath",
                           "Misty Rainforest", "Sunpetal Grove", "Hinterland Harbor", "Forest", "Island", "Plains" })
    {
        INFO(n);
        CHECK(Def(n).enter_doubler_reviewed);
    }
    for (const char* n : { "Dragon Tempest", "Scourge of Valkas", "Lathliss, Dragon Queen", "Puresteel Paladin",
                           "Silverblade Paladin", "Risen Reef", "Celes, Rune Knight", "Breaching Dragonstorm",
                           "Sigarda's Aid", "Amulet of Vigor", "Tourach, Dread Cantor", "Isochron Scepter",
                           "Extraplanar Lens", "Semblance Anvil", "Fleshbag Marauder", "Vexing Devil",
                           "Primeval Titan" })
    {
        INFO(n);
        CHECK(!Def(n).enter_doubler_reviewed);
        CHECK(!Def(n).enter_doubler_unreviewed_why.empty());
    }
}

TEST_CASE("Doubler net: an unreviewed watcher beside an own Panharmonicon stops at the next creature entry")
{
    EnsureCardsLoaded();
    StopHook hook;
    GameState s = Board();
    Put(s, "Panharmonicon", 1);
    Put(s, "Lathliss, Dragon Queen", 2);
    const int e = Put(s, "Wall of Blossoms", 3);
    CHECK_THROWS_AS(FireEtbWatchers(s, 0, e), StopThrown);
    CHECK_THROWS_AS(FireOwnEtbTriggers(s, 0, e), StopThrown);
}

TEST_CASE("Doubler net: no stop without a doubler, or when the doubler is the OTHER player's")
{
    EnsureCardsLoaded();
    StopHook hook;
    {
        GameState s = Board();
        Put(s, "Lathliss, Dragon Queen", 2);
        const int e = Put(s, "Birds of Paradise", 3);
        CHECK_NOTHROW(EnterDoublerReviewNet(s, s.battlefield[static_cast<std::size_t>(e)]));
    }
    {
        GameState s = Board();
        Put(s, "Panharmonicon", 1, /*controller=*/1);
        Put(s, "Lathliss, Dragon Queen", 2, /*controller=*/0);
        const int e = Put(s, "Birds of Paradise", 3);
        CHECK_NOTHROW(EnterDoublerReviewNet(s, s.battlefield[static_cast<std::size_t>(e)]));
    }
    {
        // A LAND entering is not covered by an artifact/creature doubler.
        GameState s = Board();
        Put(s, "Panharmonicon", 1);
        Put(s, "Lathliss, Dragon Queen", 2);
        const int e = Put(s, "Forest", 3);
        CHECK_NOTHROW(EnterDoublerReviewNet(s, s.battlefield[static_cast<std::size_t>(e)]));
    }
}

TEST_CASE("Doubler net: an unreviewed ENTRANT (own ETB outside the wrapper) stops")
{
    EnsureCardsLoaded();
    StopHook hook;
    GameState s = Board();
    Put(s, "Panharmonicon", 1);
    const int e = Put(s, "Isochron Scepter", 2);   // imprint: instance 0 only
    CHECK_THROWS_AS(EnterDoublerReviewNet(s, s.battlefield[static_cast<std::size_t>(e)]), StopThrown);
}

TEST_CASE("Item 6: a cast-pinned tutor/name choice on a doubled entry stops; undoubled it does not")
{
    EnsureCardsLoaded();
    StopHook hook;
    {
        GameState s = Board();
        Put(s, "Panharmonicon", 1);
        const int e = Put(s, "Thragtusk", 2);
        CHECK_THROWS_AS(FireOwnEtbTriggers(s, 0, e, "Forest"), StopThrown);
    }
    {
        GameState s = Board();
        const int e = Put(s, "Thragtusk", 2);
        CHECK_NOTHROW(FireOwnEtbTriggers(s, 0, e, "Forest"));
        CHECK(s.players[0].life == gamesetup::StartingLife() + 5);
    }
    {
        GameState s = Board();
        Put(s, "Panharmonicon", 1);
        const int e = Put(s, "Thragtusk", 2);
        CHECK_NOTHROW(FireOwnEtbTriggers(s, 0, e));
        CHECK(s.players[0].life == gamesetup::StartingLife() + 10);   // doubled, reviewed
    }
}

TEST_CASE("Item 5 (implemented): a Channeler record whose source leaves MID-DRAIN still resolves")
{
    EnsureCardsLoaded();
    GameState s = Board();
    for (int i = 0; i < 10; ++i)
    {
        Card c = Def("Forest").card;
        c.m_number = 500 + i;
        s.players[0].library.push_back(c);
    }
    Put(s, "Panharmonicon", 1);
    Put(s, "Aether Channeler", 10);
    Put(s, "Aether Channeler", 20);
    const CardDefinition* ch = &Def("Aether Channeler");
    // Channeler 10's one record bounces Channeler 20 (human choosers: the full legal set); 20's two records (its
    // Panharmonicon instances) then resolve without their source and each draws.
    int calls = 0;
    AttackModeChooser mode = [&calls](const GameState&, int, const std::string&, int) { return calls++ == 0 ? 1 : 2; };
    LoyaltyTargetChooser target = [](const GameState& st, int, const std::string&, const std::string&,
                                     const std::vector<int>& legal, int)
    {
        for (std::size_t i = 0; i < legal.size(); ++i)
        { if (st.battlefield[static_cast<std::size_t>(legal[i])].card.m_number == 20) { return static_cast<int>(i); } }
        return 0;
    };
    g_play_attack_mode_chooser = &mode;
    g_play_loyalty_chooser     = &target;
    g_pending_etb_bounces.clear();
    g_pending_etb_bounces.push_back(PendingEtbBounce{ 0, 10, ch, 0, true, 1 });
    g_pending_etb_bounces.push_back(PendingEtbBounce{ 0, 20, ch, 0, true, 2 });
    g_pending_etb_bounces.push_back(PendingEtbBounce{ 0, 20, ch, 1, true, 2 });
    const std::size_t hand0 = s.players[0].hand.size();
    DrainPendingEtbBounces(s);
    g_play_attack_mode_chooser = nullptr;
    g_play_loyalty_chooser     = nullptr;
    bool twenty_on_bf = false;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == 20) { twenty_on_bf = true; } }
    CHECK(!twenty_on_bf);
    CHECK(calls == 3);                                  // all three instances chose a mode
    CHECK(s.players[0].hand.size() == hand0 + 3);       // the bounced Channeler + two draws
    CHECK(g_pending_etb_bounces.empty());
}

TEST_CASE("Item 5: a record whose source was already gone when the drain started is still dropped (stale)")
{
    EnsureCardsLoaded();
    GameState s = Board();
    Put(s, "Panharmonicon", 1);
    const CardDefinition* ch = &Def("Aether Channeler");
    int calls = 0;
    AttackModeChooser mode = [&calls](const GameState&, int, const std::string&, int) { ++calls; return 2; };
    g_play_attack_mode_chooser = &mode;
    g_pending_etb_bounces.clear();
    g_pending_etb_bounces.push_back(PendingEtbBounce{ 0, 77, ch, 0, true, 1 });
    DrainPendingEtbBounces(s);
    g_play_attack_mode_chooser = nullptr;
    CHECK(calls == 0);
}
