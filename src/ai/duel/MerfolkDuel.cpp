#include "MerfolkDuel.h"
#include "../../core/SpellEffects.h"
// Merfolk duel overrides (see MerfolkDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* MerfolkDuel::DuelName() const { return "MerfolkDuel"; }

// R2-59. The goldfish prune ("the goldfish opponent does not use mana; one Island is enough for every Tide Shaper
// bonus") keeps one opposing land and none once an opposing Island exists. A real opponent taps its lands for coloured
// mana (and hosts Auras on them), and a second Island turns off a second source, so every land is a target again --
// the generic set (DecisionProvider::KickedIslandizeTargets), still the zero "no land" entry when none exists.
// SOUND IDENTITY FOLD: two lands with the same controller and name that are field-identical apart from their card
// number (LegendCopiesInterchangeable: tapped state, counters, no attachment either way, no riders) reach the same
// state up to that number when islandized; one per class is kept (the first in battlefield order).
std::vector<int> MerfolkDuel::KickedIslandizeTargets(const GameState& s, int controller) const
{
    std::vector<int> all = DecisionProvider::KickedIslandizeTargets(s, controller);
    if (all.size() <= 1) { return all; }
    std::vector<int> kept_idx;   // battlefield indices of the kept representatives
    std::vector<int> out;
    for (int num : all)
    {
        int idx = -1;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { idx = i; break; } }
        if (idx < 0) { out.push_back(num); continue; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(idx)];
        bool dup = false;
        for (int k : kept_idx)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(k)];
            if (q.controller_index != p.controller_index || q.card.m_name != p.card.m_name) { continue; }
            if (LegendCopiesInterchangeable(s, std::vector<int>{ k, idx })) { dup = true; break; }
        }
        if (dup) { continue; }
        kept_idx.push_back(idx);
        out.push_back(num);
    }
    return out;
}
