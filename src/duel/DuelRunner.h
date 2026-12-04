#pragma once
// DUEL RUNNER (docs/design/duel-s1-plan.md): one sorcery-speed mirrored duel between two decks, each playing its own
// GameState on its own helper thread (3.1), the channel (DuelChannel.h) between their turns. Reached only by a batch
// job with a "duel" block (BatchRunner) and the unit tests.
#include "DuelChannel.h"
#include "../ai/HeuristicArm.h"
#include "../ai/MulliganProfile.h"
#include "../ai/ValueArm.h"
#include "../deck/DeckLoader.h"
#include <cstdint>
#include <memory>
#include <string>

namespace duel
{
struct SideConfig
{
    std::string name;                                  // "A" / "B" in the log
    const Decklist* deck = nullptr;
    std::shared_ptr<const MulliganProfile> profile;    // the deck's shipped profile (keep table, sidecars)
    int depth = 3;
    int budget_ms = 10;
    bool second_main = false;
    std::uint64_t seed = 0;                            // this side's shuffle seed (seed + i for game i)
    Blocks blocks = Blocks::Searched;                  // how this side declares blocks when it DEFENDS
    Channel channel = Channel::Full;                   // what this side's effects may do to the other
    valuearm::Arm arm;                                 // the per-job thread-local arms, set on the side's thread
    heurarm::Arm flags = heurarm::Unset();
    int starting_life = -1;
};

struct DuelConfig
{
    SideConfig a, b;
    int game_index = 0;        // global game index (log, setup)
    int max_turns = 15;        // rounds; unresolved after this many = not won
    long long abandon_units = 0;   // per-side work ceiling (0 = none)
    bool log = false;          // print [duel-msg] / [duel-block] / [duel-turn] lines
    const char* job = "";
};

struct DuelResult
{
    int winner = 0;            // 0 none (unresolved or a draw), 1 A, 2 B
    int round = 0;             // the round the game ended in (max_turns when unresolved)
    bool draw = false;         // both sides lost at once
    int a_life = 0, b_life = 0;
    bool a_on_play = false;
    bool parity_forced = false;   // the seeds had the same parity, so B's play/draw was forced
    std::uint64_t a_digest = 0, b_digest = 0;
    int msgs = 0;              // channel messages applied
    int blocks_searched = 0;   // searched declarations made
    long long units = 0;       // both sides' search work units
    bool abandoned = false;    // a side hit the work ceiling
};

DuelResult RunDuel(const DuelConfig& cfg);
}  // namespace duel
