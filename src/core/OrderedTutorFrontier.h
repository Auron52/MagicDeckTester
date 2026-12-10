#pragma once
#include "OrderedTutorChoices.h"
#include <utility>
#include <vector>

namespace orderedtutor
{
enum class ProbeStatus { Complete, NeedChoice, BudgetStopped, Invalid };
struct ProbeResult
{
    ProbeStatus status = ProbeStatus::Invalid;
    Offer offer;
};

// The caller reports every truncation/ceiling exit through stopped. In particular, an
// incomplete apply that never reached its next resolution is not a complete zero-event tape.
inline ProbeResult ResultOfProbe(const Cursor& cursor, const Offer& offer, bool stopped)
{
    if (stopped) { return {ProbeStatus::BudgetStopped, {}}; }
    if (cursor.first_unbound != &offer || cursor.stale || cursor.next != cursor.pins.size())
    { return {ProbeStatus::Invalid, {}}; }
    if (offer.pending) { return {ProbeStatus::NeedChoice, offer}; }
    return {ProbeStatus::Complete, {}};
}

enum class FrontierWork { Replay, Choice };
enum class FrontierStatus { Yielded, BudgetStopped, Exhausted, Invalid };

// One card-specific prefix walker. Probe replays ONLY this prefix from the same original
// state and returns its first live unanswered ordered-tutor menu. Charge admits/prices a
// replay or child before work begins. No result with an unresolved choice can be yielded.
class Frontier
{
    struct Frame
    {
        std::vector<Pin> prefix;
        bool probed = false;
        Offer offer;
        std::size_t next_choice = 0;
        explicit Frame(std::vector<Pin> values) : prefix(std::move(values)) {}
    };
    std::vector<Frame> frames;
    bool invalid = false;
public:
    explicit Frontier(std::vector<Pin> prefix = {})
    { frames.emplace_back(std::move(prefix)); }

    template<class Probe, class Charge>
    FrontierStatus Next(std::vector<Pin>& out, Probe&& probe, Charge&& charge)
    {
        out.clear();
        if (invalid) { return FrontierStatus::Invalid; }
        while (!frames.empty())
        {
            Frame& frame = frames.back();
            if (!frame.probed)
            {
                if (!charge(FrontierWork::Replay)) { return FrontierStatus::BudgetStopped; }
                ProbeResult result = probe(frame.prefix);
                if (result.status == ProbeStatus::BudgetStopped)
                { return FrontierStatus::BudgetStopped; } // prefix stays pending; work is not refunded
                if (result.status == ProbeStatus::Invalid)
                { invalid = true; return FrontierStatus::Invalid; }
                if (result.status == ProbeStatus::Complete)
                {
                    if (result.offer.pending) { invalid = true; return FrontierStatus::Invalid; }
                    out = std::move(frame.prefix);
                    frames.pop_back();
                    return FrontierStatus::Yielded;
                }
                if (!result.offer.pending || result.offer.packages.empty())
                { invalid = true; return FrontierStatus::Invalid; }
                frame.offer = std::move(result.offer);
                frame.probed = true;
            }
            if (frame.next_choice == frame.offer.packages.size())
            { frames.pop_back(); continue; }
            if (!charge(FrontierWork::Choice)) { return FrontierStatus::BudgetStopped; }
            std::vector<Pin> child = frame.prefix;
            child.push_back({frame.offer.source, frame.offer.packages[frame.next_choice]});
            ++frame.next_choice;
            frames.emplace_back(std::move(child));
        }
        return FrontierStatus::Exhausted;
    }
};
}   // namespace orderedtutor
