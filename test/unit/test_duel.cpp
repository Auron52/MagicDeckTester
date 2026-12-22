// DUEL S1 (docs/design/duel-s1-plan.md): the channel between two mirrored states, combat between them with the
// defender's searched blocks, and a whole duel's determinism.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/AIEngine.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "core/ControlInject.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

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

// A vanilla creature (no card definition), owned and controlled by player 0 of its own state.
Permanent& Body(GameState& s, const std::string& name, int number, int power, int toughness,
                std::initializer_list<Keyword> kws = {})
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    for (Keyword k : kws) { p.card.AddKeyword(k); }
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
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

int Count(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == k) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("Duel channel: a projection carries the owner's public characteristics and maps back")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(b, "Test Flier", 7, 2, 3, { Keyword::Flying });
    b.battlefield.back().tapped = true;
    b.players[0].life = 13;
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    REQUIRE(g.perms.size() == 1);
    const int pi = Find(a, duel::kProjBase + 7);
    REQUIRE(pi >= 0);
    const Permanent& p = a.battlefield[static_cast<std::size_t>(pi)];
    CHECK(p.controller_index == 1);
    CHECK(p.card.m_name.str() == "Test Flier (opp)");
    CHECK(p.card.m_power.value_or(-1) == 2);
    CHECK(p.card.m_toughness.value_or(-1) == 3);
    CHECK(p.card.HasKeyword(Keyword::Flying));
    CHECK(p.tapped);
    CHECK(p.def_absent);
    CHECK(a.players[1].life == 13);
    CHECK(duel::OwnerNumber(p.card.m_number) == 7);
    // Re-projecting replaces the view instead of adding to it.
    duel::Project(a, duel::Snapshot(b));
    int n = 0;
    for (const Permanent& q : a.battlefield) { if (q.controller_index == 1) { ++n; } }
    CHECK(n == 1);
}

TEST_CASE("Duel channel: destroy, bounce, exile, tap and life cross to the owner")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(b, "Bear One", 1, 2, 2);
    Body(b, "Bear Two", 2, 2, 2);
    Body(b, "Bear Three", 3, 2, 2);
    Body(b, "Bear Four", 4, 2, 2);
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    // A's turn: it kills #1, bounces #2, exiles #3, taps #4 and deals 5 damage.
    auto take = [&](int num) {
        const int i = Find(a, duel::kProjBase + num);
        Card c = a.battlefield[static_cast<std::size_t>(i)].card;
        a.battlefield.erase(a.battlefield.begin() + i);
        return c;
    };
    a.players[1].graveyard.push_back(take(1));
    a.players[1].hand.push_back(take(2));
    a.exile.push_back(take(3));
    a.battlefield[static_cast<std::size_t>(Find(a, duel::kProjBase + 4))].tapped = true;
    a.players[1].life -= 5;
    std::vector<std::string> notes;
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full, &notes);
    CHECK(notes.empty());
    CHECK(Count(m, duel::MsgKind::Life) == 1);
    CHECK(Count(m, duel::MsgKind::Destroy) == 1);
    CHECK(Count(m, duel::MsgKind::Bounce) == 1);
    CHECK(Count(m, duel::MsgKind::Exile) == 1);
    CHECK(Count(m, duel::MsgKind::Tap) == 1);
    CHECK(duel::Apply(b, m));
    CHECK(b.players[0].life == 15);
    CHECK(Find(b, 1) < 0);
    CHECK(Find(b, 2) < 0);
    CHECK(Find(b, 3) < 0);
    REQUIRE(Find(b, 4) >= 0);
    CHECK(b.battlefield[static_cast<std::size_t>(Find(b, 4))].tapped);
    bool in_gy = false, in_hand = false;
    for (const Card& c : b.players[0].graveyard) { if (c.m_number == 1) { in_gy = true; } }
    for (const Card& c : b.players[0].hand) { if (c.m_number == 2) { in_hand = true; } }
    CHECK(in_gy);
    CHECK(in_hand);
}

TEST_CASE("Duel channel: the engine's own exile and bounce of a projection cross as exile and bounce, not destroy")
{
    // 2026-12-04: projections are numbered from 700000, above the passive opponent's spawn base (500000), and the
    // engine's ">= kFirstOppSpawnNumber" token tests made a projection "cease to exist" when Parallax Wave exiled it
    // (FadeExilePermanent) or a bounce returned it (ReturnPermanentToOwnersHand): the channel then saw it vanish and
    // sent DESTROY (dies triggers in the owner's state). A non-token projection must land in exile / its hand.
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(b, "Bear One", 1, 2, 2);
    Body(b, "Bear Two", 2, 2, 2);
    Permanent& tok = Body(b, "Bear Token", 1001, 2, 2);
    tok.is_token = true;
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    CHECK_FALSE(GameState::IsSpawnNumber(duel::kProjBase + 1));
    CHECK(GameState::IsSpawnNumber(GameState::kFirstOppSpawnNumber));
    CHECK(FadeExilePermanent(a, 0, 0, "Parallax Wave", duel::kProjBase + 1, /*linked=*/false));
    CHECK(ReturnPermanentToOwnersHand(a, Find(a, duel::kProjBase + 2), std::string()));
    CHECK(FadeExilePermanent(a, 0, 0, "Parallax Wave", duel::kProjBase + 1001, /*linked=*/false));
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    // WP3 (R2-17): the exiled token ceases to exist, but it crosses as the EXILE it was (it did not die).
    CHECK(Count(m, duel::MsgKind::Exile) == 2);
    CHECK(Count(m, duel::MsgKind::Bounce) == 1);
    CHECK(Count(m, duel::MsgKind::Destroy) == 0);
}

TEST_CASE("Duel channel: the damage-only channel carries life loss and nothing else")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(b, "Bear", 1, 2, 2);
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    const int i = Find(a, duel::kProjBase + 1);
    a.players[1].graveyard.push_back(a.battlefield[static_cast<std::size_t>(i)].card);
    a.battlefield.erase(a.battlefield.begin() + i);
    a.players[1].life -= 4;
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Damage);
    REQUIRE(m.size() == 1);
    CHECK(m[0].kind == duel::MsgKind::Life);
    CHECK(m[0].amount == -4);
    // A life GAIN given to the other side is not damage.
    GameState a2 = Fresh();
    const duel::Given g2 = duel::Project(a2, duel::Snapshot(b));
    a2.players[1].life += 3;
    CHECK(duel::Diff(a2, g2, duel::Channel::Damage).empty());
}

TEST_CASE("Duel combat: the defender's searched blocks kill an attacker with a surviving blocker")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Attacker", 1, 3, 3);
    Body(b, "Small", 1, 2, 2);
    Body(b, "Wall", 2, 4, 4);
    duel::Project(a, duel::Snapshot(b));
    const std::vector<int> atk{ Find(a, 1) };
    const ctrlblock::Plan p = duel::SearchBlocks(a, atk, 0, -1, /*unlimited=*/true);
    REQUIRE(p.by_atk.size() == 1);
    REQUIRE(p.by_atk[0].size() >= 1);
    // The 4/4 kills the 3/3 and survives; whatever else joins, the 4/4 must be in the block.
    bool wall = false;
    for (int num : p.by_atk[0]) { if (num == duel::kProjBase + 2) { wall = true; } }
    CHECK(wall);
    // Resolve the real combat in A's state with that declaration and carry the result across.
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    const std::vector<int> atk2{ Find(a, 1) };
    const ctrlblock::Plan p2 = duel::SearchBlocks(a, atk2, 0, -1, true);
    ctrlblock::ForcePlanForTest(&p2);
    ResolveCombatDamage(a, atk2, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    CHECK(Find(a, 1) < 0);                        // A's attacker died in A's own state
    CHECK(a.players[1].life == 20);               // nothing got through
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::Destroy) == (Find(a, duel::kProjBase + 1) < 0 ? 1 : 0));
    CHECK(Count(m, duel::MsgKind::Life) == 0);
}

TEST_CASE("Duel combat: facing lethal, the defender chumps; otherwise it does not throw a creature away")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Big", 1, 5, 5);
    Body(b, "Chump", 1, 1, 1);
    b.players[0].life = 5;
    duel::Project(a, duel::Snapshot(b));
    const std::vector<int> atk{ Find(a, 1) };
    ctrlblock::Plan p = duel::SearchBlocks(a, atk, 0, -1, true);
    REQUIRE(p.by_atk.size() == 1);
    CHECK(p.by_atk[0].size() == 1);   // chump: the alternative is death

    GameState a2 = Fresh(), b2 = Fresh();
    Body(a2, "Big", 1, 5, 5);
    Body(b2, "Chump", 1, 1, 1);
    b2.players[0].life = 20;
    duel::Project(a2, duel::Snapshot(b2));
    const std::vector<int> atk2{ Find(a2, 1) };
    p = duel::SearchBlocks(a2, atk2, 0, -1, true);
    CHECK(p.by_atk[0].empty());       // at 20 life the 1/1 is worth more on the board
}

TEST_CASE("Duel EE defender keeps its Presence when a vanilla body can trade")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Attacker", 1, 3, 3);
    Body(b, "Enchantress's Presence", 1, 3, 3);
    Body(b, "Vanilla", 2, 3, 3);
    b.players[0].life = 3; // unblocked damage is lethal; either body can trade
    duel::Project(a, duel::Snapshot(b));
    duelprov::OpponentProfile opp;
    EnchantedEveningDuel provider(opp);
    const duel::BlockPrune bp{ nullptr, nullptr, &provider };
    const ctrlblock::Plan plan = duel::SearchBlocks(a, { Find(a, 1) }, 0, -1, true,
                                                    nullptr, nullptr, &bp);
    REQUIRE(plan.by_atk.size() == 1);
    REQUIRE(plan.by_atk[0].size() == 1);
    CHECK(plan.by_atk[0][0] == duel::kProjBase + 2);
}

TEST_CASE("Duel Vexing Devil kill blocker choice compares the trade with taking four")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Vexing Devil", 1, 4, 3);
    Body(b, "Trade blocker", 1, 3, 3);
    duel::Project(a, duel::Snapshot(b));
    CHECK_FALSE(duel::SearchDevilKillChoice(a, 1, 4, 1, nullptr)); // keep 3/3, take four

    GameState c = Fresh(), d = Fresh();
    Body(c, "Vexing Devil", 1, 4, 3);
    Body(d, "Surviving blocker", 1, 4, 5);
    duel::Project(c, duel::Snapshot(d));
    CHECK(duel::SearchDevilKillChoice(c, 1, 4, 1, nullptr)); // block and keep 4/5
}

TEST_CASE("Duel combat: a flier cannot be blocked by a ground projection")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Bird", 1, 2, 2, { Keyword::Flying });
    Body(b, "Ground", 1, 5, 5);
    duel::Project(a, duel::Snapshot(b));
    const std::vector<int> atk{ Find(a, 1) };
    const ctrlblock::Plan p = duel::SearchBlocks(a, atk, 0, -1, true);
    CHECK(p.by_atk[0].empty());
}

TEST_CASE("Duel runner: two creature decks play to a result, deterministically")
{
    EnsureCardsLoaded();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto run = [&](std::uint64_t sa, std::uint64_t sb)
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = sa;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = sb;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit";
        return duel::RunDuel(c);
    };
    const duel::DuelResult r1 = run(100, 201);
    const duel::DuelResult r2 = run(100, 201);
    CHECK(r1.winner == r2.winner);
    CHECK(r1.round == r2.round);
    CHECK(r1.a_life == r2.a_life);
    CHECK(r1.b_life == r2.b_life);
    CHECK(r1.a_digest == r2.a_digest);
    CHECK(r1.b_digest == r2.b_digest);
    CHECK(r1.a_on_play);              // seed 100 is even: A on the play
    CHECK(!r1.parity_forced);
    CHECK(r1.round >= 1);
    // Creature decks at 20 life resolve well inside 15 rounds, and the loser is at or below 0.
    CHECK(r1.winner != 0);
    if (r1.winner == 1) { CHECK(r1.b_life <= 0); }
    if (r1.winner == 2) { CHECK(r1.a_life <= 0); }
}

TEST_CASE("Duel runner: arm A (one-way) -- no blocks, damage-only channel, life taken only")
{
    EnsureCardsLoaded();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto run = [&]
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 100;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 201;
        c.a.blocks = duel::Blocks::None;
        c.b.blocks = duel::Blocks::None;
        c.b.channel = duel::Channel::Damage;
        c.b.life_taken_only = true;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-oneway";
        return duel::RunDuel(c);
    };
    const duel::DuelResult r1 = run();
    const duel::DuelResult r2 = run();
    CHECK(r1.winner == r2.winner);
    CHECK(r1.round == r2.round);
    CHECK(r1.a_digest == r2.a_digest);
    CHECK(r1.b_digest == r2.b_digest);
    CHECK(r1.blocks_searched == 0);   // nobody blocks in arm A
    CHECK(r1.winner != 0);
    if (r1.winner == 1) { CHECK(r1.b_life <= 0); }   // B's life as A saw it: 20 - the damage A dealt
    if (r1.winner == 2) { CHECK(r1.a_life <= 0); }
}

TEST_CASE("Duel race lookahead: the projected opponent attacks, we block with the searched declaration")
{
    EnsureCardsLoaded();
    // Our state: a 4/4 wall and a 1/1; theirs: a 3/3 and a 2/2 (projected, tapped from their last attack).
    GameState a = Fresh(), b = Fresh();
    Body(a, "Wall", 1, 4, 4);
    Body(a, "Small", 2, 1, 1);
    Body(b, "Bear", 1, 3, 3).tapped = true;
    Body(b, "Cub", 2, 2, 2);
    duel::Project(a, duel::Snapshot(b));
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    CHECK(duel::LookaheadOpponentCombat(a));
    CHECK(duel::t_lookahead.calls == 1);
    // Both attacked (their untap step untapped the 3/3). The 4/4 blocks one of them and kills it without dying.
    CHECK(Find(a, 1) >= 0);                                   // the wall survived
    int theirs = 0;
    for (const Permanent& p : a.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        ++theirs;
        CHECK(p.tapped);                                      // it attacked: tapped through our next turn
    }
    CHECK(theirs <= 1);                                       // at least one died attacking into the wall
    CHECK(a.players[0].life >= 17);

    // No blocks: 5 damage.
    GameState c = Fresh(), d = Fresh();
    Body(c, "Wall", 1, 4, 4);
    Body(d, "Bear", 1, 3, 3);
    Body(d, "Cub", 2, 2, 2);
    duel::Project(c, duel::Snapshot(d));
    duel::t_lookahead.blocks = duel::Blocks::None;
    CHECK(duel::LookaheadOpponentCombat(c));
    CHECK(c.players[0].life == 15);
    CHECK(Find(c, duel::kProjBase + 1) >= 0);

    // Lethal: we are dead (false).
    GameState e = Fresh(), f = Fresh();
    e.players[0].life = 3;
    Body(f, "Bear", 1, 3, 3);
    duel::Project(e, duel::Snapshot(f));
    CHECK(!duel::LookaheadOpponentCombat(e));
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("Duel runner: the shared mulligan gives the same duel as computing it here, and race lookahead runs")
{
    EnsureCardsLoaded();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto run = [&](const std::string& key, bool race)
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 102;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 203;
        c.a.share_key = key.empty() ? "" : "A" + key;
        c.b.share_key = key.empty() ? "" : "B" + key;
        c.a.race = race;
        c.b.race = race;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-share";
        return duel::RunDuel(c);
    };
    const duel::DuelResult first = run("|unit-share-1", false);    // computes and publishes
    const duel::DuelResult second = run("|unit-share-1", false);   // copies
    CHECK(first.a_cost.mull == 1);
    CHECK(second.a_cost.mull == 2);
    CHECK(second.b_cost.mull == 2);
    CHECK(first.winner == second.winner);
    CHECK(first.round == second.round);
    CHECK(first.a_digest == second.a_digest);
    CHECK(first.b_digest == second.b_digest);
    CHECK(first.units == second.units);
    CHECK(first.a_cost.hand == second.a_cost.hand);
    const duel::DuelResult own = run("", false);                    // the mulligan on the side's own thread
    CHECK(own.a_cost.mull == 0);
    CHECK(own.a_cost.hand == first.a_cost.hand);                     // same keep either way
    const duel::DuelResult raced = run("|unit-share-1", true);
    CHECK(raced.a_cost.la_calls + raced.b_cost.la_calls > 0);       // the opponent attacked inside the lookahead
    CHECK(raced.winner != 0);
}

// ---- Duel model fixes (seventh agent, 2026-12-04): searched land life, Vexing Devil's defender choice ----
namespace
{
struct DuelFlagScope
{
    bool& f; bool saved;
    DuelFlagScope(bool& flag, bool on) : f(flag), saved(flag) { f = on; }
    ~DuelFlagScope() { f = saved; }
};
struct DuelIntScope
{
    int& f; int saved;
    DuelIntScope(int& v, int to) : f(v), saved(v) { f = to; }
    ~DuelIntScope() { f = saved; }
};
const CardDefinition& DefD(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CardD(const std::string& name, int number)
{
    Card c = DefD(name).card;
    c.m_number = number;
    return c;
}
GameState LandLifeBase(int life)
{
    EnsureCardsLoaded();
    static const GenericProvider gp;
    GameState s;
    s.m_provider          = &gp;
    s.active_player_index = 0;
    s.turn_number         = 2;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.own_death_live      = true;
    s.players[0].library.push_back(CardD("Forest", 900));
    s.players[0].library.push_back(CardD("Plains", 901));
    s.players[0].library.push_back(CardD("Temple Garden", 902));
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CardD("Calming Verse", 910 + k)); }
    s.players[0].hand.push_back(CardD("Windswept Heath", 70));
    return s;
}
// (fetch target, pin) of every enumerated plan that plays Windswept Heath.
std::set<std::pair<std::string, int>> HeathOptions(const GameState& s)
{
    std::set<std::pair<std::string, int>> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { if (p.land_to_play == "Windswept Heath") { out.insert({ p.fetch_target, p.rad_mode }); } }
    return out;
}
}   // namespace

// The crack targets ("" = the held fetch) of every Windswept Heath plan, and the pins of every Temple Garden plan.
std::set<std::string> HeathTargets(const GameState& s)
{
    std::set<std::string> out;
    for (const auto& o : HeathOptions(s)) { out.insert(o.first); }
    return out;
}
std::set<int> GardenPins(const GameState& s)
{
    std::set<int> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { if (p.land_to_play == "Temple Garden") { out.insert(p.rad_mode); } }
    return out;
}

TEST_CASE("Duel land timing: a fetch is held unless the line needs its land now; a shock pays only when its mana is needed")
{
    {   // goldfish (flag off): the provider's top-1 fetch width, cracked on play, no pin
        GameState s = LandLifeBase(20);
        const auto opts = HeathOptions(s);
        REQUIRE(opts.size() == 1);
        CHECK(opts.begin()->second == -1);
        CHECK_FALSE(opts.begin()->first.empty());
    }
    DuelFlagScope f(duelhook::t_land_life, true);
    {   // duel, nothing to cast: no crack is needed now -- only the HELD fetch is offered (it cracks at the end of the
        // opponent's turn), at life 20 too (the old hold existed only at life <= 3)
        const auto t = HeathTargets(LandLifeBase(20));
        CHECK(t == std::set<std::string>{ "" });
    }
    {   // duel, Utopia Sprawl in hand: the crack is needed for a Forest (Forest or Temple Garden), never for Plains
        GameState s = LandLifeBase(20);
        s.players[0].hand.push_back(CardD("Utopia Sprawl", 73));
        const auto t = HeathTargets(s);
        CHECK(t.count("") == 1);
        CHECK(t.count("Forest") == 1);
        CHECK(t.count("Plains") == 0);
    }
    {   // a hand Temple Garden, nothing to cast: it enters TAPPED (pin 0) -- the pay is not a searched option
        GameState s = LandLifeBase(20);
        s.players[0].hand.clear();
        s.players[0].hand.push_back(CardD("Temple Garden", 71));
        CHECK(GardenPins(s) == std::set<int>{ 0 });
        // ...and with Utopia Sprawl in hand the line that casts it needs the Garden's mana now: PAY rides beside it
        s.players[0].hand.push_back(CardD("Utopia Sprawl", 74));
        CHECK(GardenPins(s) == std::set<int>{ 0, 1 });
    }
    {   // the end-of-opponent's-turn crack: the fetched shock enters TAPPED, only the fetch's 1 life is paid
        GameState g = LandLifeBase(20);
        PerformFetch(g, 0, DefD("Windswept Heath").params, "Temple Garden", LandEntryTap::ForcedTapped);
        REQUIRE_FALSE(g.battlefield.empty());
        CHECK(g.battlefield.back().card.m_name.str() == "Temple Garden");
        CHECK(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 19);
    }
}

TEST_CASE("Duel land timing: an open extra land drop keeps the crack its continuation may need (Exploration)")
{
    // exp7 Critter e096 (duel-critter agent, 2026-12-06): T2 with Exploration out, a held Windswept Heath, Wooded
    // Foothills + Forest in hand and Parallax Wave (2WW) in hand. Wave needs both cracks AND Exploration's second land
    // drop, which only a site-10 continuation reaches -- and a continuation cannot crack a held fetch before its casts.
    // The fold dropped the section's cracks ("the same actions without them"), so turn-2 Wave was unfindable.
    DuelFlagScope f(duelhook::t_land_life, true);
    GameState s = LandLifeBase(20);
    s.players[0].hand.push_back(CardD("Forest", 72));
    s.deck_has_static_land_drops = true;
    {   // one drop (no Exploration): nothing is cast this section, so only the HELD Heath is offered (unchanged)
        CHECK(HeathTargets(s) == std::set<std::string>{ "" });
    }
    {   // Exploration: a second drop is open after the Heath, with the Forest left in hand -- the cracks stay searched
        Card ex = CardD("Exploration", 75);
        Permanent p;
        p.card = ex;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
        s.players[0].bonus_land_drops_this_turn = 1;
        const auto t = HeathTargets(s);
        CHECK(t.count("") == 1);
        CHECK(t.size() > 1);
        // ...and with no other land in hand no continuation can follow: held only again
        s.players[0].hand.pop_back();
        CHECK(HeathTargets(s) == std::set<std::string>{ "" });
    }
}

TEST_CASE("Duel fetch modes: top1 = the goldfish width, basic = the basics that cover the hand's missing colours")
{
    DuelFlagScope f(duelhook::t_land_life, true);
    GameState s = LandLifeBase(20);
    s.players[0].hand.push_back(CardD("Utopia Sprawl", 73));
    {   // TOP1: at most one crack target beside the hold
        DuelIntScope m(duelhook::t_fetch_mode, 1);
        CHECK(HeathTargets(s).size() <= 2);
    }
    {   // BASIC, green missing: the crack (needed for Sprawl) fetches the Forest only
        DuelIntScope m(duelhook::t_fetch_mode, 2);
        CHECK(HeathTargets(s) == std::set<std::string>{ "", "Forest" });
    }
    {   // BASIC, Enchanted Evening ({W/U}{W/U}) in hand and no land: only Plains covers the hybrid requirement
        std::vector<std::string> c{ "Forest", "Plains", "Temple Garden" };
        GameState g = LandLifeBase(20);
        g.players[0].hand.push_back(CardD("Enchanted Evening", 72));
        DuelBasicFetchPrune(g, 0, c);
        REQUIRE(c.size() == 1);
        CHECK(c[0] == "Plains");
    }
}

TEST_CASE("Duel Vexing Devil: the defender's rule -- kill blocker, spare wall, spare removal, going off soon")
{
    EnsureCardsLoaded();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = 20;
    // flag off: the passive rule (takes at 20)
    CHECK(VexingDevilOpponentTakesDamage(s, 0, 1, 4));
    DuelFlagScope f(duelhook::t_vexing_defender, true);
    CHECK(VexingDevilOpponentTakesDamage(s, 0, 1, 4));          // empty board, nothing held: take the 4
    { GameState g = s; g.turn_number = 6; CHECK(VexingDevilOpponentTakesDamage(g, 0, 1, 4)); }   // late alone: take
    { GameState g = s; g.players[1].life = 4; CHECK_FALSE(VexingDevilOpponentTakesDamage(g, 0, 1, 4)); }   // lethal
    auto creature = [](int num, int ctrl, int pw, int tg)
    {
        Permanent p;
        p.card.m_name = "Opalescent Bear (opp)";
        p.card.RehashName();
        p.card.AddType(CardType::Creature);
        p.card.m_power = pw;
        p.card.m_toughness = tg;
        p.card.m_number = num;
        p.controller_index = ctrl;
        p.owner_index = ctrl;
        p.def_absent = true;
        return p;
    };
    {   // (a) a blocker that kills the 4/3
        GameState g = s;
        g.battlefield.push_back(creature(700001, 1, 3, 3));
        CHECK_FALSE(VexingDevilOpponentTakesDamage(g, 0, 1, 4));
        g.battlefield.back().card.m_power = 2;
        CHECK(VexingDevilOpponentTakesDamage(g, 0, 1, 4));
    }
    {   // (a2) a 5-toughness wall we can spare -- not when the attacker has another 3-power creature it must hold off
        GameState g = s;
        g.battlefield.push_back(creature(700002, 1, 2, 5));
        CHECK_FALSE(VexingDevilOpponentTakesDamage(g, 0, 1, 4));
        g.battlefield.push_back(creature(700003, 0, 3, 3));
        CHECK(VexingDevilOpponentTakesDamage(g, 0, 1, 4));
    }
    {   // (b) / (c): the defender's own reasons count only at the REAL resolution, never in a copy
        GameState g = s;
        duelhook::t_devil = duelhook::DevilDefender{ &g, 1, false };
        CHECK_FALSE(VexingDevilOpponentTakesDamage(g, 0, 1, 4));    // removal to spare
        GameState copy = g;
        CHECK(VexingDevilOpponentTakesDamage(copy, 0, 1, 4));      // the Devil's controller cannot see the hand
        duelhook::t_devil = duelhook::DevilDefender{ &g, 0, true };
        CHECK_FALSE(VexingDevilOpponentTakesDamage(g, 0, 1, 4));    // going off soon
        duelhook::t_devil = duelhook::DevilDefender{};
    }
}

TEST_CASE("Duel block prune: a safe block drops 'no block' only when no trick is possible")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Attacker", 1, 3, 3);
    Body(b, "Wall", 2, 1, 4);     // survives the 3/3 (toughness 4 > 3), does not kill it
    duel::Project(a, duel::Snapshot(b));
    const std::vector<int> atk{ Find(a, 1) };
    const duel::TrickList none;
    const duel::TrickList pump{ duel::TrickCard{ 1, false } };
    duel::BlockSearchStats st;
    {   // off: both declarations (no block first) are resolved
        duel::SearchBlocks(a, atk, 0, -1, true, nullptr, &st);
        CHECK(st.cands == 2);
        CHECK(st.pruned == 0);
    }
    {   // on, no tricks on either side: "no block" is removed, the wall blocks
        const duel::BlockPrune bp{ &none, &none };
        const ctrlblock::Plan p = duel::SearchBlocks(a, atk, 0, -1, true, nullptr, &st, &bp);
        CHECK(st.pruned == 1);
        CHECK(st.cands == 1);
        REQUIRE(p.by_atk.size() == 1);
        CHECK(p.by_atk[0].size() == 1);
    }
    {   // the attacker's deck has a 1-mana trick but no untapped land: still not possible
        const duel::BlockPrune bp{ &pump, &none };
        duel::SearchBlocks(a, atk, 0, -1, true, nullptr, &st, &bp);
        CHECK(st.pruned == 1);
        GameState a2 = a;   // one untapped land: the trick is possible, "no block" stays
        Permanent land;
        land.card = CardDatabase::Instance().Lookup("Forest")->card;
        land.card.m_number = 40;
        land.controller_index = 0;
        land.owner_index = 0;
        a2.battlefield.push_back(land);
        duel::SearchBlocks(a2, atk, 0, -1, true, nullptr, &st, &bp);
        CHECK(st.pruned == 0);
        CHECK(st.cands == 2);
    }
    {   // an unsafe block (the 3/3 kills a 2/2): nothing is pruned
        GameState c = Fresh(), d = Fresh();
        Body(c, "Attacker", 1, 3, 3);
        Body(d, "Small", 2, 2, 2);
        duel::Project(c, duel::Snapshot(d));
        const duel::BlockPrune bp{ &none, &none };
        duel::SearchBlocks(c, { Find(c, 1) }, 0, -1, true, nullptr, &st, &bp);
        CHECK(st.pruned == 0);
    }
    // the classifier: Lightning Bolt is a trick, Force of Vigor is not
    Decklist dl;
    for (const char* n : { "Lightning Bolt", "Force of Vigor", "Forest" })
    { dl.mainboard.push_back(CardDatabase::Instance().Lookup(n)->card); }
    const duel::TrickList tl = duel::TricksOf(dl.mainboard);
    REQUIRE(tl.size() == 1);
    CHECK(tl[0].mv == 1);
}

// ---- INSTANT-SPEED RESPONSES (plan section 6 item 7) and the DEVELOPMENT FORECAST (spec 2.4) -------------------------
namespace
{
Permanent& WaveD(GameState& s, int number, int counters)
{
    Permanent p;
    p.card.m_name = "Parallax Wave";
    p.card.RehashName();
    p.card.AddType(CardType::Enchantment);
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.fade_counters = counters;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
}  // namespace

TEST_CASE("Duel response: the Wave exiles an unblockable lethal-ish attacker, and keeps its counter when a safe block exists")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Big", 1, 5, 5);
    b.players[0].life = 6;
    duel::Project(a, duel::Snapshot(b));
    std::vector<int> atk{ Find(a, 1) };
    // No counter: pass is the only candidate.
    duel::WaveChoice w0 = duel::SearchWaveBlocks(a, atk, 0, 1, /*wave_left=*/0, true, nullptr, /*real_exile=*/true);
    CHECK(w0.exile.empty());
    CHECK(w0.subsets == 1);
    // One counter: exiling the 5/5 saves 5 life (and the price is the same either way).
    duel::WaveChoice w1 = duel::SearchWaveBlocks(a, atk, 0, 1, 1, true, nullptr, true);
    REQUIRE(w1.exile.size() == 1);
    CHECK(w1.exile[0] == 1);
    CHECK(w1.subsets == 2);
    CHECK(duel::t_leaf_waves == nullptr);   // restored

    // A wall that survives the 5/5: blocking costs nothing, so the counter is kept.
    GameState c = Fresh(), d = Fresh();
    Body(c, "Big", 1, 5, 5);
    Body(d, "Wall", 1, 1, 6);
    duel::Project(c, duel::Snapshot(d));
    std::vector<int> atk2{ Find(c, 1) };
    duel::WaveChoice w2 = duel::SearchWaveBlocks(c, atk2, 0, 1, 1, true, nullptr, true);
    CHECK(w2.exile.empty());
    REQUIRE(w2.plan.by_atk.size() == 1);
    CHECK(w2.plan.by_atk[0].size() == 1);

    // Real exile + rebuild: the exiled attacker leaves the battlefield and the attacker list.
    GameState e = Fresh(), f = Fresh();
    Body(e, "Big", 1, 5, 5);
    Body(e, "Bear", 2, 2, 2);
    duel::Project(e, duel::Snapshot(f));
    std::vector<int> atk3{ Find(e, 1), Find(e, 2) };
    std::vector<int> nums{ 1, 2 };
    ctrlinject::ApplyOwnerOp(e, ctrlinject::OwnerOp::Exile, { 1 });
    int decl = 0;
    duel::RebuildAttackers(e, nums, 2, atk3, decl);
    REQUIRE(atk3.size() == 1);
    CHECK(e.battlefield[static_cast<std::size_t>(atk3[0])].card.m_number == 2);
    CHECK(decl == 1);
}

TEST_CASE("Duel response (WP14a): a Wave exile comes back -- at the next turn when the Wave is spent, later with counters")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Big", 1, 5, 5);
    Body(a, "Bear", 2, 2, 2);
    b.players[0].life = 10;
    duel::Project(a, duel::Snapshot(b));
    const duel::LeafScore both = duel::DefenderLeaf(a);   // the 5/5 and the 2/2 attack from next turn
    GameState x = a;
    const duel::LeafReturn big = duel::ReturnStatsOf(x.battlefield[static_cast<std::size_t>(Find(x, 1))], x);
    CHECK(big.pow == 5);
    CHECK(big.tough == 5);
    x.battlefield.erase(x.battlefield.begin() + Find(x, 1));
    const duel::LeafScore gone = duel::DefenderLeaf(x);   // the old model: the exile is permanent
    CHECK(both < gone);
    std::vector<duel::LeafWave> w{ duel::LeafWave{ 0, { big } } };
    duel::t_leaf_waves = &w;
    const duel::LeafScore spent = duel::DefenderLeaf(x);   // 0 counters: sacrificed at our upkeep, back next turn
    w[0].left = 3;
    const duel::LeafScore held = duel::DefenderLeaf(x);    // 3 counters: back for their 4th turn from now
    duel::t_leaf_waves = nullptr;
    CHECK(spent.tier == both.tier);
    CHECK(spent.clock == both.clock);
    CHECK(spent.board == both.board);
    CHECK(spent < gone);
    CHECK(spent < held);
    CHECK(held.clock < 1000);
    // An empty Wave list is the plain leaf.
    std::vector<duel::LeafWave> none;
    duel::t_leaf_waves = &none;
    const duel::LeafScore plain = duel::DefenderLeaf(a);
    duel::t_leaf_waves = nullptr;
    CHECK(!(plain < both));
    CHECK(!(both < plain));
}

TEST_CASE("Duel response (WP14a): the search does not count a drained Wave's exiles as gone for good")
{
    EnsureCardsLoaded();
    // Two 4/4s, life 9, one Wave with 2 counters, nothing to block with. Exiling both (0 counters left) saves 8 now,
    // but both are back next turn: 9 -> 1 -> dead at their 2nd turn. Exiling one keeps a counter: 9-4 = 5 now, the
    // exiled one back at their 3rd turn -- 5-4 = 1, then dead at their 2nd turn too; ties go to life (both = 9).
    GameState a = Fresh(), b = Fresh();
    Body(a, "Ogre", 1, 4, 4);
    Body(a, "Ogre", 2, 4, 4);
    b.players[0].life = 9;
    duel::Project(a, duel::Snapshot(b));
    std::vector<int> atk{ Find(a, 1), Find(a, 2) };
    std::vector<duel::LeafWave> w{ duel::LeafWave{ 2, {} } };
    duel::WaveChoice c = duel::SearchWaveBlocks(a, atk, 0, 2, 2, true, nullptr, true, &w);
    CHECK(c.exile.size() == 2);
    CHECK(duel::t_leaf_waves == nullptr);
    // The same Wave already holding a 6/6 from an earlier turn: draining it brings the 6/6 back too, so it keeps the
    // counters it needs (life 9: all three back next turn is 14 a turn).
    GameState e = a;
    std::vector<duel::LeafWave> w2{ duel::LeafWave{ 2, { duel::LeafReturn{ 6, 6, false, false } } } };
    duel::WaveChoice c2 = duel::SearchWaveBlocks(e, atk, 0, 2, 2, true, nullptr, true, &w2);
    CHECK(c2.exile.size() == 1);
}

TEST_CASE("Duel response (WP14a): LeafWavesOf reads each Wave's linked exiles")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    WaveD(a, 9, 1);
    Body(b, "Giant", 1, 6, 6);
    duel::Project(a, duel::Snapshot(b));
    const int gi = Find(a, duel::kProjBase + 1);
    REQUIRE(gi >= 0);
    duel::ParkLinked(a, 9, a.battlefield[static_cast<std::size_t>(gi)].card);
    a.battlefield.erase(a.battlefield.begin() + gi);
    const std::vector<duel::LeafWave> lw = duel::LeafWavesOf(a, { { 9, 1 }, { 77, 0 } });
    REQUIRE(lw.size() == 2);
    CHECK(lw[0].left == 1);
    REQUIRE(lw[0].held.size() == 1);
    CHECK(lw[0].held[0].pow == 6);
    CHECK(lw[1].held.empty());
}

TEST_CASE("Duel response: in our lookahead the Wave saves us from a lethal attacker and spends a counter")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    a.players[0].life = 5;
    WaveD(a, 9, 2);
    Body(b, "Giant", 1, 6, 6);
    duel::Project(a, duel::Snapshot(b));
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    {
        GameState x = a;
        CHECK(!duel::LookaheadOpponentCombat(x));   // respond off: dead
    }
    duel::t_lookahead.respond = true;
    CHECK(duel::LookaheadOpponentCombat(a));
    CHECK(a.players[0].life == 5);
    CHECK(Find(a, duel::kProjBase + 1) < 0);
    CHECK(a.battlefield[static_cast<std::size_t>(Find(a, 9))].fade_counters == 1);
    CHECK(duel::t_lookahead.wave_used == 1);
    // WP14a: the exiled Giant is parked in our exile linked to the Wave (it returns when the Wave leaves), not gone.
    bool parked = false;
    for (const Card& c : a.exile)
    { parked = parked || (c.m_number == duel::kProjBase + 1 && CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == 9); }
    CHECK(parked);
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("Duel develop: the forecast's hasty attacker and burn reach our lookahead; its end board stays")
{
    EnsureCardsLoaded();
    auto make = [](int life)
    {
        GameState a = Fresh(), b = Fresh();
        a.players[0].life = life;
        duel::Project(a, duel::Snapshot(b));   // nothing on their board now
        return a;
    };
    // Their forecast turn 1: a hasty 12/12 attacks (pumped), 2 burn; at the end it is an 8/8, and a 2/2 came down.
    GameState fb = Fresh();
    Body(fb, "Hoof", 7, 12, 12);
    Body(fb, "Elf", 8, 2, 2);
    duel::Forecast fc;
    fc.base_turn = 3;
    duel::ForecastTurn ft;
    ft.had_combat = true;
    {
        GameState only = Fresh();
        Body(only, "Hoof", 7, 12, 12);
        ft.combat = duel::Snapshot(only);
    }
    ft.attackers = { duel::kProjBase + 7 };
    fb.battlefield[static_cast<std::size_t>(Find(fb, 7))].card.m_power = 8;
    fb.battlefield[static_cast<std::size_t>(Find(fb, 7))].card.m_toughness = 8;
    ft.end = duel::Snapshot(fb);
    ft.burn = 2;
    fc.turns.push_back(ft);

    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    {
        GameState a = make(10);
        CHECK(duel::LookaheadOpponentCombat(a));    // no forecast: their board is empty
        CHECK(a.players[0].life == 10);
    }
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = make(10);
        a.turn_number = 3;                          // the forecast's first turn follows our turn 3
        CHECK(!duel::LookaheadOpponentCombat(a));   // 2 burn + 12 combat
    }
    duel::t_lookahead.dev_added = 0;
    {
        GameState a = make(20);
        a.turn_number = 3;
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 6);
        const int h = Find(a, duel::kProjBase + 7);
        REQUIRE(h >= 0);
        CHECK(a.battlefield[static_cast<std::size_t>(h)].card.m_power == 8);   // the pump wore off
        CHECK(a.battlefield[static_cast<std::size_t>(h)].tapped);              // it attacked
        const int e = Find(a, duel::kProjBase + 8);
        REQUIRE(e >= 0);
        CHECK(!a.battlefield[static_cast<std::size_t>(e)].tapped);            // cast after combat
        CHECK(duel::t_lookahead.dev_added == 2);
    }
    {
        GameState a = make(20);
        a.turn_number = 5;                          // beyond the forecast: nothing develops
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 20);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("Duel develop: a determinisation keeps the hidden cards and the hand size, and depends on the seed")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    for (int i = 1; i <= 10; ++i)
    {
        Card c;
        c.m_name = "C" + std::to_string(i);
        c.RehashName();
        c.m_number = i;
        if (i <= 3) { s.players[0].hand.push_back(c); } else { s.players[0].library.push_back(c); }
    }
    GameState x = s, y = s;
    duel::Determinise(x, 0, 11);
    duel::Determinise(y, 0, 12);
    CHECK(x.players[0].hand.size() == 3);
    CHECK(x.players[0].library.size() == 7);
    std::set<int> all;
    for (const Card& c : x.players[0].hand) { all.insert(c.m_number); }
    for (std::size_t i = 0; i < x.players[0].library.size(); ++i) { all.insert(x.players[0].library.RawAt(i).m_number); }
    CHECK(all.size() == 10);
    bool differ = false;
    for (std::size_t i = 0; i < 3; ++i)
    { if (x.players[0].hand[i].m_number != y.players[0].hand[i].m_number) { differ = true; } }
    for (std::size_t i = 0; i < 7; ++i)
    { if (x.players[0].library.RawAt(i).m_number != y.players[0].library.RawAt(i).m_number) { differ = true; } }
    CHECK(differ);
}

TEST_CASE("Duel response: Force of Vigor answers the cycle only when Unpredictable Cyclone would find a creature")
{
    EnsureCardsLoaded();
    auto base = [](bool creature_in_library)
    {
        GameState s = Fresh();
        s.deck_has_cycle_draw_replacement = true;
        s.casts_remaining_this_turn = -1;
        Permanent cy;
        cy.card = CardD("Unpredictable Cyclone", 40);
        cy.controller_index = 0;
        cy.owner_index = 0;
        s.battlefield.push_back(cy);
        for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(CardD("Island", 50 + i)); }
        if (creature_in_library) { s.players[0].library.push_back(CardD("Emrakul, the Aeons Torn", 60)); }
        return s;
    };
    const CardDefinition& wraith = DefD("Street Wraith");
    {
        const GameState s = base(true);
        REQUIRE(CycleDrawReplacer(s, 0, wraith) != nullptr);
        const std::vector<int> t = duel::SearchFov(s, wraith, 7, 2);
        REQUIRE(t.size() == 1);
        CHECK(t[0] == 40);
    }
    {
        const GameState s = base(false);
        CHECK(duel::SearchFov(s, wraith, 7, 2).empty());   // nothing to stop: pass (keep the cards)
    }
}

// duel-fov-audit.md defect A: the responder's Enchanted Evening makes every permanent an enchantment, but in the
// cycler's state that Evening is a definition-less projection whose static never applies there. SearchFov must take
// the responder's word for it (every_permanent_enchantment) -- and still respect shroud (Lightning Greaves).
TEST_CASE("Duel response: under the responder's Enchanted Evening, Force of Vigor reaches the cycler's creatures")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    s.deck_has_cycle_draw_replacement = true;
    s.casts_remaining_this_turn = -1;
    auto put = [&](const char* name, int number)
    {
        Permanent q;
        q.card = CardD(name, number);
        q.controller_index = 0;
        q.owner_index = 0;
        s.battlefield.push_back(q);
        return static_cast<int>(s.battlefield.size()) - 1;
    };
    put("Unpredictable Cyclone", 40);
    put("Goblin Guide", 41);                         // a 2/2: material the defender's leaf prices
    put("Goblin Guide", 42);
    const int g = put("Lightning Greaves", 43);
    s.battlefield[static_cast<std::size_t>(g)].equipped_to = 42;   // 42 has shroud: never a target
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(CardD("Island", 50 + i)); }   // the walk finds no creature
    const CardDefinition& wraith = DefD("Street Wraith");
    REQUIRE(CycleDrawReplacer(s, 0, wraith) != nullptr);
    // Without Enchanted Evening: the Cyclone and the Greaves are the only artifacts / enchantments, and destroying them
    // changes no creature, so the search passes (the existing behaviour).
    CHECK(duel::SearchFov(s, wraith, 7, 2).empty());
    // With it: the Goblin Guide without shroud is a legal target and the defender's leaf prices its removal.
    const std::vector<int> t = duel::SearchFov(s, wraith, 7, 2, /*every_permanent_enchantment=*/true);
    CHECK(std::find(t.begin(), t.end(), 41) != t.end());
    CHECK(std::find(t.begin(), t.end(), 42) == t.end());
}

// duel-fov-audit.md defect C: a projection carries the owner's SHROUD (as hexproof), so the other side cannot target a
// Greaves-equipped creature or a Sterling Grove-protected enchantment.
TEST_CASE("Duel projection: shroud from Lightning Greaves and Sterling Grove is baked as hexproof")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    s.active_player_index = 0;
    auto put = [&](const char* name, int number)
    {
        Permanent q;
        q.card = CardD(name, number);
        q.controller_index = 0;
        q.owner_index = 0;
        s.battlefield.push_back(q);
        return static_cast<int>(s.battlefield.size()) - 1;
    };
    put("Goblin Guide", 41);
    put("Goblin Guide", 42);
    const int g = put("Lightning Greaves", 43);
    s.battlefield[static_cast<std::size_t>(g)].equipped_to = 42;
    put("Opalescence", 44);
    {
        const duel::PublicView v = duel::Snapshot(s);
        auto hex = [&](int n)
        {
            for (const duel::PubPerm& pp : v.perms)
            { if (pp.perm.card.m_number == duel::kProjBase + n) { return pp.perm.card.HasKeyword(Keyword::Hexproof); } }
            FAIL("projection missing");
            return false;
        };
        CHECK_FALSE(hex(41));
        CHECK(hex(42));            // Greaves
        CHECK_FALSE(hex(44));      // no Grove yet
    }
    s.deck_has_enchantment_shroud = true;
    put("Sterling Grove", 45);
    {
        const duel::PublicView v = duel::Snapshot(s);
        bool opal = false, grove = true;
        for (const duel::PubPerm& pp : v.perms)
        {
            if (pp.perm.card.m_number == duel::kProjBase + 44) { opal = pp.perm.card.HasKeyword(Keyword::Hexproof); }
            if (pp.perm.card.m_number == duel::kProjBase + 45) { grove = pp.perm.card.HasKeyword(Keyword::Hexproof); }
        }
        CHECK(opal);               // Sterling Grove: "other enchantments you control have shroud"
        CHECK_FALSE(grove);        // not itself
    }
}

TEST_CASE("Duel develop: a line that removed their engine reads the forecast made without it")
{
    EnsureCardsLoaded();
    // Their board now: an enchantment engine (#9) and a 2/2 (#8). The forecast burns us 12 (the engine at work);
    // without the engine it burns 0; without the 2/2 it still burns 12.
    GameState now = Fresh();
    Body(now, "Elf", 8, 2, 2);
    {
        Permanent p;
        p.card.m_name = "Engine";
        p.card.RehashName();
        p.card.AddType(CardType::Enchantment);
        p.card.m_number = 9;
        p.def_absent = true;
        p.controller_index = 0;
        p.owner_index = 0;
        now.battlefield.push_back(p);
    }
    const duel::PublicView v = duel::Snapshot(now);
    duel::Forecast fc;
    fc.base_turn = 3;
    for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
    auto turn = [&](int burn)
    {
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = burn;
        return ft;
    };
    fc.turns = { turn(12) };
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 8, { turn(12) } });
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 9, { turn(0) } });
    auto make = [&](std::initializer_list<int> removed)
    {
        GameState a = Fresh();
        a.players[0].life = 10;
        duel::Project(a, v);
        for (int n : removed)
        {
            const int i = Find(a, duel::kProjBase + n);
            REQUIRE(i >= 0);
            a.battlefield.erase(a.battlefield.begin() + i);
        }
        a.turn_number = 3;
        return a;
    };
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = make({});
        CHECK(!duel::LookaheadOpponentCombat(a));   // the engine stays: 12 burn kills us at 10
        CHECK(duel::t_lookahead.dev_alt_used == 0);
    }
    {
        GameState a = make({ 8 });
        CHECK(!duel::LookaheadOpponentCombat(a));   // removing the 2/2 does not stop the burn
    }
    {
        GameState a = make({ 9 });
        CHECK(duel::LookaheadOpponentCombat(a));    // removing the engine does
        CHECK(a.players[0].life == 8);              // only the 2/2's attack
    }
    {
        GameState a = make({ 8, 9 });
        CHECK(duel::LookaheadOpponentCombat(a));    // both removed: the least-burning counterfactual
        CHECK(a.players[0].life == 10);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

// SET COUNTERFACTUALS (DuelChannel.h ForecastAltSets): a removed land, or two or more removed noncreature permanents,
// read the forecast played without exactly that set, computed once on first read; one removed nonland reads its
// singleton exactly as before; a creature singleton (the burn case) still competes under the least-burn rule.
TEST_CASE("Duel develop: a line that removed a land or several permanents reads the forecast made without that set")
{
    EnsureCardsLoaded();
    // Their board now: a 2/2 (#8), an enchantment engine (#9) and a land (#7). The forecast burns us 12.
    GameState now = Fresh();
    Body(now, "Elf", 8, 2, 2);
    auto noncreature = [&](const char* name, int num, CardType t)
    {
        Permanent p;
        p.card.m_name = name;
        p.card.RehashName();
        p.card.AddType(t);
        p.card.m_number = num;
        p.def_absent = true;
        p.controller_index = 0;
        p.owner_index = 0;
        now.battlefield.push_back(p);
    };
    noncreature("Engine", 9, CardType::Enchantment);
    noncreature("Forest", 7, CardType::Land);
    const duel::PublicView v = duel::Snapshot(now);
    duel::Forecast fc;
    fc.base_turn = 3;
    for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
    auto turn = [&](int burn)
    {
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = burn;
        return ft;
    };
    fc.turns = { turn(12) };
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 8, { turn(11) } });   // the creature (burn case)
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 9, { turn(5) } });    // the engine
    auto sets = std::make_shared<duel::ForecastAltSets>();
    sets->nums = { duel::kProjBase + 9, duel::kProjBase + 7 };
    sets->land = { false, true };
    std::vector<std::vector<int>> asked;
    // Without the land alone: 9 burn (the land fed the engine). Without engine + land: 1.
    sets->turns = 1;
    sets->make = [&](const std::vector<int>& gone, int n, bool& ended)
    {
        asked.push_back(gone);
        ended = false;
        CHECK(n == 1);
        const bool engine = std::find(gone.begin(), gone.end(), duel::kProjBase + 9) != gone.end();
        return std::vector<duel::ForecastTurn>{ turn(engine ? 1 : 9) };
    };
    fc.alt_sets = sets;
    auto make = [&](std::initializer_list<int> removed)
    {
        GameState a = Fresh();
        a.players[0].life = 13;
        duel::Project(a, v);
        for (int n : removed)
        {
            const int i = Find(a, duel::kProjBase + n);
            REQUIRE(i >= 0);
            a.battlefield.erase(a.battlefield.begin() + i);
        }
        a.turn_number = 3;
        return a;
    };
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = make({});
        CHECK_FALSE(duel::LookaheadOpponentCombat(a));   // 12 burn, then the 2/2's attack
        CHECK(sets->Computed() == 0u);
    }
    asked.clear();
    {
        GameState a = make({ 9 });   // one nonland: its singleton, no set forecast
        duel::LookaheadOpponentCombat(a);
        CHECK(asked.empty());
        CHECK(a.players[0].life == 13 - 5 - 2);
    }
    {
        GameState a = make({ 7 });   // a land: the set {land}
        duel::LookaheadOpponentCombat(a);
        REQUIRE(asked.size() == 1u);
        CHECK(asked[0] == std::vector<int>{ duel::kProjBase + 7 });
        CHECK(a.players[0].life == 13 - 9 - 2);
    }
    {
        GameState a = make({ 7, 9 });   // engine + land: the set, in board order
        duel::LookaheadOpponentCombat(a);
        REQUIRE(asked.size() == 2u);
        CHECK(asked[1] == std::vector<int>{ duel::kProjBase + 9, duel::kProjBase + 7 });
        CHECK(a.players[0].life == 13 - 1 - 2);
    }
    {
        GameState a = make({ 7, 9 });   // the same set again: computed once
        duel::LookaheadOpponentCombat(a);
        CHECK(asked.size() == 2u);
        CHECK(sets->Computed() == 2u);
    }
    {
        GameState a = make({ 7, 8 });   // the land's set (9) vs the creature singleton (11): the set burns less
        duel::LookaheadOpponentCombat(a);
        CHECK(a.players[0].life == 13 - 9);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
    // Lever off / a forecast without `make`: the singleton model, lands never read.
    fc.alt_sets.reset();
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = make({ 7 });
        CHECK_FALSE(duel::LookaheadOpponentCombat(a));   // the base forecast: 12 burn, then the 2/2
        CHECK(a.players[0].life == 13 - 12 - 2);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("Duel develop: a set forecast is played turn-lazily -- one turn until a later turn or its total burn is read")
{
    EnsureCardsLoaded();
    GameState now = Fresh();
    Body(now, "Elf", 8, 2, 2);
    auto noncreature = [&](const char* name, int num, CardType t)
    {
        Permanent p;
        p.card.m_name = name;
        p.card.RehashName();
        p.card.AddType(t);
        p.card.m_number = num;
        p.def_absent = true;
        p.controller_index = 0;
        p.owner_index = 0;
        now.battlefield.push_back(p);
    };
    noncreature("Engine", 9, CardType::Enchantment);
    noncreature("Forest", 7, CardType::Land);
    const duel::PublicView v = duel::Snapshot(now);
    duel::Forecast fc;
    fc.base_turn = 3;
    for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
    auto turn = [&](int burn)
    {
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = burn;
        return ft;
    };
    fc.turns = { turn(0), turn(0), turn(0) };
    auto sets = std::make_shared<duel::ForecastAltSets>();
    sets->nums = { duel::kProjBase + 9, duel::kProjBase + 7 };
    sets->land = { false, true };
    sets->turns = 3;
    std::vector<int> played;   // n per make call
    // Turn k of the set forecast burns k (the same turns whatever n is: a prefix).
    sets->make = [&](const std::vector<int>&, int n, bool& ended)
    {
        played.push_back(n);
        ended = false;
        std::vector<duel::ForecastTurn> out;
        for (int k = 1; k <= n; ++k) { out.push_back(turn(k)); }
        return out;
    };
    fc.alt_sets = sets;
    auto make = [&](int turn_number)
    {
        GameState a = Fresh();
        a.players[0].life = 20;
        duel::Project(a, v);
        const int i = Find(a, duel::kProjBase + 7);
        REQUIRE(i >= 0);
        a.battlefield.erase(a.battlefield.begin() + i);   // the land: its set
        a.turn_number = turn_number;
        return a;
    };
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = make(3);   // k = 1: one turn played
        duel::LookaheadOpponentCombat(a);
        CHECK(played == std::vector<int>{ 1 });
        CHECK(a.players[0].life == 20 - 1 - 2);
    }
    {
        GameState a = make(3);   // k = 1 again: cached
        duel::LookaheadOpponentCombat(a);
        CHECK(played == std::vector<int>{ 1 });
    }
    {
        GameState a = make(4);   // k = 2: the full forecast, replayed from the start
        duel::LookaheadOpponentCombat(a);
        CHECK(played == std::vector<int>{ 1, 3 });
        CHECK(a.players[0].life == 20 - 2 - 2);
    }
    {
        GameState a = make(3);   // k = 1 after the full play: read from the full one, nothing played
        duel::LookaheadOpponentCombat(a);
        CHECK(played.size() == 2u);
        CHECK(a.players[0].life == 20 - 1 - 2);
    }
    {
        GameState a = make(9);   // a turn past the forecast: no turn of it is read
        duel::LookaheadOpponentCombat(a);
        CHECK(played.size() == 2u);
    }
    // A competing creature singleton (the burn case) reads the set's total burn: the full forecast at once.
    played.clear();
    sets->done.clear();
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 8, { turn(9), turn(9), turn(9) } });
    {
        GameState a = make(3);
        const int i = Find(a, duel::kProjBase + 8);
        REQUIRE(i >= 0);
        a.battlefield.erase(a.battlefield.begin() + i);
        duel::LookaheadOpponentCombat(a);
        CHECK(played == std::vector<int>{ 3 });   // total burn 6 < 27: the set
        CHECK(a.players[0].life == 20 - 1);
    }
    // A one-turn play that ended by itself is the whole forecast: a later turn plays nothing more.
    fc.alt.clear();
    played.clear();
    sets->done.clear();
    sets->make = [&](const std::vector<int>&, int n, bool& ended)
    {
        played.push_back(n);
        ended = true;
        return std::vector<duel::ForecastTurn>{ turn(1) };
    };
    {
        GameState a = make(3);
        duel::LookaheadOpponentCombat(a);
        GameState b = make(4);
        duel::LookaheadOpponentCombat(b);
        CHECK(played == std::vector<int>{ 1 });
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("Duel develop: a forecast half reads as a sweep only when more of ours left than the opponent cast spells")
{
    const std::uint8_t cre = 1u << duel::kFcSweepCreature;
    const std::vector<std::pair<int, std::uint8_t>> pool = { { 1, cre }, { 2, cre }, { 3, 0 } };   // 2 dorks + a land
    duel::ForecastGone g;
    g.nums = { 1, 2 };
    g.ops = { 1, 1 };
    duel::FcClassifySweep(g, pool, 2);   // two Bolts: two spot removals
    CHECK(g.sweep == -1);
    duel::FcClassifySweep(g, pool, 1);   // one spell took both: a creature sweep
    CHECK(g.sweep == duel::kFcSweepCreature);
    CHECK(g.sweep_op == 1);
    duel::FcClassifySweep(g, pool, 0);   // no spell (activations): a sweep
    CHECK(g.sweep == duel::kFcSweepCreature);
    g.nums = { 1 };
    g.ops = { 1 };
    duel::FcClassifySweep(g, pool, 0);   // one removal never sweeps
    CHECK(g.sweep == -1);
}

// NON-COMBAT REMOVAL (DuelChannel.h ForecastGone; MTG_DUEL_FC_REMOVAL): what the opponent's forecast turn did to OUR
// permanents outside combat is applied in the lookahead -- listed numbers by how they left, and a SWEEP to every one of
// ours of the swept class, including one the forecast never saw (made by our line after the forecast was taken).
TEST_CASE("Duel develop: the forecast's non-combat removal of our permanents reaches the lookahead")
{
    EnsureCardsLoaded();
    auto ours = [](GameState& s, const char* name, int num, CardType t)
    {
        Permanent p;
        p.card.m_name = name;
        p.card.RehashName();
        p.card.AddType(t);
        p.card.m_number = num;
        p.def_absent = true;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    auto board = [&]()
    {
        GameState a = Fresh();
        Body(a, "Bear", 20, 2, 2);
        ours(a, "Forest", 21, CardType::Land);
        ours(a, "Totem", 22, CardType::Enchantment);
        Body(a, "New Bear", 23, 3, 3);   // made by our line after the forecast was taken
        a.turn_number = 3;
        return a;
    };
    const duel::PublicView empty = duel::Snapshot(Fresh());
    duel::Forecast fc;
    fc.base_turn = 3;
    auto run = [&](const duel::ForecastTurn& ft)
    {
        fc.turns = { ft };
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.unlimited = true;
        duel::t_lookahead.blocks = duel::Blocks::Searched;
        duel::t_lookahead.forecast = &fc;
        GameState a = board();
        CHECK(duel::LookaheadOpponentCombat(a));
        duel::t_lookahead = duel::LookaheadCfg{};
        return a;
    };
    const auto kDestroy = static_cast<std::uint8_t>(ctrlinject::OwnerOp::Destroy);
    const auto kExile = static_cast<std::uint8_t>(ctrlinject::OwnerOp::Exile);
    {
        duel::ForecastTurn ft;   // nothing recorded (the lever off): the model before, nothing of ours leaves
        ft.end = empty;
        const GameState a = run(ft);
        CHECK(Find(a, 20) >= 0);
        CHECK(Find(a, 21) >= 0);
        CHECK(Find(a, 22) >= 0);
        CHECK(Find(a, 23) >= 0);
    }
    {
        duel::ForecastTurn ft;   // a land destroyed before its combat, our enchantment exiled after it
        ft.end = empty;
        ft.gone_pre.nums = { 21 };
        ft.gone_pre.ops = { kDestroy };
        ft.gone_post.nums = { 22 };
        ft.gone_post.ops = { kExile };
        const GameState a = run(ft);
        CHECK(Find(a, 21) < 0);
        CHECK(Find(a, 22) < 0);
        CHECK(Find(a, 20) >= 0);
        CHECK(Find(a, 23) >= 0);   // a spot removal never generalises
        bool exiled = false;
        for (const Card& c : a.exile) { exiled = exiled || c.m_number == 22; }
        CHECK(exiled);
    }
    {
        duel::ForecastTurn ft;   // a creature SWEEP: the one it saw, and the one our line made since
        ft.end = empty;
        ft.gone_pre.nums = { 20 };
        ft.gone_pre.ops = { kDestroy };
        ft.gone_pre.sweep = duel::kFcSweepCreature;
        ft.gone_pre.sweep_op = kDestroy;
        const GameState a = run(ft);
        CHECK(Find(a, 20) < 0);
        CHECK(Find(a, 23) < 0);
        CHECK(Find(a, 21) >= 0);   // the land and the enchantment are no creatures
        CHECK(Find(a, 22) >= 0);
    }
    {
        duel::ForecastTurn ft;   // an every-permanent sweep (Calming Verse under Enchanted Evening)
        ft.end = empty;
        ft.gone_pre.nums = { 20, 21, 22 };
        ft.gone_pre.ops = { kDestroy, kDestroy, kDestroy };
        ft.gone_pre.sweep = duel::kFcSweepAll;
        ft.gone_pre.sweep_op = kDestroy;
        const GameState a = run(ft);
        for (int n : { 20, 21, 22, 23 }) { CHECK(Find(a, n) < 0); }
    }
}

TEST_CASE("Duel develop: the set counterfactual's state drops the set, the Auras on it, and unattaches Equipment")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    auto put = [&](const char* name, int num, CardType t)
    {
        Permanent p;
        p.card.m_name = name;
        p.card.RehashName();
        p.card.AddType(t);
        p.card.m_number = num;
        p.def_absent = true;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
        return static_cast<int>(s.battlefield.size()) - 1;
    };
    put("Forest", 1, CardType::Land);
    put("Plains", 2, CardType::Land);
    const int wg = put("Wild Growth", 3, CardType::Enchantment);
    s.battlefield[static_cast<std::size_t>(wg)].aura_attached_to = 1;
    Body(s, "Bear", 4, 2, 2);
    const int eq = put("Greaves", 5, CardType::Artifact);
    s.battlefield[static_cast<std::size_t>(eq)].equipped_to = 4;
    const int tok = put("Clue", 6, CardType::Artifact);
    s.battlefield[static_cast<std::size_t>(tok)].is_token = true;
    const std::size_t gy0 = s.players[0].graveyard.size();
    const GameState a = duel::ForecastAltState(s, { duel::kProjBase + 1, duel::kProjBase + 4, duel::kProjBase + 6 });
    CHECK(Find(a, 1) < 0);    // the Forest
    CHECK(Find(a, 3) < 0);    // its Wild Growth (the state-based action)
    CHECK(Find(a, 4) < 0);    // the Bear
    CHECK(Find(a, 6) < 0);    // the token
    REQUIRE(Find(a, 2) >= 0);
    REQUIRE(Find(a, 5) >= 0);
    CHECK(a.battlefield[static_cast<std::size_t>(Find(a, 5))].equipped_to == 0);
    CHECK(a.players[0].graveyard.size() == gy0 + 3);   // Forest, Wild Growth, Bear; the token is gone
    // The input is untouched.
    CHECK(Find(s, 1) >= 0);
}

// E1 (duel-deferral-audit.md): a token the active side creates under the OTHER player's control (Hunted Phantasm's five
// Goblins) crosses as a GIFT: it is created in the receiver's state under the receiver's control, through the enter
// cascade (the receiver's Soul Warden gains life for each), and is projected back as the receiver's permanent.
TEST_CASE("Duel channel: a token created for the other player crosses as a gift and enters in the receiver's state")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(b, "Bear", 1, 2, 2);
    {
        Permanent w;
        w.card = CardD("Soul Warden", 2);
        w.controller_index = 0;
        w.owner_index = 0;
        b.battlefield.push_back(w);
    }
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    // A's turn: five 1/1 Goblins for its opponent (the Phantasm's gift), one of them tapped by A afterwards.
    for (int k = 0; k < 5; ++k) { CreateToken(a, 1, 1, 1, std::vector<std::string>{ "Goblin" }); }
    int ntok = 0;
    for (Permanent& p : a.battlefield) { if (p.controller_index == 1 && p.is_token) { ++ntok; if (ntok == 1) { p.tapped = true; } } }
    REQUIRE(ntok == 5);
    std::vector<std::string> notes;
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full, &notes);
    CHECK(notes.empty());
    CHECK(Count(m, duel::MsgKind::Gift) == 5);
    // The damage-only arm carries no gift.
    CHECK(Count(duel::Diff(a, g, duel::Channel::Damage), duel::MsgKind::Gift) == 0);
    const int life0 = b.players[0].life;
    CHECK(duel::Apply(b, m));
    int got = 0, tapped = 0;
    std::set<int> nums;
    for (const Permanent& p : b.battlefield)
    {
        if (!p.is_token) { continue; }
        ++got;
        CHECK(p.controller_index == 0);
        CHECK(p.owner_index == 0);
        CHECK(p.card.IsCreature());
        CHECK(CardHasSubtype(p.card, "Goblin"));
        CHECK_FALSE(duel::IsProjection(p.card.m_number));
        if (p.tapped) { ++tapped; }
        nums.insert(p.card.m_number);
    }
    CHECK(got == 5);
    CHECK(tapped == 1);
    CHECK(nums.size() == 5);                      // fresh, distinct numbers in the receiver's state
    CHECK(b.players[0].life == life0 + 5);        // Soul Warden saw each one enter
    // A's next projection shows them as B's permanents, and A's own controller-1 copies are gone.
    duel::Project(a, duel::Snapshot(b));
    int proj_tok = 0, stray = 0;
    for (const Permanent& p : a.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        if (!duel::IsProjection(p.card.m_number)) { ++stray; }
        else if (p.is_token) { ++proj_tok; }
    }
    CHECK(stray == 0);
    CHECK(proj_tok == 5);
}

// E10 (duel-deferral-audit.md): Parallax Wave's exile is "until it leaves" across the two states. The exiler's Diff
// carries the link; the owner holds it (the card parked linked to the Wave's projection); the card returns as a new
// object when the Wave leaves -- in the exiler's state (a Return message; it is back there too, so it can block that
// turn) or in the owner's own state (the projection leaves: at once) -- and Project's safety net returns it when the
// source is gone from the view.
namespace
{
struct WavePair
{
    GameState a, b;    // a = the Wave's side (exiler), b = the owner of Bear #1
    int wave = 30;
    duel::Given ga;
};
WavePair WaveSetup()
{
    EnsureCardsLoaded();
    WavePair w{ Fresh(), Fresh() };
    Permanent q;
    q.card = CardD("Parallax Wave", w.wave);
    q.controller_index = 0;
    q.owner_index = 0;
    q.fade_counters = 5;
    w.a.battlefield.push_back(q);
    Body(w.b, "Bear", 1, 2, 2);
    duel::Project(w.b, duel::Snapshot(w.a));          // b sees the Wave (#700030)
    w.ga = duel::Project(w.a, duel::Snapshot(w.b));   // a sees the Bear (#700001)
    // a's turn: the Wave exiles the Bear until it leaves.
    REQUIRE(FadeExilePermanent(w.a, 0, w.wave, "Parallax Wave", duel::kProjBase + 1, /*linked=*/true));
    const std::vector<duel::Msg> m = duel::Diff(w.a, w.ga, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Exile) == 1);
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Exile) { CHECK(x.link == w.wave); } }
    REQUIRE(duel::Apply(w.b, m));
    return w;
}
bool InExile(const GameState& s, int number)
{
    for (const Card& c : s.exile) { if (c.m_number == number) { return true; } }
    return false;
}
}  // namespace

TEST_CASE("Duel linked exile: the owner holds the link; the Wave's projection leaving returns the card at once")
{
    WavePair w = WaveSetup();
    CHECK(Find(w.b, 1) < 0);
    CHECK(InExile(w.b, 1));
    // b's turn: its view still shows the Wave, so the Bear stays exiled.
    duel::Project(w.b, duel::Snapshot(w.a));
    CHECK(InExile(w.b, 1));
    // b destroys the Wave's projection: the Bear returns now, a new object under b.
    const int wi = Find(w.b, duel::kProjBase + w.wave);
    REQUIRE(wi >= 0);
    std::vector<std::string> outcome;
    Card wc = w.b.battlefield[static_cast<std::size_t>(wi)].card;
    w.b.battlefield.erase(w.b.battlefield.begin() + wi);
    w.b.players[1].graveyard.push_back(wc);
    FireLeavesBattlefieldTriggers(w.b, 1, wc);
    REQUIRE(Find(w.b, 1) >= 0);
    CHECK(w.b.battlefield[static_cast<std::size_t>(Find(w.b, 1))].controller_index == 0);
    CHECK_FALSE(InExile(w.b, 1));
}

TEST_CASE("Duel linked exile: a stale link cannot return a second copy of a visible card")
{
    WavePair w = WaveSetup();
    const int wi = Find(w.b, duel::kProjBase + w.wave);
    REQUIRE(wi >= 0);
    const Card wc = w.b.battlefield[static_cast<std::size_t>(wi)].card;
    w.b.battlefield.erase(w.b.battlefield.begin() + wi);
    w.b.players[1].graveyard.push_back(wc);
    FireLeavesBattlefieldTriggers(w.b, 1, wc);
    REQUIRE(Find(w.b, 1) >= 0);
    REQUIRE(InExile(w.a, duel::kProjBase + 1));

    const duel::Given g = duel::Project(w.a, duel::Snapshot(w.b));
    CHECK(g.linked.size() == 1);
    CHECK(InExile(w.a, duel::kProjBase + 1));
    REQUIRE(Find(w.a, duel::kProjBase + 1) >= 0);
    REQUIRE(ctrlinject::ApplyOwnerOp(w.a, ctrlinject::OwnerOp::Destroy, { w.wave }) == 1);
    CHECK_FALSE(InExile(w.a, duel::kProjBase + 1));
    int copies = 0;
    for (const Permanent& p : w.a.battlefield)
    { if (p.card.m_number == duel::kProjBase + 1) { ++copies; } }
    CHECK(copies == 1);
}

TEST_CASE("Duel linked exile: the Wave leaving in the exiler's state brings the card back there and sends Return")
{
    WavePair w = WaveSetup();
    // b's turn passes; a's next projection keeps its linked copy of the Bear in exile.
    const duel::Given g = duel::Project(w.a, duel::Snapshot(w.b));
    REQUIRE(g.linked.size() == 1);
    CHECK(InExile(w.a, duel::kProjBase + 1));
    // a's turn: the Wave leaves (destroyed by a's own effect): the Bear is back in a's state, under b.
    REQUIRE(ctrlinject::ApplyOwnerOp(w.a, ctrlinject::OwnerOp::Destroy, { w.wave }) == 1);
    REQUIRE(Find(w.a, duel::kProjBase + 1) >= 0);
    CHECK(w.a.battlefield[static_cast<std::size_t>(Find(w.a, duel::kProjBase + 1))].controller_index == 1);
    const std::vector<duel::Msg> m = duel::Diff(w.a, g, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::Return) == 1);
    CHECK(Count(m, duel::MsgKind::Destroy) == 0);
    CHECK(duel::Apply(w.b, m));
    REQUIRE(Find(w.b, 1) >= 0);
    CHECK_FALSE(InExile(w.b, 1));
    // And a returned card killed later that turn crosses as Return + Destroy.
    WavePair w2 = WaveSetup();
    const duel::Given g2 = duel::Project(w2.a, duel::Snapshot(w2.b));
    REQUIRE(ctrlinject::ApplyOwnerOp(w2.a, ctrlinject::OwnerOp::Destroy, { w2.wave }) == 1);
    const int bi = Find(w2.a, duel::kProjBase + 1);
    REQUIRE(bi >= 0);
    w2.a.players[1].graveyard.push_back(w2.a.battlefield[static_cast<std::size_t>(bi)].card);
    w2.a.battlefield.erase(w2.a.battlefield.begin() + bi);
    const std::vector<duel::Msg> m2 = duel::Diff(w2.a, g2, duel::Channel::Full);
    CHECK(Count(m2, duel::MsgKind::Return) == 1);
    CHECK(Count(m2, duel::MsgKind::Destroy) == 1);
    duel::Apply(w2.b, m2);
    CHECK(Find(w2.b, 1) < 0);
    bool gy = false;
    for (const Card& c : w2.b.players[0].graveyard) { if (c.m_number == 1) { gy = true; } }
    CHECK(gy);
}

TEST_CASE("Duel linked exile: a source gone from the view returns the owner's card at Project (safety net)")
{
    WavePair w = WaveSetup();
    w.a.battlefield.erase(w.a.battlefield.begin() + Find(w.a, w.wave));   // the Wave vanished without a message
    duel::Project(w.b, duel::Snapshot(w.a));
    CHECK(Find(w.b, 1) >= 0);
    CHECK_FALSE(InExile(w.b, 1));
    // A plain (unlinked) exile never returns.
    GameState a = Fresh(), b = Fresh();
    Body(b, "Bear", 1, 2, 2);
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    REQUIRE(FadeExilePermanent(a, 0, 30, "Parallax Wave", duel::kProjBase + 1, /*linked=*/false));
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Exile) { CHECK(x.link == 0); } }
    duel::Apply(b, m);
    duel::Project(b, duel::Snapshot(a));
    CHECK(Find(b, 1) < 0);
}

TEST_CASE("Duel linked exile: the combat window's park in the Wave's state returns the attacker when the Wave leaves")
{
    // The responder's side of the window (ApplyResponses): the exiled attacker parked linked to the paying Wave.
    EnsureCardsLoaded();
    GameState y = Fresh();
    Permanent q;
    q.card = CardD("Parallax Wave", 30);
    q.controller_index = 0;
    q.owner_index = 0;
    q.fade_counters = 4;
    y.battlefield.push_back(q);
    GameState x = Fresh();
    Body(x, "Attacker", 5, 3, 3);
    const duel::PublicView xv = duel::Snapshot(x);
    REQUIRE(xv.perms.size() == 1);
    duel::ParkLinked(y, 30, xv.perms[0].perm.card);
    const duel::Given g = duel::Project(y, duel::Snapshot(x));
    CHECK(g.linked.size() == 1);
    REQUIRE(ctrlinject::ApplyOwnerOp(y, ctrlinject::OwnerOp::Destroy, { 30 }) == 1);
    const std::vector<duel::Msg> m = duel::Diff(y, g, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::Return) == 1);
    // The owner's side: the attacker parked linked to the Wave's projection (as FadeExilePermanent does in X's state).

    GameState x2 = Fresh();
    Body(x2, "Attacker", 5, 3, 3);
    Permanent wp;
    wp.card = CardD("Parallax Wave", duel::kProjBase + 30);
    wp.controller_index = 1;
    wp.owner_index = 1;
    wp.def_absent = true;
    x2.battlefield.push_back(wp);
    REQUIRE(FadeExilePermanent(x2, 1, duel::kProjBase + 30, "Parallax Wave", 5, /*linked=*/true));
    CHECK(InExile(x2, 5));
    duel::Apply(x2, m);
    CHECK(Find(x2, 5) >= 0);
    CHECK_FALSE(InExile(x2, 5));
}

// E3 (duel-deferral-audit.md): the other side's "a player" punishers run in our state against our own actions. Eidolon
// of the Great Revel's and Spellshock's projections keep their definition, so our cast of a mana-value <= 3 spell
// takes the 2 damage here; Manabarbs is seen by the land-tap damage events; an ordinary creature stays a vanilla body.
TEST_CASE("Duel cross-side: Eidolon, Spellshock and Manabarbs projections keep their definition and punish our actions")
{
    EnsureCardsLoaded();
    CHECK(duel::CrossSideCard(DefD("Eidolon of the Great Revel")));
    CHECK(duel::CrossSideCard(DefD("Spellshock")));
    CHECK(duel::CrossSideCard(DefD("Manabarbs")));
    CHECK(duel::CrossSideCard(DefD("Spirit of the Labyrinth")));
    CHECK_FALSE(duel::CrossSideCard(DefD("Goblin Guide")));
    CHECK_FALSE(duel::CrossSideCard(DefD("Parallax Wave")));
    GameState pd = Fresh(), ee = Fresh();
    auto put = [&](const char* name, int number)
    {
        Permanent q;
        q.card = CardD(name, number);
        q.controller_index = 0;
        q.owner_index = 0;
        pd.battlefield.push_back(q);
    };
    put("Eidolon of the Great Revel", 1);
    put("Spellshock", 2);
    put("Manabarbs", 3);
    put("Goblin Guide", 4);
    duel::Project(ee, duel::Snapshot(pd));
    const int ei = Find(ee, duel::kProjBase + 1), gi = Find(ee, duel::kProjBase + 4);
    REQUIRE(ei >= 0);
    REQUIRE(gi >= 0);
    CHECK_FALSE(ee.battlefield[static_cast<std::size_t>(ei)].def_absent);
    CHECK(ee.battlefield[static_cast<std::size_t>(ei)].controller_index == 1);
    CHECK(CardDatabase::Instance().LookupCached(ee.battlefield[static_cast<std::size_t>(ei)].card) != nullptr);
    CHECK(ee.battlefield[static_cast<std::size_t>(gi)].def_absent);
    int amts[16];
    CHECK(dmgev::ManabarbsAmounts(ee, amts, 16) == 1);
    // Our cast of a 2-mana spell: Eidolon (MV <= 3) and Spellshock deal 2 each to us, the caster.
    const int life0 = ee.players[0].life;
    FireOnCastTriggers(ee, DefD("Oblivion Ring"), 3);
    CHECK(ee.players[0].life == life0 - 4);
    // A 4-mana spell: Spellshock only.
    FireOnCastTriggers(ee, DefD("Parallax Wave"), 4);
    CHECK(ee.players[0].life == life0 - 6);
    // The arming reads the other side's open list.
    GameState s = Fresh();
    s.dmg_events_armed = false;
    s.deck_has_draw_cap = false;
    duel::ArmCrossSide(s, { CardD("Goblin Guide", 1) });
    CHECK_FALSE(s.dmg_events_armed);
    duel::ArmCrossSide(s, { CardD("Manabarbs", 1), CardD("Spirit of the Labyrinth", 2) });
    CHECK(s.dmg_events_armed);
    CHECK(static_cast<bool>(s.deck_has_draw_cap));
}

// E8 (duel-deferral-audit.md): a deck that mills or exiles from the top sees the other side's library (a seeded
// determinisation of its hidden cards, as many as its library holds); what it milled / exiled crosses as counts, and the
// owner mills / exiles that many from the top of its REAL library. Running it out is the deck-out win in the miller's
// state, as against the passive opponent.
TEST_CASE("Duel library: mill and exile-top cross as counts from the owner's real library; running it out decks it")
{
    EnsureCardsLoaded();
    CHECK(duel::ReadsOpponentLibrary({ CardD("Hedron Crab", 1) }));
    CHECK(duel::ReadsOpponentLibrary({ CardD("Tasha's Hideous Laughter", 1) }));
    CHECK_FALSE(duel::ReadsOpponentLibrary({ CardD("Goblin Guide", 1), CardD("Island", 2) }));
    GameState mill = Fresh(), ee = Fresh();
    for (int i = 0; i < 20; ++i) { ee.players[0].library.push_back(CardD(i % 2 ? "Island" : "Forest", 10 + i)); }
    ee.players[0].hand.push_back(CardD("Oblivion Ring", 40));
    ee.players[0].hand.push_back(CardD("Parallax Wave", 41));
    duel::PublicView v = duel::Snapshot(ee);
    v.has_library = true;
    v.library = duel::HiddenLibrary(ee, 7);
    REQUIRE(v.library.size() == 20);   // the library's size; the hand's share stays hidden
    {
        const std::vector<Card> again = duel::HiddenLibrary(ee, 7);   // a pure function of the state and the seed
        REQUIRE(again.size() == v.library.size());
        for (std::size_t i = 0; i < again.size(); ++i) { CHECK(again[i].m_number == v.library[i].m_number); }
    }
    for (const Card& c : v.library) { CHECK(duel::IsProjection(c.m_number)); }
    const duel::Given g = duel::Project(mill, v);
    CHECK(mill.opponent_library_dealt);
    CHECK(mill.players[1].library.size() == 20);
    CHECK(opponentdeck::MillToGraveyard(mill, 3) == 3);
    CHECK(opponentdeck::TakeFromTop(mill, 2) == 2);
    CHECK_FALSE(OpponentHasLost(mill));
    const std::vector<duel::Msg> m = duel::Diff(mill, g, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Mill) == 1);
    REQUIRE(Count(m, duel::MsgKind::ExileTop) == 1);
    const Card top0 = ee.players[0].library.RawAt(0);
    CHECK(duel::Apply(ee, m));
    CHECK(ee.players[0].library.size() == 15);
    CHECK(ee.players[0].graveyard.size() == 3);
    CHECK(ee.players[0].graveyard.front().m_number == top0.m_number);   // the REAL top card
    CHECK(ee.exile.size() == 2);
    // The next view has 15; milling them all is the deck-out.
    duel::PublicView v2 = duel::Snapshot(ee);
    v2.has_library = true;
    v2.library = duel::HiddenLibrary(ee, 8);
    duel::Project(mill, v2);
    CHECK(mill.players[1].library.size() == 15);
    opponentdeck::MillToGraveyard(mill, 15);
    CHECK(OpponentHasLost(mill));
    // A view without a library leaves the gate shut.
    GameState other = Fresh();
    duel::Project(other, duel::Snapshot(ee));
    CHECK(other.players[1].library.empty());
    CHECK_FALSE(other.opponent_library_dealt);
}

// E8 ACROSS AN END-STEP SYNC (end_step_sync / EndStepSyncP): the sync re-projects the other side from a library-less
// Snapshot; a READER carries the library it already projects (CarryProjectedLibrary), so the projection is not emptied
// (an emptied one decked the other side at the reader's own end-of-turn opponent draw) and the Given keeps its numbers
// (a mill in the end step still crosses).
TEST_CASE("Duel library: an end-step sync keeps a reader's projected library and its Given numbers")
{
    EnsureCardsLoaded();
    GameState mill = Fresh(), ee = Fresh();
    for (int i = 0; i < 12; ++i) { ee.players[0].library.push_back(CardD(i % 2 ? "Island" : "Forest", 10 + i)); }
    duel::PublicView v = duel::Snapshot(ee);
    v.has_library = true;
    v.library = duel::HiddenLibrary(ee, 5);
    duel::Project(mill, v);
    CHECK(opponentdeck::MillToGraveyard(mill, 2) == 2);   // the reader's turn took two
    REQUIRE(mill.players[1].library.size() == 10);
    std::vector<int> before;
    for (std::size_t i = 0; i < mill.players[1].library.size(); ++i) { before.push_back(mill.players[1].library.RawAt(i).m_number); }
    duel::PublicView pv2 = duel::Snapshot(ee);   // the end-step view: no library
    CHECK_FALSE(pv2.has_library);
    duel::CarryProjectedLibrary(mill, pv2);
    const duel::Given g2 = duel::Project(mill, pv2);
    REQUIRE(mill.players[1].library.size() == before.size());
    for (std::size_t i = 0; i < before.size(); ++i) { CHECK(mill.players[1].library.RawAt(i).m_number == before[i]); }
    CHECK(g2.library == before);
    CHECK(mill.opponent_library_dealt);
    CHECK_FALSE(mill.opponent_decked);
    CHECK_FALSE(OpponentHasLost(mill));
    CHECK(opponentdeck::MillToGraveyard(mill, 1) == 1);   // a mill in the end step crosses against the carried Given
    const std::vector<duel::Msg> m = duel::Diff(mill, g2, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::Mill) == 1);
    // Without the carry (the old sync) the projection is emptied.
    GameState old = mill;
    duel::Project(old, duel::Snapshot(ee));
    CHECK(old.players[1].library.empty());
}

TEST_CASE("Duel library: Tasha's run is counted on the projection but repeated on the owner's REAL top cards")
{
    EnsureCardsLoaded();
    // The owner's real library: two 7-drops then lands. The projection's determinised copy differs in order, so the
    // count the active side saw is NOT the count the owner applies: the real resolution reads the real top.
    GameState mill = Fresh(), ee = Fresh();
    ee.players[0].library.push_back(CardD("Emrakul, the Aeons Torn", 10));   // 15
    ee.players[0].library.push_back(CardD("Ulamog, the Ceaseless Hunger", 11));   // 10
    for (int i = 0; i < 18; ++i) { ee.players[0].library.push_back(CardD("Island", 20 + i)); }
    duel::PublicView v = duel::Snapshot(ee);
    v.has_library = true;
    v.library = duel::HiddenLibrary(ee, 3);
    const duel::Given g = duel::Project(mill, v);
    CHECK(mill.duel_until_mv_runs == 0);
    const int removed = ResolveOpponentLibrarySpell(mill, 0, 20);
    CHECK(removed >= 2);
    CHECK(mill.duel_until_mv_runs == 1);
    CHECK(mill.duel_until_mv_threshold == 20);
    CHECK(mill.duel_until_mv_cards == removed);
    const std::vector<duel::Msg> m = duel::Diff(mill, g, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::ExileTop) == 0);
    REQUIRE(Count(m, duel::MsgKind::ExileUntilMv) == 1);
    CHECK(duel::Apply(ee, m));
    // Real top: 15 + 10 >= 20 after two cards, whatever the projection's count was.
    CHECK(ee.exile.size() == 2);
    CHECK(ee.players[0].library.size() == 18);
    // A goldfish library (no projection numbers) never records a run.
    GameState gf = Fresh();
    gf.opponent_library_dealt = true;
    for (int i = 0; i < 10; ++i) { gf.players[1].library.push_back(CardD("Island", 100 + i)); }
    ResolveOpponentLibrarySpell(gf, 0, 20);
    CHECK(gf.duel_until_mv_runs == 0);
}

TEST_CASE("Duel library: a card taken from below the top crosses by name and is searched in the real zones")
{
    EnsureCardsLoaded();
    GameState mill = Fresh(), ee = Fresh();
    for (int i = 0; i < 10; ++i) { ee.players[0].library.push_back(CardD(i == 6 ? "Parallax Wave" : "Island", 10 + i)); }
    ee.players[0].hand.push_back(CardD("Parallax Wave", 40));
    duel::PublicView v = duel::Snapshot(ee);
    v.has_library = true;
    v.library = duel::HiddenLibrary(ee, 5);
    const duel::Given g = duel::Project(mill, v);
    // Exile one projected Parallax Wave from wherever it sits, as a search would (not the top unless it is there).
    Player& opp = mill.players[1];
    std::size_t at = opp.library.size();
    for (std::size_t i = 0; i < opp.library.size(); ++i) { if (opp.library.RawAt(i).m_name.str() == "Parallax Wave") { at = i; break; } }
    if (at == 0 || at == opp.library.size()) { return; }   // seed put it on top / in the hand share: nothing to test
    auto it = opp.library.begin() + static_cast<std::ptrdiff_t>(at);
    mill.exile.push_back(*it);
    opp.library.erase(it);
    const std::vector<duel::Msg> m = duel::Diff(mill, g, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::ExileTop) == 0);
    REQUIRE(Count(m, duel::MsgKind::ExileName) == 1);
    CHECK(duel::Apply(ee, m));
    CHECK(ee.exile.size() == 2);   // the real library's copy and the one in hand
    CHECK(ee.players[0].hand.empty());
    CHECK(ee.players[0].library.size() == 9);
}

// ---- RESPONSE-WINDOW HYGIENE (duel-audit-round2.md WP2: R2-2, R2-10) ------------------------------------------------
// R2-2: the Wave window runs in the ATTACKER's real state, where Lightning Greaves' shroud is computed, not a keyword.
// The window must use the real legality test (FadeExileTargetLegal), so the equipped attacker is not exilable.
TEST_CASE("Duel response: the Wave cannot exile a Greaves-equipped attacker in the attacker's state")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    a.active_player_index = 0;
    auto put = [&](const char* name, int number)
    {
        Permanent q;
        q.card = CardD(name, number);
        q.controller_index = 0;
        q.owner_index = 0;
        a.battlefield.push_back(q);
        return static_cast<int>(a.battlefield.size()) - 1;
    };
    put("Goblin Guide", 41);
    put("Goblin Guide", 42);
    const int g = put("Lightning Greaves", 43);
    a.battlefield[static_cast<std::size_t>(g)].equipped_to = 42;
    b.players[0].life = 4;
    duel::Project(a, duel::Snapshot(b));
    CHECK(duel::WaveTargetable(a.battlefield[static_cast<std::size_t>(Find(a, 41))], a));
    CHECK_FALSE(duel::WaveTargetable(a.battlefield[static_cast<std::size_t>(Find(a, 42))], a));
    // Two counters, two lethal-ish attackers: only the unequipped one may go.
    std::vector<int> atk{ Find(a, 41), Find(a, 42) };
    const duel::WaveChoice w = duel::SearchWaveBlocks(a, atk, 0, 2, /*wave_left=*/2, true, nullptr, /*real_exile=*/true);
    CHECK(std::find(w.exile.begin(), w.exile.end(), 42) == w.exile.end());
    CHECK(w.subsets == 2);   // {} and {41}: the equipped attacker is never a candidate
    // The lookahead's mirrored state sees the same restriction through the baked hexproof (the projection's own word).
    GameState y = Fresh();
    duel::Project(y, duel::Snapshot(a));
    for (const Permanent& p : y.battlefield)
    {
        if (p.card.m_number == duel::kProjBase + 42) { y.active_player_index = 1; CHECK_FALSE(duel::WaveTargetable(p, y)); }
        if (p.card.m_number == duel::kProjBase + 41) { y.active_player_index = 1; CHECK(duel::WaveTargetable(p, y)); }
    }
}

// R2-10: a Wave the active side removed earlier in its turn has no ability left: it pays nothing in a later window,
// and the others keep their counters less what this turn's windows already took.
TEST_CASE("Duel response: a Wave destroyed earlier in the active turn exiles nothing; live counters")
{
    EnsureCardsLoaded();
    GameState x = Fresh(), y = Fresh();
    WaveD(y, 10, 3);
    WaveD(y, 11, 5);
    duel::Project(x, duel::Snapshot(y));
    const std::vector<std::pair<int, int>> waves{ { 10, 3 }, { 11, 5 } };
    CHECK(duel::LiveWaves(x, waves, {}) == waves);
    CHECK(duel::LiveWaves(x, waves, { 10, 10, 10, 11 }) == std::vector<std::pair<int, int>>{ { 11, 4 } });
    // X destroys the first Wave in its main phase.
    x.battlefield.erase(x.battlefield.begin() + Find(x, duel::kProjBase + 10));
    CHECK(duel::LiveWaves(x, waves, {}) == std::vector<std::pair<int, int>>{ { 11, 5 } });
    x.battlefield.erase(x.battlefield.begin() + Find(x, duel::kProjBase + 11));
    CHECK(duel::LiveWaves(x, waves, {}).empty());
}

// R2-10: Force of Vigor's mana is read against the responder's sources as the active turn has left them.
TEST_CASE("Duel response: Force of Vigor's mana after land destruction")
{
    EnsureCardsLoaded();
    static const GenericProvider gp;
    GameState x = Fresh(), y = Fresh();
    y.m_provider = &gp;
    y.active_player_index = 0;
    for (int i = 0; i < 4; ++i)
    {
        Permanent q;
        q.card = CardD("Forest", 20 + i);
        q.controller_index = 0;
        q.owner_index = 0;
        y.battlefield.push_back(q);
    }
    const ManaCost cost = DefD("Force of Vigor").card.m_mana_cost;
    duel::Project(x, duel::Snapshot(y));
    CHECK(duel::LiveCanPay(x, y, cost));
    // One Forest destroyed in X's main phase: three lands cannot pay {2}{G}{G}.
    x.battlefield.erase(x.battlefield.begin() + Find(x, duel::kProjBase + 21));
    CHECK_FALSE(duel::LiveCanPay(x, y, cost));
    // A Forest X tapped is not a source either.
    GameState x2 = Fresh();
    duel::Project(x2, duel::Snapshot(y));
    x2.battlefield[static_cast<std::size_t>(Find(x2, duel::kProjBase + 22))].tapped = true;
    CHECK_FALSE(duel::LiveCanPay(x2, y, cost));
}

// ---- Force of Vigor windows on the active side's turn (duel-fov-audit.md section 7) ---------------------------------
namespace
{
Permanent& PutD(GameState& s, const char* name, int number, bool tapped = false)
{
    Permanent q;
    q.card = CardD(name, number);
    q.controller_index = 0;
    q.owner_index = 0;
    q.tapped = tapped;
    q.entered_this_turn = false;
    s.battlefield.push_back(q);
    return s.battlefield.back();
}
bool HasClassWith(const std::vector<std::vector<int>>& cls, int num)
{
    for (const auto& c : cls) { if (std::find(c.begin(), c.end(), num) != c.end()) { return true; } }
    return false;
}
}  // namespace

TEST_CASE("Duel FoV windows: target classes fold identical permanents, keep attackers apart, respect hexproof / shroud")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    PutD(s, "Mountain", 10);
    PutD(s, "Mountain", 11);
    PutD(s, "Mountain", 12, /*tapped=*/true);
    PutD(s, "Goblin Guide", 20);
    PutD(s, "Goblin Guide", 21);
    PutD(s, "Goblin Guide", 22);
    PutD(s, "Lightning Greaves", 30).equipped_to = 22;    // 22 has shroud
    Body(s, "Hexer", 40, 2, 2, { Keyword::Hexproof });
    Body(s, "Theirs", 50, 2, 2).controller_index = 1;     // the responder's own projection: never a target
    // Without Enchanted Evening: the Greaves is the only artifact / enchantment.
    const auto plain = duel::FovTargetClasses(s, false, {}, false);
    REQUIRE(plain.size() == 1);
    CHECK(plain[0] == std::vector<int>{ 30 });
    // Under it: every permanent of the active side, folded; the tapped Mountain and the attacking Guide stand apart.
    const auto ee = duel::FovTargetClasses(s, true, { 20 }, false);
    int mountains_untapped = -1;
    for (std::size_t c = 0; c < ee.size(); ++c) { if (ee[c].front() == 10) { mountains_untapped = static_cast<int>(c); } }
    REQUIRE(mountains_untapped >= 0);
    CHECK(ee[static_cast<std::size_t>(mountains_untapped)] == std::vector<int>{ 10, 11 });
    CHECK(HasClassWith(ee, 12));
    bool guide_apart = false;
    for (const auto& c : ee) { if (c == std::vector<int>{ 20 }) { guide_apart = true; } }
    CHECK(guide_apart);                                      // the attacker is not folded with the idle Guide
    CHECK(HasClassWith(ee, 21));
    CHECK_FALSE(HasClassWith(ee, 22));                       // shroud (Greaves)
    CHECK_FALSE(HasClassWith(ee, 40));                       // hexproof
    CHECK_FALSE(HasClassWith(ee, 50));                       // ours
    CHECK(HasClassWith(ee, 30));
    // The end-step window resumes at cleanup, a combat at main 2.
    s.phase = Phase::Ending; s.step = Step::End;
    CHECK(duel::FovResumeAfter(s) == static_cast<int>(GameEngine::ResumeAt::Cleanup));
    s.phase = Phase::PreCombatMain; s.step = Step::MainPhase;
    CHECK(duel::FovResumeAfter(s) == static_cast<int>(GameEngine::ResumeAt::Main1));
}

TEST_CASE("Duel FoV windows: pass is candidate 0, a cast must strictly beat it, and the forward play prices an engine")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    for (int n = 10; n < 16; ++n) { PutD(s, "Forest", n); }
    const auto classes = duel::FovTargetClasses(s, true, {}, false);
    REQUIRE(classes.size() == 1);                            // six identical untapped Forests: one class
    REQUIRE(classes[0].size() == 6);
    // Unfolded (as if six distinct lands) to exercise the pair staging.
    std::vector<std::vector<int>> six;
    for (int n = 10; n < 16; ++n) { six.push_back({ n }); }
    auto none = [](GameState&, std::size_t, int) { return static_cast<int>(GameEngine::ResumeAt::Cleanup); };
    // Nothing changes the score: pass. Unlimited: pass + 15 pairs + 6 singles; finite: pairs of the 4 best singles.
    const duel::FovSearchResult u = duel::SearchFovTargets(s, six, 2, true, 7, none, &duel::FovLeafScore);
    CHECK(u.best == 0);
    CHECK(u.cands.size() == 22);
    CHECK(u.scored == 22);
    const duel::FovSearchResult f = duel::SearchFovTargets(s, six, 2, false, 7, none, &duel::FovLeafScore);
    CHECK(f.best == 0);
    CHECK(f.scored == 1 + 6 + 6);
    // A stand-in forward play: while the "engine" (13) is on the battlefield the active side gets a 3/3 next turn.
    // Destroying it is the only thing that changes the score, so every chosen set holds it.
    auto engine = [](GameState& probe, int, bool, int) -> duel::FovScore
    {
        if (Find(probe, 13) >= 0) { Body(probe, "Spawned", 99, 3, 3); }
        return duel::FovScoreOf(probe);
    };
    for (bool unl : { true, false })
    {
        const duel::FovSearchResult e = duel::SearchFovTargets(s, six, 2, unl, 7, none, engine);
        REQUIRE(e.best != 0);
        const auto& t = e.cands[static_cast<std::size_t>(e.best)];
        CHECK(std::find(t.begin(), t.end(), 13) != t.end());
        CHECK(e.pass_score < e.best_score);
    }
    // RACE TIES: a cast that beats pass only below the race keys (here the board key) is a tie and keeps pass; one that
    // improves a race key (here the clock) is cast. Without the rule the board key decides.
    auto board_only = [](GameState& probe, int, bool cast, int) -> duel::FovScore
    {
        duel::FovScore f = duel::FovScoreOf(probe);
        f.leaf.board = 0;
        if (cast) { f.leaf.board = 5; }
        return f;
    };
    const duel::FovSearchResult bt = duel::SearchFovTargets(s, six, 2, true, 7, none, board_only, /*race_ties=*/true);
    CHECK(bt.best == 0);
    CHECK(bt.demoted != 0);
    const duel::FovSearchResult bf = duel::SearchFovTargets(s, six, 2, true, 7, none, board_only, /*race_ties=*/false);
    CHECK(bf.best != 0);
    CHECK(bf.demoted == 0);
    auto clock = [](GameState& probe, int, bool, int) -> duel::FovScore
    {
        duel::FovScore f = duel::FovScoreOf(probe);
        f.leaf.board = 0;
        if (Find(probe, 13) < 0) { f.leaf.clock += 1; }   // the "engine" gone: the race improves
        return f;
    };
    const duel::FovSearchResult ct = duel::SearchFovTargets(s, six, 2, true, 7, none, clock, /*race_ties=*/true);
    REQUIRE(ct.best != 0);
    CHECK(ct.demoted == 0);
    const auto& ctt = ct.cands[static_cast<std::size_t>(ct.best)];
    CHECK(std::find(ctt.begin(), ctt.end(), 13) != ctt.end());
}

TEST_CASE("Duel FoV window close: 'opp' adds the active side's turn after the responder's last forecast turn")
{
    // The forecast's plies after the rest of the active side's turn (X): Y, X, ..., Y; "opp" closes on X.
    CHECK(duel::FovForecastSchedule(2, false) == "XYXY");
    CHECK(duel::FovForecastSchedule(2, true) == "XYXYX");
    CHECK(duel::FovForecastSchedule(1, false) == "XY");
    CHECK(duel::FovForecastSchedule(1, true) == "XYX");
    CHECK(duel::FovForecastSchedule(3, true) == "XYXYXYX");
    CHECK(duel::FovForecastSchedule(0, false) == "XY");      // at least one responder turn
}

TEST_CASE("Duel FoV K determinisations: every candidate, pass included, is scored on the same K shuffles")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    const int me = s.active_player_index;
    for (int n = 10; n < 14; ++n) { PutD(s, "Forest", n); }
    for (int i = 0; i < 20; ++i)   // the active side's hidden zones: 3 in hand, 17 in library
    {
        Card c;
        c.m_name = "H" + std::to_string(i);
        c.RehashName();
        c.m_number = 100 + i;
        if (i < 3) { s.players[static_cast<std::size_t>(me)].hand.push_back(c); }
        else { s.players[static_cast<std::size_t>(me)].library.push_back(c); }
    }
    std::vector<std::vector<int>> four;
    for (int n = 10; n < 14; ++n) { four.push_back({ n }); }
    auto none = [](GameState&, std::size_t, int) { return static_cast<int>(GameEngine::ResumeAt::Cleanup); };
    // The scorer records, per call, the determinisation and the hidden order it was handed.
    std::vector<std::pair<int, std::vector<int>>> calls;
    std::vector<int> cast_flags;
    auto rec = [&](GameState& probe, int, bool cast, int det) -> duel::FovScore
    {
        const Player& p = probe.players[static_cast<std::size_t>(me)];
        std::vector<int> order;
        for (const Card& c : p.hand) { order.push_back(c.m_number); }
        for (std::size_t i = 0; i < p.library.size(); ++i) { order.push_back(p.library.RawAt(i).m_number); }
        calls.emplace_back(det, order);
        cast_flags.push_back(cast ? 1 : 0);
        duel::FovScore f = duel::FovScoreOf(probe);
        f.leaf.board = 0;
        f.leaf.life = det == 1 && Find(probe, 12) < 0 ? 1 : 0;   // only determinisation 1 sees a gain, only for 12
        return f;
    };
    const int K = 4;
    const duel::FovSearchResult r = duel::SearchFovTargets(s, four, 1, true, 7, none, rec, /*race_ties=*/false, K);
    REQUIRE(r.cands.size() == 5);                            // pass + 4 singles
    CHECK(r.scored == 5);
    REQUIRE(calls.size() == 5u * K);                         // no identity fold: every candidate differs
    std::map<int, std::vector<int>> by_det;
    int pass_calls = 0;
    for (std::size_t c = 0; c < calls.size(); ++c)
    {
        const int d = calls[c].first;
        REQUIRE(d >= 0);
        REQUIRE(d < K);
        if (cast_flags[c] == 0) { ++pass_calls; }
        auto it = by_det.find(d);
        if (it == by_det.end()) { by_det[d] = calls[c].second; }
        else { CHECK(it->second == calls[c].second); }        // the same shuffle for every candidate, pass included
    }
    CHECK(pass_calls == K);                                  // pass is scored on all K
    REQUIRE(by_det.size() == static_cast<std::size_t>(K));
    for (int d = 1; d < K; ++d) { CHECK(by_det[d] != by_det[0]); }   // the K shuffles differ
    // Determinisation 0 is the single-determinisation seed: the window at K = 1 is unchanged.
    GameState d0 = s;
    duel::Determinise(d0, me, duel::FovDetSeed(7, 0));
    std::vector<int> o0;
    for (const Card& c : d0.players[static_cast<std::size_t>(me)].hand) { o0.push_back(c.m_number); }
    for (std::size_t i = 0; i < d0.players[static_cast<std::size_t>(me)].library.size(); ++i)
    { o0.push_back(d0.players[static_cast<std::size_t>(me)].library.RawAt(i).m_number); }
    CHECK(by_det[0] == o0);
    CHECK(duel::FovDetSeed(7, 0) == 7u);
    // The aggregate: the per-key sum over the K determinisations; destroying 12 gains in one of them and wins.
    CHECK(r.cands[static_cast<std::size_t>(r.best)] == std::vector<int>{ 12 });
    CHECK(r.best_score.leaf.life == 1);
    CHECK(r.pass_score.leaf.life == 0);
    CHECK(r.pass_score.leaf.tier == K * duel::FovScoreOf(s).leaf.tier);
    // K = 1: only determinisation 0 is scored; it sees no gain, so pass.
    calls.clear();
    cast_flags.clear();
    const duel::FovSearchResult one = duel::SearchFovTargets(s, four, 1, true, 7, none, rec, false, 1);
    CHECK(one.best == 0);
    CHECK(calls.size() == 5u);
    for (const auto& c : calls) { CHECK(c.first == 0); CHECK(c.second == o0); }
}

TEST_CASE("Duel FoV at declare attackers: under Enchanted Evening the Force kills a lethal attacker, and a Wave counter keeps it")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Big", 1, 5, 5);
    b.players[0].life = 4;
    duel::Project(a, duel::Snapshot(b));
    a.phase = Phase::Combat; a.step = Step::DeclareAttackers;
    std::vector<int> atk{ Find(a, 1) };
    // No Enchanted Evening: no target (the 5/5 is no artifact or enchantment): the window holds pass only.
    const duel::FovSearchResult p = duel::SearchFovCombat(a, atk, 0, 1, 0, duel::Blocks::Searched, true, nullptr, false, 7,
                                                          &duel::FovLeafScore);
    CHECK(p.cands.size() == 1);
    CHECK(p.best == 0);
    CHECK(p.best_score.outcome == 0);                        // the 5/5 kills us
    // Under it: destroying the attacker is the only line that lives.
    const duel::FovSearchResult e = duel::SearchFovCombat(a, atk, 0, 1, 0, duel::Blocks::Searched, true, nullptr, true, 7,
                                                          &duel::FovLeafScore);
    REQUIRE(e.best != 0);
    CHECK(e.cands[static_cast<std::size_t>(e.best)] == std::vector<int>{ 1 });
    CHECK(e.best_score.outcome == 1);
    // With a Wave counter the joint search lets the Wave answer it: the Force ties and is kept (pass first).
    const duel::FovSearchResult w = duel::SearchFovCombat(a, atk, 0, 1, 1, duel::Blocks::Searched, true, nullptr, true, 7,
                                                          &duel::FovLeafScore);
    CHECK(w.best == 0);
    CHECK(w.pass_score.outcome == 1);
    CHECK(Find(a, 1) >= 0);                                  // the real state is untouched
}

TEST_CASE("Duel FoV end step: the hook runs once per real turn, at the end step, before cleanup")
{
    EnsureCardsLoaded();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const MulliganProfile prof = MulliganProfile::DefaultProfile();
    GameState st = GoldFishRunner::SetupGame(da, 11, 0);
    GoldFishRunner::PopulateOpponentSpawns(st, 0);
    AIEngine ai(prof, 1, 5);
    GameEngine eng(ai);
    eng.BeginDuelGame(st, 15);
    duel::PrepareDuelState(st);
    static int calls = 0;
    static bool at_end = true;
    static int resume = -1;
    calls = 0;
    duelhook::t_end_step_response = [](GameState& s) -> bool
    {
        ++calls;
        at_end = at_end && s.phase == Phase::Ending && s.step == Step::End;
        resume = duel::FovResumeAfter(s);
        return false;
    };
    eng.RunDuelTurn(st);
    eng.RunDuelTurn(st);
    duelhook::t_end_step_response = nullptr;
    CHECK(calls == 2);
    CHECK(at_end);
    CHECK(resume == static_cast<int>(GameEngine::ResumeAt::Cleanup));
}

TEST_CASE("Duel FoV combat forecast preserves the Wave's linked exile")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Big", 1, 5, 5);
    b.players[0].life = 4;
    duel::Project(a, duel::Snapshot(b));
    Permanent wave;
    wave.card = CardD("Parallax Wave", duel::kProjBase + 30);
    wave.controller_index = 1;
    wave.owner_index = 1;
    wave.fade_counters = 1;
    a.battlefield.push_back(wave);
    a.phase = Phase::Combat;
    a.step = Step::DeclareAttackers;
    const std::vector<std::pair<int, int>> payers{ { 30, 1 } };
    bool linked = false;
    bool counter_spent = false;
    std::vector<duel::FovWaveUse> uses;
    auto score = [&](GameState& probe, int, bool, int) -> duel::FovScore
    {
        for (const Card& c : probe.exile)
        { if (c.m_number == 1 && c.m_staged_expiry != 0) { linked = true; } }
        const int wi = Find(probe, duel::kProjBase + 30);
        if (wi >= 0 && probe.battlefield[static_cast<std::size_t>(wi)].fade_counters == 0)
        { counter_spent = true; }
        return duel::FovScoreOf(probe);
    };
    const duel::FovSearchResult r = duel::SearchFovCombat(a, { Find(a, 1) }, 0, 1, 1,
        duel::Blocks::Searched, true, nullptr, false, 7, score, false, 1, &payers,
        [&](std::vector<duel::FovWaveUse> v) { uses = std::move(v); });
    CHECK(r.best == 0);
    CHECK(linked);
    CHECK(counter_spent);
    REQUIRE(uses.size() == 1);
    CHECK(uses[0].wave == 30);
    CHECK(uses[0].proj.m_number == duel::kProjBase + 1);
    CHECK_FALSE(uses[0].token);
}

TEST_CASE("Duel WP5: projected Evening and Opalescence kill the opponent's land")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    duel::ArmCrossSide(a, { CardD("Enchanted Evening", 90), CardD("Opalescence", 91) });
    CHECK(a.deck_has_type_statics);
    auto put = [&](GameState& s, const char* name, int n)
    {
        Permanent p;
        p.card = CardD(name, n);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    put(a, "Forest", 1);
    put(b, "Enchanted Evening", 2);
    put(b, "Opalescence", 3);
    duel::Project(a, duel::Snapshot(b));
    REQUIRE(Find(a, duel::kProjBase + 2) >= 0);
    CHECK_FALSE(a.battlefield[static_cast<std::size_t>(Find(a, duel::kProjBase + 2))].def_absent);
    CHECK(LandDiesToTypeStatics(a, DefD("Evolving Wilds"))); // no fetch activation window
    TypeStaticsSbaCheckpoint(a);
    CHECK(Find(a, 1) < 0);
}

TEST_CASE("Duel WP5: projected Aura stays noncreature under Opalescence")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    duel::ArmCrossSide(a, { CardD("Opalescence", 90) });
    Permanent op, aura;
    op.card = CardD("Opalescence", 1);
    aura.card = CardD("Spreading Seas", 2);
    b.battlefield.push_back(op);
    b.battlefield.push_back(aura);
    duel::Project(a, duel::Snapshot(b));
    RefreshTypeStatics(a);
    const int i = Find(a, duel::kProjBase + 2);
    REQUIRE(i >= 0);
    CHECK_FALSE(a.battlefield[static_cast<std::size_t>(i)].card.IsCreature());
}

TEST_CASE("Duel WP5: projected counters survive Opalescence's base overwrite")
{
    // WP5b: a real printed card (the receiver reads the printed base from the projection's definition).
    // Kitchen Finks: printed 3/2, mana value 3, two +1/+1 counters.
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    a.deck_has_type_statics = true;
    b.deck_has_type_statics = true;
    for (const auto& [name, n] : std::vector<std::pair<const char*, int>>{
             { "Enchanted Evening", 1 }, { "Opalescence", 2 } })
    {
        Permanent p;
        p.card = CardD(name, n);
        b.battlefield.push_back(p);
    }
    Permanent& q = Body(b, "Kitchen Finks", 3, 3, 2);
    q.card.m_mana_cost = DefD("Kitchen Finks").card.m_mana_cost; // mana value 3
    q.counters.Add(Counter::Type::PlusOnePlusOne, 2);
    RefreshTypeStatics(b);
    CHECK(CombatPowerOf(b.battlefield.back(), b) == 5);
    CHECK(LethalToughness(b.battlefield.back(), b) == 5);
    duel::Project(a, duel::Snapshot(b));
    RefreshTypeStatics(a);
    const int i = Find(a, duel::kProjBase + 3);
    REQUIRE(i >= 0);
    CHECK(CombatPowerOf(a.battlefield[static_cast<std::size_t>(i)], a) == 5);
    CHECK(LethalToughness(a.battlefield[static_cast<std::size_t>(i)], a) == 5);
    const int op = Find(a, duel::kProjBase + 2);
    REQUIRE(op >= 0);
    a.battlefield.erase(a.battlefield.begin() + op);
    RefreshTypeStatics(a);
    const int restored = Find(a, duel::kProjBase + 3);
    REQUIRE(restored >= 0);
    CHECK(CombatPowerOf(a.battlefield[static_cast<std::size_t>(restored)], a) == 5);   // printed 3 + 2 counters
    CHECK(LethalToughness(a.battlefield[static_cast<std::size_t>(restored)], a) == 4); // printed 2 + 2 counters
    const int ee = Find(a, duel::kProjBase + 1);
    REQUIRE(ee >= 0);
    CHECK_FALSE(a.battlefield[static_cast<std::size_t>(ee)].card.IsCreature());
}

// WP5b (the WP5 1v1 gate's root cause): the opposing side's lords / counters are part of what its creatures
// ARE in our state, not an until-end-of-turn pump. WP5 carried them in temp_power_bonus / temp_tough_bonus, which
// every cleanup zeroes, so inside our lookahead Merfolk's lord-pumped team attacked at printed size after our first
// simulated cleanup (Merfolk e000_g03n: Enchanted Evening tutored Opalescence over Parallax Wave and died).
TEST_CASE("Duel WP5b: projected lord and counter bonuses survive the receiving side's cleanup")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    // b plays against a type-statics deck (its projections take the WP5 layered path); a is that deck.
    duel::ArmCrossSide(b, { CardD("Enchanted Evening", 90), CardD("Opalescence", 91) });
    a.deck_has_type_statics = true;
    auto put = [&](GameState& s, const char* name, int n) -> Permanent&
    {
        Permanent p;
        p.card = CardD(name, n);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
        return s.battlefield.back();
    };
    put(b, "Lord of Atlantis", 1);
    put(b, "Silvergill Adept", 2);                                    // 2/1, +1/+1 from the Lord
    put(b, "Kitchen Finks", 3).counters.Add(Counter::Type::PlusOnePlusOne, 1);   // 3/2 + a counter
    CHECK(CombatPowerOf(b.battlefield[1], b) == 3);
    CHECK(LethalToughness(b.battlefield[1], b) == 2);
    duel::Project(a, duel::Snapshot(b));
    auto stats = [&](int num) {
        const int i = Find(a, duel::kProjBase + num);
        REQUIRE(i >= 0);
        const Permanent& p = a.battlefield[static_cast<std::size_t>(i)];
        return std::pair<int, int>{ CombatPowerOf(p, a), LethalToughness(p, a) };
    };
    CHECK(stats(2) == std::pair<int, int>{ 3, 2 });
    CHECK(stats(3) == std::pair<int, int>{ 4, 3 });
    EotWindowEndOfTurnReset(a);   // a cleanup in the receiving state (the lookahead's turn boundary)
    CHECK(stats(2) == std::pair<int, int>{ 3, 2 });
    CHECK(stats(3) == std::pair<int, int>{ 4, 3 });
    // Under Enchanted Evening + Opalescence in the receiving state the 7b base is the mana value and the
    // observed modifiers stay on top: Silvergill MV 2 + 1 = 3/3, Finks MV 3 + 1 = 4/4.
    a.battlefield.push_back([] { Permanent p; p.card = CardD("Enchanted Evening", 50); return p; }());
    a.battlefield.push_back([] { Permanent p; p.card = CardD("Opalescence", 51); return p; }());
    RefreshTypeStatics(a);
    CHECK(stats(2) == std::pair<int, int>{ 3, 3 });
    CHECK(stats(3) == std::pair<int, int>{ 4, 4 });
}

TEST_CASE("Duel WP5c: the forecast's until-end-of-turn pump on an attacker already on the board reaches our lookahead")
{
    // WP5 sends a type-statics opponent's projections with their printed base and their owner's until-end-of-turn
    // pumps (prowess, firebreathing) in temp_power_bonus / temp_tough_bonus. The development forecast's combat view
    // is the opponent's board AS IT ATTACKED, pumps included; DevelopTo must carry those pumps onto a projection that
    // is already on our board, not only onto one it adds. Before the fix it copied the card alone, so a 1/2 prowess
    // creature pumped twice by burn spells attacked our lookahead as a 1/2.
    EnsureCardsLoaded();
    GameState b = Fresh();
    duel::ArmCrossSide(b, { CardD("Enchanted Evening", 90), CardD("Opalescence", 91) });
    Body(b, "Prowler", 7, 1, 2);
    duel::Forecast fc;
    fc.base_turn = 3;
    fc.start = { duel::kProjBase + 7 };
    duel::ForecastTurn ft;
    ft.had_combat = true;
    {
        GameState pumped = b;
        Permanent& p = pumped.battlefield[static_cast<std::size_t>(Find(pumped, 7))];
        p.temp_power_bonus = 2;   // two noncreature spells before combat
        p.temp_tough_bonus = 2;
        ft.combat = duel::Snapshot(pumped);
    }
    REQUIRE(ft.combat.perms.size() == 1);
    CHECK(ft.combat.perms[0].perm.temp_power_bonus == 2);   // the WP5b path carries the pump in the temp field
    ft.attackers = { duel::kProjBase + 7 };
    ft.end = duel::Snapshot(b);                              // its end board: the pump worn off
    fc.turns.push_back(ft);

    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    auto make = [&](int life)
    {
        GameState a = Fresh();
        a.players[0].life = life;
        a.turn_number = 3;
        duel::Project(a, duel::Snapshot(b));   // the Prowler is already on our board
        return a;
    };
    {
        GameState a = make(3);
        CHECK(!duel::LookaheadOpponentCombat(a));   // the pumped 3/4 is lethal
    }
    {
        GameState a = make(10);
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 7);
        const int h = Find(a, duel::kProjBase + 7);
        REQUIRE(h >= 0);
        const Permanent& p = a.battlefield[static_cast<std::size_t>(h)];
        CHECK(p.tapped);                                 // it attacked
        CHECK(CombatPowerOf(p, a) == 1);                 // the end view: the pump wore off with its turn
        CHECK(LethalToughness(p, a) == 2);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("Duel WP5d: type-statics-animated creatures stay creatures in the lookahead's combat")
{
    // Snapshot sends a type-statics side's permanents with their PRINTED types and base (the receiving board re-applies
    // Enchanted Evening / Opalescence). Enchanted Evening's creatures are Opalescence-animated enchantments, so a view
    // of them is creature-less until a refresh. Two readers looked before one: DevelopTo's copy fed the opponent's
    // `any_attacker` gate (Enchanted Evening's forecast attack was skipped), and the mirrored combat listed our
    // creatures from the raw view (our animated blockers that died were never destroyed).
    EnsureCardsLoaded();
    auto put = [](GameState& s, const char* name, int n)
    {
        Permanent p;
        p.card = CardD(name, n);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    const std::vector<Card> ee_list = { CardD("Enchanted Evening", 90), CardD("Opalescence", 91) };
    SUBCASE("the opponent's lookahead takes Enchanted Evening's forecast attack")
    {
        GameState ee = Fresh();
        put(ee, "Opalescence", 2);
        put(ee, "Sterling Grove", 3);   // mana value 2: a 2/2 under Opalescence
        RefreshTypeStatics(ee);
        REQUIRE(ee.battlefield[static_cast<std::size_t>(Find(ee, 3))].card.IsCreature());
        duel::Forecast fc;
        fc.base_turn = 3;
        fc.start = { duel::kProjBase + 2, duel::kProjBase + 3 };
        duel::ForecastTurn ft;
        ft.had_combat = true;
        ft.combat = duel::Snapshot(ee);
        ft.attackers = { duel::kProjBase + 3 };
        ft.end = duel::Snapshot(ee);
        fc.turns.push_back(ft);
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.unlimited = true;
        duel::t_lookahead.blocks = duel::Blocks::Searched;
        duel::t_lookahead.forecast = &fc;
        GameState a = Fresh();
        duel::ArmCrossSide(a, ee_list);
        a.players[0].life = 2;
        duel::Project(a, duel::Snapshot(ee));
        CHECK_FALSE(duel::LookaheadOpponentCombat(a));   // the animated 2/2 Grove attacks for lethal
        duel::t_lookahead = duel::LookaheadCfg{};
    }
    SUBCASE("our animated chump blocker dies in our lookahead")
    {
        GameState a = Fresh();   // Enchanted Evening's own state: its own type statics apply
        put(a, "Opalescence", 1);
        put(a, "Sterling Grove", 2);
        RefreshTypeStatics(a);
        GameState opp = Fresh();
        duel::ArmCrossSide(opp, ee_list);
        Body(opp, "Brute", 7, 3, 3);
        duel::Project(a, duel::Snapshot(opp));
        a.players[0].life = 3;
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.unlimited = true;
        duel::t_lookahead.blocks = duel::Blocks::Searched;
        CHECK(duel::LookaheadOpponentCombat(a));   // the 2/2 Grove chumps the 3/3
        CHECK(a.players[0].life == 3);
        CHECK(Find(a, 2) < 0);                     // ...and is gone: it cannot block again next turn
        CHECK(Find(a, 1) >= 0);
        duel::t_lookahead = duel::LookaheadCfg{};
    }
}
