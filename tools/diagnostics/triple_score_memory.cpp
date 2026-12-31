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
#include <charconv>
#include <cstdint>
#include <system_error>
#include <vector>
#include <limits>
#include <map>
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
struct Request
{
    uint64_t seed = 0;
    int gi = 0;
    std::filesystem::path deck, cards, output;
    bool validate_only = false;
};
Request request;

Request Parse(int argc, char** argv)
{
    if (argc != 12 || (std::string(argv[1]) != "--run-score" && std::string(argv[1]) != "--validate-only"))
    { throw std::runtime_error("use --run-score|--validate-only --seed S --game-index GI --deck ABS --cards-json ABS --output ABSENT_ABS"); }
    std::map<std::string, std::string> values;
    for (int i = 2; i < argc; i += 2)
    { if (!values.emplace(argv[i], argv[i + 1]).second) { throw std::runtime_error("duplicate option"); } }
    const std::vector<std::string> required{"--seed", "--game-index", "--deck", "--cards-json", "--output"};
    if (values.size() != required.size()) { throw std::runtime_error("unknown or missing option"); }
    for (const auto& key : required)
    { if (!values.contains(key)) { throw std::runtime_error("missing option: " + key); } }
    Request out;
    const auto integer = [&](const std::string& key, auto& target)
    {
        const auto& text = values.at(key);
        const auto got = std::from_chars(text.data(), text.data() + text.size(), target);
        if (got.ec != std::errc{} || got.ptr != text.data() + text.size() || text.empty())
        { throw std::runtime_error("invalid integer: " + key); }
    };
    integer("--seed", out.seed); integer("--game-index", out.gi);
    if (out.gi < 0) { throw std::runtime_error("negative game index"); }
    out.deck = values.at("--deck"); out.cards = values.at("--cards-json"); out.output = values.at("--output");
    for (const auto& path : {out.deck, out.cards, out.output})
    { if (!path.is_absolute() || path.lexically_normal() != path) { throw std::runtime_error("absolute normalized paths required"); } }
    if (!std::filesystem::is_regular_file(out.deck) || !std::filesystem::is_regular_file(out.cards))
    { throw std::runtime_error("deck/cards must be existing regular files"); }
    if (std::filesystem::exists(out.output) || std::filesystem::is_symlink(out.output)
        || !std::filesystem::is_directory(out.output.parent_path()))
    { throw std::runtime_error("output must be absent with an existing parent"); }
    out.validate_only = std::string(argv[1]) == "--validate-only";
    return out;
}
std::atomic<int> phase{0};

void Stage(int value, const char* name)
{
    phase.store(value, std::memory_order_release);
    std::fprintf(stderr, "[score-memory] seed=%llu gi=%d phase=%d %s\n",
                 static_cast<unsigned long long>(request.seed), request.gi, value, name);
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
    try
    {
        request = Parse(argc, argv);
        if (request.validate_only)
        {
            std::printf("{\"cli_valid\":true,\"seed\":%llu,\"gi\":%d,\"engine_executions\":0}\n",
                        static_cast<unsigned long long>(request.seed), request.gi);
            return 0;
        }
        ApplyHeuristicDefaults();
        WarnUnknownMtgFlags();
        membudget::StartRssWatchdog("triple-score-memory-diagnostic");
        const std::filesystem::path output = request.output;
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
        Stage(1, "load-cards");
        CardDatabase::Instance().LoadFromJson(request.cards);
        Stage(2, "load-deck");
        const Decklist deck = DeckLoader::LoadFromFile(request.deck);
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
                std::fprintf(stderr, "[score-memory] OBSERVER FAILURE %s\n", error.what());
                std::fflush(stderr);
                std::_Exit(125);
            }
            catch (...)
            {
                std::fprintf(stderr, "[score-memory] OBSERVER FAILURE unknown exception\n");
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
                Stage(5, "setup-explicit-seed-gi-no-opponent-spawns");
                GameState state = GoldFishRunner::SetupGame(deck, request.seed, request.gi);
                Stage(6, "RunGame-T8");
                result = engine.RunGame(state, 8);
                // Copy the same kept-opener record while the AI still exists.
                const auto opener = ai.GetKeptOpeningHand();
                std::fprintf(stderr, "[score-memory] COMPLETE seed=%llu gi=%d result=%d kept_opening_hand_size=%zu\n",
                             static_cast<unsigned long long>(request.seed), request.gi, result, opener.size());
                for (const auto& name : opener)
                { std::fprintf(stderr, "[score-memory] kept_opening_card=%s\n", name.c_str()); }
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
        std::printf("{\"seed\":%llu,\"gi\":%d,\"depth\":5,\"budget_ms\":20,\"max_turns\":8,\"win_turn\":%d,\"diagnostic_only\":true}\n",
                    static_cast<unsigned long long>(request.seed), request.gi, result);
        return result == GameEngine::kAbandoned ? 2 : 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "[score-memory] ERROR %s\n", error.what());
        return 1;
    }
}
