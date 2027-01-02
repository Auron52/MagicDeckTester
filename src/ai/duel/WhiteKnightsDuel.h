#pragma once
// White Knights: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22; stage 1 -> 2:
// docs/design/duel-stage2-wknights.md). It inherits WhiteKnightsProvider; every goldfish hook it does not override
// plays exactly as the goldfish provider. What it overrides (restrict / ORDER only; "do nothing more" is never touched):
//   * WK1 THREAT TIERS (MTG_DUEL_WK_THREAT, DEFAULT ON: an order, the Stompy ST1 / Merfolk E1 precedent): this deck's OWN
//     tiers, read by the OPPONENT's removal order (DuelBase ThreatKey / OrderByThreat, behind MTG_DUEL_THREAT_ORDER). The
//     force multipliers first (Knight Exemplar while it protects another Knight, Kinsbaile Cavalier, Hero of Bladehold,
//     Benalish Marshal, a paired Silverblade, a wide Adeline), then the bodies by combat power, then lands.
//   * WK1 ANSWER-FIRST CLASS (read by a remover only behind its default-OFF MER3 lever): the same multipliers.
//   * WK2 EARLY LAND THRESHOLDS (the duelland prune, itself default OFF under MTG_DUEL_EARLY_LAND until its A/B and the
//     USER's call): always make the drop below 3, below 4 unless a land-drop punisher, hold freely from 4 (a 1-3 curve
//     whose WWW three-drops -- Benalish Marshal -- and the two four-drops need the third and fourth source).
//   * WK3 UNEXPECTEDLY ABSENT (MTG_DUEL_WK_UA, DEFAULT ON: the USER's ruling on the same card in the same situation,
//     Critter Lifegain R2-37 / Q3 2026-12-06 "Yes, enable it."): in a REAL duel the opposing-target cast is offered
//     (TurnSolver enumerates every opposing nonland permanent, identity-folded) and X is searched over {0, 1, the owner's
//     library size} (capped at what is payable). Its targets here: Parallax Wave, Opalescence, Enchanted Evening, The
//     Rack, Ensnaring Bridge, Liliana of the Veil, a lord, a dragon. The self-target form stays the goldfish prune.
#include "DuelBase.h"

class WhiteKnightsDuel final : public DuelBase<WhiteKnightsProvider>
{
public:
    using DuelBase<WhiteKnightsProvider>::DuelBase;
    const char* DuelName() const override;
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 3, 4 }; }
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const override;
    bool ThreatAnswerFirst(const GameState& s, int perm_index) const override;
    bool OffersTuckRemovalCast(const GameState& s, const CardDefinition& def, bool self_target) const override;
    void TuckRemovalX(const GameState& s, int controller, const CardDefinition& def, int max_affordable,
                      std::vector<int>& xs) const override;
};

namespace wkduel
{
// The levers (read once per process; a unit test pins them through the overrides below).
bool ThreatOn();
bool UaOn();
// Test seams: -1 = the env value, 0 / 1 = forced.
inline int t_force_threat = -1;
inline int t_force_ua = -1;
// A REAL duel state: the other side's permanents are duel projections (numbered from GameState::kDuelProjectionBase).
// The class also plays this side's mulligan rollouts against the goldfish pool, where the goldfish rules hold.
bool RealDuel(const GameState& s);
}  // namespace wkduel
