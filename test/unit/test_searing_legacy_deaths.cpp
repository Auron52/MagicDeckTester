// Delayed death damage delivery and callback-safe life-gain trigger payloads.
#include <doctest/doctest.h>
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/TurnSolver.h"
#include "ai/Dominance.h"
#include "core/EffectHandler.h"
#include "core/DelayedGainResults.h"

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
void AnimatedPending(GameState& s, Permanent& p)
{
    p.is_animated = true;
    delayeddeath::Register(s, p, CardDatabase::Instance().Lookup("Searing Blood")->card, 0, 3);
}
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
        AnimatedPending(s, s.battlefield[i]);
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
    p.card.AddType(CardType::Enchantment); AnimatedPending(s, p);
    SUBCASE("indestructible means no death")
    {
        p.temp_indestructible = true;
        DestroyAllEnchantments(s);
        REQUIRE(s.battlefield.size() == 1);
        CHECK(delayeddeath::Amount(s, s.battlefield.front().delayed_death_head) == 3);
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
    AnimatedPending(s, s.battlefield[i]); s.battlefield[i].owner_index = 1;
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

// Source-aware delayed effects: source LKI is the resolving spell, while the
// damaged player is the creature's controller at its actual death.
namespace
{
Card PayloadSource(int number = 81, bool lifelink = false)
{
    Card c = CardDatabase::Instance().Lookup("Searing Blood")->card;
    c.m_number = number;
    if (lifelink) { c.AddKeyword(Keyword::Lifelink); }
    return c;
}
DelayedDeathHead PayloadOn(GameState& s, int i, const Card& source, int controller, int amount = 3)
{
    s.deck_m2_tracks_noncombat = true; // observe noncombat damage independently of actual life loss
    delayeddeath::Register(s, s.battlefield[i], source, controller, amount);
    return s.battlefield[i].delayed_death_head;
}
}

TEST_CASE("Source death payload: source controllers survive control changes and source reuse")
{
    GameState s = LegacyBoard();
    s.dmg_events_armed = true;
    LegacyPut(s, "Tamanoa", 11, 0); LegacyPut(s, "Tamanoa", 12, 1);
    const int victim = LegacyPut(s, "Arbor Elf", 13, 0);
    Card old_source = PayloadSource(81);
    const DelayedDeathHead first = PayloadOn(s, victim, old_source, 0);
    const DelayedDeathHead head = PayloadOn(s, victim, PayloadSource(82), 1);
    // Returning/recasting physical #81 cannot rewrite the old source snapshot.
    old_source.m_number = 500; old_source.RemoveType(CardType::Instant);
    old_source.AddType(CardType::Creature); old_source.AddKeyword(Keyword::Lifelink);
    REQUIRE(delayeddeath::At(s, first).source_lki.m_number == 81);
    CHECK_FALSE(delayeddeath::At(s, first).source_lki.HasKeyword(Keyword::Lifelink));
    REQUIRE(delayeddeath::At(s, head).next == first);
    s.battlefield[victim].controller_index = 1;
    s.battlefield[victim].owner_index = 0;
    SacrificePermanentAt(s, 1, victim);
    CHECK(LegacyFind(s, 13) < 0);
    CHECK(s.players[0].graveyard.back().m_number == 13);
    CHECK(s.players[0].life == 23); // first spell's Tamanoa
    CHECK(s.players[1].life == 17); // both hits, second spell's Tamanoa
    CHECK(s.opponent_lost_life_this_turn);
    CHECK(s.PlayerDealtNoncombatDamage(1));
    CHECK_FALSE(s.PlayerDealtNoncombatDamage(0));
}

TEST_CASE("Source death payload: two three-damage events differ from one six-damage event")
{
    GameState base = LegacyBoard(); base.dmg_events_armed = true;
    base.players[1].life = 30;
    LegacyPut(base, "Tamanoa", 11); LegacyPut(base, "Dina, Soul Steeper", 12);
    const int victim = LegacyPut(base, "Arbor Elf", 13, 1);
    GameState two = base, one = base;
    PayloadOn(two, victim, PayloadSource(81), 0);
    PayloadOn(two, victim, PayloadSource(82), 0);
    PayloadOn(one, victim, PayloadSource(81), 0, 6);
    CHECK(delayeddeath::Amount(two, two.battlefield[victim].delayed_death_head) == 6);
    CHECK(delayeddeath::Key(two, two.battlefield[victim].delayed_death_head)
          != delayeddeath::Key(one, one.battlefield[victim].delayed_death_head));
    SacrificePermanentAt(two, 1, victim); SacrificePermanentAt(one, 1, victim);
    CHECK(two.players[0].life == 26); CHECK(one.players[0].life == 26);
    CHECK(two.players[0].life_gained_this_turn == 6);
    CHECK(two.players[1].life == 22); // two damage events and two Dina triggers
    CHECK(one.players[1].life == 23); // one damage event and one Dina trigger
}

TEST_CASE("Source death payload: life lock preserves damage and noncreature Tamanoa")
{
    GameState s = LegacyBoard(); s.dmg_events_armed = true;
    LegacyPut(s, "Tamanoa", 11);
    LegacyPut(s, kLegacyLock, 12, 1);
    const int victim = LegacyPut(s, "Arbor Elf", 13, 1);
    PayloadOn(s, victim, PayloadSource(), 0);
    SacrificePermanentAt(s, 1, victim);
    CHECK(s.players[1].life == 20);
    CHECK(s.players[0].life == 23);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    CHECK(s.PlayerDealtNoncombatDamage(1));
}

TEST_CASE("Source death payload: prevention tests the damaged player independently of source")
{
    GameState s = LegacyBoard(); s.dmg_events_armed = true;
    LegacyPut(s, "Tamanoa", 11, 1);
    LegacyPut(s, "Purity", 12, 0);
    const int victim = LegacyPut(s, "Arbor Elf", 13, 0);
    PayloadOn(s, victim, PayloadSource(), 1);
    SUBCASE("Purity prevents the event")
    {
        SacrificePermanentAt(s, 0, victim);
        CHECK(s.players[0].life == 23); CHECK(s.players[1].life == 20);
        CHECK_FALSE(s.PlayerDealtNoncombatDamage(0));
    }
    SUBCASE("damage-cannot-be-prevented overrides Purity")
    {
        s.damage_cant_be_prevented_this_turn = true;
        SacrificePermanentAt(s, 0, victim);
        CHECK(s.players[0].life == 17); CHECK(s.players[1].life == 23);
        CHECK(s.PlayerDealtNoncombatDamage(0));
        CHECK_FALSE(s.opponent_lost_life_this_turn); // active-relative, not source-relative
    }
}

TEST_CASE("Source death payload: source lifelink is a damage result before the life SBA")
{
    GameState s = LegacyBoard(); s.own_death_live = true; s.dmg_events_armed = true;
    s.players[0].life = 2;
    const int victim = LegacyPut(s, "Arbor Elf", 13);
    PayloadOn(s, victim, PayloadSource(81, true), 0);
    SUBCASE("self hit survives using stored source lifelink")
    {
        SacrificePermanentAt(s, 0, victim);
        CHECK(s.players[0].life == 2);
        CHECK(s.players[0].life_gained_this_turn == 3);
    }
    SUBCASE("a later Tamanoa trigger cannot save lethal self damage")
    {
        // This source snapshot did not have lifelink; Tamanoa's later gain never resolves.
        s.battlefield[victim].delayed_death_head = 0;
        PayloadOn(s, victim, PayloadSource(), 0);
        LegacyPut(s, "Tamanoa", 11);
        SacrificePermanentAt(s, 0, victim);
        CHECK(s.players[0].life <= 0);
        CHECK(s.players[0].life_gained_this_turn == 0);
    }
    SUBCASE("life lock blocks both loss and source lifelink")
    {
        LegacyPut(s, kLegacyLock, 11);
        SacrificePermanentAt(s, 0, victim);
        CHECK(s.players[0].life == 2); CHECK(s.players[0].life_gained_this_turn == 0);
        CHECK(s.PlayerDealtNoncombatDamage(0));
    }
}

TEST_CASE("Source death payload: semantic keys use reachable contents and forked arenas")
{
    GameState base = LegacyBoard();
    const int victim = LegacyPut(base, "Arbor Elf", 13, 1);
    const auto clean_mid = TurnSolver::MidTurnStateKeyOf(base);
    const auto clean_sim = TurnSolver::DedupKeyOf(base);
    GameState a = base, b = base, history = base;
    PayloadOn(a, victim, PayloadSource(81), 0);
    PayloadOn(b, victim, PayloadSource(82), 1);
    REQUIRE(a.battlefield[victim].delayed_death_head == b.battlefield[victim].delayed_death_head);
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != TurnSolver::MidTurnStateKeyOf(b));
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(b));
    CHECK(base.delayed_death_nodes.empty()); CHECK(base.battlefield[victim].delayed_death_head == 0);
    // Unreachable append history must not perturb either semantic search key.
    delayeddeath::Append(history, 0, PayloadSource(99), 1, 1);
    CHECK(TurnSolver::MidTurnStateKeyOf(history) == clean_mid);
    CHECK(TurnSolver::DedupKeyOf(history) == clean_sim);
    PayloadOn(history, victim, PayloadSource(81), 0);
    CHECK(a.battlefield[victim].delayed_death_head != history.battlefield[victim].delayed_death_head);
    CHECK(TurnSolver::MidTurnStateKeyOf(a) == TurnSolver::MidTurnStateKeyOf(history));
    CHECK(TurnSolver::DedupKeyOf(a) == TurnSolver::DedupKeyOf(history));
    CHECK_FALSE(a == history); // intentionally stronger memberwise board equality stays safe
    // Equal raw indices from independent branches are rebased during a board graft.
    delayeddeath::ImportBattlefield(b, a);
    CHECK(delayeddeath::Key(b, b.battlefield[victim].delayed_death_head)
          == delayeddeath::Key(a, a.battlefield[victim].delayed_death_head));
    CHECK(TurnSolver::MidTurnStateKeyOf(a) == TurnSolver::MidTurnStateKeyOf(b));
    GameState single = base;
    PayloadOn(single, victim, PayloadSource(82), 1);
    single.battlefield[victim] = delayeddeath::ImportPermanent(single, a, a.battlefield[victim]);
    CHECK(delayeddeath::Key(single, single.battlefield[victim].delayed_death_head)
          == delayeddeath::Key(a, a.battlefield[victim].delayed_death_head));
    // Same-state battlefield restore can retain heads after append-only callback history.
    const auto saved = a.battlefield;
    PayloadOn(a, victim, PayloadSource(84), 1);
    a.battlefield = saved;
    CHECK(delayeddeath::Amount(a, a.battlefield[victim].delayed_death_head) == 3);
}

TEST_CASE("Source death payload: copies and fresh objects never inherit delayed effects")
{
    GameState s = LegacyBoard();
    const int victim = LegacyPut(s, "Arbor Elf", 13);
    PayloadOn(s, victim, PayloadSource(), 0);
    CreateTrickCopyToken(s, 0, victim);
    REQUIRE(s.battlefield.size() == 2);
    CHECK(s.battlefield[0].delayed_death_head != 0);
    CHECK(s.battlefield[1].delayed_death_head == 0);
    const Card card = s.battlefield[0].card;
    s.battlefield.erase(s.battlefield.begin()); // a non-death departure, followed by a new object
    Permanent returned; returned.card = card; s.battlefield.push_back(returned);
    CHECK(s.battlefield.back().card.m_number == 13);
    CHECK(s.battlefield.back().delayed_death_head == 0);
    CHECK(s.players[0].life == 20);
}

TEST_CASE("Source death payload: cleanup expires phased-out object effects")
{
    GameState s = LegacyBoard();
    const int victim = LegacyPut(s, "Frenetic Efreet", 13);
    PayloadOn(s, victim, PayloadSource(), 0);
    // Phasing moves the same object. Exercise the common reset and actual phase-in path.
    s.phased_out_permanents.push_back(std::move(s.battlefield[victim]));
    s.battlefield.erase(s.battlefield.begin() + victim);
    CHECK(delayeddeath::Amount(s, s.phased_out_permanents.front().delayed_death_head) == 3);
    EotWindowEndOfTurnReset(s);
    REQUIRE(s.delayed_death_nodes.empty());
    REQUIRE(s.phased_out_permanents.front().delayed_death_head == 0);
    PhaseInCoinPermanents(s, 0);
    REQUIRE(s.battlefield.size() == 1);
    SacrificePermanentAt(s, 0, 0);
    CHECK(s.players[0].life == 20);
}

TEST_CASE("Source death payload: dominance refuses live or unexpired arena state")
{
    GameState s = LegacyBoard();
    const int victim = LegacyPut(s, "Frenetic Efreet", 13);
    REQUIRE(dominance::AtCleanBoundary(s));
    PayloadOn(s, victim, PayloadSource(), 0);
    CHECK_FALSE(dominance::AtCleanBoundary(s));
    s.phased_out_permanents.push_back(s.battlefield[victim]);
    s.battlefield.clear();
    CHECK_FALSE(dominance::AtCleanBoundary(s));
    s.phased_out_permanents.front().delayed_death_head = 0;
    CHECK_FALSE(dominance::AtCleanBoundary(s)); // unreachable history still awaits cleanup
    delayeddeath::Expire(s);
    REQUIRE(s.delayed_death_nodes.capacity() > 0);
    CHECK(dominance::AtCleanBoundary(s)); // retained storage alone is not a game effect
    s.phased_out_permanents.front().delayed_death_head = 1;
    CHECK_FALSE(dominance::AtCleanBoundary(s)); // malformed stale head also fails closed
}

TEST_CASE("Source death payload: callback arena reallocation preserves every pending event")
{
    GameState s = LegacyBoard(); s.dmg_events_armed = true;
    LegacyPut(s, "Tamanoa", 11); LegacyPut(s, "Well of Lost Dreams", 12);
    const int victim = LegacyPut(s, "Arbor Elf", 13, 1);
    PayloadOn(s, victim, PayloadSource(81), 0); PayloadOn(s, victim, PayloadSource(82), 0);
    Card draw = CardDatabase::Instance().Lookup("Forest")->card; draw.m_number = 91;
    s.players[0].library.push_back(draw); s.floating_mana.colorless = 1;
    int calls = 0;
    XValueChooser choose = [&](const GameState&, int, const std::string&, int, int, int, int) {
        if (++calls != 1) { return 0; }
        const auto old_capacity = s.delayed_death_nodes.capacity();
        for (std::size_t i = 0; i <= old_capacity; ++i)
        { delayeddeath::Append(s, 0, PayloadSource(99), 1, 1); }
        REQUIRE(s.delayed_death_nodes.capacity() > old_capacity);
        return 1;
    };
    struct Restore { XValueChooser* old; ~Restore() { g_play_x_value_chooser = old; } } restore{g_play_x_value_chooser};
    g_play_x_value_chooser = &choose;
    SacrificePermanentAt(s, 1, victim);
    CHECK(calls >= 1); CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[0].life == 26); CHECK(s.players[1].life == 14);
}

TEST_CASE("Source death payload: more than 65536 instances resolve without truncation")
{
    GameState s = LegacyBoard();
    const int victim = LegacyPut(s, "Arbor Elf", 13, 1);
    constexpr int events = 65537;
    s.players[1].life = events + 20;
    for (int i = 0; i < events; ++i) { PayloadOn(s, victim, PayloadSource(), 0, 1); }
    REQUIRE(s.delayed_death_nodes.size() == events);
    SacrificePermanentAt(s, 1, victim);
    CHECK(s.players[1].life == 20);
    CHECK(s.PlayerDealtNoncombatDamage(1));
}

TEST_CASE("Source death payload: executor and ApplyPlan register the physical resolving spell")
{
    GameState s = LegacyBoard();
    LegacyPut(s, "Terastodon", 13, 1);
    LegacyPut(s, "Mountain", 21); LegacyPut(s, "Mountain", 22);
    const auto* blood = CardDatabase::Instance().Lookup("Searing Blood");
    REQUIRE(blood != nullptr);
    Card source = blood->card; source.m_number = 81;
    s.players[0].hand.push_back(source);
    s.players[0].lands_played_this_turn = 1;
    GameState real = s;
    StackEntry entry; entry.source = source; entry.controller_index = 0;
    Target target; target.type = Target::Type::Permanent; target.permanent_index = 0;
    entry.targets.push_back(target);
    REQUIRE(EffectHandler::Resolve(real, entry, *blood));
    Action cast; cast.kind = Action::Kind::CastFromHand; cast.card_name = source.m_name;
    cast.def = blood; cast.hand_index = -1; cast.cost = source.m_mana_cost; cast.is_noncreature = true;
    TurnSolver::Plan plan; plan.actions.push_back(cast);
    TurnSolver::ApplyPlan(s, plan, true);
    for (const GameState* state : {&s, &real})
    {
        const int i = LegacyFind(*state, 13); REQUIRE(i >= 0);
        const auto head = state->battlefield[i].delayed_death_head;
        REQUIRE(head != 0);
        const DelayedDeathNode& n = delayeddeath::At(*state, head);
        CHECK(n.source_lki.m_number == 81); CHECK(n.source_controller == 0);
        CHECK(n.source_lki.m_type_mask == source.m_type_mask);
        CHECK(n.amount == 3); CHECK(n.next == 0);
        CHECK(state->players[1].life == 20);
    }
}

TEST_CASE("Delayed gain results: a lock or gain prohibition prevents Remedy replacement")
{
    GameState s = LegacyBoard();
    LegacyPut(s, "Tainted Remedy", 11, 0);
    SUBCASE("controller-specific lock") { LegacyPut(s, kLegacyLock, 12, 1); }
    SUBCASE("turn-wide gain prohibition") { s.players_cant_gain_life_this_turn = true; }
    SUBCASE("player-specific lasting gain prohibition") { s.cant_gain_life_rest_of_game_mask |= 2u; }
    SUBCASE("static gain prohibition") { LegacyPut(s, "Sunspine Lynx", 12); }
    const auto prepared = delayedgain::Prepare(s, 1, 3);
    const std::vector<delayedgain::Result> expected{{0, 0}};
    REQUIRE(prepared.choices == expected);
    const auto event = delayedgain::Commit(s, prepared, 0);
    CHECK(event.gain == 0); CHECK(event.loss == 0);
    CHECK(s.players[1].life == 20); CHECK_FALSE(s.opponent_lost_life_this_turn);
}

TEST_CASE("Delayed gain results: replacements and actual-loss flags follow the gaining controller")
{
    GameState s = LegacyBoard();
    int gainer = 1;
    SUBCASE("opposing gainer") { LegacyPut(s, "Tainted Remedy", 11, 0); }
    SUBCASE("active gainer") { gainer = 0; LegacyPut(s, "Plague Drone", 11, 1); }
    const auto prepared = delayedgain::Prepare(s, gainer, 3);
    const std::vector<delayedgain::Result> expected{{0, 3}};
    REQUIRE(prepared.choices == expected);
    const auto event = delayedgain::Commit(s, prepared, 0);
    CHECK(event.player == gainer); CHECK(event.gain == 0); CHECK(event.loss == 3);
    CHECK(s.players[gainer].life == 17);
    CHECK(s.players[gainer].life_gained_this_turn == 0);
    CHECK(s.opponent_lost_life_this_turn == (gainer == 1));
}

TEST_CASE("Delayed gain results: every distinct Remedy Bilbo Rhox order is exposed")
{
    GameState s = LegacyBoard();
    LegacyPut(s, "Tainted Remedy", 11, 0);
    LegacyPut(s, "Bilbo, Birthday Celebrant", 12, 1);
    LegacyPut(s, "Rhox Faithmender", 13, 1);
    const auto prepared = delayedgain::Prepare(s, 1, 3);
    const std::vector<delayedgain::Result> expected{{0, 3}, {0, 4}, {0, 6}, {0, 7}, {0, 8}};
    REQUIRE(prepared.choices == expected);
    // The test supplies each explicit legal choice. The primitive chooses none.
    for (std::size_t i = 0; i < prepared.choices.size(); ++i)
    {
        GameState branch = s;
        const auto event = delayedgain::Commit(branch, prepared, i);
        CHECK(branch.players[1].life == 20 - expected[i].loss);
        CHECK(event.loss == expected[i].loss); CHECK(event.gain == 0);
    }
    CHECK_THROWS_AS(delayedgain::Commit(s, prepared, prepared.choices.size()), std::logic_error);
    CHECK(s.players[1].life == 20); // an unbound/stale result does not debit anything
}

TEST_CASE("Delayed gain results: ordinary gain replacement orders are also choices")
{
    GameState s = LegacyBoard();
    LegacyPut(s, "Bilbo, Birthday Celebrant", 12);
    LegacyPut(s, "Rhox Faithmender", 13);
    const auto prepared = delayedgain::Prepare(s, 0, 3);
    const std::vector<delayedgain::Result> expected{{7, 0}, {8, 0}};
    REQUIRE(prepared.choices == expected);
    const auto event = delayedgain::Commit(s, prepared, 0); // explicitly select double then plus
    CHECK(event.gain == 7); CHECK(event.loss == 0);
    CHECK(s.players[0].life == 27); CHECK(s.players[0].life_gained_this_turn == 7);
}

TEST_CASE("Delayed gain results: event snapshot differs from a later triggered gain")
{
    GameState s = LegacyBoard();
    LegacyPut(s, kLegacyLock, 11, 1);
    const auto event_locks = lifechange::Snapshot(s);
    s.battlefield.clear(); // the event's own result removed the last lock
    const auto simultaneous = delayedgain::Prepare(s, 1, 3, &event_locks);
    const std::vector<delayedgain::Result> blocked{{0, 0}};
    CHECK(simultaneous.choices == blocked);
    const auto later = delayedgain::Prepare(s, 1, 3);
    const std::vector<delayedgain::Result> permitted{{3, 0}};
    CHECK(later.choices == permitted);
}

TEST_CASE("Delayed gain results: a lifelink result commits before the life SBA")
{
    GameState s = LegacyBoard(); s.own_death_live = true;
    s.players[0].life = 2;
    bool remedied = false;
    SUBCASE("ordinary source lifelink saves lethal self damage") {}
    SUBCASE("Remedy replaces source lifelink into additional loss")
    { remedied = true; LegacyPut(s, "Tainted Remedy", 11, 1); }
    const auto event_locks = lifechange::Snapshot(s);
    const auto prepared = delayedgain::Prepare(s, 0, 3, &event_locks);
    REQUIRE(prepared.choices.size() == 1);
    lifechange::ChangeNoEvents(s, 0, -3, &event_locks); // the same event's damage result
    const auto deferred = delayedgain::Commit(s, prepared, 0);
    CHECK(deferred.gain == (remedied ? 0 : 3)); CHECK(deferred.loss == (remedied ? 3 : 0));
    CHECK(dmgev::SbaCheckpoint(s) == remedied);
    CHECK(s.players[0].life_gained_this_turn == (remedied ? 0 : 3));
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    if (!remedied) { CHECK(s.players[0].life == 2); }
}

TEST_CASE("Delayed gain results: watcher delivery is deferred until the caller's checkpoint")
{
    GameState s = LegacyBoard();
    SUBCASE("actual gain waits to fire Dina")
    {
        LegacyPut(s, "Dina, Soul Steeper", 11);
        const auto prepared = delayedgain::Prepare(s, 0, 3);
        const auto event = delayedgain::Commit(s, prepared, 0);
        CHECK(s.players[0].life == 23); CHECK(s.players[1].life == 20);
        CHECK_FALSE(s.opponent_lost_life_this_turn);
        FireLifegainWatchers(s, event.player, event.gain);
        CHECK(s.players[1].life == 19);
    }
    SUBCASE("converted loss waits to fire Exquisite Blood")
    {
        LegacyPut(s, "Tainted Remedy", 11); LegacyPut(s, "Exquisite Blood", 12);
        const auto prepared = delayedgain::Prepare(s, 1, 3);
        const auto event = delayedgain::Commit(s, prepared, 0);
        CHECK(s.players[1].life == 17); CHECK(s.players[0].life == 20);
        FireOppLifeLossWatchers(s, event.player, event.loss);
        CHECK(s.players[0].life == 23);
    }
}

TEST_CASE("Delayed gain results: more than 64 equal replacement instances are retained")
{
    GameState s = LegacyBoard();
    for (int n = 0; n < 65; ++n) { LegacyPut(s, "Bilbo, Birthday Celebrant", 100 + n); }
    const auto prepared = delayedgain::Prepare(s, 0, 1);
    const std::vector<delayedgain::Result> expected{{66, 0}};
    REQUIRE(prepared.choices == expected);
    const auto event = delayedgain::Commit(s, prepared, 0);
    CHECK(event.gain == 66); CHECK(s.players[0].life == 86);
}

TEST_CASE("Delayed gain results: logically paid sources do not replace or prohibit gain")
{
    GameState s = LegacyBoard();
    const int remedy = LegacyPut(s, "Tainted Remedy", 11, 1);
    const int rhox = LegacyPut(s, "Rhox Faithmender", 12);
    const int lynx = LegacyPut(s, "Sunspine Lynx", 13);
    s.battlefield[remedy].pay_sac_eaten = true;
    s.battlefield[rhox].pay_sac_eaten = true;
    s.battlefield[lynx].pay_sac_eaten = true;
    const auto prepared = delayedgain::Prepare(s, 0, 3);
    const std::vector<delayedgain::Result> expected{{3, 0}};
    REQUIRE(prepared.choices == expected);
}


TEST_CASE("Paid damage observers: paid sources provide no Purity Tamanoa or gain replacement")
{
    GameState s = LegacyBoard();
    const int purity = LegacyPut(s, "Purity", 61, 0);
    const int tamanoa = LegacyPut(s, "Tamanoa", 62, 0);
    const int rhox = LegacyPut(s, "Rhox Faithmender", 63, 0);
    s.dmg_events_armed = true;
    CHECK(dmgev::PurityProtects(s, 0));
    CHECK(dmgev::CountTamanoa(s, 0) == 1);
    CHECK(dmgev::ApplyLifegainReplacements(s, 0, 3) == 6);
    // Reservations have not paid the sacrifice: the marker remains false, as above.
    // A logically completed mana sacrifice must disappear from all three observers.
    for (int i : {purity, tamanoa, rhox}) { s.battlefield[i].pay_sac_eaten = true; }
    CHECK_FALSE(dmgev::PurityProtects(s, 0));
    CHECK(dmgev::CountTamanoa(s, 0) == 0);
    CHECK(dmgev::ApplyLifegainReplacements(s, 0, 3) == 3);
    // Definition/LKI access stays available: it is not itself a live-presence predicate.
    for (int i : {purity, tamanoa, rhox}) { CHECK(dmgev::Def(s.battlefield[i]) != nullptr); }
}

TEST_CASE("Paid damage observers: logically paid global restrictions are absent")
{
    GameState s = LegacyBoard();
    const int lynx = LegacyPut(s, "Sunspine Lynx", 61, 1);
    LegacyPut(s, "Purity", 62, 0);
    s.deck_has_static_life_locks = true;
    CHECK(PlayersCantGainLifeNow(s));
    CHECK(DamageCantBePreventedNow(s));
    CHECK_FALSE(dmgev::PurityProtects(s, 0));
    s.battlefield[lynx].pay_sac_eaten = true;
    CHECK_FALSE(PlayersCantGainLifeNow(s));
    CHECK_FALSE(DamageCantBePreventedNow(s));
    CHECK(dmgev::PurityProtects(s, 0));
    // Turn-scoped prohibitions retain their independent lifetime.
    s.players_cant_gain_life_this_turn = true;
    s.damage_cant_be_prevented_this_turn = true;
    CHECK(PlayersCantGainLifeNow(s));
    CHECK(DamageCantBePreventedNow(s));
    CHECK_FALSE(dmgev::PurityProtects(s, 0));
}

TEST_CASE("Paid damage observers: the real delayed route ignores paid Purity and Tamanoa")
{
    GameState s = LegacyBoard();
    s.dmg_events_armed = true;
    s.own_death_live = true;
    SUBCASE("a paid Purity does not replace the later damage")
    {
        const int p = LegacyPut(s, "Purity", 61, 0);
        s.battlefield[p].pay_sac_eaten = true;
    }
    SUBCASE("a paid Tamanoa does not observe the later damage")
    {
        const int p = LegacyPut(s, "Tamanoa", 61, 0);
        s.battlefield[p].pay_sac_eaten = true;
    }
    DelayedDeathNode node;
    node.source_lki = CardDatabase::Instance().Lookup("Searing Blood")->card;
    node.source_controller = 0;
    node.amount = 3;
    ResolveDelayedDeathDamageEvent(s, 0, node);
    CHECK(s.players[0].life == 17);
    CHECK(s.players[0].life_gained_this_turn == 0);
}


TEST_CASE("Paid damage observers: retained source definition still classifies life payment")
{
    GameState s = LegacyBoard();
    s.dmg_events_armed = true;
    LegacyPut(s, "Purity", 61, 0);
    const int canyon = LegacyPut(s, "Sunbaked Canyon", 62, 0);
    Permanent& source = s.battlefield[canyon];
    // This is a retained source of an already executing operation, not permission
    // to activate a logically absent permanent again. Def supplies source facts;
    // the individual live-observer loops enforce presence instead.
    SUBCASE("ordinary source") { }
    SUBCASE("source retained after logical departure") { source.pay_sac_eaten = true; }
    const auto* d = dmgev::Def(source);
    REQUIRE(d != nullptr);
    REQUIRE(d->params.tap_is_life_payment);
    CHECK(dmgev::CanPayManaTapLife(s, 0, *d));
    dmgev::ArmedManaTap(s, 0, source, 1);
    CHECK(s.players[0].life == 19); // paying life is not prevented by Purity
    CHECK(source.mana_tap_life_loss == 0); // no damage history was invented
    CHECK(source.mana_tap_mark == dmgev::kMarkLand);
    CHECK(s.players[0].life_gained_this_turn == 0);
}


TEST_CASE("Live damage event: Tamanoa captures precede Purity's optional-draw callback")
{
    GameState s = LegacyBoard(); s.dmg_events_armed = true;
    LegacyPut(s, "Purity", 11); LegacyPut(s, "Tamanoa", 12);
    LegacyPut(s, "Well of Lost Dreams", 13);
    s.floating_mana.colorless = 1;
    Card draw = CardDatabase::Instance().Lookup("Forest")->card;
    draw.m_number = 91; s.players[0].library.push_back(draw);
    int callback_calls = 0;
    bool depart = true;
    SUBCASE("source departs") {}
    SUBCASE("source changes controller") { depart = false; }
    XValueChooser callback = [&](const GameState&, int, const std::string&, int, int, int, int) {
        if (++callback_calls == 1)
        {
            const int i = LegacyFind(s, 12);
            REQUIRE(i >= 0);
            if (depart) { s.battlefield.erase(s.battlefield.begin() + i); }
            else { s.battlefield[i].controller_index = 1; }
        }
        return 0;
    };
    struct Scope
    {
        XValueChooser* old;
        explicit Scope(XValueChooser& callback) : old(g_play_x_value_chooser) { g_play_x_value_chooser = &callback; }
        ~Scope() { g_play_x_value_chooser = old; }
    } scope(callback);
    CHECK(dmgev::DealDamageEvent(s, 0, false, false, 2, 1, 0, "owned capture fixture") == 1);
    CHECK(callback_calls >= 1);
    CHECK(s.players[0].life == 23); // Purity 2, then the ORIGINAL controller's Tamanoa 1
    CHECK(s.players[1].life == 19);
}


TEST_CASE("Terastodon destination: only actual graveyard arrivals create Elephants")
{
    // Check both autonomous destruction loops and the human resolver. An Unearth
    // replacement still consumes one chosen target, but never supplies a token.
    for (int route : {0, 1, 2})
    {
        for (int destination : {0, 1, 2})
        {
            CAPTURE(route);
            CAPTURE(destination);
            GameState s = LegacyBoard();
            const int victim = LegacyPut(s, "Forest", 11);
            s.battlefield[victim].owner_index = 1; // token recipient follows controller, not owner
            s.battlefield[victim].tapped = true;
            s.battlefield[victim].unearthed = destination == 1;
            s.battlefield[victim].temp_indestructible = destination == 2;
            const int tera = LegacyPut(s, "Terastodon", 13);
            LoyaltyTargetChooser choose = [](const GameState&, int, const std::string&,
                                             const std::string&, const std::vector<int>&, int pick) {
                return pick;
            };
            struct Restore
            {
                LoyaltyTargetChooser* old_chooser = g_play_loyalty_chooser;
                decltype(g_tera_drain_hook) old_hook = g_tera_drain_hook;
                std::int8_t old_arm = heurarm::t_arm[heurarm::TERA_DRAIN_DOOMED];
                ~Restore()
                {
                    g_play_loyalty_chooser = old_chooser;
                    g_tera_drain_hook = old_hook;
                    heurarm::t_arm[heurarm::TERA_DRAIN_DOOMED] = old_arm;
                }
            } restore;
            g_play_loyalty_chooser = route == 2 ? &choose : nullptr;
            g_tera_drain_hook = route == 1 ? +[](GameState&, int, int) {} : nullptr;
            heurarm::t_arm[heurarm::TERA_DRAIN_DOOMED] = 1;
            FireOwnEtbTriggers(s, 0, tera, std::string(), 1);
            int tokens = 0;
            for (const Permanent& p : s.battlefield)
            {
                if (!p.is_token) { continue; }
                ++tokens;
                CHECK(p.controller_index == 0);
                CHECK(p.EffectivePower() == 3);
            }
            CHECK(tokens == (destination == 0 ? 1 : 0));
            CHECK(s.players[0].graveyard.empty());
            CHECK(s.players[1].graveyard.size() == (destination == 0 ? 1u : 0u));
            CHECK(s.exile.size() == (destination == 1 ? 1u : 0u));
            CHECK((LegacyFind(s, 11) >= 0) == (destination == 2));
            CHECK(LegacyFind(s, 13) >= 0);
        }
    }
}
