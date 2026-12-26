#pragma once
#include "GameState.h"
#include "OpponentDeck.h"
#include <algorithm>
#include <vector>
#include <optional>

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
    bool ring_loot = false;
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
            || permanent.pay_sac_eaten || number == 0
            || std::find(seen.begin(),seen.end(),number) != seen.end()) { return false; }
        seen.push_back(number);
        const int head = DeclaredDefenderHead(declarations,number);
        if (head != 1 && !(head == 2 && opponentdeck::HasSecondHead(state))) { return false; }
    }
    return true;
}

// The same extra-combat flag occurs on both sides of main 2. A declaration
// forecast owns its exact remaining turn position, so it cannot invent another
// regular combat or main phase after a post-main extra combat.
enum class CombatContinuationPosition
{
    BeforeRegularExtra,
    Regular,
    AfterSecondMainExtra
};

// O(N) storage even when N attackers have 2^N legal defending-head products.
// Standing policy and Human per-attacker menus need only the default declaration.
inline std::optional<AttackDefenderDeclarations> DefaultAttackDefenderDeclaration(
    const GameState& state, int controller, const std::vector<int>& attackers)
{
    AttackDefenderDeclarations first;
    for (const int index : attackers)
    {
        if (index < 0 || static_cast<std::size_t>(index) >= state.battlefield.size()) { return std::nullopt; }
        first.push_back({state.battlefield[static_cast<std::size_t>(index)].card.m_number,1});
    }
    if (!AttackDefenderDeclarationsLegal(state,controller,attackers,-1,first)) { return std::nullopt; }
    return first;
}

class AttackDefenderDeclarationCursor
{
    AttackDefenderDeclarations current_;
    bool second_head_ = false;
    bool available_ = false;
public:
    AttackDefenderDeclarationCursor(const GameState& state, int controller, const std::vector<int>& attackers)
        : second_head_(opponentdeck::HasSecondHead(state))
    {
        if (auto first = DefaultAttackDefenderDeclaration(state,controller,attackers))
        { current_ = std::move(*first); available_ = true; }
    }
    bool Next(AttackDefenderDeclarations& out)
    {
        if (!available_) { return false; }
        out = current_;
        if (second_head_)
        {
            for (auto& declaration : current_)
            {
                if (declaration.defender_head == 1) { declaration.defender_head = 2; return true; }
                declaration.defender_head = 1;
            }
        }
        available_ = false;
        return true;
    }
};
