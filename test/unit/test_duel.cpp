// DUEL S1 (docs/design/duel-s1-plan.md): the channel between two mirrored states, combat between them with the
// defender's searched blocks, and a whole duel's determinism.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "ai/AIEngine.h"
#include "runner/GoldFishRunner.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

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
    CHECK(Count(m, duel::MsgKind::Exile) == 1);
    CHECK(Count(m, duel::MsgKind::Bounce) == 1);
    CHECK(Count(m, duel::MsgKind::Destroy) == 1);   // the token ceases to exist: a destroy is how it crosses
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
    CHECK(duel::t_leaf_wave_left == 0);   // restored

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

TEST_CASE("Duel response: the Wave counter price leaves DefenderLeaf unchanged at 0 and removes the biggest attackers")
{
    EnsureCardsLoaded();
    GameState a = Fresh(), b = Fresh();
    Body(a, "Big", 1, 5, 5);
    Body(a, "Bear", 2, 2, 2);
    b.players[0].life = 10;
    duel::Project(a, duel::Snapshot(b));
    const duel::LeafScore l0 = duel::DefenderLeaf(a);
    duel::t_leaf_wave_left = 1;
    const duel::LeafScore l1 = duel::DefenderLeaf(a);
    duel::t_leaf_wave_left = 0;
    const duel::LeafScore l0b = duel::DefenderLeaf(a);
    CHECK(!(l0 < l0b));
    CHECK(!(l0b < l0));
    CHECK(l0 < l1);                 // the 5/5 priced out: their clock is slower, their board smaller
    CHECK(l1.board == l0.board + 10);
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
    const auto plain = duel::FovTargetClasses(s, false, {});
    REQUIRE(plain.size() == 1);
    CHECK(plain[0] == std::vector<int>{ 30 });
    // Under it: every permanent of the active side, folded; the tapped Mountain and the attacking Guide stand apart.
    const auto ee = duel::FovTargetClasses(s, true, { 20 });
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
    const auto classes = duel::FovTargetClasses(s, true, {});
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
