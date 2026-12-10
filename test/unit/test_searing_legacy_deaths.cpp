// Delayed death damage delivery and callback-safe life-gain trigger payloads.
#include <doctest/doctest.h>
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

namespace
{
constexpr const char* kLegacyLock = "Legacy death animated lock fixture";
constexpr const char* kWatcherA = "Death callback watcher A fixture";
constexpr const char* kWatcherB = "Death callback watcher B fixture";
void LegacyLoad()
{
    static const bool once = [] {
        auto& db = CardDatabase::Instance();
        db.LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        REQUIRE(db.Lookup("Forest") != nullptr);
        const CardDefinition forest = *db.Lookup("Forest");
        db.Register(kLegacyLock, [forest] {
            CardDefinition d = forest;
            d.card.m_name = kLegacyLock; d.card.RehashName(); d.card.m_def = nullptr;
            d.params.controller_life_cant_change = true;
            return d;
        });
        REQUIRE(db.Lookup("Arbor Elf") != nullptr);
        const CardDefinition elf = *db.Lookup("Arbor Elf");
        for (const char* name : {kWatcherA, kWatcherB})
        {
            db.Register(name, [elf, name] {
                CardDefinition d = elf;
                d.card.m_name = name; d.card.RehashName(); d.card.m_def = nullptr;
                d.card.m_subtypes.clear(); d.card.m_subtypes.push_back("Goblin");
                d.params = CardParams{};
                d.params.own_creature_dies_lifegain = 1;
                return d;
            });
        }
        return true;
    }();
    REQUIRE(once);
}
GameState LegacyBoard()
{
    LegacyLoad();
    GameState s; s.active_player_index = 0;
    s.phase = Phase::PreCombatMain; s.step = Step::MainPhase; s.next_token_number = 1000;
    s.players[0].life = s.players[1].life = 20;
    return s;
}
int LegacyPut(GameState& s, const char* name, int number, int controller = 0)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Permanent p; p.card = d->card; p.card.m_number = number;
    p.controller_index = controller; p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
void AnimatedPending(Permanent& p)
{ p.is_animated = true; p.pending_death_trigger = 3; }
int LegacyFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[i].card.m_number == number) { return i; } }
    return -1;
}
struct LegacyChoosers
{
    XValueChooser x;
    BounceChooser sacrifice;
    XValueChooser* old_x = g_play_x_value_chooser;
    BounceChooser* old_sac = g_play_sacrifice_chooser;
    int x_calls = 0;
    explicit LegacyChoosers(GameState& state, int victim)
    {
        // Deliberately inject a legal mana activation in the live chooser callback. The
        // ordinary auto-fodder payer rejects valuable deaths, so this is a callback-
        // mutation/LKI unit test, not a claim that that payer auto-eats Mogg today.
        x = [this, &state, victim](const GameState&, int, const std::string&, int, int, int, int) {
            if (++x_calls != 1) { return 0; }
            ApplySacForMana(state, 0, 12, "R", 1, victim);
            return 1;
        };
        sacrifice = [victim](const GameState& s, int, const std::string&, const std::vector<int>& legal, int dflt) {
            for (int j = 0; j < static_cast<int>(legal.size()); ++j)
            { if (s.battlefield[legal[j]].card.m_number == victim) { return j; } }
            return dflt;
        };
        g_play_x_value_chooser = &x; g_play_sacrifice_chooser = &sacrifice;
    }
    ~LegacyChoosers() { g_play_x_value_chooser = old_x; g_play_sacrifice_chooser = old_sac; }
};
}

TEST_CASE("Legacy pending death: all animated enchantment locks leave before delayed damage")
{
    GameState s = LegacyBoard();
    for (int n : {71, 72})
    {
        const int i = LegacyPut(s, kLegacyLock, n, 1);
        s.battlefield[i].card.AddType(CardType::Enchantment);
        AnimatedPending(s.battlefield[i]);
    }
    DestroyAllEnchantments(s);
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 14); // neither last-lock victim shields the other's event
    CHECK(s.players[1].graveyard.size() == 2);
    CHECK(s.opponent_lost_life_this_turn);
}

TEST_CASE("Legacy pending death: destruction immunity, exile replacement, and current type")
{
    GameState s = LegacyBoard();
    const int i = LegacyPut(s, kLegacyLock, 71, 1);
    Permanent& p = s.battlefield[i];
    p.card.AddType(CardType::Enchantment); AnimatedPending(p);
    SUBCASE("indestructible means no death")
    {
        p.temp_indestructible = true;
        DestroyAllEnchantments(s);
        REQUIRE(s.battlefield.size() == 1);
        CHECK(s.battlefield.front().pending_death_trigger == 3);
        CHECK(s.players[1].graveyard.empty()); CHECK(s.players[1].life == 20);
    }
    SUBCASE("Unearth exiles without death")
    {
        p.unearthed = true; DestroyAllEnchantments(s);
        CHECK(s.battlefield.empty()); CHECK(s.exile.size() == 1);
        CHECK(s.players[1].graveyard.empty()); CHECK(s.players[1].life == 20);
    }
    SUBCASE("stopped being a creature before graveyard move")
    {
        p.is_animated = false; DestroyAllEnchantments(s);
        CHECK(s.battlefield.empty()); CHECK(s.players[1].graveyard.size() == 1);
        CHECK(s.players[1].life == 20); // stale pending scalar is not a death
    }
}

TEST_CASE("Legacy pending death: animated land sacrifices use controller and real owner")
{
    GameState s = LegacyBoard();
    const int i = LegacyPut(s, kLegacyLock, 71);
    AnimatedPending(s.battlefield[i]); s.battlefield[i].owner_index = 1;
    SUBCASE("genuine sacrifice")
    {
        SacrificeLandAt(s, 0, i);
        CHECK(s.players[0].life == 17); CHECK(s.players[1].life == 20);
        REQUIRE(s.players[1].graveyard.size() == 1);
        CHECK(s.players[1].graveyard.front().m_number == 71);
    }
    SUBCASE("Unearth replacement")
    {
        s.battlefield[i].unearthed = true;
        SacrificeLandAt(s, 0, i);
        CHECK(s.players[0].life == 20); CHECK(s.players[1].graveyard.empty());
        CHECK(s.exile.size() == 1);
    }
    CHECK(s.battlefield.empty());
}

TEST_CASE("Death callback: injected Well chooser Prospector mutation preserves payloads")
{
    GameState s = LegacyBoard();
    LegacyPut(s, "Mogg War Marshal", 11);
    LegacyPut(s, "Skirk Prospector", 12);
    LegacyPut(s, kWatcherA, 13);
    LegacyPut(s, kWatcherB, 14);
    LegacyPut(s, "Well of Lost Dreams", 15);
    Card draw = CardDatabase::Instance().Lookup("Forest")->card;
    draw.m_number = 91; s.players[0].library.push_back(draw);
    s.floating_mana.colorless = 1; // make the first Well prompt independently affordable
    const std::vector<int> prefiltered{2, 3};
    SUBCASE("one erase plus one token keeps size equal; both original gains resolve")
    {
        LegacyChoosers choices(s, 11);
        FireCreatureDiesWatchers(s, 0, &prefiltered);
        CHECK(LegacyFind(s, 11) < 0);
        CHECK(s.battlefield.size() == 5); // Mogg's one death token replaces its body
        CHECK(s.players[0].life == 24); // outer two + nested Mogg-death two
        CHECK(s.players[0].hand.size() == 1);
        CHECK(choices.x_calls >= 1);
    }
    SUBCASE("an already-triggered source removed during payment still resolves")
    {
        LegacyChoosers choices(s, 14);
        FireCreatureDiesWatchers(s, 0, &prefiltered);
        CHECK(LegacyFind(s, 14) < 0);
        CHECK(s.players[0].life == 23); // outer A+B, nested own-death A only
        CHECK(s.players[0].hand.size() == 1);
    }
}
