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

// Entire owned ability payload, shared by stack and not-yet-placed attack triggers.
template<class Emit>
inline void FoldOwnedStackEntry(const StackEntry& entry, Emit emit)
{
    emit(static_cast<std::uint64_t>(entry.type));
    auto optional = [&](const std::optional<int>& value)
    { emit(value.has_value()); if (value) { emit(*value); } };
    auto text = [&](const std::string& value)
    { emit(value.size()); for (const unsigned char ch : value) { emit(ch); } };
    const Card& card = entry.source;
    text(card.m_name.str()); emit(card.m_number);
    emit(static_cast<std::uint64_t>(card.m_origin_head));
    emit(card.m_type_mask); emit(card.m_supertype_mask); emit(card.m_color_mask);
    emit(card.m_keyword_mask); optional(card.m_power); optional(card.m_toughness);
    auto mana_cost = [&](const ManaCost& cost)
    {
    emit(cost.generic); emit(cost.white); emit(cost.blue); emit(cost.black);
    emit(cost.red); emit(cost.green); emit(cost.colorless); emit(cost.has_x); emit(cost.x_pips);
    emit(cost.hybrid_count); for (const auto x : cost.hybrid_pair) { emit(x); }
    emit(cost.phyrexian_count); for (const auto x : cost.phyrexian_color) { emit(x); }
    emit(cost.twobrid_count); for (const auto x : cost.twobrid_color) { emit(x); }
    emit(cost.snow_pips);
    };
    mana_cost(card.m_mana_cost);
    emit(card.m_subtypes.size()); for (const auto& subtype : card.m_subtypes) { text(subtype); }
    emit(card.m_is_staged); emit(card.m_impulse_no_land); emit(card.m_staged_expiry);
    emit(card.m_ts_mask); emit(card.m_ts_saved_power); emit(card.m_ts_saved_tough);
    emit(entry.casting_announcement);
    emit(static_cast<std::uint64_t>(entry.activation_kind));
    emit(entry.activation_target_number); emit(entry.activation_search_pin);
    emit(entry.activation_entry_pin); emit(entry.activation_shock_choice);
    emit(entry.controller_index); emit(entry.cast_with_flashback);
    emit(entry.targets.size());
    for (const auto& target : entry.targets)
    {
        emit(static_cast<std::uint64_t>(target.type)); emit(target.player_index);
        emit(target.permanent_index); emit(target.stack_index);
    }
    optional(entry.chosen_x); optional(entry.devour_count); optional(entry.soulfire_own_targets);
    optional(entry.crackle_targets); optional(entry.ponder_keep); optional(entry.splice_count);
    text(entry.tutor_target); emit(entry.tutor_resolution_selected); text(entry.chosen_float_color);
    emit(entry.cast_from_hand); emit(entry.enchant_target); emit(entry.awaken);
    emit(entry.attach_equip_id); emit(entry.bestow); emit(entry.library_casts);
    const ManaPool& pool = entry.land_put_credit;
    emit(pool.white); emit(pool.blue); emit(pool.black); emit(pool.red); emit(pool.green);
    emit(pool.colorless); emit(pool.wild); emit(pool.wild_c); emit(pool.wild_phantom);
    emit(pool.wild_conv); emit(pool.snow_units);
    emit(entry.evoke); emit(entry.face_up_on_resolve); emit(entry.trick_redirect);
    if (entry.fiery_copy_target != 0) { emit(entry.fiery_copy_target); }   // set only on a Fiery Gambit
    emit(entry.dies_tuck); emit(entry.legend_keep); emit(entry.scry_pin); emit(entry.browbeat_flip);
    emit(entry.modal_opp_draw_picks); emit(entry.player_target); emit(entry.haste_from_mana);
    emit(static_cast<std::uint64_t>(entry.trigger_kind)); emit(entry.is_copy);
    // Default-empty new transport leaves every legacy stack fold unchanged.
    if (entry.ritual_line_rest)
    { emit(0x52495455414C4C55ull); mana_cost(*entry.ritual_line_rest); }
    if (entry.player_target_announced) { emit(0x504C415954415247ull); }
}

// Exact additional state shared by dominance, plan/rollout caches and provider
// identity. Empty legacy stacks/zones emit nothing. The ordered zone positions deliberately
// over-distinguish origin-bearing objects rather than merging distinct owners.
template<class Emit>
inline void FoldTriadRulesState(const GameState& state, Emit emit)
{
    for (std::size_t index = 0; index != state.battlefield.size(); ++index)
    {
        const auto& permanent = state.battlefield[index];
        if (!permanent.declared_attack_member) { continue; }
        emit(0x4445434C4D454D42ull); emit(index); emit(permanent.card.m_number);
    }
    if (!state.declared_attack_priority_numbers.empty())
    {
        emit(0x41545441434B574Eull); emit(state.declared_attack_priority_numbers.size());
        for (const int number : state.declared_attack_priority_numbers) { emit(number); }
    }
    if (!state.waiting_declared_attack_triggers.empty())
    {
        emit(0x41545441434B504Eull); emit(state.waiting_declared_attack_triggers.size());
        for (const auto& entry : state.waiting_declared_attack_triggers) { FoldOwnedStackEntry(entry, emit); }
    }
    if (state.scripted_upkeep_responses)
    {
        emit(0x55504B5343524950ull);
        emit(UpkeepResponseScriptKeyOf(*state.scripted_upkeep_responses));
        emit(state.upkeep_response_cursor);
    }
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
    // A miracle offer changes the legal priority menu even with an empty stack.
    // Fold both the offer and the first draw it belongs to before the Triad gate.
    if (state.deck_has_miracle)
    {
        emit(0x5052494F4D495241ull);
        for (const auto& player : state.players)
        {
            emit(player.pending_miracle_card_number);
            emit(player.first_draw_card_number_this_turn);
        }
    }
    // Pending spells/abilities are live priority state. Same source and stack
    // size do not identify different tutor picks, targets or cast riders.
    for (std::size_t i = 0; i != state.stack.size(); ++i)
    {
        const auto& entry = state.stack[i];
        emit(0x5052494F53544143ull); emit(i);
        FoldOwnedStackEntry(entry, emit);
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
