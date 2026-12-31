#pragma once

#include <array>
#include <cstddef>
#include <string>

// The 1-based position of `name` in a USER-reviewed cast order, 0 when the order does not list it.
template <std::size_t N>
int ReviewedCardPosition(const std::string& name, const std::array<const char*, N>& order)
{
    for (std::size_t i = 0; i < N; ++i)
    { if (name == order[i]) { return static_cast<int>(i) + 1; } }
    return 0;
}
