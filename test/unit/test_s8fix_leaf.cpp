// SET8 FIX GROUP "leaf" (logs/duel/s8fix-leaf.md): two forecast-quality defects that decided set8 games.
//   1  MTG_DUEL_LA_OPP_HOLDBACK: in the duel lookahead the OTHER side's notional attack sent every untapped creature
//      whatever we could block with. After Enchanted Evening + Opalescence (S8__Merfolk__EE__02 seq 38) Merfolk's two
//      3/3 lords attacked EE's 5/5 on every notional turn, one died to its block each time, and EE scored a symmetric
//      Armageddon "win T8-T10" that the real game (both sides holding) never allowed: a draw at the round cap. The
//      forecast side now attacks with its team hold-back (ctrlblock::TeamHeldAmong), as its real declaration does.
//   2  MTG_DUEL_PROGRESS_TIE: at a duel pass root the first verified in-horizon win took every tie, so Merfolk held Lord
//      of Atlantis behind two summoning-sick 1-drops (S8__Merfolk__EE__00 seq 51; EE left at 4 instead of 1). The held
//      win now yields to a later plan that wins on the same turn and leaves the opponent strictly lower.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void S8LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

struct S8Arm   // pin one heurarm slot for the scope
{
    heurarm::Arm saved;
    S8Arm(heurarm::Slot slot, int v) : saved(heurarm::t_arm) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); }
    ~S8Arm() { heurarm::t_arm = saved; }
};

// A vanilla creature (no card definition), controlled by player 0 of its own state.
Permanent& S8Body(GameState& s, const std::string& name, int number, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState S8Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

int S8Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int S8Theirs(const GameState& s, int* tapped = nullptr)
{
    int n = 0, t = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        ++n;
        if (p.tapped) { ++t; }
    }
    if (tapped != nullptr) { *tapped = t; }
    return n;
}

// Our board `mine` (vanilla P/T pairs) against their projected board `theirs`, one notional turn of theirs.
struct LaRun
{
    bool alive = false;
    int life = 0;
    int theirs = 0;
    int theirs_tapped = 0;
    long long calls = 0;
};
LaRun RunLa(const std::vector<std::pair<int, int>>& mine, const std::vector<std::pair<int, int>>& theirs, int life,
            duel::Blocks blocks)
{
    GameState a = S8Fresh(), b = S8Fresh();
    a.players[0].life = life;
    int n = 1;
    for (const auto& [pw, tg] : mine) { S8Body(a, "Mine" + std::to_string(n), n, pw, tg); ++n; }
    n = 1;
    for (const auto& [pw, tg] : theirs) { S8Body(b, "Theirs" + std::to_string(n), n, pw, tg); ++n; }
    duel::Project(a, duel::Snapshot(b));
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = blocks;
    LaRun r;
    r.alive = duel::LookaheadOpponentCombat(a);
    r.life = a.players[0].life;
    r.theirs = S8Theirs(a, &r.theirs_tapped);
    r.calls = duel::t_lookahead.calls;
    duel::t_lookahead = duel::LookaheadCfg{};
    return r;
}
}   // namespace

TEST_CASE("s8fix-leaf item 1: the forecast side keeps home the attackers our blocks would kill for nothing")
{
    S8LoadCards();
    // S8__Merfolk__EE__02 after seq 38: Enchanted Evening's 5/5 against two 3/3s. A double block would kill the 5/5, so
    // the 5/5 holds; a lone 3/3 attacking it dies to the block, so the 3/3s hold too. Nothing happens, as in the game.
    for (const duel::Blocks bl : { duel::Blocks::Rule, duel::Blocks::Searched })
    {
        CAPTURE(static_cast<int>(bl));
        const LaRun on = RunLa({ { 5, 5 } }, { { 3, 3 }, { 3, 3 } }, 17, bl);
        CHECK(on.alive);
        CHECK(on.life == 17);          // no attack
        CHECK(on.theirs == 2);         // nobody died attacking
        CHECK(on.theirs_tapped == 0);  // ...and nobody attacked
        CHECK(on.calls == 0);          // the combat was not played at all
        S8Arm off(heurarm::DUEL_LA_OPP_HOLDBACK, 0);   // the control arm: everything attacks, as before the fix
        const LaRun was = RunLa({ { 5, 5 } }, { { 3, 3 }, { 3, 3 } }, 17, bl);
        CHECK(was.alive);
        CHECK(was.life == 14);         // the unblocked 3/3
        CHECK(was.theirs == 1);        // the blocked one died: the free kill the old model handed us every turn
        CHECK(was.calls == 1);
    }
    // The old test board (test_duel.cpp "Duel race lookahead"): a 4/4 wall and a 1/1 against a 3/3 and a 2/2 -- the wall
    // kills either attacker and survives, and no clock pays, so both stay home.
    {
        const LaRun on = RunLa({ { 4, 4 }, { 1, 1 } }, { { 3, 3 }, { 2, 2 } }, 20, duel::Blocks::Searched);
        CHECK(on.alive);
        CHECK(on.life == 20);
        CHECK(on.theirs == 2);
        CHECK(on.theirs_tapped == 0);
    }
}

TEST_CASE("s8fix-leaf item 1: the hold-back still attacks when nothing kills the attacker, or when the clock pays")
{
    S8LoadCards();
    // A 1/1 cannot kill a 3/3: the 3/3 attacks, and the 1/1 does not chump (20 life is not in danger).
    {
        const LaRun on = RunLa({ { 1, 1 } }, { { 3, 3 } }, 20, duel::Blocks::Rule);
        CHECK(on.alive);
        CHECK(on.life == 17);
        CHECK(on.theirs_tapped == 1);
    }
    // Three 3/3s into our 5/5 at 6 life: the 5/5 blocks one, 6 gets through -- lethal this combat, so all three attack.
    {
        const LaRun on = RunLa({ { 5, 5 } }, { { 3, 3 }, { 3, 3 }, { 3, 3 } }, 6, duel::Blocks::Rule);
        CHECK_FALSE(on.alive);
    }
    // No blockers on our side: nothing is held (the hold-back never reads a defender that cannot block).
    {
        const LaRun on = RunLa({}, { { 3, 3 }, { 2, 2 } }, 20, duel::Blocks::Rule);
        CHECK(on.alive);
        CHECK(on.life == 15);
    }
    // Blocks off (cfg.blocks == None): nothing would block, so nothing is held -- the 5/5 cannot stop them.
    {
        const LaRun on = RunLa({ { 5, 5 } }, { { 3, 3 }, { 3, 3 } }, 17, duel::Blocks::None);
        CHECK(on.life == 11);
        CHECK(on.theirs == 2);
    }
}

TEST_CASE("s8fix-leaf item 1: TeamHeldAmong is TeamHeld's decision on an explicit candidate list")
{
    S8LoadCards();
    // Attacker (player 0, active) with two 3/3s; defender (player 1) with a 5/5; the rule's blocking policy on.
    GameState t;
    t.active_player_index = 0;
    t.turn_number = 5;
    t.players[0].life = 20;
    t.players[1].life = 17;
    t.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
    S8Body(t, "A1", 1, 3, 3);
    S8Body(t, "A2", 2, 3, 3);
    S8Body(t, "D", 3, 5, 5).controller_index = 1;
    t.battlefield.back().owner_index = 1;
    const std::vector<int> held = ctrlblock::TeamHeldAmong(t, 0, { 0, 1 }, {});
    CHECK(held.size() == 2);
    // A forced attacker is never held (it still draws its blocker in the rule's declaration).
    const std::vector<int> held_f = ctrlblock::TeamHeldAmong(t, 0, { 0, 1 }, { 1 });
    CHECK(std::find(held_f.begin(), held_f.end(), 1) == held_f.end());
    // Blocking off on the state: nothing held. No candidates: nothing held.
    GameState u = t;
    u.ctrl_block = 0;
    CHECK(ctrlblock::TeamHeldAmong(u, 0, { 0, 1 }, {}).empty());
    CHECK(ctrlblock::TeamHeldAmong(t, 0, {}, {}).empty());
}

namespace
{
const CardDefinition& S8Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
void S8Put(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = S8Def(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}
void S8Hand(GameState& s, const std::string& name, int number)
{
    Card c = S8Def(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}
// S8__Merfolk__EE__00 seq 51, reduced: two lords that pump each other (3/3 + 3/3 = 6), two Islands, and in hand Lord of
// Atlantis (UU: +1/+1 to both attackers = 8) or two 1-drops (6). The opponent at 10 cannot die this turn, and every line
// kills it next turn. Passive opponent (no forecast), a library of Islands.
GameState LordBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 10;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod")));
    for (int k = 0; k < 20; ++k)
    {
        Card c = S8Def("Island").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    S8Put(s, "Island", 50);
    S8Put(s, "Island", 51);
    S8Put(s, "Master of the Pearl Trident", 1);
    S8Put(s, "Merfolk Mistbinder", 2);
    S8Hand(s, "Lord of Atlantis", 10);
    S8Hand(s, "Cosi's Trickster", 11);
    S8Hand(s, "Tide Shaper", 12);
    duel::PrepareDuelState(s);
    return s;
}
bool CastsLord(const TurnSolver::SearchLine& l)
{
    if (l.phases.empty()) { return false; }
    for (const auto& ph : l.phases)
    {
        if (!ph.is_pre_combat) { break; }   // the root turn's main 1 only
        for (const Action& a : ph.plan.actions) { if (a.card_name == "Lord of Atlantis") { return true; } }
        break;
    }
    return false;
}
}   // namespace

TEST_CASE("s8fix-leaf item 2: a duel pass root's tied in-horizon win goes to the plan that leaves the opponent lowest")
{
    S8LoadCards();
    constexpr int kMaxTurns = 8;
    TurnSolver::SearchLine on, off;
    {
        const GameState s = LordBoard();
        TurnSolver::ClearPerGameCaches();
        on = TurnSolver::FullSearchLine(s, 2, kMaxTurns, /*second_main=*/false);
    }
    {
        S8Arm a(heurarm::DUEL_PROGRESS_TIE, 0);
        const GameState s = LordBoard();
        TurnSolver::ClearPerGameCaches();
        off = TurnSolver::FullSearchLine(s, 2, kMaxTurns, /*second_main=*/false);
    }
    // No win turn changes: both find next turn's kill (8 < 10 now, every line kills on turn 5).
    CHECK(on.win_turn == 5);
    CHECK(off.win_turn == on.win_turn);
    // The tie goes to Lord of Atlantis: the opponent at 2 instead of 4.
    CHECK(CastsLord(on));
    // Goldfish (not a duel side): the rule never runs, so the line is the control arm's.
    {
        GameState g = LordBoard();
        g.duel_hex_search = false;
        TurnSolver::ClearPerGameCaches();
        const TurnSolver::SearchLine gl = TurnSolver::FullSearchLine(g, 2, kMaxTurns, false);
        S8Arm a(heurarm::DUEL_PROGRESS_TIE, 0);
        TurnSolver::ClearPerGameCaches();
        const TurnSolver::SearchLine gl0 = TurnSolver::FullSearchLine(g, 2, kMaxTurns, false);
        CHECK(gl.win_turn == gl0.win_turn);
        CHECK(CastsLord(gl) == CastsLord(gl0));
    }
}
