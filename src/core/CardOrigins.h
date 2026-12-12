#pragma once
#include "GameState.h"

inline int CardOwnerHead(const Card& card, int legacy_owner)
{
    return card.m_origin_head == Card::OriginHead::Legacy
        ? legacy_owner : static_cast<int>(card.m_origin_head) - 1;
}
inline int CardOwnerPlayer(const Card& card, int legacy_owner)
{ return CardOwnerHead(card, legacy_owner) == 0 ? 0 : 1; }
inline std::vector<Card>& CardOwnersGraveyard(GameState& state, const Card& card, int legacy_owner)
{
    const int head = CardOwnerHead(card, legacy_owner);
    return head == 2 ? state.opponent2_graveyard : state.players[head].graveyard;
}
inline std::vector<Card>& CardOwnersHand(GameState& state, const Card& card, int legacy_owner)
{
    const int head = CardOwnerHead(card, legacy_owner);
    return head == 2 ? state.opponent2_hand : state.players[head].hand;
}
inline Library& CardOwnersLibrary(GameState& state, const Card& card, int legacy_owner)
{
    const int head = CardOwnerHead(card, legacy_owner);
    return head == 2 ? state.opponent2_library : state.players[head].library;
}

// Nonzero only for a physical card that crossed the Triad boundary. The physical
// ID is intentional: equal-name cards with different origin/grant are not fungible.
template<class Emit>
inline void FoldCardOrigin(const Card& card, Emit emit)
{
    if (card.m_origin_head == Card::OriginHead::Legacy) { return; }
    emit(0x4F524947494Eull);
    emit(static_cast<std::uint64_t>(card.m_origin_head));
    emit(static_cast<std::uint64_t>(card.m_number));
}

// Exact additional state shared by dominance, plan/rollout caches and provider
// identity. Legacy states emit nothing. The ordered zone positions deliberately
// over-distinguish origin-bearing objects rather than merging distinct owners.
template<class Emit>
inline void FoldTriadRulesState(const GameState& state, Emit emit)
{
    if (state.casting_library_mask != 0)
    {
        emit(0x43415354434F5354ull); emit(state.casting_library_mask);
        for (int player = 0; player != 2; ++player)
        {
            if ((state.casting_library_mask & (1u << player)) == 0) { continue; }
            emit(state.players[player].library.CastingNewTopHidden());
        }
        for (const auto& entry : state.stack)
        {
            if (!entry.casting_announcement) { continue; }
            emit(entry.source.m_number); emit(entry.source.m_name_hash);
            emit(entry.controller_index);
        }
    }
    for (std::size_t i = 0; i != state.stack.size(); ++i)
    {
        const auto& entry = state.stack[i];
        if (entry.type != StackEntry::EntryType::Activated) { continue; }
        emit(0x55504B4545504143ull); emit(i);
        emit(static_cast<std::uint64_t>(entry.activation_kind));
        emit(entry.source.m_number); emit(entry.source.m_name_hash);
        emit(static_cast<std::uint64_t>(entry.source.m_origin_head));
        emit(entry.controller_index); emit(entry.activation_target_number);
        emit(entry.activation_search_pin); emit(entry.activation_entry_pin);
        emit(entry.activation_shock_choice);
    }
    if (!state.triad_rules_observable) { return; }
    emit(0x545249414452554Cull);
    emit(state.pending_gy_shuffles[2]);
    bool observes_opponent_top = true;
    auto card = [&](const Card& c, std::uint64_t zone, std::uint64_t position)
    {
        if (c.m_origin_head == Card::OriginHead::Legacy) { return; }
        observes_opponent_top = true;
        emit(0x54524941444F5249ull); emit(zone); emit(position);
        FoldCardOrigin(c, emit);
    };
    auto zone = [&](const auto& cards, std::uint64_t id)
    {
        std::uint64_t i = 0;
        for (const Card& c : cards) { card(c, id, i++); }
    };
    for (std::uint64_t player = 0; player != 2; ++player)
    {
        const auto& p = state.players[player];
        const auto base = player * 16;
        zone(p.hand, base + 1); zone(p.library, base + 2);
        zone(p.graveyard, base + 3); zone(p.sideboard, base + 4);
        for (std::size_t i = 0; i != p.staged_cards.size(); ++i)
        { card(p.staged_cards[i].card, base + 5, i); }
        for (std::size_t i = 0; i != p.suspended_cards.size(); ++i)
        { card(p.suspended_cards[i].card, base + 6, i); }
    }
    zone(state.exile, 40); zone(state.opponent2_hand, 41);
    zone(state.opponent2_library, 42); zone(state.opponent2_graveyard, 43);
    for (std::size_t i = 0; i != state.battlefield.size(); ++i)
    {
        const auto& p = state.battlefield[i];
        card(p.card, 44, i);
    }
    for (std::size_t i = 0; i != state.phased_out_permanents.size(); ++i)
    { card(state.phased_out_permanents[i].card, 45, i); }
    for (std::size_t i = 0; i != state.stack.size(); ++i)
    {
        const auto& entry = state.stack[i];
        card(entry.source, 46, i);
        if (entry.trigger_kind == StackEntry::TriggerKind::UpkeepTriad)
        {
            observes_opponent_top = true;
            emit(0x545249414453544Bull); emit(i);
            emit(entry.source.m_number); emit(entry.controller_index);
        }
    }
    if (!state.opponent2_graveyard.empty())
    {
        emit(0x5452494144475932ull); emit(state.opponent2_graveyard.size());
        for (const auto& c : state.opponent2_graveyard)
        { emit(c.m_number); emit(c.m_name_hash); }
    }
    if (!state.exile_play_permissions.empty())
    {
        emit(0x5452494144504552ull); emit(state.exile_play_permissions.size());
        for (const auto& permission : state.exile_play_permissions)
        {
            emit(permission.card_number); emit(permission.caster_index);
            emit(permission.expiry_turn_seq); emit(permission.mana_cost_waived);
        }
    }
    if (observes_opponent_top && state.opponent2_slot != 0xFF)
    {
        emit(0x54524941444C4942ull); emit(state.opponent2_library.size());
        for (const auto& c : state.opponent2_library)
        { emit(c.m_number); emit(c.m_name_hash); }
    }
}
