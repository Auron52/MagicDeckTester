#pragma once
// THE SHARED DUEL BASE (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). USER ruling 1 (2026-12-06):
// "We will have to work on removing and editing prunes for the purposes of 1v1 play, likely in a separate provider, but
// with some code in common."
//
// Shape (B.1 option 5): `template <class Base> class DuelBase : public Base` holds the deck-INDEPENDENT duel hooks, and
// every deck gets an explicit `class <Deck>Duel final : public DuelBase<<Deck>Provider>` (ai/duel/<Deck>Duel.h) for its
// own duel overrides. Inheritance keeps every goldfish hook the duel class does not override exactly as the deck's
// goldfish provider has it -- no copies, no forwarding gap, and the provider dynamic_casts keep working.
//
// WP11 is the SCAFFOLD: DuelBase overrides only identity / selection hooks and the moved-in switches (which answer from
// the same thread-locals the engine reads today), and every <Deck>Duel is empty. A duel therefore plays byte-for-byte
// as before; the later packages fill the classes. Each instance is constructed with its side's OpponentProfile at duel
// setup and is immutable, process-lifetime and shared between threads (duelprov::SelectDuelProvider interns them).
#include "../DecisionProviders.h"
#include "../../core/DuelHooks.h"
#include "DuelProviders.h"
#include "OpponentProfile.h"
#include <string>

template <class Base>
class DuelBase : public Base
{
public:
    explicit DuelBase(const duelprov::OpponentProfile& opp) : m_opp(opp) {}

    bool IsDuelProvider() const override { return true; }
    const duelprov::OpponentProfile* DuelOpponent() const override { return &m_opp; }
    std::string DuelMulliganKey() const override
    {
        const char* n = this->DuelName();
        return std::string("duel:") + (n != nullptr ? n : "?");
    }

    // The moved-in switches (DecisionProvider.h): the duel side's per-side config, today carried by the thread-locals
    // DuelRunner sets after the mulligan (so the mulligan keeps the goldfish answers, as now).
    bool DuelVexingDefender(const GameState&) const override { return duelhook::t_vexing_defender; }
    int DuelFetchMode(const GameState&) const override { return duelhook::t_land_life ? duelhook::t_fetch_mode : -1; }
    // WP21: the USER's fetch ruling (DuelProviders.h RuledFetchPrune), both sides, every deck.
    void DuelFetchTargets(const GameState& s, int controller, std::vector<std::string>& cands, bool off_turn) const override
    { duelprov::RuledFetchPrune(s, controller, cands, off_turn, m_opp.pressures_life); }

protected:
    const duelprov::OpponentProfile& Opp() const { return m_opp; }

private:
    duelprov::OpponentProfile m_opp;
};
