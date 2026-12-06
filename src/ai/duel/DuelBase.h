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

    // NO BOARD-LETHAL SHORT-CIRCUIT IN A DUEL (duel-deck-onboarding.md X11; the R2-61 class, WP22). The opt-in cut
    // (Goblins, Bruna, Mirrorwing, Equipment / Martyr Lifegain, Stompy, Shadowborn) collapses a search frame to its
    // attack-only plan when PendingAttackDamage >= life, verified by LethalCutKillIsReal's simulated combat. Against
    // the goldfish that kill is real; against a real opponent it rests on PREDICTED blocks and responses (searched
    // blocks, a Parallax Wave answer, a flash blocker), which can differ from the defender's real ones, and the cut
    // then has deleted every plan that deploys an extra attacker, removes a blocker first, or keeps a post-combat
    // board. A cut that can be wrong against blockers must not run, so the duel takes the full cast-subset walk (the
    // same plans the cut-off goldfish search enumerates). Turning it off is sound by construction: the cut is a pure
    // skip, the walk it skips contains its plan. The GREEDY policy beyond the horizon keeps its own verified stop
    // (MTG_GREEDY_LETHAL_STOP, TurnSolver Solve host), which does not read this hook. This supersedes the per-deck
    // copy in wip/duel-wp18b's StompyDuel.h (same override), which integration may drop.
    bool UseLethalShortCircuit() const override { return false; }

protected:
    const duelprov::OpponentProfile& Opp() const { return m_opp; }

private:
    duelprov::OpponentProfile m_opp;
};
