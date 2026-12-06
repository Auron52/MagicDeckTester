#pragma once
// Mill: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits MillProvider and
// overrides only what assumes a passive opponent (WP18, widen-only; definitions and proofs in MillDuel.cpp):
//   * R2-52  Surgical Extraction's ranking reads the REAL opponent's printed list (the profile's decklist, round-2 Q1
//            default (a)), not the goldfish pool's random list;
//   * R2-53  Surgical's {B/P} is no longer pinned to the life payment: both payments are searched (life is a resource
//            against a real attacker);
//   * duel-provider.md B.2 item 3: NeverCast (Counterspell, Drown in the Loch, Fatal Push) -> nothing; the opponent
//            casts spells and presents creatures.
#include "DuelBase.h"

class MillDuel final : public DuelBase<MillProvider>
{
public:
    using DuelBase<MillProvider>::DuelBase;
    const char* DuelName() const override;
    bool NeverCast(const CardDefinition& def) const override;
    bool LifeOnlyPhyrexianCast(const GameState& s, const CardDefinition& def) const override;

protected:
    int SurgicalPrintedCount(const GameState& state, const std::string& name, int& order) const override;
};
