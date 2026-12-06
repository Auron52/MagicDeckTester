#include "SpiritsDuel.h"
#include "../../core/GameState.h"
// Spirits duel overrides (see SpiritsDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* SpiritsDuel::DuelName() const { return "SpiritsDuel"; }

namespace
{
// A REAL duel state: the other side's permanents are duel projections (numbered from GameState::kDuelProjectionBase).
// The same duel class plays this side's mulligan rollouts against the goldfish pool, where the goldfish soundness
// argument (SpiritsProvider's boast-only phase, DecisionProviders.cpp) still holds, so those keep the goldfish phase.
// A pure function of the state, as RestrictedSecondMainLive requires (every post-combat site of both worlds agrees).
bool OpponentIsDuelSide(const GameState& s)
{
    const int opp = 1 - s.active_player_index;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == opp && p.card.m_number >= GameState::kDuelProjectionBase) { return true; } }
    return false;
}
}   // namespace

// R2-60. SpiritsProvider's own note: "GOLDFISH- and LIST-SPECIFIC ... re-derive it for a real opponent". Its proof
// that the boast-only phase loses nothing is that combat creates nothing main 1 lacked, card by card -- including "the
// opponent's board does not change". In a duel it does (blocks kill, a Parallax Wave exiles an attacker), so a creature
// cast, an Aether Vial put or a Skyclave Apparition held until after combat is a real line. The phase therefore opens
// on every post-combat state of a real duel, and its menu is the full one; the idle pass is always the engine's first
// option, so nothing is forced. A WIDENING only: the goldfish phase's options are a subset of this one's.
bool SpiritsDuel::RestrictedSecondMainLive(const GameState& s) const
{
    return OpponentIsDuelSide(s) || SpiritsProvider::RestrictedSecondMainLive(s);
}

bool SpiritsDuel::RestrictedSecondMainAdmits(const GameState& s, const Action& a) const
{
    return OpponentIsDuelSide(s) || SpiritsProvider::RestrictedSecondMainAdmits(s, a);
}
