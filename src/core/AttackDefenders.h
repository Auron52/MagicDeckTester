#pragma once
#include "GameState.h"
#include "OpponentDeck.h"
#include <algorithm>
#include <vector>

// CR 805.10b/e: chosen when this physical creature is declared attacking.
// The owned declaration is retained even if battlefield indices later move.
struct AttackDefenderDeclaration
{
    int attacker_number = 0;
    int defender_head = 1;
    bool operator==(const AttackDefenderDeclaration&) const = default;
};
using AttackDefenderDeclarations = std::vector<AttackDefenderDeclaration>;

// Event-time source and effect values captured after validating the declaration,
// before any attack trigger can change or remove its source.
struct DeclaredAttackTrigger
{
    Card source;
    int defender_head = 1;
    int annihilator = 0;
    int exile_top = 0;
};
using DeclaredAttackTriggers = std::vector<DeclaredAttackTrigger>;

inline bool DeclaredAttackTriggerHeadsLegal(const GameState& state, const DeclaredAttackTriggers& triggers)
{
    return std::all_of(triggers.begin(),triggers.end(),[&](const auto& trigger)
    { return (trigger.defender_head == 1
        || (trigger.defender_head == 2 && opponentdeck::HasSecondHead(state)))
        && trigger.annihilator >= 0 && trigger.exile_top >= 0; });
}

inline int DeclaredDefenderHead(const AttackDefenderDeclarations& declarations, int number)
{
    const auto found = std::find_if(declarations.begin(),declarations.end(),
        [number](const auto& declaration) { return declaration.attacker_number == number; });
    return found == declarations.end() ? 0 : found->defender_head;
}

inline bool AttackDefenderDeclarationsLegal(const GameState& state, int controller,
    const std::vector<int>& attackers, int declared_n, const AttackDefenderDeclarations& declarations)
{
    if (controller != 0) { return false; } // the passive opponent never declares attackers
    const auto count = declared_n < 0 ? attackers.size()
        : std::min(attackers.size(),static_cast<std::size_t>(declared_n));
    if (declarations.size() != count) { return false; }
    std::vector<int> seen;
    for (std::size_t k = 0; k < count; ++k)
    {
        const int index = attackers[k];
        if (index < 0 || static_cast<std::size_t>(index) >= state.battlefield.size()) { return false; }
        const auto& permanent = state.battlefield[static_cast<std::size_t>(index)];
        const int number = permanent.card.m_number;
        if (permanent.controller_index != controller || (!permanent.card.IsCreature() && !permanent.is_animated)
            || permanent.def_absent || permanent.pay_sac_eaten || number == 0
            || std::find(seen.begin(),seen.end(),number) != seen.end()) { return false; }
        seen.push_back(number);
        const int head = DeclaredDefenderHead(declarations,number);
        if (head != 1 && !(head == 2 && opponentdeck::HasSecondHead(state))) { return false; }
    }
    return true;
}
