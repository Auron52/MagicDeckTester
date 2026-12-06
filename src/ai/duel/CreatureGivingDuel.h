#pragma once
// Creature Giving: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CreatureGivingProvider and overrides only the folds and restrictions whose premise is "an opposing creature has no
// downside" (WP18, widen-only; round-2 Q4 default, USER-owned; definitions in CreatureGivingDuel.cpp):
//   * duel-provider.md B.2 item 3: DominanceOpponentBoard -> EqualRequired (gifted bodies arm a real opponent);
//   * R2-54  War-Riders' age counters -> EqualRequired (each counter is one more opposing creature per upkeep);
//   * R2-55  the Defense of the Heart free-gain put fold no longer counts Varchild's War-Riders as free;
//   * R2-56  (Q4 default) land tutors: Forbidden Orchard FIRST, then the generic list (was Orchard only).
//   * WP20 (Q4 (iii)): DuelGiftAlwaysTaken -- while we control a gift-paying enter watcher, every optional gift is taken
//     (the driver's searched gift-vs-hold at the turn boundary is pruned to "gift"). The Orchard's tap timing itself
//     (Q4 (iv)) and the searched War-Riders upkeep are engine / driver work (core/DuelHooks.h t_orchard_tap, t_gift_pin).
#include "DuelBase.h"

class CreatureGivingDuel final : public DuelBase<CreatureGivingProvider>
{
public:
    using DuelBase<CreatureGivingProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    DomDir DominanceOpponentBoard() const override { return DomDir::EqualRequired; }
    DomDir DominanceAxisDirection(DomAxis a) const override;
    bool SacTutorFreeGainPut(const CardDefinition& d) const override;
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool DuelGiftAlwaysTaken(const GameState& s, int controller) const override;
};
