// Duel RSS probe: run duels in a loop on one thread, print jemalloc stats.allocated after each.
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelRunner.h"
#include <jemalloc/jemalloc.h>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
static long long Alloc()
{
    uint64_t e = 1; size_t sz = sizeof(e); mallctl("epoch", &e, &sz, &e, sz);
    size_t a = 0; sz = sizeof(a); mallctl("stats.allocated", &a, &sz, nullptr, 0); return (long long)a;
}
int main(int argc, char** argv)
{
    const int n = argc > 1 ? atoi(argv[1]) : 10;
    const int depth = argc > 2 ? atoi(argv[2]) : 3;
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    std::printf("start allocated %.1f MB\n", Alloc() / 1048576.0);
    for (int i = 0; i < n; ++i)
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = depth; c.a.budget_ms = 20; c.a.seed = 100 + i;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = depth; c.b.budget_ms = 20; c.b.seed = 201 + i;
        c.game_index = i; c.max_turns = 15; c.job = "probe";
        const duel::DuelResult r = duel::RunDuel(c);
        std::printf("duel %d winner %d round %d allocated %.1f MB\n", i, r.winner, r.round, Alloc() / 1048576.0);
        std::fflush(stdout);
        if (i == 2 || i == n - 1) { mallctl("prof.dump", nullptr, nullptr, nullptr, 0); }
    }
}
