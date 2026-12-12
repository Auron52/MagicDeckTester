#pragma once
#include "ManaPool.h"
#include <memory>
#include <string>
#include <vector>
#include <utility>

// A real activation chooses its color BEFORE payment/reveal. One list belongs
// to one cast; a later untap/cast may legally name the same physical source again.
struct LiteralManaTap
{
    int source_number = 0;
    Color color = Color::Colorless;
    bool operator==(const LiteralManaTap&) const = default;
};
struct LiteralManaTapSource
{
    int source_number = 0;
    std::vector<Color> colors;
};
struct LiteralManaTapPins
{
    std::shared_ptr<const std::vector<LiteralManaTap>> value;
    LiteralManaTapPins() = default;
    explicit LiteralManaTapPins(std::vector<LiteralManaTap> taps)
        : value(std::make_shared<const std::vector<LiteralManaTap>>(std::move(taps))) {}
    explicit operator bool() const { return static_cast<bool>(value); }
    const std::vector<LiteralManaTap>& operator*() const { return *value; }
    const std::vector<LiteralManaTap>* operator->() const { return value.get(); }
    bool operator==(const LiteralManaTapPins& other) const
    {
        if (value == other.value) { return true; }
        return value && other.value && *value == *other.value;
    }
    std::string Key() const
    {
        if (!value) { return {}; }
        std::string key = "#LT[";
        for (const LiteralManaTap& tap : *value)
        { key += std::to_string(tap.source_number) + ":" + std::to_string(static_cast<int>(tap.color)) + ";"; }
        return key + "]";
    }
};
