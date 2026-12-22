#pragma once
// Included at the tail of SpellEffects.h, after its draw, discard, scry and SBA helpers.
// CR 701.54: progress belongs to the player; bearer and delayed sacrifice belong
// to a battlefield object and are not copiable values.
inline std::vector<int> RingBearerCandidates(const GameState& state, int controller)
{
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index == controller && (p.card.IsCreature() || p.is_animated)) { out.push_back(i); }
    }
    return out;
}
inline void ResolveRingTemptation(GameState& state, const PendingRingTemptation& receipt)
{
        const int controller = receipt.controller;
        state.players[controller].ring_level = static_cast<std::uint8_t>(
            std::min(4, static_cast<int>(state.players[controller].ring_level) + 1));
        const auto legal = RingBearerCandidates(state, controller);
        int pick = legal.empty() ? -1 : legal.front();
        const std::string pin = receipt.bearer_pin.str();
        if (pin == "@R?" && g_ring_bearer_probe_offer && g_ring_bearer_probe_offer->empty()
            && (g_ring_bearer_probe_number == 0 || receipt.source.m_number == g_ring_bearer_probe_number))
        {
            for (int index : legal)
            { g_ring_bearer_probe_offer->push_back("@R" + std::to_string(state.battlefield[index].card.m_number)); }
            if (legal.empty()) { g_ring_bearer_probe_offer->push_back("@R0"); }
        }
        if (pin.size() > 2 && pin != "@R?")
        {
            const int number = std::atoi(pin.c_str() + 2);
            for (int index : legal) { if (state.battlefield[index].card.m_number == number) { pick = index; break; } }
        }
        if (!legal.empty() && g_play_sacrifice_chooser)
        {
            const int answer = (*g_play_sacrifice_chooser)(state, controller,
                "Ring bearer: " + receipt.source.m_name.str(), legal,
                static_cast<int>(std::find(legal.begin(), legal.end(), pick) - legal.begin()));
            if (answer >= 0 && answer < static_cast<int>(legal.size())) { pick = legal[answer]; }
        }
        const int chosen_number = pick < 0 ? 0 : state.battlefield[pick].card.m_number;
        if (pick >= 0)
        {
            for (Permanent& p : state.battlefield)
            { if (p.ring_bearer_controller == controller) { p.ring_bearer = false; p.ring_bearer_controller = -1; } }
            state.battlefield[pick].ring_bearer = true;
            state.battlefield[pick].ring_bearer_controller = controller;
        }
        // Snapshot triggered watchers before an SBA can remove their source.
        std::vector<std::pair<Card,int>> watchers;
        if (chosen_number != 0)
        {
            for (const Permanent& p : state.battlefield)
            {
                const auto* def = CardDatabase::Instance().LookupCached(p.card);
                if (p.controller_index == controller && p.card.m_number != chosen_number && def
                    && def->params.ring_tempt_other_bearer_scry > 0)
                { watchers.emplace_back(p.card, def->params.ring_tempt_other_bearer_scry); }
            }
        }
        // A legend designation can cause an SBA. Never retain an outer ETB slot.
        EnforceLegendRule(state, controller);
        for (const auto& watcher : watchers)
        {
                std::optional<ScriptedTopChoice> pin;
                if (receipt.scry_pin >= 0) { pin.emplace(receipt.scry_pin); }
                if (state.stack_rules_observable)
                {
                    StackEntry trigger;
                    trigger.type = StackEntry::EntryType::Triggered;
                    trigger.trigger_kind = StackEntry::TriggerKind::RingScry;
                    trigger.source = watcher.first; trigger.controller_index = controller;
                    trigger.chosen_x = watcher.second; trigger.scry_pin = static_cast<std::int8_t>(receipt.scry_pin);
                    state.stack.push_back(std::move(trigger));
                }
                else { ScryTopForPlayer(state, watcher.second, watcher.first.m_name.str(),controller); }
        }

}
inline void DrainPendingRingTemptations(GameState& state)
{
    while (!state.pending_ring_temptations.empty())
    {
        const auto receipt = state.pending_ring_temptations.front();
        state.pending_ring_temptations.erase(state.pending_ring_temptations.begin());
        if (state.stack_rules_observable)
        {
            StackEntry trigger;
            trigger.type = StackEntry::EntryType::Triggered;
            trigger.trigger_kind = StackEntry::TriggerKind::RingTemptation;
            trigger.source = receipt.source; trigger.controller_index = receipt.controller;
            trigger.tutor_target = receipt.bearer_pin;
            trigger.scry_pin = static_cast<std::int8_t>(receipt.scry_pin);
            state.stack.push_back(std::move(trigger));
        }
        else { ResolveRingTemptation(state,receipt); }
    }
}
inline bool RingCanBeBlockedBy(const GameState& state, const Permanent& attacker, const Permanent& blocker)
{
    return !IsRingBearer(attacker) || state.players[attacker.controller_index].ring_level < 1
        || CombatPowerOf(blocker, state) <= CombatPowerOf(attacker, state);
}
// Explicit declaration hook: the goldfish declares no blockers, while rules
// tests and a future block host share this same object-local delayed effect.
inline void RingBecameBlocked(GameState& state, int bearer_number, const std::vector<int>& blockers)
{
    const int bearer = BattlefieldIndexOfNumber(state, bearer_number);
    if (bearer < 0 || !IsRingBearer(state.battlefield[bearer])
        || state.players[state.battlefield[bearer].controller_index].ring_level < 3) { return; }
    for (int number : blockers)
    {
        const int index = BattlefieldIndexOfNumber(state, number);
        if (index >= 0) { state.battlefield[index].ring_blocker_sacrifice_pending = true; }
    }
}
inline void ResolveRingEndCombatSacrifices(GameState& state)
{
    std::vector<int> numbers;
    for (const Permanent& p : state.battlefield)
    { if (p.ring_blocker_sacrifice_pending) { numbers.push_back(p.card.m_number); } }
    for (int number : numbers)
    {
        const int index = BattlefieldIndexOfNumber(state, number);
        if (index < 0 || !state.battlefield[index].ring_blocker_sacrifice_pending) { continue; }
        state.battlefield[index].ring_blocker_sacrifice_pending = false;
        SacrificePermanentAt(state, state.battlefield[index].controller_index, index);
    }
}
inline void ApplyRingAttackLoot(GameState& state, int controller, const std::vector<int>& attackers, int declared_n)
{
    if (state.players[controller].ring_level < 2) { return; }
    const int count = DeclaredSpan(attackers, declared_n);
    bool triggered = false;
    for (int n = 0; n < count; ++n)
    {
        const int index = attackers[n];
        if (index >= 0 && index < static_cast<int>(state.battlefield.size())
            && state.battlefield[index].controller_index == controller && IsRingBearer(state.battlefield[index]))
        { triggered = true; break; }
    }
    if (!triggered) { return; }
    ResolveRingAttackLoot(state,controller,0);
}
inline void ResolveRingAttackLoot(GameState& state, int controller, int discard_number)
{
    // The ability was captured at declaration. Losing the source or designation
    // during responses does not remove it. Draw triggers wait until loot finishes.
    DrawTriggerFlushScope flush(state);
    const bool lost_before = state.player_lost_on_draw;
    TrickDraw(state, controller, 1);
    if (controller != state.active_player_index && !lost_before && state.player_lost_on_draw)
    { state.player_lost_on_draw=false; state.opponent_decked=true; }
    std::vector<int> legal;
    for (int index = 0; index < static_cast<int>(state.players[controller].hand.size()); ++index)
    { if (!state.players[controller].hand[index].m_is_staged) { legal.push_back(index); } }
    if (legal.empty()) { return; }
    // The searched host pins a physical card. Beyond its horizon, use the
    // provider's own noncleanup discard order, including the existing bound arm.
    const auto rank = [&] {
        if (controller == state.active_player_index)
        { return ResolveProvider(state).CleanupDiscardCandidates(state, nullptr); }
        GameState view = state; view.active_player_index = controller;
        return ResolveProvider(view).CleanupDiscardCandidates(view, nullptr);
    }();
    int pick = legal.front();
    static const bool s_worst_env = EnvOn("MTG_NONCLEANUP_SHED_WORST");
    const bool worst = heurarm::Flag(heurarm::NONCLEANUP_SHED_WORST, s_worst_env);
    for (std::size_t offset = 0; offset < rank.size(); ++offset)
    {
        const int index = rank[worst ? rank.size()-1-offset : offset];
        if (std::find(legal.begin(), legal.end(), index) != legal.end()) { pick=index; break; }
    }
    if (state.scripted_discard_choice >= 0)
    { pick = legal[std::min(static_cast<std::size_t>(state.scripted_discard_choice), legal.size() - 1)]; }
    if (discard_number > 0)
    { for (int index : legal) { if (state.players[controller].hand[index].m_number == discard_number) { pick=index; break; } } }
    if (g_play_discard_chooser)
    {
        NonCleanupDiscardContext() = "The Ring (attack loot)";
        NonCleanupDiscardIsEffect() = true;
        NonCleanupDiscardRemaining() = 1;
        NonCleanupDiscardAiSet() = {pick};
        const int answer = (*g_play_discard_chooser)(state, controller, legal, pick);
        NonCleanupDiscardContext().clear();
        NonCleanupDiscardIsEffect() = false;
        NonCleanupDiscardAiSet().clear();
        if (std::find(legal.begin(), legal.end(), answer) != legal.end()) { pick = answer; }
    }
    state.scripted_discard_choice = -1;
    std::vector<MadnessPending> madness;
    DiscardCardFromHand(state, controller, pick, &madness, "The Ring (attack loot)");
    ResolvePendingMadness(state, madness, MadnessWindowNow(state), MadnessPin{}, "The Ring (attack loot)");
}
inline void FireRingCombatDamage(GameState& state, int controller,
                                 const std::vector<int>& connectors, const std::vector<int>& damage)
{
    if (state.players[controller].ring_level < 4) { return; }
    int events = 0;
    for (std::size_t i = 0; i < connectors.size() && i < damage.size(); ++i)
    {
        const int index = connectors[i];
        if (damage[i] > 0 && index >= 0 && index < static_cast<int>(state.battlefield.size())
            && state.battlefield[index].controller_index == controller && IsRingBearer(state.battlefield[index])) { ++events; }
    }
    for (int event = 0; event < events && !OpponentHasLost(state) && !SelfHasLostUnderModel(state); ++event)
    {
        const int heads = gamesetup::OpponentHeads();
        const int lost = -lifechange::ChangeNoEvents(state, 1 - controller, -3 * heads);
        if (lost > 0 && 1-controller != state.active_player_index) { state.opponent_lost_life_this_turn = true; }
        for (int head = 0; head < heads; ++head) { FireOppLifeLossWatchers(state, 1 - controller, lost / heads); }
    }
}
