#include "DelverCounterspellDuel.h"
// Delver Counterspell duel overrides (see DelverCounterspellDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.
#include "../../core/EnvFlags.h"
#include "../../core/SpellEffects.h"   // RecurToTopNames, LandEntryController

#include <algorithm>
#include <utility>

const char* DelverCounterspellDuel::DuelName() const { return "DelverCounterspellDuel"; }

namespace delverduel
{
int SanctuaryTopRank(const std::string& name)
{
    // DC-2's counter order (docs/design/analysis-Delver Counterspell.md), then the draw and the finisher.
    static const char* const kOrder[] = { "Counterspell", "Cryptic Command", "Memory Lapse", "Dismiss", "Spell Pierce",
                                          "Fact or Fiction", "Sublime Epiphany" };
    for (int i = 0; i < static_cast<int>(sizeof(kOrder) / sizeof(kOrder[0])); ++i)
    { if (name == kOrder[i]) { return i; } }
    return static_cast<int>(sizeof(kOrder) / sizeof(kOrder[0]));
}

bool ControlsUnflippedDelver(const GameState& s, int controller)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && !d->params.upkeep_reveal_transform_types.empty()) { return true; }
    }
    return false;
}
}  // namespace delverduel

// DC-3 (MTG_DELVER_SANCTUARY_ORDER, DEFAULT OFF until the USER approves the draft). The base list is
// RecurToTopPinsFor's: k >= 1 = the k-th name of RecurToTopNames, then 0 = decline. An ORDER only: the same values,
// decline still last, every one still fanned by the land drop. Inert without an unflipped Delver of ours, with fewer
// than two names, for any other land, and in human play (the viewer asks; the provider is never consulted there).
std::vector<int> DelverCounterspellDuel::LandEntryPinCandidates(const GameState& s, int controller,
                                                                const CardDefinition& def) const
{
    std::vector<int> v = DuelBase<DelverCounterspellProvider>::LandEntryPinCandidates(s, controller, def);
    static const bool s_on = EnvOn("MTG_DELVER_SANCTUARY_ORDER");
    if (!s_on || v.size() < 3 || def.params.etb_untapped_recur_to_top_types.empty()) { return v; }
    const int ctrl = LandEntryController(s, controller);
    if (!delverduel::ControlsUnflippedDelver(s, ctrl)) { return v; }
    const std::vector<std::string> names = RecurToTopNames(s, ctrl, def);
    std::vector<std::pair<int, int>> keyed;   // (rank, pin) for every k >= 1
    for (int pin : v)
    {
        if (pin < 1 || pin > static_cast<int>(names.size())) { continue; }
        keyed.emplace_back(delverduel::SanctuaryTopRank(names[static_cast<std::size_t>(pin - 1)]), pin);
    }
    if (keyed.size() + 1 != v.size()) { return v; }   // not the expected shape (names then decline): leave it alone
    std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<int> out;
    out.reserve(v.size());
    for (const auto& kp : keyed) { out.push_back(kp.second); }
    out.push_back(0);   // decline last, as the base has it
    return out;
}
