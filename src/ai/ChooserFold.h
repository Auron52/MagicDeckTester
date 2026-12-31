#pragma once
// duel-speed7: THE OUTCOME CHOOSER'S IDENTITY FOLD (MTG_DUEL_OUTCOME_DUP_FOLD, DEFAULT ON; AIEngine.cpp BlindChooseOutcome).
// Pure helpers, unit-tested (test/unit/test_duel_speed7.cpp).
#include <cstddef>
#include <vector>

namespace chooserfold
{
// For each of `n` options, the index of the FIRST earlier option equal to it (`eq(i, j)`, j < i), or -1 when none: the
// option keeps its own searches. Option 0 is never folded. An option folded onto j is folded onto j's own representative
// (j is the first of its class), so a class is always represented by its lowest index -- the one the chooser's ties pick.
template <class Eq>
inline std::vector<int> FirstEqualEarlier(int n, Eq&& eq)
{
    std::vector<int> out(static_cast<std::size_t>(n > 0 ? n : 0), -1);
    for (int i = 1; i < n; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            if (out[static_cast<std::size_t>(j)] >= 0) { continue; }   // j is itself folded: compare representatives only
            if (eq(i, j)) { out[static_cast<std::size_t>(i)] = j; break; }
        }
    }
    return out;
}
// The number of distinct classes (options that keep their own searches).
inline int Distinct(const std::vector<int>& dup_of)
{
    int d = 0;
    for (int x : dup_of) { if (x < 0) { ++d; } }
    return d;
}
}  // namespace chooserfold
