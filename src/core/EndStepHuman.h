#pragma once
// THE BEGINNING OF THE END STEP FOR A HUMAN (viewer / claude-play): every beginning-of-end-step trigger the person
// controls, as the rules run it (Flicker follow-up to items 13 and 10/15, USER 2026-12-20: "Deferrals of clearly
// goldfish-inert effects are one thing, but ignoring how the rules are meant to function is pretty much guaranteed to
// bite us sooner or later.").
//
//   1. COLLECT (CR 603.2 / 603.3): one TRIGGER ITEM per pending trigger -- its kind, its source, the object a delayed
//      trigger tracks -- from the board as the step BEGINS. A permanent that enters later in the step (an earlier
//      trigger's returning object, a token) has no trigger this step. An intervening-if trigger (Ocelot Pride's "if you
//      gained life this turn", Pyrohemia's "if no creatures are on the battlefield", Reaper's morbid) exists only if its
//      condition holds now (CR 603.4).
//   2. TARGETS AND MODES AS THE TRIGGERS GO ON THE STACK (CR 603.3d, 601.2b-c): Athreos's coin target, every blink's
//      target ("up to one" / "you may": none is an answer), Abiding Grace's mode and target, Reaper's target -- asked in
//      the AI's order, all before ANY of them resolves, with the same prompts (type, source text) the fixed resolver
//      used. Default = the AI's pick, the searched pin's rank (an earlier trigger's pick counted as taken).
//   3. THE ORDER (CR 603.3b): when two or more DIFFERENT triggers will do something, the `dig` prompt
//      "End step triggers (end-step trigger order)" asks which resolves NEXT, repeatedly, until the rest are
//      interchangeable (identical triggers: same kind, source and target); -1 = the AI's order for the rest. The AI's
//      order is the fixed order of the autonomous end step (GameEngine::EndStepBody), so a person who takes every
//      default plays the step the engine would.
//   4. RESOLUTION in that order. Each kind runs the SAME per-trigger body as the autonomous sweep (shared helpers in
//      SpellEffects.h / ManaPayment.cpp). On resolution an intervening-if is checked again (CR 603.4) and a target is
//      checked for legality (CR 608.2b): a target, or a delayed trigger's object, that LEFT the battlefield during the
//      step -- even one a blink brought back, a new object (CR 400.7) -- is gone, and the trigger does nothing.
//
// Reached ONLY when EndStepHumanOrders() (g_play_flicker_chooser set, not a tap speculation): RevealLogPause nulls that
// chooser in every search scope and the rollout twin (TurnSolver::SimulateEndAndStartNextTurn) never calls this, so
// autonomous play, the search and every rollout are unchanged. The search does not need an order axis: in every list
// the kinds commute or the per-ordinal ranks reach every ordered outcome (docs/design/analysis-Flicker.md).
#include "SpellEffects.h"
#include "../ai/ManaPayment.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// A human plays this end step (the gate GameEngine::EndStepBody routes on).
inline bool EndStepHumanOrders() { return g_play_flicker_chooser != nullptr && !g_tap_speculating; }

// "Exile those tokens at the beginning of the next end step" (Twinflame copies, Permanent::exile_at_end) for the
// permanent at battlefield index `i`: shared by the autonomous sweep (GameEngine::EndStepBody) and the human end step.
inline void ExileEndStepTokenAt(GameState& state, int i)
{
    const Permanent leaving = state.battlefield[static_cast<std::size_t>(i)];
    state.exile.push_back(RevealedCard(leaving.card));
    state.battlefield.erase(state.battlefield.begin() + i);
    ResolveAthreosExile(state, leaving); NoteCreatureExiledFromBattlefield(state, leaving);
}

// The kinds, in the AUTONOMOUS order (GameEngine::EndStepBody): the AI's order of the human prompt.
enum class EndStepTriggerKind : int
{
    AthreosCoin, ExileTokens, UnearthExile, DelayedSacrifice, DelayedReturn, AttackedDestroy, SelfSacrifice,
    LifegainTokens, NoCreatureSacrifice, VenserReturn, Blink, Manabond, AbidingGrace, MorbidDestroy, DiscardHands,
    Reclamation
};

struct EndStepTriggerItem
{
    EndStepTriggerKind    kind = EndStepTriggerKind::AthreosCoin;
    int                   src = 0;        // the source's m_number (0: a delayed trigger; `obj` stands in)
    std::string           src_name;
    int                   obj = 0;        // the tracked object (delayed triggers) or the chosen target (m_number); 0 none
    int                   ctrl = 0;       // the tracked object's controller (delayed triggers)
    std::size_t           sub = 0;        // blink snapshot ordinal / Venser return index
    const CardDefinition* def = nullptr;  // token trigger / Grace
    int                   choice = 0;     // Grace: kGraceGainOption or the graveyard card's m_number
    std::string           target_name;
    std::string           excl;           // Reaper: the excluded subtype ("Demon"), read as the trigger went on the stack
    std::string           label;          // the order prompt's tile text
    Card                  tile;           // the order prompt's card
};

namespace endstep_human
{
inline Card TileCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    Card c = d != nullptr ? d->card : Card{};
    c.m_number = number;
    return c;
}
inline int IndexOf(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
    return -1;
}
inline std::string NameOf(const GameState& s, int num)
{
    const int i = IndexOf(s, num);
    return i >= 0 ? s.battlefield[static_cast<std::size_t>(i)].card.m_name.str() : "#" + std::to_string(num);
}
inline bool InGraveyard(const GameState& s, int controller, int num)
{
    for (const Card& c : s.players[static_cast<std::size_t>(controller)].graveyard) { if (c.m_number == num) { return true; } }
    return false;
}
inline void Narrate(const GameState& s, const std::string& text)
{
    if (g_play_event_sink != nullptr) { EmitPlayEvent(s.turn_number, "trigger", text); }
}
// Two items whose order cannot matter: the same kind from the same-named source on the same target.
inline std::string ClassKey(const EndStepTriggerItem& it)
{
    return std::to_string(static_cast<int>(it.kind)) + "|" + it.src_name + "|" + it.target_name + "|"
         + std::to_string(it.kind == EndStepTriggerKind::AbidingGrace ? it.choice : 0);
}
inline int DistinctClasses(const std::vector<EndStepTriggerItem>& v)
{
    std::vector<std::string> keys;
    for (const EndStepTriggerItem& it : v)
    {
        const std::string k = ClassKey(it);
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) { keys.push_back(k); }
    }
    return static_cast<int>(keys.size());
}
}   // namespace endstep_human

// `grace_snapshot`, `blinks`, `morbid_triggers`: the step-start snapshots GameEngine::EndStepBody takes for the fixed
// resolver (CR 603.3d / 603.4); `log` = the executor's logger (Reclamation's bank lines).
inline void PerformEndStepHuman(GameState& state, const std::vector<int>& grace_snapshot,
                                const EndStepBlinkSnapshot& blinks, int morbid_triggers, GameLogger* log)
{
    using namespace endstep_human;
    using K = EndStepTriggerKind;
    const int me = state.active_player_index;
    // ---- The pins this step consumes, exactly as the fixed resolver does (each is the AI's default here). ----------
    const int athreos_pin = state.scripted_athreos_coin;
    state.scripted_athreos_coin = -1;
    const std::int64_t blink_pin = state.scripted_endstep_blink;
    state.scripted_endstep_blink = -1;
    const int grace_pin = state.scripted_grace_choice;
    state.scripted_grace_choice = -1;
    const int demon_pin = state.scripted_demon_trigger;
    if (demon_pin >= 0)
    {
        const int rest = demon_pin & ~0xFF;
        state.scripted_demon_trigger = static_cast<std::int16_t>(rest != 0 ? rest : -1);
    }
    // The end-step choice context (a returned / blinked Channeler's enter choice reads an ETB ordinal of the pin).
    EndStepChoiceCtx ctx;
    ctx.pin = blink_pin;
    ctx.blink_ordinals = static_cast<int>(blinks.src.size());
    EndStepChoiceCtx* const prior_ctx = t_endstep_choice_ctx;
    t_endstep_choice_ctx = &ctx;
    std::vector<int> left;   // every object that left the battlefield during the step (FireLeavesBattlefieldTriggers)
    std::vector<int>* const prior_left = t_endstep_left_objects;
    t_endstep_left_objects = &left;
    struct Restore
    {
        EndStepChoiceCtx* c; std::vector<int>* l;
        ~Restore() { t_endstep_choice_ctx = c; t_endstep_left_objects = l; }
    } restore{ prior_ctx, prior_left };
    const bool blink_fixed = blink_pin >= 0 && (blink_pin & kEndStepBlinkFixed) != 0;
    constexpr int kNone = DecisionProvider::kEndStepBlinkDeclineOption;

    // ---- 1 + 2. Collect, in the AI's order, choosing targets and modes as each goes on the stack. -------------------
    std::vector<EndStepTriggerItem> items;
    auto add = [&items](EndStepTriggerItem it) { items.push_back(std::move(it)); };
    // Athreos, Shroud-Veiler: "put a coin counter on another target creature".
    std::vector<int> coin_taken;
    for (std::size_t si = 0; si < state.battlefield.size(); ++si)
    {
        const Permanent& source = state.battlefield[si];
        if (source.controller_index != me) { continue; }
        const CardDefinition* sd = CardDatabase::Instance().LookupCached(source.card);
        if (!sd || !sd->params.athreos_shroud) { continue; }
        std::vector<int> legal;
        for (int j = 0; j < static_cast<int>(state.battlefield.size()); ++j)
        {
            if (AthreosCoinTargetLegal(state, state.battlefield[static_cast<std::size_t>(j)], me, source.card.m_number))
            { legal.push_back(j); }
        }
        if (legal.empty()) { continue; }   // no legal target: the trigger is removed (CR 603.3d)
        const int rank = athreos_pin >= 0 ? athreos_pin : ResolveProvider(state).AthreosCoinTargetRank(state, me, legal);
        int dflt = std::min(rank, static_cast<int>(legal.size()) - 1);
        int pick = legal[static_cast<std::size_t>(dflt)];
        if (g_play_loyalty_chooser && legal.size() > 1)
        {
            const int chosen = (*g_play_loyalty_chooser)(state, me, source.card.m_name.str(), "gets a coin counter",
                                                         legal, dflt);
            if (chosen >= 0 && chosen < static_cast<int>(legal.size())) { pick = legal[static_cast<std::size_t>(chosen)]; }
        }
        EndStepTriggerItem it;
        it.kind = K::AthreosCoin; it.src = source.card.m_number; it.src_name = source.card.m_name.str();
        it.obj = state.battlefield[static_cast<std::size_t>(pick)].card.m_number;
        it.target_name = NameOf(state, it.obj);
        it.label = it.src_name + ": a coin counter on " + it.target_name;
        it.tile = source.card;
        coin_taken.push_back(it.obj);
        add(it);
    }
    // Delayed triggers on tracked objects (Twinflame's token exile, unearth, Soulstoke's sacrifice, Ilharg's return,
    // Berserk's destroy) and the "sacrifice this creature" self-triggers, in the fixed sweeps' order.
    for (int i = static_cast<int>(state.battlefield.size()) - 1; i >= 0; --i)
    {
        const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
        if (!p.exile_at_end) { continue; }
        EndStepTriggerItem it;
        it.kind = K::ExileTokens; it.obj = p.card.m_number; it.ctrl = p.controller_index;
        it.src_name = p.card.m_name.str(); it.target_name = it.src_name;
        it.label = it.src_name + ": exiled (the token copy's delayed trigger)"; it.tile = p.card;
        add(it);
    }
    auto add_delayed = [&](K kind, bool (*bit)(const Permanent&), const char* what)
    {
        for (const Permanent& p : state.battlefield)
        {
            if (!bit(p)) { continue; }
            EndStepTriggerItem it;
            it.kind = kind; it.obj = p.card.m_number; it.ctrl = p.controller_index;
            it.src_name = p.card.m_name.str(); it.target_name = it.src_name;
            it.label = it.src_name + what; it.tile = p.card;
            add(it);
        }
    };
    add_delayed(K::UnearthExile, [](const Permanent& p) { return static_cast<bool>(p.unearthed); },
                ": exiled (unearth)");
    add_delayed(K::DelayedSacrifice, [](const Permanent& p) { return static_cast<bool>(p.sac_at_end_step); },
                ": sacrificed (put onto the battlefield this turn)");
    add_delayed(K::DelayedReturn, [](const Permanent& p) { return static_cast<bool>(p.return_at_end_step); },
                ": returned to your hand (Ilharg)");
    for (Permanent& p : state.battlefield)
    {
        if (!p.destroy_at_end_if_attacked) { continue; }
        p.destroy_at_end_if_attacked = false;   // the delayed trigger fires once, whatever it does
        if (p.AttacksThisTurn() <= 0 || p.HasKeyword(Keyword::Indestructible)) { continue; }   // it will do nothing
        EndStepTriggerItem it;
        it.kind = K::AttackedDestroy; it.obj = p.card.m_number; it.ctrl = p.controller_index;
        it.src_name = "Berserk"; it.target_name = p.card.m_name.str();
        it.label = "Berserk: destroys " + it.target_name + " (it attacked this turn)"; it.tile = p.card;
        add(it);
    }
    if (state.deck_has_endstep_self_sac)
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr || !d->params.endstep_sacrifice_self) { continue; }
            EndStepTriggerItem it;
            it.kind = K::SelfSacrifice; it.obj = p.card.m_number; it.ctrl = p.controller_index;
            it.src = p.card.m_number; it.src_name = p.card.m_name.str(); it.target_name = it.src_name;
            it.label = it.src_name + ": sacrificed (its own trigger)"; it.tile = p.card;
            add(it);
        }
    }
    // Ocelot Pride's family: the intervening-if as the step begins (CR 603.4).
    {
        const int gained = state.players[static_cast<std::size_t>(me)].life_gained_this_turn;
        if (gained > 0 || state.deck_has_unconditional_endstep_tokens)
        {
            for (const Permanent& p : state.battlefield)
            {
                if (p.controller_index != me) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (!d || !HasEndStepTokenTrigger(d->params)) { continue; }
                const CardParams& pp = d->params;
                if (!pp.endstep_tokens_unconditional && gained < std::max(1, pp.endstep_lifegain_threshold)) { continue; }
                EndStepTriggerItem it;
                it.kind = K::LifegainTokens; it.src = p.card.m_number; it.src_name = p.card.m_name.str(); it.def = d;
                it.label = it.src_name + ": creates its token(s)"; it.tile = p.card;
                add(it);
            }
        }
    }
    // Pyrohemia: "if no creatures are on the battlefield" as the step begins (CR 603.4).
    {
        bool creature = false;
        for (const Permanent& q : state.battlefield) { if (q.card.IsCreature()) { creature = true; break; } }
        if (!creature)
        {
            for (int i = static_cast<int>(state.battlefield.size()) - 1; i >= 0; --i)
            {
                const Permanent& q = state.battlefield[static_cast<std::size_t>(i)];
                if (q.def_absent) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
                if (d == nullptr || !d->params.endstep_sac_if_no_creatures) { continue; }
                EndStepTriggerItem it;
                it.kind = K::NoCreatureSacrifice; it.src = q.card.m_number; it.src_name = q.card.m_name.str();
                it.label = it.src_name + ": sacrificed (no creatures on the battlefield)"; it.tile = q.card;
                add(it);
            }
        }
    }
    // Venser, the Sojourner's delayed returns (the returning card is not on the battlefield: no blink can target it).
    std::vector<GameState::EndStepReturn> due;
    due.swap(state.exiled_until_end_step);
    for (std::size_t i = 0; i < due.size(); ++i)
    {
        EndStepTriggerItem it;
        it.kind = K::VenserReturn; it.sub = i; it.src_name = "Venser, the Sojourner";
        it.target_name = due[i].card.m_name.str();
        it.label = "Venser, the Sojourner: returns " + it.target_name; it.tile = due[i].card;
        add(it);
    }
    // The end-step blinks (Teleportation Circle / Soulherder / Thassa): each trigger's target over its full legal set
    // from the beginning-of-step board.
    std::vector<int> blink_target(blinks.src.size(), kNone);
    {
        std::vector<int> taken;
        std::vector<std::string> prior, keys;
        for (std::size_t j = 0; j < blinks.src.size(); ++j)
        {
            const std::vector<int> opts = EndStepBlinkOptions(state, blinks, j, taken, &prior, &keys);
            const bool past = j >= static_cast<std::size_t>(kEndStepBlinkMaxOrdinals);
            const int k = EndStepBlinkRank(state, blink_pin, past ? kEndStepPinSlots : static_cast<int>(j),
                                           static_cast<int>(opts.size()), blink_fixed, past);
            const int ai = opts[static_cast<std::size_t>(k)];
            prior.push_back(std::string());   // a human pick: no order constraint on the later ordinals' defaults
            const std::vector<int> legal = EndStepBlinkLegalNow(state, blinks, j, std::vector<int>{});
            int pick = kNone;
            if (!legal.empty())
            {
                int heur = -1;
                for (std::size_t li = 0; li < legal.size(); ++li)
                { if (state.battlefield[static_cast<std::size_t>(legal[li])].card.m_number == ai) { heur = static_cast<int>(li); break; } }
                const int c = (*g_play_flicker_chooser)(state, me, blinks.name[j] + " (end step)", legal, heur);
                if (c >= 0 && c < static_cast<int>(legal.size()))
                { pick = state.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(c)])].card.m_number; }
            }
            blink_target[j] = pick;
            if (pick == kNone)
            {
                if (!legal.empty()) { Narrate(state, blinks.name[j] + " (end step): no blink"); }
                continue;
            }
            taken.push_back(pick);
            EndStepTriggerItem it;
            it.kind = K::Blink; it.sub = j; it.src = blinks.src[j]; it.src_name = blinks.name[j]; it.obj = pick;
            it.target_name = NameOf(state, pick);
            it.label = blinks.name[j] + ": exile and return " + it.target_name;
            it.tile = TileCard(blinks.name[j], blinks.src[j]);
            add(it);
        }
    }
    // Manabond (a "may": its yes / no is asked as it resolves).
    if (state.deck_has_crossing_land_put)
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != me) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr || !d->params.endstep_may_dump_hand_lands_discard_hand) { continue; }
            EndStepTriggerItem it;
            it.kind = K::Manabond; it.src = p.card.m_number; it.src_name = p.card.m_name.str();
            it.label = it.src_name + ": may put the lands from your hand, then discard it"; it.tile = p.card;
            add(it);
        }
    }
    // Abiding Grace: the MODE and the target as the trigger goes on the stack (CR 603.3c / 601.2b-c).
    if (state.deck_has_endstep_reanimate)
    {
        std::vector<int> grace_taken;
        int j = 0;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != me || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr || !HasEndStepGraceTrigger(d->params)) { continue; }
            const CardParams& pp = d->params;
            const std::string src = d->card.m_name.str();
            std::vector<int> snap_left;   // the default skips a card an earlier Grace already returns
            for (int num : grace_snapshot)
            { if (std::find(grace_taken.begin(), grace_taken.end(), num) == grace_taken.end()) { snap_left.push_back(num); } }
            const std::vector<int> opts = GraceOptions(state, me, pp, &snap_left);
            const std::vector<int> per_copy = GyReanimateCandidates(state, me, GraceFilter(pp), &grace_snapshot);
            if (opts.empty() && per_copy.empty()) { ++j; continue; }   // no mode can be chosen: removed (CR 603.3c)
            int choice = DecisionProvider::kGraceGainOption;
            if (!opts.empty())
            {
                int k = 0;
                if (grace_pin >= 0 && j < kGraceMaxOrdinals) { k = (grace_pin >> (kGracePinBits * j)) & kGracePinMask; }
                choice = opts[static_cast<std::size_t>(std::min(k, static_cast<int>(opts.size()) - 1))];
            }
            else if (!per_copy.empty()) { choice = per_copy.front(); }
            if (g_play_gy_return_one_chooser != nullptr && !per_copy.empty())
            {
                std::vector<Card> cards;
                const std::vector<Card>& gy = state.players[static_cast<std::size_t>(me)].graveyard;
                for (int num : per_copy)
                { for (const Card& c : gy) { if (c.m_number == num) { cards.push_back(c); break; } } }
                int def = 0;
                if (choice != DecisionProvider::kGraceGainOption)
                {
                    for (std::size_t ci = 0; ci < per_copy.size(); ++ci)
                    { if (per_copy[ci] == choice) { def = static_cast<int>(ci) + 1; break; } }
                }
                else if (pp.endstep_modal_lifegain <= 0) { def = 1; }
                const std::string alt = pp.endstep_modal_lifegain > 0
                    ? "Gain " + std::to_string(pp.endstep_modal_lifegain) + " life" : std::string();
                int r = (*g_play_gy_return_one_chooser)(state, me, src, alt, cards, def);
                if (r < 0 || r > static_cast<int>(per_copy.size())) { r = def; }
                if (r == 0 && pp.endstep_modal_lifegain <= 0) { r = def; }
                choice = (r == 0) ? DecisionProvider::kGraceGainOption : per_copy[static_cast<std::size_t>(r - 1)];
            }
            EndStepTriggerItem it;
            it.kind = K::AbidingGrace; it.src = p.card.m_number; it.src_name = src; it.def = d; it.choice = choice;
            if (choice == DecisionProvider::kGraceGainOption)
            {
                it.label = src + ": you gain " + std::to_string(pp.endstep_modal_lifegain) + " life";
            }
            else
            {
                for (const Card& c : state.players[static_cast<std::size_t>(me)].graveyard)
                { if (c.m_number == choice) { it.target_name = c.m_name.str(); break; } }
                it.label = src + ": returns " + it.target_name + " from your graveyard";
                grace_taken.push_back(choice);
            }
            it.tile = p.card;
            add(it);
            ++j;
        }
    }
    // Reaper from the Abyss (morbid, snapshotted as the step began): "destroy target non-Demon creature" -- MANDATORY.
    if (morbid_triggers > 0)
    {
        std::string excl;
        std::vector<std::pair<int, std::string>> reapers;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != me || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr || !d->params.endstep_morbid_destroy_target_creature) { continue; }
            if (reapers.empty()) { excl = d->params.endstep_destroy_excluded_subtype; }
            reapers.emplace_back(p.card.m_number, d->card.m_name.str());
        }
        std::vector<int> taken;
        for (int j = 0; j < morbid_triggers; ++j)
        {
            const int src_num = j < static_cast<int>(reapers.size()) ? reapers[static_cast<std::size_t>(j)].first : 0;
            const std::string src = !reapers.empty()
                ? reapers[static_cast<std::size_t>(std::min<int>(j, static_cast<int>(reapers.size()) - 1))].second
                : std::string("Reaper from the Abyss");
            const std::vector<int> reps = DemonTriggerClassReps(state, me, /*destroy=*/true, excl);
            if (reps.empty())
            {
                Narrate(state, src + ": no legal target -- the trigger is removed");
                continue;
            }
            int k = std::min<int>(DemonPinRank(demon_pin, 0, j), static_cast<int>(reps.size()) - 1);
            for (int step = 0; step < static_cast<int>(reps.size()); ++step)   // the default skips a taken target
            {
                const int cand = reps[static_cast<std::size_t>((k + step) % static_cast<int>(reps.size()))];
                const int num = state.battlefield[static_cast<std::size_t>(cand)].card.m_number;
                if (std::find(taken.begin(), taken.end(), num) == taken.end()) { k = (k + step) % static_cast<int>(reps.size()); break; }
            }
            int bi = reps[static_cast<std::size_t>(k)];
            if (g_play_loyalty_chooser != nullptr)
            {
                std::vector<int> legal;
                for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
                {
                    if (MorbidDestroyTargetLegal(state, state.battlefield[static_cast<std::size_t>(i)], me, excl))
                    { legal.push_back(i); }
                }
                if (legal.size() > 1)
                {
                    int heur = 0;
                    for (int li = 0; li < static_cast<int>(legal.size()); ++li)
                    { if (legal[static_cast<std::size_t>(li)] == bi) { heur = li; break; } }
                    const int c = (*g_play_loyalty_chooser)(state, me, src,
                                                             "destroyed (morbid: target non-Demon creature -- mandatory)",
                                                             legal, heur);
                    bi = legal[static_cast<std::size_t>((c >= 0 && c < static_cast<int>(legal.size())) ? c : heur)];
                }
            }
            EndStepTriggerItem it;
            it.kind = K::MorbidDestroy; it.src = src_num; it.src_name = src;
            it.obj = state.battlefield[static_cast<std::size_t>(bi)].card.m_number;
            it.target_name = NameOf(state, it.obj);
            it.label = src + ": destroys " + it.target_name;
            it.tile = TileCard(src, src_num);
            it.excl = excl;
            taken.push_back(it.obj);
            add(it);
        }
    }
    // Sire of Insanity ("each player discards their hand") and Wilderness Reclamation ("untap all lands you control").
    if (state.deck_has_demon_triggers)
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != me || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr || !d->params.endstep_each_player_discards_hand) { continue; }
            EndStepTriggerItem it;
            it.kind = K::DiscardHands; it.src = p.card.m_number; it.src_name = p.card.m_name.str();
            it.label = it.src_name + ": each player discards their hand"; it.tile = p.card;
            add(it);
        }
    }
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != me) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !d->params.end_step_untap_lands) { continue; }
        EndStepTriggerItem it;
        it.kind = K::Reclamation; it.src = p.card.m_number; it.src_name = p.card.m_name.str();
        it.label = it.src_name + ": untap all lands you control"; it.tile = p.card;
        add(it);
    }

    // ---- 3. The order (CR 603.3b). ---------------------------------------------------------------------------------
    std::vector<std::size_t> order;
    {
        std::vector<std::size_t> rest;
        for (std::size_t i = 0; i < items.size(); ++i) { rest.push_back(i); }
        bool ask = g_play_dig_chooser != nullptr;
        while (!rest.empty())
        {
            std::size_t pick = 0;
            std::vector<EndStepTriggerItem> left_items;
            for (std::size_t i : rest) { left_items.push_back(items[i]); }
            if (ask && DistinctClasses(left_items) >= 2)
            {
                std::vector<Card> examined;
                std::vector<int> idx;
                std::vector<std::string> labels;
                for (std::size_t k = 0; k < rest.size(); ++k)
                {
                    examined.push_back(items[rest[k]].tile);
                    idx.push_back(static_cast<int>(k));
                    labels.push_back(items[rest[k]].label);
                }
                const std::vector<std::string>* saved = dmgrx::t_viewer_dig_labels;
                dmgrx::t_viewer_dig_labels = &labels;
                const int got = (*g_play_dig_chooser)(state, me, std::string("End step triggers") + kEndStepOrderPromptTag,
                                                      examined, idx, 0);
                dmgrx::t_viewer_dig_labels = saved;
                if (got >= 0 && got < static_cast<int>(rest.size())) { pick = static_cast<std::size_t>(got); }
                else { ask = false; }   // -1: the AI's order for the rest
            }
            order.push_back(rest[pick]);
            rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(pick));
        }
    }
    bool reordered = false;
    for (std::size_t k = 0; k < order.size(); ++k) { if (order[k] != k) { reordered = true; break; } }
    if (reordered && g_play_event_sink != nullptr)
    {
        std::string text = "\xE2\x9A\xA1 end-step trigger order:";
        for (std::size_t k = 0; k < order.size(); ++k) { text += (k ? "; " : " ") + items[order[k]].label; }
        EmitPlayEvent(state.turn_number, "trigger", text);
    }

    // ---- 4. Resolution, re-checking intervening-ifs and targets. ---------------------------------------------------
    ctx.venser_twin_n = 0;   // the Venser / blink draw-twin marks are search folds; a person is asked in full
    ctx.draw_twin     = 0;
    std::vector<int> blinked;
    std::vector<int> gy_left;   // graveyard cards (Grace targets) that left the graveyard during the step
    auto gone = [&left](int num) { return std::find(left.begin(), left.end(), num) != left.end(); };
    auto does_nothing = [&state](const EndStepTriggerItem& it, const std::string& why)
    { Narrate(state, it.label + " -- " + why + ": the trigger does nothing"); };
    for (std::size_t oi = 0; oi < order.size(); ++oi)
    {
        if (state.won_by_effect) { break; }
        const EndStepTriggerItem& it = items[order[oi]];
        std::vector<int> bf_before;
        for (const Permanent& q : state.battlefield) { bf_before.push_back(q.card.m_number); }
        switch (it.kind)
        {
        case K::AthreosCoin:
        {
            const int ti = IndexOf(state, it.obj);
            if (ti < 0 || gone(it.obj)
                || !AthreosCoinTargetLegal(state, state.battlefield[static_cast<std::size_t>(ti)], me, it.src))
            { does_nothing(it, "the target is no longer legal"); break; }
            PutAthreosCoinOn(state, state.battlefield[static_cast<std::size_t>(ti)]);
            Narrate(state, it.label);
            break;
        }
        case K::ExileTokens:
        {
            const int ti = IndexOf(state, it.obj);
            if (ti >= 0 && !gone(it.obj) && state.battlefield[static_cast<std::size_t>(ti)].exile_at_end)
            { ExileEndStepTokenAt(state, ti); }
            break;
        }
        case K::UnearthExile:     if (!gone(it.obj)) { ResolveEndStepUnearthExile(state, it.obj); } break;
        case K::DelayedSacrifice: if (!gone(it.obj)) { ResolveEndStepDelayedSacrifice(state, it.obj, it.ctrl); } break;
        case K::DelayedReturn:    if (!gone(it.obj)) { ResolveEndStepDelayedReturn(state, it.obj, it.ctrl); } break;
        case K::AttackedDestroy:
        {
            const int ti = IndexOf(state, it.obj);
            if (ti < 0 || gone(it.obj)) { break; }
            const Permanent& q = state.battlefield[static_cast<std::size_t>(ti)];
            if (q.AttacksThisTurn() <= 0 || q.HasKeyword(Keyword::Indestructible)) { break; }
            ResolveEndStepAttackedDestroy(state, it.obj, it.ctrl);
            break;
        }
        case K::SelfSacrifice:    if (!gone(it.obj)) { ResolveEndStepSelfSacrifice(state, it.obj, it.ctrl); } break;
        case K::LifegainTokens:   // the intervening-if again, on resolution (CR 603.4)
            ResolveEndStepTokenTrigger(state, it.def, state.players[static_cast<std::size_t>(me)].life_gained_this_turn);
            break;
        case K::NoCreatureSacrifice:
        {
            bool creature = false;
            for (const Permanent& q : state.battlefield) { if (q.card.IsCreature()) { creature = true; break; } }
            if (creature) { does_nothing(it, "a creature is on the battlefield now"); break; }   // CR 603.4
            const int si = IndexOf(state, it.src);
            if (si >= 0 && !gone(it.src)) { SacrificeNoCreatureSourceAt(state, si); }
            break;
        }
        case K::VenserReturn:
            ResolveVenserEndStepReturn(state, due[it.sub]);
            DrainPendingEtbBounces(state);   // a returned permanent's recorded enter choices (Channeler)
            break;
        case K::Blink:
        {
            const std::size_t j = it.sub;
            const int t = it.obj;
            const int ti = IndexOf(state, t);
            const bool is_new = gone(t) || std::find(blinked.begin(), blinked.end(), t) != blinked.end();
            if (ti < 0 || is_new
                || !EndStepBlinkTargetLegal(state, state.battlefield[static_cast<std::size_t>(ti)], me, blinks.src[j],
                                            blinks.filter[j], blinks.other[j]))
            {
                Narrate(state, blinks.name[j] + " (end step): " + it.target_name
                               + (is_new ? " is a new object since it left the battlefield" : " is no longer a legal target")
                               + " -- the trigger does nothing");
                break;
            }
            Narrate(state, blinks.name[j] + " (end step): exile and return " + it.target_name);
            ctx.cur_ordinal = static_cast<int>(j);
            ApplyEndStepBlinkChoice(state, blinks, j, t, blinked);
            break;
        }
        case K::Manabond:
            PerformEndStepManabond(state, 1);
            TryOffMainAltWinActivation(state);   // the off-main win after the dump (the fixed resolver's position)
            break;
        case K::AbidingGrace:
        {
            const CardParams& pp = it.def->params;
            if (it.choice == DecisionProvider::kGraceGainOption)
            {
                Narrate(state, it.src_name + " (end step): you gain " + std::to_string(pp.endstep_modal_lifegain) + " life");
                GainLife(state, me, pp.endstep_modal_lifegain);
                break;
            }
            // The target must still be the same card in our graveyard (one that left it and came back is new).
            if (std::find(gy_left.begin(), gy_left.end(), it.choice) != gy_left.end() || !InGraveyard(state, me, it.choice))
            { does_nothing(it, "the target is no longer in your graveyard"); break; }
            ResolveGyReanimate(state, me, it.choice, it.src_name);
            break;
        }
        case K::MorbidDestroy:
        {
            const std::string& excl = it.excl;
            const int ti = IndexOf(state, it.obj);
            if (!state.creature_died_this_turn) { does_nothing(it, "no creature died this turn"); break; }   // CR 603.4
            if (ti < 0 || gone(it.obj)
                || !MorbidDestroyTargetLegal(state, state.battlefield[static_cast<std::size_t>(ti)], me, excl))
            { does_nothing(it, "the target is no longer legal"); break; }
            MorbidDestroyAt(state, me, it.src_name, ti);
            break;
        }
        case K::DiscardHands:     PerformEndStepDiscardHands(state, me, 1); break;
        case K::Reclamation:      ResolveEndStepUntapAndBankOnce(state, log); break;
        }
        // Anything that left without a leave trigger (a token exile, a Pyrohemia sacrifice) is gone too.
        for (int num : bf_before)
        {
            if (IndexOf(state, num) < 0 && !gone(num)) { left.push_back(num); }
        }
        // A pending Grace target that left our graveyard (an earlier Grace returned it) is gone for good.
        for (std::size_t k = oi + 1; k < order.size(); ++k)
        {
            const EndStepTriggerItem& g = items[order[k]];
            if (g.kind != K::AbidingGrace || g.choice == DecisionProvider::kGraceGainOption) { continue; }
            if (!InGraveyard(state, me, g.choice)) { gy_left.push_back(g.choice); }
        }
    }
    // The off-main win check at the end of the step's triggers (the fixed resolver calls it after Manabond, before
    // Grace; a person may have ordered the triggers differently, so it is checked again once all have resolved).
    if (!state.won_by_effect) { TryOffMainAltWinActivation(state); }
}
