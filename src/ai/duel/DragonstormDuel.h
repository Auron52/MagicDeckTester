#pragma once
// Dragonstorm: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// DragonstormProvider; every goldfish hook it does not override plays exactly as the goldfish provider (the ritual order,
// the Lathliss-first put order, the payoff prunes), bar the deck-independent DuelBase hooks.
// Stage 1 -> 2 (docs/design/duel-stage2-dragonstorm.md, 2027-01-02): the declarations an OPPONENT reads about this deck.
// Neither restricts or orders any of OUR options; both are read by the other side's provider (its profile of us, its
// removal order). MTG_DUEL_DSTORM_DECLARE (DEFAULT ON, =0 restores the empty stub's answers).
#include "DuelBase.h"

class DragonstormDuel final : public DuelBase<DragonstormProvider>
{
public:
    using DuelBase<DragonstormProvider>::DuelBase;
    const char* DuelName() const override;
    // DS-P1: the combo pieces an opponent's profile reads (OpponentProfile::lock_piece_names / relies_on_art_ench; the
    // DragonsDuel / BreachingDragonstormDuel precedent): Dragonstorm, Lotus Bloom, Ruby Medallion. Read once at duel
    // setup, never in play.
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    // DS-P2: this deck's OWN threat tiers (docs/design/duel-threat-tiers-draft.md), read by the opponent's removal ORDER
    // (DuelBase OrderByThreat / ThreatKey, behind MTG_DUEL_THREAT_ORDER). An order only: every target stays searched.
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const override;
    // DS-P3: the early land-drop prune's thresholds (DuelBase.h duelland; the prune itself is MTG_DUEL_EARLY_LAND, DEFAULT
    // OFF, and these numbers are a USER question until adopted): always make the drop below 4, below 6 unless a land-drop
    // punisher, hold freely from 6. Every land of this list is mana on the combo turn (storage lands bank one a turn,
    // Sandstone Needle makes two), and the deck goes off on turn 3-5 with 4-8 cards in hand (39 USER references).
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 4, 6 }; }
};

namespace dstormduel
{
// MTG_DUEL_DSTORM_DECLARE (DEFAULT ON): DS-P1 and DS-P2 above. =0 = the stub's answers (no pieces, untagged).
bool DeclareOn();
// The printed names DS-P1 declares (exposed for the unit test).
bool IsComboPieceName(const std::string& n);
}  // namespace dstormduel
