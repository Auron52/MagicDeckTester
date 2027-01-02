#pragma once
// Delver Counterspell: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It
// inherits DelverCounterspellProvider; this deck's duel overrides land here and in DelverCounterspellDuel.cpp (drafts in
// docs/design/analysis-Delver Counterspell.md DC-0..DC-6, USER-owned and NOT adopted; the stage-2 provider design is
// docs/design/duel-stage2-delver.md section 4).
//
// What it overrides today (each an ORDER or a restriction behind its own lever; nothing is picked, the idle pass and
// every option stay searched):
//   * LandEntryPinCandidates -- DC-3 (MTG_DELVER_SANCTUARY_ORDER, DEFAULT OFF: the USER-owned draft): with an UNFLIPPED
//     Delver of Secrets of ours on the battlefield, Mystic Sanctuary's top-set candidates are ORDERED by the DC-2
//     counter order (Counterspell, Cryptic Command, Memory Lapse, Dismiss, Spell Pierce, then Fact or Fiction, Sublime
//     Epiphany, then the rest in graveyard order), "decline" kept last. Every candidate stays fanned; the front is only
//     the unpinned default (the playout beyond the horizon) and the tie order.
#include "DuelBase.h"

class DelverCounterspellDuel final : public DuelBase<DelverCounterspellProvider>
{
public:
    using DuelBase<DelverCounterspellProvider>::DuelBase;
    const char* DuelName() const override;
    std::vector<int> LandEntryPinCandidates(const GameState& s, int controller, const CardDefinition& def) const override;
};

namespace delverduel
{
// DC-3's rank of an instant / sorcery name (lower first); exposed for the unit test.
int SanctuaryTopRank(const std::string& name);
// Does `controller` control an untransformed Delver of Secrets (an upkeep reveal-transform front face)?
bool ControlsUnflippedDelver(const GameState& s, int controller);
}  // namespace delverduel
