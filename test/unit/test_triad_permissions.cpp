#include <doctest/doctest.h>
#include "core/TriadPermissions.h"
#include "core/CardOrigins.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"

namespace
{
Card TriadCard(const char* name, int number)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    // Deliberately use the production placeholder shape: characteristics must come
    // from the definition, not the empty mana cost of a library placeholder.
    Card card;
    card.Rename(name);
    card.m_number = number;
    return card;
}
StackEntry TriadTrigger()
{
    StackEntry trigger;
    trigger.type = StackEntry::EntryType::Triggered;
    trigger.trigger_kind = StackEntry::TriggerKind::UpkeepTriad;
    trigger.controller_index = 0;
    trigger.source = TriadCard("Platinum Emperion", 41);
    return trigger;
}
void ResolveTriad(GameState& s, const StackEntry& trigger)
{
    const auto* def = CardDatabase::Instance().LookupCached(trigger.source);
    REQUIRE(def != nullptr);
    EffectHandler handler;
    REQUIRE(handler.Resolve(s, trigger, *def));
}
}

TEST_CASE("Triad permission: strict mana value comparison and independent opponent heads")
{
    GameState s;
    s.turn_number = 4;
    s.opponent2_slot = 0;
    s.players[0].library.push_back(TriadCard("Platinum Emperion", 7)); // MV8
    s.players[1].library.push_back(TriadCard("Terastodon", 100007));  // equal MV8
    s.opponent2_library.push_back(TriadCard("Forest", 110007));     // MV0
    ResolveTriad(s, TriadTrigger());
    REQUIRE(s.exile.size() == 3);
    CHECK(s.players[0].library.empty());
    CHECK(s.players[1].library.empty());
    CHECK(s.opponent2_library.empty());
    CHECK_FALSE(s.opponent_decked);
    CHECK_FALSE(s.player_lost_on_draw);
    CHECK(ExilePermissionFor(s, 0, 7) != nullptr);
    CHECK(ExilePermissionFor(s, 0, 100007) == nullptr);
    CHECK(ExilePermissionFor(s, 0, 110007) != nullptr);
    CHECK(ExilePermissionFor(s, 1, 110007) == nullptr);
    CHECK(s.exile[0].m_origin_head == Card::OriginHead::Player0);
    CHECK(s.exile[1].m_origin_head == Card::OriginHead::Player1);
    CHECK(s.exile[2].m_origin_head == Card::OriginHead::Opponent2);
    for (const Card& c : s.exile) { CHECK_FALSE(c.IsTokenCard()); }
}

TEST_CASE("Triad permission: own land is playable and foreign land is not strictly lower")
{
    GameState s;
    s.players[0].library.push_back(TriadCard("Forest", 4));
    s.players[1].library.push_back(TriadCard("Forest", 100004));
    ResolveTriad(s, TriadTrigger());
    CHECK(ExilePermissionFor(s, 0, 4) != nullptr);
    CHECK(ExilePermissionFor(s, 0, 100004) == nullptr);
}

TEST_CASE("Triad permission: empty own library still exiles both opponents without permissions")
{
    GameState s;
    s.opponent2_slot = 0;
    s.players[1].library.push_back(TriadCard("Arbor Elf", 100009));
    s.opponent2_library.push_back(TriadCard("Forest", 110009));
    ResolveTriad(s, TriadTrigger());
    CHECK(s.exile.size() == 2);
    CHECK(s.exile_play_permissions.empty());
    CHECK_FALSE(s.player_lost_on_draw);
    CHECK_FALSE(s.opponent_decked);
    ResolveTriad(s, TriadTrigger()); // all empty is still not a draw loss
    CHECK(s.exile.size() == 2);
    CHECK_FALSE(s.opponent_decked);
}

TEST_CASE("Triad permission: queued physical sources survive departure and use current tops")
{
    GameState s;
    CardDefinition draft = *CardDatabase::Instance().LookupCached(TriadCard("Platinum Emperion", 1));
    draft.params.upkeep_triad_exile_free_play = true;
    for (int number : {51, 52})
    {
        Permanent p;
        p.card = draft.card;
        p.card.m_def = &draft;
        p.card.m_number = number;
        p.controller_index = 0;
        s.battlefield.push_back(p);
    }
    QueueTriadUpkeepTriggers(s);
    REQUIRE(s.stack.size() == 2);
    CHECK(s.stack[0].source.m_number == 51);
    CHECK(s.stack[1].source.m_number == 52);
    s.battlefield.clear(); // neither trigger needs its source to remain
    s.players[0].library.push_back(TriadCard("Forest", 11));
    s.players[0].library.push_back(TriadCard("Arbor Elf", 12));
    auto first = s.stack.back(); s.stack.pop_back();
    ResolveTriad(s, first);
    // A response between pending triggers changes the next current top. This
    // transition is independent of the future human/search priority host.
    s.players[0].library.insert(s.players[0].library.begin(), TriadCard("Terastodon", 13));
    auto second = s.stack.back(); s.stack.pop_back();
    ResolveTriad(s, second);
    REQUIRE(s.exile.size() == 2);
    CHECK(s.exile[0].m_number == 11);
    CHECK(s.exile[1].m_number == 13);
    CHECK(s.players[0].library.front().m_number == 12);
}

TEST_CASE("Triad permission: expiry keeps exile cards and absent objects have no permission")
{
    GameState s;
    s.players[0].library.push_back(TriadCard("Arbor Elf", 17));
    ResolveTriad(s, TriadTrigger());
    REQUIRE(ExilePermissionFor(s, 0, 17) != nullptr);
    GameState later = s;
    ++later.turn_number;
    CHECK(ExilePermissionFor(later, 0, 17) == nullptr);
    GameState extra = s;
    ++extra.extra_turns_taken;
    CHECK(ExilePermissionFor(extra, 0, 17) == nullptr);
    const auto taken = TakePermittedExileCard(s, 0, 17);
    REQUIRE(taken.has_value());
    CHECK(s.exile.empty());
    CHECK(s.exile_play_permissions.empty());
    s.exile.push_back(*taken); // same physical ID, new exile object, no old permission
    CHECK(ExilePermissionFor(s, 0, 17) == nullptr);
    ExpireExilePlayPermissions(later);
    CHECK(later.exile_play_permissions.empty());
    REQUIRE(later.exile.size() == 1);
    CHECK(later.exile.front().m_number == 17);
}

TEST_CASE("Triad identity: ownership and permission lifetime cannot share a future state")
{
    auto key = [](const GameState& state)
    {
        std::vector<std::uint64_t> fields;
        FoldTriadRulesState(state, [&](std::uint64_t v) { fields.push_back(v); });
        return fields;
    };
    GameState s;
    CHECK(key(s).empty()); // untouched decks return before any zone walk
    s.players[0].library.push_back(TriadCard("Arbor Elf", 27));
    ResolveTriad(s, TriadTrigger());
    GameState other = s;
    other.exile.front().m_origin_head = Card::OriginHead::Opponent2;
    CHECK(key(s) != key(other));
    other = s;
    ++other.exile_play_permissions.front().expiry_turn_seq;
    CHECK(key(s) != key(other));
    other = s;
    other.exile_play_permissions.front().caster_index = 1;
    CHECK(key(s) != key(other));
    other = s;
    other.exile_play_permissions.front().mana_cost_waived = false;
    CHECK(key(s) != key(other));
    s.opponent2_slot = 0;
    s.opponent2_library.push_back(TriadCard("Forest", 110027));
    s.opponent2_library.push_back(TriadCard("Terastodon", 110028));
    other = s;
    std::swap(other.opponent2_library[0], other.opponent2_library[1]);
    CHECK(key(s) != key(other));
    // The sticky gate makes the same order observable before the first trigger,
    // while a future Triad is still in its deck (setup is responsible for arming it).
    s.exile.clear(); s.exile_play_permissions.clear();
    other = s;
    std::swap(other.opponent2_library[0], other.opponent2_library[1]);
    CHECK(key(s) != key(other));
    other = s;
    other.opponent2_graveyard.push_back(TriadCard("Arbor Elf", 110029));
    CHECK(key(s) != key(other));
}
