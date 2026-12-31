#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "cards/CardDatabase.h"
#include "core/FlagRegistry.h"
#include "core/GameEngine.h"
#include "core/HeuristicDefaults.h"
#include "core/MemBudget.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include <jemalloc/jemalloc.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
const std::filesystem::path kTree = BuildSourceDir();
const std::filesystem::path kDeck = "/workspaces/MagicDeckTester/build/scratch/codex-decks-baselines-20261229/assets/Triple Triad/Triple Triad.cod";
std::atomic<int> phase{0};

void Stage(int value, const char* name)
{
    phase.store(value, std::memory_order_release);
    std::fprintf(stderr, "[gi67] phase=%d %s\n", value, name);
    std::fflush(stderr);
}

long long MonotonicNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool ReadBool(const char* name)
{
    bool value = false;
    std::size_t size = sizeof(value);
    if (mallctl(name, &value, &size, nullptr, 0) != 0 || size != sizeof(value))
    { throw std::runtime_error(std::string("jemalloc unavailable: ") + name); }
    return value;
}

void Dump(const std::filesystem::path& output, const std::string& tag, std::ofstream& events)
{
    const std::string path = (output / (tag + ".heap")).string();
    const char* filename = path.c_str();
    const int rc = mallctl("prof.dump", nullptr, nullptr, &filename, sizeof(filename));
    events << "{\"kind\":\"heap_dump\",\"tag\":\"" << tag << "\",\"rc\":" << rc
           << ",\"phase\":" << phase.load(std::memory_order_acquire)
           << ",\"monotonic_ns\":" << MonotonicNs()
           << ",\"rss_bytes\":" << membudget::CurrentRssBytes() << "}\n" << std::flush;
    if (rc != 0) { throw std::runtime_error("jemalloc prof.dump failed: " + std::to_string(rc)); }
}
}

int main(int argc, char** argv)
{
    ApplyHeuristicDefaults();
    WarnUnknownMtgFlags();
    membudget::StartRssWatchdog("triple-gi67-diagnostic");
    try
    {
        if (argc != 3 || std::string(argv[1]) != "--run-gi67")
        { throw std::runtime_error("explicit --run-gi67 ABSENT_ABSOLUTE_PROFILE_DIR required"); }
        const std::filesystem::path output(argv[2]);
        if (!output.is_absolute() || !std::filesystem::create_directory(output))
        { throw std::runtime_error("profile directory must be absolute and absent"); }
        if (!ReadBool("config.prof") || !ReadBool("opt.prof") || !ReadBool("prof.active") || !ReadBool("opt.prof_thread_active_init"))
        { throw std::runtime_error("jemalloc profiling must be compiled, enabled and active"); }
        std::size_t sample = 0;
        std::size_t sample_size = sizeof(sample);
        if (mallctl("opt.lg_prof_sample", &sample, &sample_size, nullptr, 0) != 0 || sample != 20)
        { throw std::runtime_error("jemalloc lg_prof_sample must be 20"); }
        std::ofstream events(output / "observer.jsonl", std::ios::out);
        events.exceptions(std::ios::badbit | std::ios::failbit);
        if (kTree.empty() || !kTree.is_absolute() || !std::filesystem::exists(kTree / "src/cards/data/cards.json"))
        { throw std::runtime_error("diagnostic requires its own baked source tree"); }
        Stage(1, "load-cards");
        CardDatabase::Instance().LoadFromJson(kTree / "src/cards/data/cards.json");
        Stage(2, "load-deck");
        const Decklist deck = DeckLoader::LoadFromFile(kDeck);
        MulliganProfile profile;
        bool has_early_spell = false;
        for (const Card& card : deck.mainboard)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(card);
            if (def && !def->card.IsLand() && def->card.m_mana_cost.ManaValue() <= 2)
            { has_early_spell = true; break; }
        }
        if (!has_early_spell) { profile.curve_check = CurveCheck::None; }
        if (profile.curve_check != CurveCheck::TwoDrop)
        { throw std::runtime_error("frozen Triple deck must retain the analyzer's TwoDrop default"); }
        Stage(3, "fresh-profile-ready");
        std::jthread observer([&](std::stop_token stop)
        {
            try
            {
                const int thresholds[] = {1, 2, 4, 6};
                bool dumped[4] = {};
                while (!stop.stop_requested())
                {
                    const long long rss = membudget::CurrentRssBytes();
                    events << "{\"kind\":\"rss\",\"bytes\":" << rss << ",\"phase\":"
                           << phase.load(std::memory_order_acquire) << ",\"monotonic_ns\":"
                           << MonotonicNs() << "}\n" << std::flush;
                    for (int i = 0; i < 4; ++i)
                    {
                        if (!dumped[i] && rss >= thresholds[i] * 1073741824LL)
                        {
                            Dump(output, "rss-" + std::to_string(thresholds[i]) + "GiB", events);
                            dumped[i] = true;
                        }
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(250));
                }
            }
            catch (const std::exception& error)
            {
                std::fprintf(stderr, "[gi67] OBSERVER FAILURE %s\n", error.what());
                std::fflush(stderr);
                std::_Exit(125);
            }
            catch (...)
            {
                std::fprintf(stderr, "[gi67] OBSERVER FAILURE unknown exception\n");
                std::fflush(stderr);
                std::_Exit(125);
            }
        });
        int result = -999;
        std::exception_ptr worker_error;
        // RunForRecords constructs AI/GameEngine on a worker, not the main thread.
        std::thread worker([&]()
        {
            try
            {
                Stage(4, "worker-ai");
                AIEngine ai(profile, 5, 20);
                ai.SetSearchPostCombat(GoldFishRunner::DeckUsesSecondMain(deck));
                GameEngine engine(ai);
                Stage(5, "setup-seed23261297-gi67-no-opponent-spawns");
                GameState state = GoldFishRunner::SetupGame(deck, 23261297ULL, 67);
                Stage(6, "RunGame-T8");
                result = engine.RunGame(state, 8);
                // Copy the same kept-opener record while the AI still exists.
                const auto opener = ai.GetKeptOpeningHand();
                std::fprintf(stderr, "[gi67] result=%d kept_opening_hand_size=%zu\n", result, opener.size());
                for (const auto& name : opener)
                { std::fprintf(stderr, "[gi67] kept_opening_card=%s\n", name.c_str()); }
                std::fflush(stderr);
                Stage(7, "worker-return");
            }
            catch (...) { worker_error = std::current_exception(); }
        });
        worker.join();
        observer.request_stop();
        observer.join();
        if (worker_error) { std::rethrow_exception(worker_error); }
        Dump(output, "normal-final", events);
        Stage(8, "normal-closure");
        std::printf("{\"seed\":23261297,\"gi\":67,\"depth\":5,\"budget_ms\":20,\"max_turns\":8,\"win_turn\":%d,\"diagnostic_only\":true}\n", result);
        return result == GameEngine::kAbandoned ? 2 : 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "[gi67] ERROR %s\n", error.what());
        return 1;
    }
}
