// DUEL WP10a (docs/design/duel-audit-round2.md WP10, round-1 gap E2): the generalised non-active-side windows.
//   * The engine opens a window (core/DuelResponseHooks.h t_priority) at the beginning of combat, after attackers, after
//     blockers, at the end step and after each cast, on a duel side's real turn only. A hook that does nothing leaves
//     the game exactly as it was.
//   * After a window changed the board the engine re-finds the attackers by card number; a blocker that left keeps its
//     attacker blocked (CR 509.1h / 506.4); a countered spell never resolves.
//   * (The generic search's units -- pass always offered and winning every tie, the active side's worst answer, race
//     ties -- moved with SearchResponse's deletion to test_w3_r45.cpp, on the exchange: W3-R45 / R5.)
//   * Every duel provider carries the menu interface, empty by default (no window opens).
//   * A taken response that leaves a player at 0 or less life ends the game at once (CR 704.5a), not at the end of
//     the turn: nothing more of the turn is played.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/MulliganProfile.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/duel/GoblinsDuel.h"
#include "ai/duel/DuelResponse.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "mtg_test_seam.h"
#include "runner/GoldFishRunner.h"

#include <memory>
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
    REQUIRE(loaded);
}

Permanent& Body(GameState& s, const std::string& name, int number, int power, int toughness, int controller = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

void Erase(GameState& s, int number)
{
    const int i = Find(s, number);
    REQUIRE(i >= 0);
    s.exile.push_back(s.battlefield[static_cast<std::size_t>(i)].card);
    s.battlefield.erase(s.battlefield.begin() + i);
}

// The recording hook (a plain function pointer: state in statics).
struct Seen
{
    duelhook::Window w;
    int turn;
    int atk;          // attackers handed to the window (combat windows)
    int rows;         // block rows handed to the window (after blockers)
    int spell;        // the spell's card number (after cast)
    bool spell_ok;    // the spell is the active player's, a non-copy, and off the stack
};
std::vector<Seen> g_seen;
int g_upkeep_seen = 0;
std::vector<bool> g_damage_steps;
int g_utvara_points = 0;
int g_attack_priority_points = 0;
int g_declared_recount = -1;
const GameState* g_real = nullptr;   // the windows open on the REAL state only (the driver's hook checks the same)
bool Record(GameState& s, duelhook::PrioritySite& site)
{
    if (&s != g_real) { return false; }
    if (site.kind == duelhook::PrioritySite::Kind::Upkeep)
    {
        CHECK(s.step == Step::Upkeep);
        ++g_upkeep_seen;
        return false;
    }
    if (site.kind == duelhook::PrioritySite::Kind::CombatDamage)
    {
        CHECK(s.step == Step::CombatDamage);
        g_damage_steps.push_back(site.first_strike_step);
        return false;
    }
    Seen e{ site.window, s.turn_number, site.atk_idx != nullptr ? static_cast<int>(site.atk_idx->size()) : -1,
            site.blocks != nullptr ? static_cast<int>(site.blocks->size()) : -1,
            site.spell != nullptr ? site.spell->source.m_number : 0, true };
    if (site.spell != nullptr)
    {
        e.spell_ok = site.spell->controller_index == s.active_player_index && !site.spell->is_copy;
        for (const StackEntry& q : s.stack) { if (&q == site.spell) { e.spell_ok = false; } }
    }
    g_seen.push_back(e);
    return false;
}

GameState StompyGame(AIEngine& ai, GameEngine& eng)
{
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    GameState st = GoldFishRunner::SetupGame(d, 11, 0);
    GoldFishRunner::PopulateOpponentSpawns(st, 0);
    (void)ai;
    eng.BeginDuelGame(st, 15);
    duel::PrepareDuelState(st);
    return st;
}

std::string Sig(const GameState& s)
{
    std::string out = std::to_string(s.turn_number) + "|" + std::to_string(s.players[0].life) + "|"
                    + std::to_string(s.players[1].life) + "|";
    for (const Permanent& p : s.battlefield) { out += p.card.m_name.str() + (p.tapped ? "T" : "") + ","; }
    out += "|";
    for (const Card& c : s.players[0].hand) { out += c.m_name.str() + ","; }
    out += "|";
    for (const Card& c : s.players[0].graveyard) { out += c.m_name.str() + ","; }
    return out;
}
}  // namespace

TEST_CASE("Duel S1: Utvara attack tokens survive source or attacker removal after declaration")
{
    Load();
    const CardDefinition* utvara = CardDatabase::Instance().Lookup("Utvara Hellkite");
    const CardDefinition* dragon = CardDatabase::Instance().Lookup("Glorybringer");
    REQUIRE(utvara != nullptr);
    REQUIRE(dragon != nullptr);
    auto put = [](GameState& s, const CardDefinition& d, int number)
    {
        Permanent p;
        p.card = d.card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(std::move(p));
    };
    GameState declared = Fresh();
    put(declared, *utvara, 11);  // nonattacking watcher, before the attacker in battlefield order
    put(declared, *dragon, 12);
    const std::vector<int> attackers{ 1 };
    const auto captured = CaptureUtvaraAttackTriggers(declared, 0, attackers);
    REQUIRE(captured.size() == 1);
    CHECK(captured[0].source.m_number == 11);
    CHECK(captured[0].attacker_number == 12);
    CHECK(captured[0].controller == 0);
    CHECK(captured[0].token_count == 1);

    GameState two_attacks = declared;
    put(two_attacks, *dragon, 13);
    const auto two_triggers = CaptureUtvaraAttackTriggers(two_attacks, 0, { 1, 2 });
    REQUIRE(two_triggers.size() == 2);  // one stack object per attacking Dragon
    CHECK(two_triggers[0].attacker_number == 12);
    CHECK(two_triggers[1].attacker_number == 13);

    for (int removed : { 11, 12 })
    {
        GameState s = declared;
        Erase(s, removed);  // the old battlefield index may now be stale
        FireUtvaraAttackTokens(s, 0, attackers, &captured);
        REQUIRE(s.battlefield.size() == 2);
        const Permanent& token = s.battlefield.back();
        CHECK(token.card.m_power == 6);
        CHECK(token.card.m_toughness == 6);
        CHECK(CardHasSubtype(token.card, "Dragon"));
        CHECK_FALSE(token.tapped);
    }

    GameState late = Fresh();
    put(late, *dragon, 12);
    const auto no_watcher = CaptureUtvaraAttackTriggers(late, 0, { 0 });
    CHECK(no_watcher.empty());
    put(late, *utvara, 11);  // entered after declaration: no retroactive attack trigger
    FireUtvaraAttackTokens(late, 0, { 0 }, &no_watcher);
    CHECK(late.battlefield.size() == 2);
}

TEST_CASE("Duel S1: Utvara opens one declaration trigger point per Dragon and survives a response")
{
    Load();
    const CardDefinition* utvara = CardDatabase::Instance().Lookup("Utvara Hellkite");
    const CardDefinition* dragon = CardDatabase::Instance().Lookup("Glorybringer");
    REQUIRE(utvara != nullptr);
    REQUIRE(dragon != nullptr);
    GameState s = Fresh();
    auto put = [](GameState& state, const CardDefinition& d, int number)
    {
        Permanent p;
        p.card = d.card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, *utvara, 11);
    put(s, *dragon, 12);
    put(s, *dragon, 13);
    const std::vector<int> declared{Find(s, 12), Find(s, 13)};
    const auto triggers = CaptureUtvaraAttackTriggers(s, 0, declared);
    REQUIRE(triggers.size() == 2);
    g_utvara_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->type == StackEntry::EntryType::Triggered);
        CHECK(site.object->source.m_number == 11);
        CHECK(site.object->controller_index == 0);
        CHECK(site.object->targets.empty());
        ++g_utvara_points;
        if (g_utvara_points == 1)
        {
            Erase(state, 11);
            Erase(state, 12);
            return true;
        }
        return false;
    };
    const bool changed = FireUtvaraAttackTokens(s, 0, declared, &triggers);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK_FALSE(duelhook::TurnOver());
    CHECK(g_utvara_points == 2);
    REQUIRE(s.battlefield.size() == 3);
    std::vector<int> live_attackers = declared;
    int live_declared_n = 2;
    duelhook::RefindAttackers(s, { 12, 13 }, live_declared_n, live_attackers, live_declared_n);
    REQUIRE(live_attackers.size() == 1);
    CHECK(live_attackers[0] == 0);
    CHECK(live_declared_n == 1);
    for (std::size_t i = 1; i < s.battlefield.size(); ++i)
    {
        CHECK(s.battlefield[i].card.m_power == 6);
        CHECK(s.battlefield[i].card.m_toughness == 6);
        CHECK(CardHasSubtype(s.battlefield[i].card, "Dragon"));
    }
}

TEST_CASE("Duel S1: combat damage opens one empty point per damage step")
{
    Load();
    for (bool first_strike : { false, true })
    {
        GameState s = Fresh();
        s.step = Step::CombatDamage;
        Body(s, "Attacker", 1, 2, 2);
        if (first_strike) { s.battlefield[0].card.AddKeyword(Keyword::FirstStrike); }
        Body(s, "Regular", 2, 3, 3);
        const std::vector<int> attackers{ 0, 1 };
        GameState plain = s;
        ResolveCombatDamage(plain, attackers, 0, false, 2);
        g_real = &s;
        g_damage_steps.clear();
        duelhook::t_priority = &Record;
        const CombatDamageResult result = ResolveCombatDamage(s, attackers, 0, false, 2);
        duelhook::t_priority = nullptr;
        g_real = nullptr;
        CHECK_FALSE(result.priority_changed);
        CHECK(s.players[1].life == plain.players[1].life);
        CHECK(s.players[1].life == 15);
        CHECK(Sig(s) == Sig(plain));
        const std::vector<bool> expected = first_strike ? std::vector<bool>{ true, false } : std::vector<bool>{ false };
        CHECK(g_damage_steps == expected);
    }
}

TEST_CASE("Duel S1: a first-strike response re-finds regular damage sources")
{
    Load();
    GameState s = Fresh();
    s.step = Step::CombatDamage;
    Body(s, "Bystander", 99, 1, 1);
    Body(s, "First", 1, 2, 2).card.AddKeyword(Keyword::FirstStrike);
    Body(s, "Regular", 2, 3, 3);
    const std::vector<int> attackers{ 1, 2 };
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::CombatDamage || !site.first_strike_step) { return false; }
        Erase(state, 99);   // shift both attacker indices before the regular step
        return true;
    };
    const CombatDamageResult result = ResolveCombatDamage(s, attackers, 0, true, 2);
    duelhook::t_priority = nullptr;
    CHECK(result.priority_changed);
    CHECK(s.players[1].life == 15);
    CHECK(Find(s, 99) < 0);
    CHECK(result.attacker_descs.size() == 2);
}

TEST_CASE("Duel S1: native cast trigger priority precedes spell priority and resolution")
{
    Load();
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Llanowar Elves");
    const CardDefinition* emrakul = CardDatabase::Instance().Lookup("Emrakul, the Aeons Torn");
    REQUIRE(elf != nullptr);
    REQUIRE(emrakul != nullptr);
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 5);
    GameEngine eng(ai);
    GameState s = Fresh();
    StackEntry spell;
    spell.type = StackEntry::EntryType::Spell;
    spell.source = elf->card;
    spell.source.m_number = 42;
    spell.controller_index = 0;
    s.stack.push_back(spell);
    StackEntry trigger;
    trigger.type = StackEntry::EntryType::Triggered;
    trigger.trigger_kind = StackEntry::TriggerKind::ExtraTurn;
    trigger.source = emrakul->card;
    trigger.source.m_number = 43;
    trigger.controller_index = 0;
    s.stack.push_back(trigger);
    GameState plain = s;
    MtgTestSeam::GeResolveStack(eng, plain);
    static int trigger_seen = 0, spell_seen = 0;
    trigger_seen = spell_seen = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind == duelhook::PrioritySite::Kind::CastTrigger)
        {
            REQUIRE(site.object != nullptr);
            CHECK(site.object->trigger_kind == StackEntry::TriggerKind::ExtraTurn);
            CHECK(site.object->source.m_number == 43);
            CHECK(state.stack.size() == 1);
            CHECK(state.pending_extra_turns == 0);
            ++trigger_seen;
        }
        else if (site.kind == duelhook::PrioritySite::Kind::Window && site.window == duelhook::Window::AfterCast)
        {
            REQUIRE(site.spell != nullptr);
            CHECK(site.spell->source.m_number == 42);
            CHECK(state.pending_extra_turns == 1);
            CHECK(trigger_seen == 1);
            ++spell_seen;
        }
        return false;
    };
    MtgTestSeam::GeResolveStack(eng, s);
    duelhook::t_priority = nullptr;
    CHECK(trigger_seen == 1);
    CHECK(spell_seen == 1);
    CHECK(s.pending_extra_turns == plain.pending_extra_turns);
    CHECK(s.pending_extra_turns == 1);
    CHECK(Sig(s) == Sig(plain));
    CHECK(Find(s, 42) >= 0);
}

TEST_CASE("Duel WP10a: the windows open at begin-combat, after attackers, at the end step and after each cast; an inert "
          "hook leaves the game unchanged")
{
    Load();
    const MulliganProfile prof = MulliganProfile::DefaultProfile();
    // The game without any hook.
    std::string plain;
    {
        AIEngine ai(prof, 1, 5);
        GameEngine eng(ai);
        GameState st = StompyGame(ai, eng);
        for (int t = 0; t < 4; ++t) { eng.RunDuelTurn(st); }
        plain = Sig(st);
    }
    // The same game with a hook that records every window and does nothing.
    AIEngine ai(prof, 1, 5);
    GameEngine eng(ai);
    GameState st = StompyGame(ai, eng);
    g_seen.clear();
    g_upkeep_seen = 0;
    g_real = &st;
    duelhook::t_priority = &Record;
    int casts = 0;
    for (int t = 0; t < 4; ++t)
    {
        eng.RunDuelTurn(st);
        casts += st.spells_cast_this_turn;
    }
    duelhook::t_priority = nullptr;
    CHECK(Sig(st) == plain);
    CHECK(g_upkeep_seen == 4);
    int begin = 0, after_atk = 0, end = 0, after_cast = 0, after_blk = 0;
    int last_turn = -1;
    bool order_ok = true, spell_ok = true;
    duelhook::Window prev = duelhook::Window::EndStep;
    for (const Seen& e : g_seen)
    {
        switch (e.w)
        {
            case duelhook::Window::BeginCombat: ++begin; break;
            case duelhook::Window::AfterAttackers: ++after_atk; order_ok = order_ok && prev == duelhook::Window::BeginCombat
                                                                          && e.atk > 0; break;
            case duelhook::Window::AfterBlockers: ++after_blk; break;
            case duelhook::Window::EndStep: ++end; break;
            case duelhook::Window::AfterCast: ++after_cast; spell_ok = spell_ok && e.spell_ok && e.spell != 0; break;
            case duelhook::Window::DrawStep: break;   // WP10d's window (its own unit: test_duel_wp10d.cpp)
        }
        if (e.w == duelhook::Window::BeginCombat) { order_ok = order_ok && e.turn != last_turn; last_turn = e.turn; }
        prev = e.w;
    }
    // Once per turn, except a turn that won in combat (the game ends there, CR 104.3a / 704.5a: no end step).
    INFO("opponent life " << st.players[1].life);
    CHECK(end + (OpponentHasLost(st) ? 1 : 0) == 4);
    CHECK(begin == 4);                  // one combat per turn
    CHECK(after_atk >= 1);              // Stompy attacked at least once in four turns
    CHECK(after_atk <= begin);
    CHECK(after_blk == after_atk);      // every combat with attackers reaches the declare-blockers step
    CHECK(after_cast >= 1);
    CHECK(after_cast <= casts);         // only cast spells (no copy, no ability), at most once each
    CHECK(order_ok);
    CHECK(spell_ok);
}

TEST_CASE("Duel WP10a: an after-attackers window that removes an attacker -- the engine re-finds the rest")
{
    Load();
    const MulliganProfile prof = MulliganProfile::DefaultProfile();
    AIEngine ai(prof, 1, 5);
    GameEngine eng(ai);
    GameState st = StompyGame(ai, eng);
    static int removed = 0;
    removed = 0;
    g_real = &st;
    duelhook::t_priority = [](GameState& s, duelhook::PrioritySite& site) -> bool
    {
        if (&s != g_real) { return false; }
        if (site.window != duelhook::Window::AfterAttackers || removed != 0 || site.atk_idx->empty()) { return false; }
        // Remove the LAST attacker (the engine re-finds the others by card number).
        const int last = s.battlefield[static_cast<std::size_t>(site.atk_idx->back())].card.m_number;
        removed = last;
        Erase(s, last);
        return true;
    };
    for (int t = 0; t < 5 && removed == 0; ++t) { eng.RunDuelTurn(st); }
    duelhook::t_priority = nullptr;
    REQUIRE(removed != 0);
    CHECK(Find(st, removed) < 0);
    bool exiled = false;
    for (const Card& c : st.exile) { if (c.m_number == removed) { exiled = true; } }
    CHECK(exiled);
    CHECK(st.players[1].life <= 20);
}

TEST_CASE("Utvara's attack tokens exist before the after-attackers window and survive its exile")
{
    Load();
    const MulliganProfile prof = MulliganProfile::DefaultProfile();
    AIEngine ai(prof, 1, 5);
    GameEngine eng(ai);
    GameState st = StompyGame(ai, eng);
    st.players[1].life = 100;
    auto add_dragon = [&](const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        st.battlefield.push_back(p);
    };
    add_dragon("Utvara Hellkite", 98101);
    add_dragon("Karrthus, Tyrant of Jund", 98102);
    auto tokens = [](const GameState& s)
    {
        int n = 0;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == 0 && p.is_token && p.card.m_power == 6 && p.card.m_toughness == 6) { ++n; } }
        return n;
    };
    bool saw_window = false;
    g_real = &st;
    duelhook::t_priority = [](GameState& s, duelhook::PrioritySite& site) -> bool
    {
        if (&s != g_real || site.kind != duelhook::PrioritySite::Kind::Window
            || site.window != duelhook::Window::AfterAttackers) { return false; }
        bool utvara_attacked = false, karrthus_attacked = false;
        for (int i : *site.atk_idx)
        {
            const int num = s.battlefield[static_cast<std::size_t>(i)].card.m_number;
            utvara_attacked |= num == 98101;
            karrthus_attacked |= num == 98102;
        }
        if (!utvara_attacked || !karrthus_attacked) { return false; }
        int n = 0;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == 0 && p.is_token && p.card.m_power == 6 && p.card.m_toughness == 6) { ++n; } }
        CHECK(n == 2);
        Erase(s, 98101);
        return true;
    };
    eng.RunDuelTurn(st);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    saw_window = Find(st, 98101) < 0;
    CHECK(saw_window);
    CHECK(tokens(st) == 2);  // ResolveCombatDamage must not fire the same trigger again.
}

TEST_CASE("Duel WP10a: after blockers -- a blocker that leaves keeps its attacker blocked; an attacker that leaves deals "
          "nothing; shifted indices are re-found")
{
    Load();
    static int mode = 0;
    duelhook::t_priority = [](GameState& s, duelhook::PrioritySite& site) -> bool
    {
        if (site.window != duelhook::Window::AfterBlockers) { return false; }
        REQUIRE(site.blocks != nullptr);
        REQUIRE(site.blocks->size() == site.atk_idx->size());
        if (mode == 1) { Erase(s, duel::kProjBase + 5); return true; }   // the blocker
        if (mode == 2) { Erase(s, 1); return true; }                     // the blocked attacker
        if (mode == 3) { Erase(s, 7); return true; }                     // a bystander before the attackers
        return false;
    };
    for (mode = 0; mode <= 3; ++mode)
    {
        INFO("mode " << mode);
        GameState a = Fresh();
        a.ctrl_block = 2;
        Body(a, "Bystander", 7, 1, 1);
        Body(a, "Blocked", 1, 3, 3);
        Body(a, "Free", 2, 2, 2);
        Body(a, "Blocker", duel::kProjBase + 5, 2, 2, 1);
        const std::vector<int> atk{ Find(a, 1), Find(a, 2) };
        const ctrlblock::Plan p{ { { duel::kProjBase + 5 }, {} } };
        ctrlblock::ForcePlanForTest(&p);
        ResolveCombatDamage(a, atk, 0, false, 2);
        ctrlblock::ForcePlanForTest(nullptr);
        if (mode == 0)
        {
            CHECK(a.players[1].life == 18);                  // the free 2/2 connects
            CHECK(Find(a, duel::kProjBase + 5) < 0);         // the 3/3 kills its 2/2 blocker
        }
        if (mode == 1)
        {
            CHECK(a.players[1].life == 18);                  // the 3/3 stays BLOCKED: no damage through (no trample)
            CHECK(Find(a, 1) >= 0);
        }
        if (mode == 2)
        {
            CHECK(a.players[1].life == 18);
            CHECK(Find(a, duel::kProjBase + 5) >= 0);        // its blocker took no damage
        }
        if (mode == 3)
        {
            CHECK(a.players[1].life == 18);                  // the right creatures still fight after the shift
            CHECK(Find(a, duel::kProjBase + 5) < 0);
            CHECK(Find(a, 1) >= 0);
        }
    }
    duelhook::t_priority = nullptr;
}

TEST_CASE("Duel WP10a: after cast -- a countered spell never resolves and goes where the counter puts it; a pass "
          "resolves it")
{
    Load();
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Llanowar Elves");
    REQUIRE(elf != nullptr);
    for (int dest = -1; dest <= 1; ++dest)
    {
        INFO("dest " << dest);
        static int s_dest = 0;
        s_dest = dest;
        duelhook::t_priority = [](GameState& s, duelhook::PrioritySite& site) -> bool
        {
            if (site.window != duelhook::Window::AfterCast || s_dest < 0) { return false; }
            (void)ctrlinject::MoveCounteredSpell(s, *site.spell, s_dest);
            site.countered = true;
            return true;
        };
        AIEngine ai(MulliganProfile::DefaultProfile(), 1, 5);
        GameEngine eng(ai);
        GameState s = Fresh();
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = elf->card;
        e.source.m_number = 42;
        e.controller_index = 0;
        s.stack.push_back(e);
        MtgTestSeam::GeResolveStack(eng, s);
        duelhook::t_priority = nullptr;
        CHECK(s.stack.empty());
        const bool on_bf = Find(s, 42) >= 0;
        bool in_gy = false, in_hand = false;
        for (const Card& c : s.players[0].graveyard) { if (c.m_number == 42) { in_gy = true; } }
        for (const Card& c : s.players[0].hand) { if (c.m_number == 42) { in_hand = true; } }
        CHECK(on_bf == (dest < 0));
        CHECK(in_gy == (dest == 0));
        CHECK(in_hand == (dest == 1));
    }
}

TEST_CASE("Duel WP10a: the probe's declared combat keeps a departed blocker's attacker blocked and does not re-fire "
          "rampage")
{
    Load();
    GameState a = Fresh();
    a.ctrl_block = 2;
    Body(a, "Blocked", 1, 3, 3);
    Body(a, "Free", 2, 2, 2);
    const std::vector<int> nums{ 1, 2 };
    const std::vector<std::vector<int>> rows{ { duel::kProjBase + 9 }, {} };   // the blocker has left
    const int resume = duel::ResolveDeclaredCombat(a, nums, 2, 0, rows);
    CHECK(resume == static_cast<int>(GameEngine::ResumeAt::Main2));
    CHECK(a.players[1].life == 18);   // only the unblocked 2/2
    CHECK(!ctrlblock::ForcedPlanDeclared());
}

TEST_CASE("Duel WP10a: every duel provider carries the response menus, empty by default")
{
    Load();
    const EnchantedEveningDuel p{ duelprov::OpponentProfile{} };
    const DecisionProvider& base = p;
    const auto* r = dynamic_cast<const duelresp::Responder*>(&base);
    REQUIRE(r != nullptr);
    GameState s = Fresh();
    CHECK(r->DuelResponseWindows(s) == 0u);
    std::vector<duelresp::Option> out;
    duelresp::MenuCtx mc;
    mc.active = &s;
    mc.owner = &s;
    r->DuelResponseMenu(mc, out);
    CHECK(out.empty());
    duelresp::CounterCtx cc;
    cc.active = &s;
    r->DuelCounterMenu(cc, out);
    CHECK(out.empty());
}

TEST_CASE("Duel WP10a: RefindAttackers keeps the order, drops the departed and recounts the declared prefix")
{
    GameState s = Fresh();
    Body(s, "A", 1, 1, 1);
    Body(s, "B", 2, 1, 1);
    Body(s, "C", 3, 1, 1);
    Body(s, "Theirs", 4, 1, 1, 1);
    std::vector<int> atk;
    int decl = 0;
    duelhook::RefindAttackers(s, { 3, 1, 2, 4 }, 2, atk, decl);
    CHECK(atk == std::vector<int>{ 2, 0, 1 });   // 4 is not the active player's: not an attacker
    CHECK(decl == 2);
    Erase(s, 3);
    duelhook::RefindAttackers(s, { 3, 1, 2 }, 2, atk, decl);
    CHECK(atk == std::vector<int>{ 0, 1 });
    CHECK(decl == 1);
}

namespace
{
// A responder whose only action, after attackers, deals the active side 50: the search takes it (it wins the game), and
// the state-based-action check that follows ends the game at once. Statics: what the window saw.
int g_lethal_calls = 0;
int g_lethal_x_life = 0;      // the active side's life at the window
int g_lethal_y_view = 0;      // the active side's view of the responder's life at the window (before combat damage)
bool g_lethal_on = true;
class LethalResponder final : public DuelBase<GoblinsProvider>
{
public:
    using DuelBase<GoblinsProvider>::DuelBase;
    const char* DuelName() const override { return "UnitLethal"; }
    unsigned DuelResponseWindows(const GameState&) const override
    { return duelhook::WindowBit(duelhook::Window::AfterAttackers); }
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override
    {
        if (!g_lethal_on || c.window != duelhook::Window::AfterAttackers) { return; }
        // Count and record the REAL window only. W3-HOLD (DuelHold.cpp Walk::AfterAttackers) asks this same menu from
        // B's own-turn lookahead, at the notional opponent turn's after-attackers point, on a mirrored scratch state
        // (MirrorActive: a fresh GameState, no provider); the real window's active state is A's game state (or its NC
        // copy), which carries A's provider.
        if (c.active->m_provider != nullptr)
        {
            ++g_lethal_calls;
            g_lethal_x_life = c.active->players[0].life;
            g_lethal_y_view = c.active->players[1].life;
        }
        duelresp::Option o;
        o.label = "unit: 50 to the face";
        o.resolve = [](GameState& a) { a.players[0].life -= 50; };
        o.answerable = false;
        out.push_back(o);
    }
};
}  // namespace

TEST_CASE("Duel WP10a: a response that deals lethal damage ends the game at once (CR 704.5a), not at the end of the turn")
{
    Load();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    const LethalResponder yb{ duelprov::OpponentProfile{} };
    auto run = [&]
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 100;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 201;
        c.b.provider = &yb;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-wp10a-lethal";
        return duel::RunDuel(c);
    };
    g_lethal_on = true;
    g_lethal_calls = 0;
    const duel::DuelResult r1 = run();
    REQUIRE(g_lethal_calls == 1);   // A's first attack; the game ended in that window, so no window opened again
    CHECK(r1.winner == 2);
    CHECK_FALSE(r1.draw);
    // At once: A's state is the one right after the response -- its life is exactly the window's minus 50 (nothing of
    // the turn after it was played), and the attack that opened the window dealt B no damage.
    CHECK(r1.a_life == g_lethal_x_life - 50);
    CHECK(r1.b_life == g_lethal_y_view);
    // Deterministic, like every duel.
    const int x_life = g_lethal_x_life, y_view = g_lethal_y_view;
    g_lethal_calls = 0;
    const duel::DuelResult r2 = run();
    CHECK(g_lethal_calls == 1);
    CHECK(r2.winner == r1.winner);
    CHECK(r2.round == r1.round);
    CHECK(r2.a_digest == r1.a_digest);
    CHECK(r2.b_digest == r1.b_digest);
    CHECK(g_lethal_x_life == x_life);
    CHECK(g_lethal_y_view == y_view);
    // The same duel with the menu empty plays on past that combat (the window had attackers to stop).
    g_lethal_on = false;
    const duel::DuelResult r0 = run();
    g_lethal_on = true;
    CHECK(r0.round >= r1.round);
    CHECK(duelhook::t_priority == nullptr);
    CHECK_FALSE(duelhook::TurnOver());
}

TEST_CASE("Duel S1: declaration captures quest and damage triggers before either source changes")
{
    Load();
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Beastmaster Ascension", 10);
    put(s, "Inferno Titan", 20);
    const std::vector<int> declared{Find(s, 20)};
    const auto quests = CaptureAttackQuestTriggers(s, 0, declared);
    const auto damage = CaptureAttackDamageTriggers(s, 0, declared);
    REQUIRE(quests.size() == 1);
    REQUIRE(damage.size() == 1);
    CHECK(quests[0].source.m_number == 10);
    CHECK(quests[0].attacker_num == 20);
    CHECK(quests[0].counters_to_add == 1);
    CHECK(damage[0].source.m_number == 20);
    CHECK(damage[0].amount == 3);

    // The quest object is already on the stack, so changing control of its source does not erase
    // it. Likewise, removing the Titan before its later helper runs does not erase its damage.
    s.battlefield[static_cast<std::size_t>(Find(s, 10))].controller_index = 1;
    ApplyAttackQuestCounters(s, 0, declared, &quests);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 10))].quest_counters == 1);
    Erase(s, 20);
    ApplyAttackTriggerDamage(s, 0, declared, &damage);
    CHECK(s.players[1].life == 17);
}

TEST_CASE("Duel S1: response to Beastmaster does not erase Titan's attack trigger")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Beastmaster Ascension", 10);
    put(s, "Inferno Titan", 20);
    const std::vector<int> declared{Find(s, 20)};
    const auto quests = CaptureAttackQuestTriggers(s, 0, declared);
    const auto damage = CaptureAttackDamageTriggers(s, 0, declared);
    REQUIRE(quests.size() == 1);
    REQUIRE(damage.size() == 1);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 10);
        CHECK(site.object->targets.empty());
        ++g_attack_priority_points;
        Erase(state, 20);
        return true;
    };
    const bool changed = ApplyAttackQuestCounters(s, 0, declared, &quests);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 10))].quest_counters == 1);
    ApplyAttackTriggerDamage(s, 0, declared, &damage);
    CHECK(s.players[1].life == 17);
}

TEST_CASE("Duel S1: response to Titan does not erase Giant's modal attack trigger")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    s.players[1].life = 10;
    s.scripted_tectonic_mode = 0;  // choose the damage mode before the defender gets priority
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Inferno Titan", 20);
    put(s, "Tectonic Giant", 30);
    const std::vector<int> declared{Find(s, 20), Find(s, 30)};
    const auto damage = CaptureAttackDamageTriggers(s, 0, declared);
    const auto modal = CaptureAttackModalTriggers(s, 0, declared);
    REQUIRE(damage.size() == 1);
    REQUIRE(modal.size() == 1);
    CHECK(modal[0].mode == 0);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 20);
        REQUIRE(site.object->targets.size() == 1);
        CHECK(site.object->targets[0].type == Target::Type::Player);
        CHECK(site.object->targets[0].player_index == 1);
        ++g_attack_priority_points;
        Erase(state, 30);
        return true;
    };
    const bool changed = ApplyAttackTriggerDamage(s, 0, declared, &damage);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(s.players[1].life == 7);
    ApplyAttackModalTriggers(s, 0, declared, &modal);
    CHECK(s.players[1].life == 4);
}

TEST_CASE("Duel S1: combat batch keeps Titan's damage after a response to Beastmaster")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        state.battlefield.push_back(p);
    };
    put(s, "Beastmaster Ascension", 10);
    put(s, "Inferno Titan", 20);
    g_attack_priority_points = 0;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real || site.kind != duelhook::PrioritySite::Kind::InlineTrigger
            || site.object == nullptr) { return false; }
        CHECK(state.step == Step::DeclareAttackers);
        if (site.object->source.m_number == 10)
        {
            ++g_attack_priority_points;
            Erase(state, 20);
            return true;
        }
        if (site.object->source.m_number == 20)
        {
            ++g_attack_priority_points;
            CHECK(Find(state, 20) < 0);
        }
        return false;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 2);
    CHECK(Find(s, 20) < 0);
    CHECK(s.players[1].life == 17);  // Titan's trigger resolved; its combat damage did not.
}

TEST_CASE("Duel S1: combat batch keeps Giant's chosen mode after a response to Titan")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    s.scripted_tectonic_mode = 0;  // declaration chooses three damage, not impulse exile
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        state.battlefield.push_back(p);
    };
    put(s, "Inferno Titan", 20);
    put(s, "Tectonic Giant", 30);
    g_attack_priority_points = 0;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real || site.kind != duelhook::PrioritySite::Kind::InlineTrigger
            || site.object == nullptr || site.object->source.m_number != 20) { return false; }
        CHECK(state.step == Step::DeclareAttackers);
        ++g_attack_priority_points;
        Erase(state, 30);
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 1);
    CHECK(Find(s, 30) < 0);
    CHECK(s.players[1].life == 8);  // Titan trigger 3, captured Giant mode 3, Titan combat 6.
}

TEST_CASE("Duel S1: a second attack response still counts the surviving declared attacker")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    s.scripted_tectonic_mode = 0;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        state.battlefield.push_back(p);
    };
    put(s, "Inferno Titan", 20);
    put(s, "Tectonic Giant", 30);
    put(s, "Plains", 40);
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr)
        { return false; }
        if (site.object->source.m_number == 20)
        {
            ++g_attack_priority_points;
            Erase(state, 20);
            return true;
        }
        if (site.object->source.m_number == 30)
        {
            ++g_attack_priority_points;
            Erase(state, 40);
            return true;
        }
        return false;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 2);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 30) >= 0);
}

TEST_CASE("Duel S1: a modal attack trigger keeps its declaration mode and survives its source")
{
    Load();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };

    GameState s = Fresh();
    s.players[1].life = 5;
    put(s, "Inferno Titan", 20);
    put(s, "Tectonic Giant", 30);
    const std::vector<int> declared{Find(s, 20), Find(s, 30)};
    const auto damage = CaptureAttackDamageTriggers(s, 0, declared);
    const auto modal = CaptureAttackModalTriggers(s, 0, declared);
    REQUIRE(modal.size() == 1);
    CHECK(modal[0].source.m_number == 30);
    CHECK(modal[0].ordinal == 0);
    CHECK(modal[0].mode == 1);   // At declaration, three damage is not lethal.

    ApplyAttackTriggerDamage(s, 0, declared, &damage);
    CHECK(s.players[1].life == 2);
    Erase(s, 30);
    ApplyAttackModalTriggers(s, 0, declared, &modal);
    CHECK(s.players[1].life == 2);   // The later Titan damage cannot change the Giant's chosen mode.

    GameState lethal = Fresh();
    lethal.players[1].life = 3;
    put(lethal, "Tectonic Giant", 40);
    const std::vector<int> one{Find(lethal, 40)};
    const auto chosen = CaptureAttackModalTriggers(lethal, 0, one);
    REQUIRE(chosen.size() == 1);
    CHECK(chosen[0].mode == 0);
    Erase(lethal, 40);
    ApplyAttackModalTriggers(lethal, 0, one, &chosen);
    CHECK(lethal.players[1].life == 0);   // The source left, but its already-created trigger resolves.
}

TEST_CASE("Duel S1: Tectonic Giant keeps its declaration mode across its priority response")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    const CardDefinition* giant = CardDatabase::Instance().Lookup("Tectonic Giant");
    const CardDefinition* mountain = CardDatabase::Instance().Lookup("Mountain");
    REQUIRE(giant != nullptr);
    REQUIRE(mountain != nullptr);
    Permanent p;
    p.card = giant->card;
    p.card.m_number = 30;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    for (int n : { 40, 41 })
    {
        Card card = mountain->card;
        card.m_number = n;
        s.players[0].library.push_back(card);
    }
    const auto modal = CaptureAttackModalTriggers(s, 0, { Find(s, 30) });
    REQUIRE(modal.size() == 1);
    CHECK(modal[0].mode == 1);  // impulse exile was chosen while opponent was at 20 life
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 30);
        CHECK(site.object->targets.empty());
        CHECK(state.players[0].hand.empty());  // effect has not resolved yet
        ++g_attack_priority_points;
        Erase(state, 30);
        state.players[1].life = 2;             // mode must not change to damage at resolution
        return true;
    };
    const bool changed = ApplyAttackModalTriggers(s, 0, { 0 }, &modal);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(Find(s, 30) < 0);
    CHECK(s.players[1].life == 2);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.exile.size() == 2);  // Giant plus the unchosen library card
}

TEST_CASE("Duel S1: a hone trigger survives its attacking source")
{
    Load();
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Dwalin, Weaponmaster", 10);
    put(s, "Bone Saw", 20);
    const std::vector<int> declared{Find(s, 10)};
    const auto hone = CaptureAttackHoneTriggers(s, 0, declared);
    REQUIRE(hone.size() == 1);
    CHECK(hone[0].source.m_number == 10);
    CHECK(hone[0].counters == 1);
    Erase(s, 10);
    ApplyAttackHoneCounters(s, 0, declared, &hone);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 20))].hone_counters == 1);
}

TEST_CASE("Duel S1: Dwalin's attack trigger puts counters after its priority response")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Dwalin, Weaponmaster", 10);
    put(s, "Bone Saw", 20);
    const std::vector<int> declared{Find(s, 10)};
    const auto hone = CaptureAttackHoneTriggers(s, 0, declared);
    REQUIRE(hone.size() == 1);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 10);
        CHECK(site.object->targets.empty());
        const int equipment = Find(state, 20);
        REQUIRE(equipment >= 0);
        CHECK(state.battlefield[static_cast<std::size_t>(equipment)].hone_counters == 0);
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    const bool changed = ApplyAttackHoneCounters(s, 0, declared, &hone);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 20))].hone_counters == 1);
}

TEST_CASE("Duel S1: a choose-one trigger keeps its mode after its attacker leaves")
{
    Load();
    GameState s = Fresh();
    s.deck_has_attack_choose_one = true;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Elder Gargaroth");
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    const int life_mode[] = { 1 };
    s.scripted_attack_choose_mode = static_cast<std::int16_t>(AttackChoosePackModes(life_mode, 1));
    const std::vector<int> declared{Find(s, 10)};
    const auto chosen = CaptureAttackChooseOneTriggers(s, 0, declared);
    REQUIRE(chosen.size() == 1);
    CHECK(chosen[0].source.m_number == 10);
    CHECK(chosen[0].mode == 1);

    Erase(s, 10);
    const int token_mode[] = { 0 };
    s.scripted_attack_choose_mode = static_cast<std::int16_t>(AttackChoosePackModes(token_mode, 1));
    ApplyAttackChooseOneTriggers(s, 0, declared, &chosen);
    CHECK(s.players[0].life == 23);
    CHECK(s.scripted_attack_choose_mode == -1);
    CHECK(s.battlefield.empty());   // The later pin could not change the captured life mode to a token.
}

TEST_CASE("Duel S1: Gargaroth's chosen attack mode resolves after priority removes its source")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    s.deck_has_attack_choose_one = true;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Elder Gargaroth");
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    const int life_mode[] = { 1 };
    s.scripted_attack_choose_mode = static_cast<std::int16_t>(AttackChoosePackModes(life_mode, 1));
    const std::vector<int> declared{Find(s, 10)};
    const auto chosen = CaptureAttackChooseOneTriggers(s, 0, declared);
    REQUIRE(chosen.size() == 1);

    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 10);
        CHECK(site.object->targets.empty());
        CHECK(state.players[0].life == 20);
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    const bool changed = ApplyAttackChooseOneTriggers(s, 0, declared, &chosen);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(s.players[0].life == 23);
    CHECK(s.battlefield.empty());
}

TEST_CASE("Duel S1: a nonattacking Pride watcher leaves but its trigger can still be paid")
{
    Load();
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Plains", 10);
    put(s, "Cenn's Heir", 20);
    put(s, "Militia's Pride", 30);
    std::vector<int> declared{Find(s, 20)};
    const auto triggered = CaptureAttackMilitiaTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 30);
    CHECK(triggered[0].attacker.m_number == 20);
    Erase(s, 30);
    s.scripted_militia_pride_pay = 1;
    FireMilitiaPrideTokens(s, 0, declared, &triggered);
    REQUIRE(declared.size() == 2);
    REQUIRE(s.battlefield.size() == 3);
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[2].is_token);
    CHECK(s.battlefield[2].tapped);
    CHECK(s.scripted_militia_pride_pay == -1);
}

TEST_CASE("Duel S1: Militia's Pride opens priority before the optional payment")
{
    Load();
    GameState base = Fresh();
    base.step = Step::DeclareAttackers;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(base, "Plains", 10);
    put(base, "Cenn's Heir", 20);
    put(base, "Militia's Pride", 30);
    const std::vector<int> declared{Find(base, 20)};
    const auto triggered = CaptureAttackMilitiaTriggers(base, 0, declared);
    REQUIRE(triggered.size() == 1);

    for (int pin : {0, 1})
    {
        GameState s = base;
        s.scripted_militia_pride_pay = static_cast<std::int16_t>(pin);
        std::vector<int> attackers = declared;
        g_attack_priority_points = 0;
        duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
        {
            CHECK(state.step == Step::DeclareAttackers);
            CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
            REQUIRE(site.object != nullptr);
            CHECK(site.object->source.m_number == 30);
            CHECK(site.object->targets.empty());
            CHECK(Find(state, 20) >= 0);  // payment and token entry follow this point
            ++g_attack_priority_points;
            Erase(state, 30);
            Erase(state, 20);
            return true;
        };
        const bool changed = FireMilitiaPrideTokens(s, 0, attackers, &triggered);
        duelhook::t_priority = nullptr;
        CHECK(changed);
        CHECK(g_attack_priority_points == 1);
        CHECK(s.scripted_militia_pride_pay == -1);
        if (pin == 0)
        {
            CHECK(attackers.empty());
            CHECK(s.battlefield.size() == 1);
            CHECK_FALSE(s.battlefield[0].tapped);
        }
        else
        {
            REQUIRE(attackers.size() == 1);
            REQUIRE(s.battlefield.size() == 2);
            const Permanent& token = s.battlefield[static_cast<std::size_t>(attackers[0])];
            CHECK(token.is_token);
            CHECK(token.tapped);
            CHECK(CardHasSubtype(token.card, "Kithkin"));
            CHECK(s.battlefield[0].tapped);  // Plains paid after the response.
        }
    }
}

TEST_CASE("Duel S1: Harbin's five-Soldier event survives its watcher leaving")
{
    Load();
    GameState s = Fresh();
    s.deck_has_attack_threshold = true;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    std::vector<int> declared;
    for (int i = 0; i < 5; ++i)
    {
        put(s, "Goldmeadow Stalwart", 20 + i);
        declared.push_back(Find(s, 20 + i));
    }
    put(s, "Harbin, Vanguard Aviator", 30);
    const auto triggered = CaptureAttackThresholdTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 30);
    CHECK(triggered[0].attacker_count == 5);
    Erase(s, 30);
    ApplyAttackThresholdTeamPump(s, 0, declared, 5, &triggered);
    for (int i = 0; i < 5; ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(Find(s, 20 + i))];
        CHECK(p.temp_power_bonus == 1);
        CHECK(p.temp_tough_bonus == 1);
    }
}

TEST_CASE("Duel S1: Harbin priority keeps the declaration count and pumps the live team")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    s.deck_has_attack_threshold = true;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    std::vector<int> declared;
    for (int i = 0; i < 5; ++i)
    {
        put(s, "Goldmeadow Stalwart", 20 + i);
        declared.push_back(Find(s, 20 + i));
    }
    put(s, "Harbin, Vanguard Aviator", 30);
    const auto triggered = CaptureAttackThresholdTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].attacker_count == 5);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 30);
        CHECK(site.object->targets.empty());
        ++g_attack_priority_points;
        Erase(state, 30);
        Erase(state, 20);
        Body(state, "Late Soldier", 40, 2, 2);
        return true;
    };
    const bool changed = ApplyAttackThresholdTeamPump(s, 0, declared, 5, &triggered);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(Find(s, 20) < 0);
    CHECK(Find(s, 30) < 0);
    for (int number : {21, 22, 23, 24, 40})
    {
        const int i = Find(s, number);
        REQUIRE(i >= 0);
        CHECK(s.battlefield[static_cast<std::size_t>(i)].temp_power_bonus == 1);
        CHECK(s.battlefield[static_cast<std::size_t>(i)].temp_tough_bonus == 1);
    }
}

TEST_CASE("Duel S1: Raggadragga's untap trigger survives its watcher leaving")
{
    Load();
    GameState s = Fresh();
    s.deck_has_attack_untap = true;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Llanowar Elves", 10);
    put(s, "Raggadragga, Goreguts Boss", 20);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackUntapManaTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 20);
    CHECK(triggered[0].attacker_number == 10);
    Erase(s, 20);
    s.battlefield[static_cast<std::size_t>(Find(s, 10))].tapped = true;
    const auto numbers = AttackUntapManaAttackers(s, 0, declared, 1, &triggered);
    REQUIRE(numbers == std::vector<int>{ 10 });
    UntapManaAttackers(s, 0, numbers);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(Find(s, 10))].tapped);
}

TEST_CASE("Duel S1: Raggadragga priority keeps the attacker after its watcher leaves")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    s.deck_has_attack_untap = true;
    auto put = [](GameState& state, const char* name, int number, bool summoning_sick)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = summoning_sick;
        state.battlefield.push_back(p);
    };
    put(s, "Raggadragga, Goreguts Boss", 20, true);
    put(s, "Llanowar Elves", 10, false);
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr
            || site.object->source.m_number != 20) { return false; }
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(Find(state, 10) >= 0);
        ++g_attack_priority_points;
        Erase(state, 20);  // shifts the declared attacker's battlefield index
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 1);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 20) < 0);
    REQUIRE(Find(s, 10) >= 0);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(Find(s, 10))].tapped);
}

TEST_CASE("Duel S1: Kalonian Hydra's team doubling survives its attacker leaving")
{
    Load();
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Kalonian Hydra", 10);
    put(s, "Llanowar Elves", 20);
    AddPlusCounters(s.battlefield[static_cast<std::size_t>(Find(s, 20))], 1);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackDoubleTeamTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    Erase(s, 10);
    CHECK(ApplyAttackDoubleTeamCounters(s, 0, declared, 1, &triggered) == 1);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(Find(s, 20))]) == 2);
}

TEST_CASE("Duel S1: each Kalonian Hydra priority point doubles the live team")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Kalonian Hydra", 10);
    put(s, "Kalonian Hydra", 20);
    put(s, "Llanowar Elves", 30);
    AddPlusCounters(s.battlefield[static_cast<std::size_t>(Find(s, 30))], 1);
    const std::vector<int> declared{Find(s, 10), Find(s, 20)};
    const auto captured = CaptureAttackDoubleTeamTriggers(s, 0, declared);
    REQUIRE(captured.size() == 2);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->targets.empty());
        const int source = site.object->source.m_number;
        CHECK(source == (g_attack_priority_points == 0 ? 10 : 20));
        ++g_attack_priority_points;
        if (source == 10)
        {
            Erase(state, 20);   // its already-created trigger still opens next
            Permanent& late = Body(state, "Late creature", 40, 2, 2);
            AddPlusCounters(late, 1);
        }
        else
        {
            CHECK(Find(state, 20) < 0);
            REQUIRE(Find(state, 30) >= 0);
            AddPlusCounters(state.battlefield[static_cast<std::size_t>(Find(state, 30))], 1);
        }
        return true;
    };
    bool changed = false;
    const int fired = ApplyAttackDoubleTeamCounters(s, 0, declared, 2, &captured, &changed);
    duelhook::t_priority = nullptr;
    CHECK(fired == 2);
    CHECK(changed);
    CHECK(g_attack_priority_points == 2);
    CHECK(Find(s, 20) < 0);
    REQUIRE(Find(s, 30) >= 0);
    REQUIRE(Find(s, 40) >= 0);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(Find(s, 30))]) == 6);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(Find(s, 40))]) == 4);
}

TEST_CASE("Duel S1: Kalonian Hydra response re-finds surviving attackers")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        state.battlefield.push_back(p);
    };
    put(s, "Kalonian Hydra", 10);
    put(s, "Llanowar Elves", 20);
    AddPlusCounters(s.battlefield[static_cast<std::size_t>(Find(s, 10))], 4);
    AddPlusCounters(s.battlefield[static_cast<std::size_t>(Find(s, 20))], 1);
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            REQUIRE(site.atk_idx != nullptr);
            REQUIRE(site.atk_idx->size() == 1);
            CHECK(state.battlefield[static_cast<std::size_t>(site.atk_idx->front())].card.m_number == 20);
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr
            || site.object->source.m_number != 10) { return false; }
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 1);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 10) < 0);
    REQUIRE(Find(s, 20) >= 0);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(Find(s, 20))]) == 2);
}

TEST_CASE("Duel S1: Ulamog's library exile survives its attacker leaving")
{
    Load();
    GameState s = Fresh();
    s.opponent_library_dealt = true;
    const CardDefinition* ulamog = CardDatabase::Instance().Lookup("Ulamog, the Ceaseless Hunger");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(ulamog != nullptr);
    REQUIRE(forest != nullptr);
    Permanent p;
    p.card = ulamog->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    s.players[1].library = Library{};
    for (int i = 0; i < 21; ++i)
    {
        Card c = forest->card;
        c.m_number = 100 + i;
        s.players[1].library.push_back(c);
    }
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackExileTopTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].count == 20);
    Erase(s, 10);
    const std::size_t exile_before = s.exile.size();
    ApplyAttackExileDefenderTop(s, 0, declared, 1, &triggered);
    CHECK(s.players[1].library.size() == 1);
    CHECK(s.exile.size() == exile_before + 20);
    CHECK_FALSE(s.opponent_decked);
}

TEST_CASE("Duel S1: each Ulamog exile opens priority before its own trigger resolves")
{
    Load();
    GameState s = Fresh();
    s.opponent_library_dealt = true;
    const CardDefinition* ulamog = CardDatabase::Instance().Lookup("Ulamog, the Ceaseless Hunger");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(ulamog != nullptr);
    REQUIRE(forest != nullptr);
    for (int number : {10, 20})
    {
        Permanent p;
        p.card = ulamog->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[1].library = Library{};
    for (int i = 0; i < 45; ++i)
    {
        Card c = forest->card;
        c.m_number = 100 + i;
        s.players[1].library.push_back(c);
    }
    const std::vector<int> declared{Find(s, 10), Find(s, 20)};
    const auto triggered = CaptureAttackExileTopTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 2);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->targets.empty());
        CHECK(site.object->source.m_number == (g_attack_priority_points == 0 ? 10 : 20));
        CHECK(state.players[1].library.size() == (g_attack_priority_points == 0 ? 45 : 25));
        ++g_attack_priority_points;
        if (g_attack_priority_points == 1)
        {
            Erase(state, 20);   // its already-created trigger must still get its own point
            return true;
        }
        CHECK(Find(state, 20) < 0);
        return false;
    };
    const bool changed = ApplyAttackExileDefenderTop(s, 0, declared, 2, &triggered);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 2);
    CHECK(s.players[1].library.size() == 5);
    CHECK(s.exile.size() == 41);   // 40 library cards and the removed second source
}

TEST_CASE("Duel S1: Ulamog exile response re-finds the surviving attacker")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    s.opponent_library_dealt = true;
    const CardDefinition* ulamog = CardDatabase::Instance().Lookup("Ulamog, the Ceaseless Hunger");
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Llanowar Elves");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(ulamog != nullptr);
    REQUIRE(elf != nullptr);
    REQUIRE(forest != nullptr);
    auto put = [&](const CardDefinition* def, int number)
    {
        Permanent p;
        p.card = def->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    };
    put(ulamog, 10);
    put(elf, 20);
    s.players[1].library = Library{};
    for (int i = 0; i < 21; ++i)
    {
        Card c = forest->card;
        c.m_number = 100 + i;
        s.players[1].library.push_back(c);
    }
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            REQUIRE(site.atk_idx != nullptr);
            REQUIRE(site.atk_idx->size() == 1);
            CHECK(state.battlefield[static_cast<std::size_t>(site.atk_idx->front())].card.m_number == 20);
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr
            || site.object->source.m_number != 10) { return false; }
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 1);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 10) < 0);
    CHECK(Find(s, 20) >= 0);
    CHECK(s.players[1].library.size() == 1);
}

TEST_CASE("Duel S1: each Goblin Guide reveal keeps its captured source")
{
    Load();
    GameState s = Fresh();
    s.opponent_library_dealt = true;
    const CardDefinition* guide = CardDatabase::Instance().Lookup("Goblin Guide");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(guide != nullptr);
    REQUIRE(forest != nullptr);
    for (int number : {10, 20})
    {
        Permanent p;
        p.card = guide->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[1].library = Library{};
    for (int number : {100, 101})
    {
        Card c = forest->card;
        c.m_number = number;
        s.players[1].library.push_back(c);
    }
    const std::vector<int> declared{Find(s, 10), Find(s, 20)};
    const auto triggered = CaptureAttackGoblinGuideTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 2);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == (g_attack_priority_points == 0 ? 10 : 20));
        CHECK(site.object->targets.empty());
        CHECK(state.players[1].hand.size() == static_cast<std::size_t>(g_attack_priority_points));
        ++g_attack_priority_points;
        if (g_attack_priority_points == 1)
        {
            Erase(state, 20);   // the later reveal still resolves from the declaration snapshot
            return true;
        }
        CHECK(Find(state, 20) < 0);
        return false;
    };
    const bool changed = ApplyGoblinGuideAttackTriggers(s, 0, declared, 2, &triggered);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 2);
    CHECK(s.players[1].hand.size() == 2);
    CHECK(s.players[1].library.empty());
}

TEST_CASE("Duel S1: Goblin Guide reveal response re-finds the surviving attacker")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    s.opponent_library_dealt = true;
    const CardDefinition* guide = CardDatabase::Instance().Lookup("Goblin Guide");
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Llanowar Elves");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(guide != nullptr);
    REQUIRE(elf != nullptr);
    REQUIRE(forest != nullptr);
    auto put = [&](const CardDefinition* def, int number)
    {
        Permanent p;
        p.card = def->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    };
    put(guide, 10);
    put(elf, 20);
    s.players[1].library = Library{};
    Card c = forest->card;
    c.m_number = 100;
    s.players[1].library.push_back(c);
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            REQUIRE(site.atk_idx != nullptr);
            REQUIRE(site.atk_idx->size() == 1);
            CHECK(state.battlefield[static_cast<std::size_t>(site.atk_idx->front())].card.m_number == 20);
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr
            || site.object->source.m_number != 10) { return false; }
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 1);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 10) < 0);
    CHECK(Find(s, 20) >= 0);
    CHECK(s.players[1].hand.size() == 1);
}

TEST_CASE("Duel S1: annihilator keeps its declaration amount after the attacker leaves")
{
    Load();
    GameState s = Fresh();
    s.deck_has_annihilator = true;
    const CardDefinition* ulamog = CardDatabase::Instance().Lookup("Ulamog, the Infinite Gyre");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(ulamog != nullptr);
    REQUIRE(forest != nullptr);
    Permanent attacker;
    attacker.card = ulamog->card;
    attacker.card.m_number = 10;
    attacker.controller_index = 0;
    attacker.owner_index = 0;
    s.battlefield.push_back(attacker);
    for (int i = 0; i < 5; ++i)
    {
        Permanent land;
        land.card = forest->card;
        land.card.m_number = 100 + i;
        land.controller_index = 1;
        land.owner_index = 1;
        s.battlefield.push_back(land);
    }
    std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackAnnihilatorTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].amount == 4);
    Erase(s, 10);
    declared.clear();
    GameState uncaptured = s;
    ApplyAnnihilator(uncaptured, 0, declared, 0);
    CHECK(uncaptured.battlefield.size() == 5);  // a later live scan has lost the trigger
    ApplyAnnihilator(s, 0, declared, 0, nullptr, &triggered);
    REQUIRE(s.battlefield.size() == 1);
    CHECK(s.battlefield[0].card.m_number == 104);
    CHECK(s.players[1].graveyard.size() == 4);
}

TEST_CASE("Duel S1: Bogbeast's attack trigger survives its source and reads life gained at resolution")
{
    Load();
    GameState s = Fresh();
    const CardDefinition* bogbeast = CardDatabase::Instance().Lookup("Blossoming Bogbeast");
    const CardDefinition* warrior = CardDatabase::Instance().Lookup("Tidal Warrior");
    REQUIRE(bogbeast != nullptr);
    REQUIRE(warrior != nullptr);
    auto put = [&](const CardDefinition* definition, int number, int controller)
    {
        Permanent p;
        p.card = definition->card;
        p.card.m_number = number;
        p.controller_index = controller;
        p.owner_index = controller;
        s.battlefield.push_back(p);
    };
    put(bogbeast, 10, 0);
    put(warrior, 11, 0);
    put(warrior, 12, 1);
    std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackLifegainTeamPumpTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].life_gain == 2);
    CHECK(triggered[0].team_pump);
    CHECK(triggered[0].evasion == CardParams::kEvTrample);

    Erase(s, 10);
    declared.clear();
    s.players[0].life_gained_this_turn = 3;
    GameState uncaptured = s;
    ApplyAttackLifegainTeamPump(uncaptured, 0, declared, 0);
    CHECK(uncaptured.players[0].life == 20);
    REQUIRE(Find(uncaptured, 11) >= 0);
    CHECK(uncaptured.battlefield[static_cast<std::size_t>(Find(uncaptured, 11))].temp_power_bonus == 0);

    ApplyAttackLifegainTeamPump(s, 0, declared, 0, &triggered);
    CHECK(s.players[0].life == 22);
    CHECK(s.players[0].life_gained_this_turn == 5);
    REQUIRE(Find(s, 11) >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 11))].temp_power_bonus == 5);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 11))].temp_tough_bonus == 5);
    REQUIRE(Find(s, 12) >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 12))].temp_power_bonus == 0);
}

TEST_CASE("Duel S1: Bogbeast priority reads life gained after a response")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    auto put = [](GameState& state, const char* name, int number, int controller)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = controller;
        p.owner_index = controller;
        state.battlefield.push_back(p);
    };
    put(s, "Blossoming Bogbeast", 10, 0);
    put(s, "Tidal Warrior", 11, 0);
    put(s, "Tidal Warrior", 12, 1);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackLifegainTeamPumpTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 10);
        CHECK(site.object->targets.empty());
        ++g_attack_priority_points;
        Erase(state, 10);
        GainLife(state, 0, 3);
        Body(state, "Late creature", 40, 2, 2);
        return true;
    };
    const bool changed = ApplyAttackLifegainTeamPump(s, 0, declared, 1, &triggered);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(Find(s, 10) < 0);
    CHECK(s.players[0].life == 25);
    CHECK(s.players[0].life_gained_this_turn == 5);
    for (int number : {11, 40})
    {
        const int i = Find(s, number);
        REQUIRE(i >= 0);
        CHECK(s.battlefield[static_cast<std::size_t>(i)].temp_power_bonus == 5);
        CHECK(s.battlefield[static_cast<std::size_t>(i)].temp_tough_bonus == 5);
    }
    REQUIRE(Find(s, 12) >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 12))].temp_power_bonus == 0);
}

TEST_CASE("Duel S1: attack-token points keep both Hero triggers and only their tokens attacking")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    auto hero = [](GameState& state, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup("Hero of Bladehold");
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        state.battlefield.push_back(p);
    };
    hero(s, 10);
    hero(s, 20);
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            int soldiers = 0;
            bool late_attacked = false;
            for (int i : *site.atk_idx)
            {
                REQUIRE(i >= 0);
                REQUIRE(i < static_cast<int>(state.battlefield.size()));
                const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
                soldiers += p.is_token && CardHasSubtype(p.card, "Soldier");
                late_attacked |= p.card.m_number == 40;
            }
            CHECK(soldiers == 4);
            CHECK_FALSE(late_attacked);
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr) { return false; }
        const int source = site.object->source.m_number;
        if (source != 10 && source != 20) { return false; }
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(source == (g_attack_priority_points == 0 ? 10 : 20));
        ++g_attack_priority_points;
        if (source != 10) { return false; }
        Erase(state, 10);   // the second trigger and attacker survive the shifted battlefield
        Body(state, "Late creature", 40, 2, 2);
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 2);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 10) < 0);
    CHECK(Find(s, 20) >= 0);
}

TEST_CASE("Duel S1: Mavren's one-or-more Vampire trigger survives its watcher leaving")
{
    Load();
    GameState s = Fresh();
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Vampire of the Dire Moon", 10);
    put(s, "Mavren Fein, Dusk Apostle", 20);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackOneOrMoreTokenTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 20);
    CHECK(triggered[0].n == 1);
    Erase(s, 20);
    FireAttackOneOrMoreTokens(s, 0, declared, &triggered);
    REQUIRE(s.battlefield.size() == 2);
    const Permanent& token = s.battlefield.back();
    CHECK(token.is_token);
    CHECK_FALSE(token.tapped);
    CHECK(token.card.m_power == 1);
    CHECK(token.card.m_toughness == 1);
    CHECK(CardHasSubtype(token.card, "Vampire"));
}

TEST_CASE("Duel S1: Mavren's attack trigger survives watcher and attacker leaving at priority")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    auto put = [](GameState& state, const char* name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    };
    put(s, "Vampire of the Dire Moon", 10);
    put(s, "Mavren Fein, Dusk Apostle", 20);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackOneOrMoreTokenTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);

    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 20);
        CHECK(site.object->targets.empty());
        CHECK(state.battlefield.size() == 2);
        ++g_attack_priority_points;
        Erase(state, 20);
        Erase(state, 10);
        return true;
    };
    const bool changed = FireAttackOneOrMoreTokens(s, 0, declared, &triggered);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    REQUIRE(s.battlefield.size() == 1);
    const Permanent& token = s.battlefield.front();
    CHECK(token.is_token);
    CHECK_FALSE(token.tapped);
    CHECK(CardHasSubtype(token.card, "Vampire"));
}

TEST_CASE("Duel S1: Goblin Guide's attack reveal survives its attacker leaving")
{
    Load();
    GameState s = Fresh();
    s.opponent_library_dealt = true;
    const CardDefinition* guide = CardDatabase::Instance().Lookup("Goblin Guide");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    const CardDefinition* mountain = CardDatabase::Instance().Lookup("Mountain");
    REQUIRE(guide != nullptr);
    REQUIRE(forest != nullptr);
    REQUIRE(mountain != nullptr);
    Permanent p;
    p.card = guide->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    s.players[1].library = Library{};
    s.players[1].hand.clear();
    Card top = forest->card;
    top.m_number = 100;
    Card next = mountain->card;
    next.m_number = 101;
    s.players[1].library.push_back(top);
    s.players[1].library.push_back(next);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackGoblinGuideTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    Erase(s, 10);
    ApplyGoblinGuideAttackTriggers(s, 0, declared, 1, &triggered);
    REQUIRE(s.players[1].hand.size() == 1);
    CHECK(s.players[1].hand[0].m_number == 100);
    REQUIRE(s.players[1].library.size() == 1);
    CHECK(s.players[1].library[0].m_number == 101);
}

TEST_CASE("Duel S1: Jorn's snow untap trigger survives its attacker leaving")
{
    Load();
    GameState s = Fresh();
    const CardDefinition* jorn = CardDatabase::Instance().Lookup("Jorn, God of Winter");
    REQUIRE(jorn != nullptr);
    Permanent p;
    p.card = jorn->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackUntapSnowTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].controller == 0);
    Erase(s, 10);
    CHECK_FALSE(AttackUntapSnowFires(s, 0, declared));
    CHECK(AttackUntapSnowFires(s, 0, declared, 1, &triggered));
}

TEST_CASE("Duel S1: Jorn's attack point keeps the untap and re-finds surviving attackers")
{
    Load();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine eng(ai);
    GameState s = Fresh();
    const CardDefinition* jorn = CardDatabase::Instance().Lookup("Jorn, God of Winter");
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Boreal Druid");
    const CardDefinition* snow = CardDatabase::Instance().Lookup("Snow-Covered Forest");
    REQUIRE(jorn != nullptr);
    REQUIRE(elf != nullptr);
    REQUIRE(snow != nullptr);
    auto put = [&](const CardDefinition* def, int number, bool tapped)
    {
        Permanent p;
        p.card = def->card;
        p.card.m_number = number;
        p.controller_index = p.owner_index = 0;
        p.entered_this_turn = false;
        p.tapped = tapped;
        s.battlefield.push_back(p);
    };
    put(jorn, 10, false);
    put(elf, 20, false);
    put(snow, 30, true);
    g_attack_priority_points = 0;
    g_declared_recount = -1;
    g_real = &s;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (&state != g_real) { return false; }
        if (site.kind == duelhook::PrioritySite::Kind::Window
            && site.window == duelhook::Window::AfterAttackers)
        {
            g_declared_recount = site.declared_n;
            REQUIRE(site.atk_idx != nullptr);
            REQUIRE(site.atk_idx->size() == 1);
            CHECK(state.battlefield[static_cast<std::size_t>(site.atk_idx->front())].card.m_number == 20);
            CHECK_FALSE(state.battlefield[static_cast<std::size_t>(Find(state, 30))].tapped);
            state.battlefield[static_cast<std::size_t>(Find(state, 30))].tapped = true;
            return false;
        }
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger || site.object == nullptr
            || site.object->source.m_number != 10) { return false; }
        CHECK(site.object->targets.empty());
        CHECK(state.battlefield[static_cast<std::size_t>(Find(state, 30))].tapped);
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    MtgTestSeam::GeCombatPhase(eng, s);
    duelhook::t_priority = nullptr;
    g_real = nullptr;
    CHECK(g_attack_priority_points == 1);
    CHECK(g_declared_recount == 1);
    CHECK(Find(s, 10) < 0);
    CHECK(Find(s, 20) >= 0);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(Find(s, 20))].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 30))].tapped);
}

TEST_CASE("Duel S1: Jorn's untapped snow attacker stays untapped through two damage steps")
{
    Load();
    const CardDefinition* snow = CardDatabase::Instance().Lookup("Boreal Druid");
    const CardDefinition* first = CardDatabase::Instance().Lookup("Goblin Chainwhirler");
    REQUIRE(snow != nullptr);
    REQUIRE(first != nullptr);
    GameState s = Fresh();
    s.step = Step::CombatDamage;
    auto put = [&](const CardDefinition* def, int number)
    {
        Permanent p;
        p.card = def->card;
        p.card.m_number = number;
        p.controller_index = p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    };
    put(snow, 20);
    put(first, 30);
    const std::vector<int> attackers{Find(s, 20), Find(s, 30)};
    const std::vector<int> jorn_untapped{20};
    GameState later_tapped = s;
    later_tapped.battlefield[static_cast<std::size_t>(Find(later_tapped, 20))].tapped = true;
    ResolveCombatDamage(s, attackers, 0, false, 2, &jorn_untapped);
    ResolveCombatDamage(later_tapped, attackers, 0, false, 2, &jorn_untapped);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(Find(s, 20))].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 30))].tapped);
    CHECK(later_tapped.battlefield[static_cast<std::size_t>(Find(later_tapped, 20))].tapped);
}

TEST_CASE("Duel S1: battle cry keeps removed sources and excludes the surviving source")
{
    Load();
    GameState s = Fresh();
    const CardDefinition* paladin = CardDatabase::Instance().Lookup("Accorder Paladin");
    REQUIRE(paladin != nullptr);
    for (int number : {10, 11})
    {
        Permanent p;
        p.card = paladin->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    Body(s, "Other Attacker", 20, 2, 2);
    const std::vector<int> declared{Find(s, 10), Find(s, 11), Find(s, 20)};
    const auto triggered = CaptureAttackBattleCryTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 2);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[1].source.m_number == 11);
    Erase(s, 10);
    const std::vector<int> remaining{Find(s, 11), Find(s, 20)};
    GameState live_scan = s;
    ApplyBattleCry(live_scan, 0, remaining, 2);
    CHECK(live_scan.battlefield[static_cast<std::size_t>(Find(live_scan, 11))].temp_power_bonus == 0);
    CHECK(live_scan.battlefield[static_cast<std::size_t>(Find(live_scan, 20))].temp_power_bonus == 1);
    ApplyBattleCry(s, 0, remaining, 2, &triggered);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 11))].temp_power_bonus == 1);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 20))].temp_power_bonus == 2);
}

TEST_CASE("Duel S1: attack draws survive Hellkite and delayed Saga attackers leaving")
{
    Load();
    GameState s = Fresh();
    const CardDefinition* hellkite = CardDatabase::Instance().Lookup("Two-Headed Hellkite");
    const CardDefinition* merfolk = CardDatabase::Instance().Lookup("Tidal Warrior");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(hellkite != nullptr);
    REQUIRE(merfolk != nullptr);
    REQUIRE(forest != nullptr);
    auto put = [&](const CardDefinition* definition, int number)
    {
        Permanent p;
        p.card = definition->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    put(hellkite, 10);
    put(merfolk, 11);
    s.eot_attack_draw_n = 2;
    s.players[0].library = Library{};
    for (int i = 0; i < 5; ++i)
    {
        Card c = forest->card;
        c.m_number = 100 + i;
        s.players[0].library.push_back(c);
    }
    const std::vector<int> declared{Find(s, 10), Find(s, 11)};
    const auto triggered = CaptureAttackDrawTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 3);
    CHECK(triggered[0].attacker.m_number == 10);
    CHECK(triggered[0].cards == 2);
    CHECK_FALSE(triggered[0].delayed);
    CHECK(triggered[1].attacker.m_number == 11);
    CHECK(triggered[1].delayed);
    CHECK(triggered[2].delayed);
    Erase(s, 10);
    Erase(s, 11);
    GameState live_scan = s;
    ApplyAttackDrawTriggers(live_scan, 0, declared, 2);
    CHECK(live_scan.players[0].cards_drawn_this_turn == 0);
    ApplyAttackDrawTriggers(s, 0, declared, 2, &triggered);
    CHECK(s.players[0].cards_drawn_this_turn == 4);
    CHECK(s.players[0].hand.size() == 4);
    CHECK(s.players[0].library.size() == 1);
    CHECK_FALSE(s.player_lost_on_draw);
}

TEST_CASE("Duel S1: Primeval Titan's attack search survives its source leaving")
{
    Load();
    GameState s = Fresh();
    s.deck_has_land_search = true;
    const CardDefinition* titan = CardDatabase::Instance().Lookup("Primeval Titan");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    const CardDefinition* mountain = CardDatabase::Instance().Lookup("Mountain");
    REQUIRE(titan != nullptr);
    REQUIRE(forest != nullptr);
    REQUIRE(mountain != nullptr);
    Permanent p;
    p.card = titan->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    s.players[0].library = Library{};
    Card land = forest->card;
    land.m_number = 100;
    s.players[0].library.push_back(land);
    land = mountain->card;
    land.m_number = 101;
    s.players[0].library.push_back(land);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackLandSearchTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].controller == 0);
    Erase(s, 10);
    GameState live_scan = s;
    std::vector<int> no_attackers;
    FireAttackLandSearch(live_scan, 0, no_attackers);
    CHECK(live_scan.players[0].library.size() == 2);
    FireAttackLandSearch(s, 0, no_attackers, &triggered);
    CHECK(s.players[0].library.empty());
    CHECK(Find(s, 100) >= 0);
    CHECK(Find(s, 101) >= 0);
    CHECK(no_attackers.empty());
}

TEST_CASE("Duel S1: Primeval Titan's attack search resolves after its priority response")
{
    Load();
    GameState s = Fresh();
    s.step = Step::DeclareAttackers;
    s.deck_has_land_search = true;
    const CardDefinition* titan = CardDatabase::Instance().Lookup("Primeval Titan");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    const CardDefinition* mountain = CardDatabase::Instance().Lookup("Mountain");
    REQUIRE(titan != nullptr);
    REQUIRE(forest != nullptr);
    REQUIRE(mountain != nullptr);
    Permanent p;
    p.card = titan->card;
    p.card.m_number = 10;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    s.players[0].library = Library{};
    Card land = forest->card;
    land.m_number = 100;
    s.players[0].library.push_back(land);
    land = mountain->card;
    land.m_number = 101;
    s.players[0].library.push_back(land);
    std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackLandSearchTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);

    g_attack_priority_points = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        CHECK(state.step == Step::DeclareAttackers);
        CHECK(site.kind == duelhook::PrioritySite::Kind::InlineTrigger);
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 10);
        CHECK(site.object->targets.empty());
        CHECK(state.players[0].library.size() == 2);
        ++g_attack_priority_points;
        Erase(state, 10);
        return true;
    };
    const bool changed = FireAttackLandSearch(s, 0, declared, &triggered);
    duelhook::t_priority = nullptr;
    CHECK(changed);
    CHECK(g_attack_priority_points == 1);
    CHECK(Find(s, 10) < 0);
    CHECK(Find(s, 100) >= 0);
    CHECK(Find(s, 101) >= 0);
    CHECK(declared.empty());
}

TEST_CASE("Duel S1: Flinger's attack trigger sacrifices after its source leaves")
{
    Load();
    GameState s = Fresh();
    const CardDefinition* flinger = CardDatabase::Instance().Lookup("Surtland Flinger");
    const CardDefinition* titan = CardDatabase::Instance().Lookup("Inferno Titan");
    REQUIRE(flinger != nullptr);
    REQUIRE(titan != nullptr);
    auto put = [&](const CardDefinition* definition, int number)
    {
        Permanent p;
        p.card = definition->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    put(flinger, 10);
    put(titan, 11);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackSacFlingTriggers(s, 0, declared);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].controller == 0);
    CHECK(triggered[0].double_subtype == "Giant");

    Erase(s, 10); // an earlier response removes the attacker, not its trigger
    std::vector<int> remaining;
    GameState live_scan = s;
    FireAttackSacFling(live_scan, 0, remaining, 1);
    CHECK(live_scan.players[1].life == 20);
    CHECK(Find(live_scan, 11) >= 0);

    FireAttackSacFling(s, 0, remaining, 1, &triggered);
    CHECK(s.players[1].life == 8); // Titan's 6 power, doubled because it was a Giant
    CHECK(Find(s, 11) < 0);
    CHECK(remaining.empty());
}

TEST_CASE("Duel S1: Ilharg's attack put survives its source leaving")
{
    Load();
    GameState s = Fresh();
    const CardDefinition* ilharg = CardDatabase::Instance().Lookup("Ilharg, the Raze-Boar");
    const CardDefinition* hierarch = CardDatabase::Instance().Lookup("Ignoble Hierarch");
    REQUIRE(ilharg != nullptr);
    REQUIRE(hierarch != nullptr);
    Permanent p;
    p.card = ilharg->card;
    p.card.m_number = 10;
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
    Card hand = hierarch->card;
    hand.m_number = 20;
    s.players[0].hand.push_back(hand);
    const std::vector<int> declared{Find(s, 10)};
    const auto triggered = CaptureAttackPutFromHandTriggers(s, 0, declared, 1);
    REQUIRE(triggered.size() == 1);
    CHECK(triggered[0].source.m_number == 10);
    CHECK(triggered[0].controller == 0);
    CHECK(triggered[0].return_at_end_step);

    Erase(s, 10); // a response removes Ilharg after the attack trigger exists
    s.scripted_attack_put = 20;
    std::vector<int> attackers;
    int declared_n = 0;
    GameState live_scan = s;
    FireAttackPutFromHand(live_scan, 0, attackers, declared_n);
    CHECK(Find(live_scan, 20) < 0);
    CHECK(live_scan.players[0].hand.size() == 1);

    FireAttackPutFromHand(s, 0, attackers, declared_n, /*live=*/true, &triggered);
    const int at = Find(s, 20);
    REQUIRE(at >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(at)].tapped);
    CHECK(static_cast<bool>(s.battlefield[static_cast<std::size_t>(at)].return_at_end_step));
    CHECK(s.players[0].hand.empty());
    CHECK(attackers.size() == 1);
    CHECK(declared_n == 0); // the put creature attacks but was not declared
}

// THE WINDOW RE-SOLVE (duel X-3b triage game 14, 2026-12-26; AIEngine::WindowReSolveRequested). Midrange Burn's committed
// plan was Bolt + Fireblast (sacrifice both Mountains) + Chain Lightning; Merfolk countered the Bolt in its after-cast
// window, and the executor went on to cast the Fireblast of a plan scored on a board where the Bolt resolved. A response
// that changes the REAL state now ends the plan there: the rest is skipped and the phase is searched afresh (GameEngine's
// re-entry). Off a duel side's real turn (duelhook::t_real not this state) the executor is unchanged.
TEST_CASE("Duel window re-solve: a response that counters a planned cast ends the plan there; the phase is re-searched")
{
    Load();
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Llanowar Elves");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(elf != nullptr);
    REQUIRE(forest != nullptr);
    for (int live = 0; live <= 1; ++live)
    {
        INFO("live " << live);
        static int s_countered = 0;
        s_countered = 0;
        // Counter the FIRST spell only (to the graveyard), as Hexcatcher's tax did to the Bolt.
        duelhook::t_priority = [](GameState& s, duelhook::PrioritySite& site) -> bool
        {
            if (site.window != duelhook::Window::AfterCast || site.spell == nullptr || s_countered > 0) { return false; }
            ++s_countered;
            (void)ctrlinject::MoveCounteredSpell(s, *site.spell, 0);
            site.countered = true;
            return true;
        };
        AIEngine ai(MulliganProfile::DefaultProfile(), 3, 20);
        GameEngine eng(ai);
        GameState s = Fresh();
        s.active_player_index = 0;
        s.players[0].lands_played_this_turn = 1;
        for (int k = 0; k < 20; ++k)
        {
            Card c = forest->card;
            c.m_number = 900 + k;
            s.players[0].library.push_back(c);
        }
        for (int k = 0; k < 2; ++k)
        {
            Permanent p;
            p.card = forest->card;
            p.card.m_number = 60 + k;
            p.controller_index = 0;
            p.owner_index = 0;
            s.battlefield.push_back(p);
        }
        TurnSolver::Plan plan;
        for (int k = 0; k < 2; ++k)
        {
            Card c = elf->card;
            c.m_number = 70 + k;
            s.players[0].hand.push_back(c);
        }
        for (int k = 0; k < 2; ++k)
        {
            Action a;
            a.kind = Action::Kind::CastFromHand;
            a.card_name = elf->card.m_name;
            a.def = elf;
            a.hand_index = k;
            a.cost = elf->card.m_mana_cost;
            a.card_mv = elf->card.m_mana_cost.ManaValue();
            plan.actions.push_back(a);
        }
        MtgTestSeam::CommitPhasePlan(ai, plan, true);
        duelhook::t_real = live != 0 ? &s : nullptr;
        const bool again = ai.TakeTurn(s, true, [&eng](GameState& st) { MtgTestSeam::GeResolveStack(eng, st); });
        duelhook::t_real = nullptr;
        duelhook::t_priority = nullptr;
        CHECK(s_countered == 1);
        int elves_on_bf = 0, elves_in_hand = 0;
        for (const Permanent& p : s.battlefield) { if (p.card.m_name == elf->card.m_name) { ++elves_on_bf; } }
        for (const Card& c : s.players[0].hand) { if (c.m_name == elf->card.m_name) { ++elves_in_hand; } }
        if (live != 0)
        {
            CHECK(ai.WindowReSolveRequested());
            CHECK(again);                    // GameEngine re-enters the phase for a fresh search
            CHECK(elves_on_bf == 0);         // the second cast of the stale plan was skipped...
            CHECK(elves_in_hand == 1);       // ...and the card is still in hand for the re-solve
            CHECK(ai.CommittedLineSize() == 0);
        }
        else
        {
            CHECK_FALSE(ai.WindowReSolveRequested());
            CHECK(elves_on_bf == 1);         // the old executor: the plan runs on past the counter
            CHECK(elves_in_hand == 0);
        }
    }
}

// A PROJECTED LORD'S BONUS ENDS WHEN THE LORD LEAVES (duel X-3b triage game 16, 2026-12-26; CR 611.3c / 613.1). Merfolk
// double-blocked Enchanted Evening's 4/4 Opalescence with Silvergill Adept (2/1, +1/+1 from Merfolk Mistbinder and from
// Vodalian Hexcatcher) and Hexcatcher; the 4 damage went 2 + 2, Hexcatcher died, and Silvergill -- now a 3/2 with 2 damage
// -- had to die too. In EE's state the lords' +1/+1 was BAKED into the projected Silvergill, so it lived on as a 4/3. A
// plain lord now travels as its live twin and Snapshot leaves its bonus out of the base.
TEST_CASE("Duel projection: a plain lord's +1/+1 is live in the other state and ends when the projected lord leaves")
{
    Load();
    auto put = [](GameState& s, const std::string& name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    };
    GameState own = Fresh();   // Merfolk (player 0 in its own state)
    GameState act = Fresh();   // Enchanted Evening (player 0 in ITS state)
    put(own, "Silvergill Adept", 39);
    put(own, "Merfolk Mistbinder", 27);
    put(own, "Vodalian Hexcatcher", 53);
    const Permanent* real_sg = nullptr;
    for (const Permanent& p : own.battlefield) { if (p.card.m_number == 39) { real_sg = &p; } }
    REQUIRE(real_sg != nullptr);
    CHECK(CombatPowerOf(*real_sg, own) == 4);
    CHECK(LethalToughness(*real_sg, own) == 3);
    duel::Project(act, duel::Snapshot(own));
    auto proj = [&act](const std::string& name) -> Permanent*
    {
        for (Permanent& p : act.battlefield)
        { if (p.controller_index == 1 && p.card.m_name.str() == name + " (opp)") { return &p; } }
        return nullptr;
    };
    Permanent* sg = proj("Silvergill Adept");
    REQUIRE(sg != nullptr);
    REQUIRE(proj("Vodalian Hexcatcher") != nullptr);
    REQUIRE(proj("Merfolk Mistbinder") != nullptr);
    // The same creature in both states while both lords are there.
    CHECK(CombatPowerOf(*sg, act) == 4);
    CHECK(LethalToughness(*sg, act) == 3);
    CHECK(CombatPowerOf(*proj("Merfolk Mistbinder"), act) == 3);    // Hexcatcher's +1/+1 on the other lord
    CHECK(CombatPowerOf(*proj("Vodalian Hexcatcher"), act) == 2);   // ...and Mistbinder's on Hexcatcher
    // Combat: 2 damage on each; Hexcatcher dies. Silvergill is a 3/2 with 2 damage now -> it dies at the next check.
    sg->damage = 2;
    {
        const int hi = Find(act, proj("Vodalian Hexcatcher")->card.m_number);
        REQUIRE(hi >= 0);
        act.battlefield.erase(act.battlefield.begin() + hi);
    }
    sg = proj("Silvergill Adept");
    REQUIRE(sg != nullptr);
    CHECK(CombatPowerOf(*sg, act) == 3);
    CHECK(LethalToughness(*sg, act) == 2);
    CHECK(LethalToughness(*sg, act) - sg->damage <= 0);   // lethal damage marked (CR 704.5g)
}
