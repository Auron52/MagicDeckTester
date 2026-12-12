#pragma once
#include "GameState.h"
#include "cards/CardDatabase.h"
#include <algorithm>
#include <optional>

// These helpers only perform rules transitions. The upkeep priority host decides when
// an already queued trigger resolves; it must not rescan the battlefield at resolution.
inline void QueueTriadUpkeepTriggers(GameState& state)
{
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index || p.def_absent || p.pay_sac_eaten) { continue; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(p.card);
        if (!def || !def->params.upkeep_triad_exile_free_play) { continue; }
        state.triad_rules_observable = true;
        StackEntry trigger;
        trigger.type = StackEntry::EntryType::Triggered;
        trigger.trigger_kind = StackEntry::TriggerKind::UpkeepTriad;
        trigger.controller_index = p.controller_index;
        trigger.source = p.card;
        state.stack.push_back(std::move(trigger));
    }
}

inline const GameState::ExilePlayPermission* ExilePermissionFor(
    const GameState& state, int caster, int card_number)
{
    for (const auto& permission : state.exile_play_permissions)
    {
        if (permission.card_number != card_number || permission.caster_index != caster
            || permission.expiry_turn_seq != state.TurnSeq()) { continue; }
        // The permission names this physical exile object. A card that has left exile
        // cannot be cast again using the stale permission.
        const auto card = std::find_if(state.exile.begin(), state.exile.end(),
            [=](const Card& c) { return c.m_number == card_number; });
        if (card != state.exile.end()) { return &permission; }
    }
    return nullptr;
}

// Call only after the caller has validated timing and any land-drop quota. A successful
// move consumes the grant as well as the exile object (CR 400.7); later re-exile of this
// physical card must not revive the old permission.
inline std::optional<Card> TakePermittedExileCard(GameState& state, int caster, int number)
{
    if (ExilePermissionFor(state, caster, number) == nullptr) { return std::nullopt; }
    const auto it = std::find_if(state.exile.begin(), state.exile.end(),
        [=](const Card& card) { return card.m_number == number; });
    Card card = *it;
    state.exile.erase(it);
    std::erase_if(state.exile_play_permissions,
        [=](const auto& permission) { return permission.card_number == number; });
    return card;
}

inline void ExpireExilePlayPermissions(GameState& state)
{
    state.exile_play_permissions.clear();
    // CR 400.7 / 611.2a: losing permission does not move the cards out of exile.
}

inline void ResolveTriadUpkeepTrigger(GameState& state, const StackEntry& trigger)
{
    state.triad_rules_observable = true;
    const int controller = trigger.controller_index;
    if (controller < 0 || controller > 1) { return; }
    std::optional<Card> tops[3];
    auto take = [&](Library& library, int head)
    {
        if (library.empty()) { return; }
        // This is exile, not a draw. In particular an empty library causes no loss.
        tops[head] = library.DrawTop();
        tops[head]->m_origin_head = static_cast<Card::OriginHead>(head + 1);
    };
    take(state.players[0].library, 0);
    take(state.players[1].library, 1);
    if (state.opponent2_slot != 0xFF) { take(state.opponent2_library, 2); }

    auto mana_value = [](const Card& c)
    {
        const auto* def = CardDatabase::Instance().LookupCached(c);
        return (def ? def->card : c).m_mana_cost.ManaValue();
    };
    const auto& own = tops[controller];
    const int own_mv = own ? mana_value(*own) : 0;
    for (int head = 0; head != 3; ++head)
    {
        if (!tops[head]) { continue; }
        const Card& card = *tops[head];
        const bool permitted = head == controller || (own && mana_value(card) < own_mv);
        state.exile.push_back(card);
        if (permitted)
        {
            state.exile_play_permissions.push_back({
                card.m_number, controller, state.TurnSeq(), true});
        }
    }
}
