#pragma once
#include "GameEngine.h"
#include "../ai/TurnSolver.h"
#include "../ai/AIEngine.h"
#include "../ai/ManaPayment.h"
#include "TriadPermissions.h"
#include "SpellEffects.h"
#include <functional>
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <utility>

// Entire choices are owned. No borrowed menu/Action/string pointer survives a
// decision, and an empty prefix never silently supplies a default pass.
struct UpkeepResponseChoice
{
    enum class Kind { Pass, Spell, Activation, Mana, MiracleAccept, MiracleDecline, LandSearch, TutorResolve, AttackTrigger, Firebreath, RingResolve, SpellResolve, Count };
    Kind kind = Kind::Pass;
    int menu_rank = -1; // exact ordinal in the deterministic current menu
    Action action;
    TurnSolver::PreTap mana;
    int card_number = 0;
    int waiting_trigger_index = -1;
    StackEntry attack_trigger;
    int search_pin = -1;
    int entry_pin = -1;
    int shock_choice = -1;
    bool operator==(const UpkeepResponseChoice&) const = default;
};
struct UpkeepResponseScript
{
    enum class Control { Explicit, PaymentOwned };
    std::vector<UpkeepResponseChoice> choices;
    std::uint64_t root_h1 = 0, root_h2 = 0;
    Control control = Control::Explicit;
};

inline std::vector<UpkeepResponseChoice> RankedUpkeepResponses(std::vector<UpkeepResponseChoice> choices)
{
    for (std::size_t i = 0; i != choices.size(); ++i) { choices[i].menu_rank = static_cast<int>(i); }
    return choices;
}

// Preview just the draw instruction, including caps/replacements, before an
// atomic spell/loot resolution chooses its put-back/discard. Preserve all live
// chooser cursors and observers: this copy must not consume a real draw offer.
inline GameState PreviewOwnedDraw(const GameState& state, int controller, int count)
{
    GameState preview=state;
    RevealLogPause quiet;
    std::vector<int> remaining;
    if (g_scripted_dredge)
    {
        const auto& script=*g_scripted_dredge;
        remaining.assign(script.pins.begin()+std::min(script.cursor,script.pins.size()),script.pins.end());
    }
    struct Observers
    {
        ActualDrawObserver* draw=g_actual_draw_observer;
        std::vector<int>* dredge=g_dredge_boundary_first_offer;
        Observers() { g_actual_draw_observer=nullptr; g_dredge_boundary_first_offer=nullptr; }
        ~Observers() { g_actual_draw_observer=draw; g_dredge_boundary_first_offer=dredge; }
    } observers;
    ScriptedDredge script(remaining);
    const auto draws=DrawIntoHandDetailed(preview,controller,count,HandEntryReason::Draw);
    preview.players[controller].cards_drawn_this_turn+=draws.drawn;
    return preview;
}

// first_only: only menu[0] is wanted (a rank-0 choice being validated, or the playout's provider default when it
// takes the first response). Rank 0 is never a spell, activation or mana choice: before those sections the menu
// already holds a tutor pin, a land search or the pass. So the menu is cut there, and menu[0] -- its kind, payload
// and menu_rank -- is exactly the full menu's. The mana section alone (a tap token per source x face x Aura colour)
// was ~half of Triple Triad gi103's T6 playouts (2026-12-20 profile), rebuilt twice per playout upkeep step.
//
// limit: the general form. 0 = the whole menu; k = at least the first k entries (all of them if the menu is shorter), each
// identical to the full menu's. Entries are only appended and menu_rank is the position, so stopping once k are held cuts
// a suffix. A reader of menu[rank] asks for rank + 1 (UpkeepChoiceOnMenu); first_only is limit 1 (a bool converts).
inline std::vector<UpkeepResponseChoice> CollectUpkeepResponses(const GameState& state,
    UpkeepResponseScript::Control control = UpkeepResponseScript::Control::Explicit, std::size_t limit = 0)
{
    if (!GameEngine::OwnedResponseWindow(state)) { return {}; }
    using Choice = UpkeepResponseChoice;
    std::vector<Choice> out;
    const auto enough = [&] { return limit != 0 && out.size() >= limit; };
    // All simultaneously captured abilities must be placed before anyone gets
    // priority. Each choice puts this exact receipt on top; every order remains.
    if (!state.waiting_declared_attack_triggers.empty())
    {
        for (std::size_t i = 0; i != state.waiting_declared_attack_triggers.size(); ++i)
        {
            Choice choice; choice.kind = Choice::Kind::AttackTrigger;
            choice.waiting_trigger_index = static_cast<int>(i);
            choice.attack_trigger = state.waiting_declared_attack_triggers[i];
            out.push_back(std::move(choice));
        }
        return RankedUpkeepResponses(std::move(out));
    }
    const int miracle = GameEngine::UpkeepMiracleCard(state);
    if (miracle != 0)
    {
        Choice decline; decline.kind = Choice::Kind::MiracleDecline; decline.card_number = miracle;
        out.push_back(decline);
        if (GameEngine::CanAnnounceUpkeepMiracle(state, miracle))
        {
            Choice accept = decline; accept.kind = Choice::Kind::MiracleAccept;
            out.push_back(std::move(accept));
        }
        return RankedUpkeepResponses(std::move(out));
    }
    const auto searches = GameEngine::UpkeepLandSearchChoices(state);
    auto tutors = GameEngine::UpkeepTutorResolutionOptions(state);
    // Provider restriction (TutorFailToFindSearched): the searched menu may drop a fail-to-find
    // when a real pick exists. The filter runs before ranking, so search and replay (both reading
    // this function under the same control) see the same menu_rank ordinals.
    if (control == UpkeepResponseScript::Control::PaymentOwned && tutors.size() > 1
        && !HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor))
    {
        const auto* tdef = CardDatabase::Instance().LookupCached(state.stack.back().source);
        if (tdef && !ResolveProvider(state).TutorFailToFindSearched(state, *tdef))
        {
            const std::string empty_package = orderedtutor::Encode({});
            std::vector<std::string> kept;
            for (const auto& pin : tutors)
            { if (pin != kTutorDeclineTarget && pin != empty_package) { kept.push_back(pin); } }
            if (!kept.empty()) { tutors = std::move(kept); }
        }
    }
    if (!tutors.empty())
    {
        for (const auto& pin : tutors)
        {
            if (enough()) { break; }
            Choice choice; choice.kind = Choice::Kind::TutorResolve;
            choice.card_number = state.stack.back().source.m_number;
            choice.action.card_name = state.stack.back().source.m_name;
            choice.action.tutor_target = pin;
            out.push_back(std::move(choice));
        }
    }
    else if (searches.empty())
    {
        const StackEntry* top = state.stack.empty() ? nullptr : &state.stack.back();
        const bool ring = top && top->type == StackEntry::EntryType::Triggered
            && (top->trigger_kind == StackEntry::TriggerKind::RingTemptation
                || top->trigger_kind == StackEntry::TriggerKind::RingScry
                || top->trigger_kind == StackEntry::TriggerKind::RingAttackLoot);
        const auto* draw_def = top && top->type == StackEntry::EntryType::Spell
            ? CardDatabase::Instance().LookupCached(top->source) : nullptr;
        const bool draw_choice = state.stack_rules_observable && draw_def
            && (draw_def->params.cast_scry > 0 || draw_def->params.cast_reorder > 0
                || draw_def->params.put_back_from_hand > 0 || draw_def->params.dig_take > 0);
        // Each receipt gets a new full-width decision after responses. A spell
        // resolves atomically: preview only the cards its own draw reveals for
        // Brainstorm's put-back, without applying triggers or consuming a draw.
        if (draw_choice && !g_play_top_chooser && !g_play_dig_chooser)
        {
            const auto& pp = draw_def->params;
            int width = 1;
            if (pp.put_back_from_hand > 0)
            {
                const auto preview=PreviewOwnedDraw(state,top->controller_index,SpellDrawCount(state,pp));
                // The owned host consumes the SAME provider prune as the legacy
                // axis. A receipt still gets its own whole-plan searched trial;
                // only a provider-declared singleton has one resolution pin.
                width = top->controller_index == state.active_player_index
                    && !HumanPlayActive() && !DecisionUnpruned()
                    && ResolveProvider(preview).PutBackSingleCandidate(preview) ? 1
                    : PutBackCandidateCount(preview,preview.players[top->controller_index].hand,pp.put_back_from_hand);
            }
            else if (pp.dig_take > 0)
            { width = LookTakeCandidateCount(state,top->controller_index,pp); }
            else
            {
                int who = top->controller_index;
                if (pp.cast_reorder_target_player)
                {
                    who = top->player_target ? 1-who : who;
                    for (const auto& target : top->targets)
                    { if (target.type == Target::Type::Player) { who=target.player_index; break; } }
                }
                const auto& lib = state.players[who].library;
                const bool scry = pp.cast_scry > 0;
                const int look = std::min(scry ? pp.cast_scry : pp.cast_reorder,static_cast<int>(lib.size()));
                const int saved_draw = g_reorder_draw_after;
                const bool saved_owner = g_look_target_opponent;
                g_reorder_draw_after = pp.draw;
                g_look_target_opponent = who != state.active_player_index;
                if (look > 0) { width = static_cast<int>(TopDispositionCandidates(state,
                    std::vector<Card>(lib.begin(),lib.begin()+look),scry ? LookKind::Scry : LookKind::Reorder,-1).size()); }
                g_reorder_draw_after = saved_draw; g_look_target_opponent = saved_owner;
            }
            for (int pin=0;pin<std::max(1,width);++pin)
            { Choice c; c.kind=Choice::Kind::SpellResolve; c.search_pin=pin;
              c.card_number=top->source.m_number; out.push_back(std::move(c)); }
        }
        else
        // A resolution choice is offered on the LIVE post-response board. The
        // human's pass opens the existing bearer/scry chooser at resolution.
        if (ring && !g_play_sacrifice_chooser && !g_play_top_chooser && !g_play_discard_chooser)
        {
            if (top->trigger_kind == StackEntry::TriggerKind::RingAttackLoot)
            {
                const auto preview=PreviewOwnedDraw(state,top->controller_index,1);
                for (const auto& card : preview.players[top->controller_index].hand)
                { if (!card.m_is_staged) { Choice c; c.kind=Choice::Kind::RingResolve;
                  c.card_number=card.m_number; out.push_back(std::move(c)); } }
                if (out.empty()) { Choice c; c.kind=Choice::Kind::RingResolve; out.push_back(std::move(c)); }
            }
            else if (top->trigger_kind == StackEntry::TriggerKind::RingScry)
            {
                const ScopedLookOwner owner_scope(top->controller_index != state.active_player_index);
                const auto& lib = state.players[top->controller_index].library;
                const int look = std::min(top->chosen_x.value_or(3),static_cast<int>(lib.size()));
                const int width = look == 0 ? 1 : static_cast<int>(TopDispositionCandidates(state,
                    std::vector<Card>(lib.begin(),lib.begin()+look),LookKind::Scry,-1).size());
                for (int pin=0;pin<width;++pin)
                { Choice c; c.kind=Choice::Kind::RingResolve; c.search_pin=pin; out.push_back(std::move(c)); }
            }
            else
            {
                const auto legal = RingBearerCandidates(state,top->controller_index);
                if (legal.empty()) { Choice c; c.kind=Choice::Kind::RingResolve; out.push_back(std::move(c)); }
                // IDENTITY FOLD (MTG_RING_BEARER_TWIN_FOLD, DEFAULT ON; =0 offers every candidate). Two candidates that
                // are the same card apart from its number and are field-identical on the battlefield
                // (LegendCopiesInterchangeable: tapped, age, counters, damage, attachments, pumps, riders...) reach
                // the same board up to which copy carries the Ring, so every line from one is a line from the other.
                // Only the first of each such class is offered. Talrand's Drake tokens made this menu ~6% of a
                // Cantrips main-preparation walk's children. Fails closed on any difference (the current bearer
                // included).
                static const bool s_bearer_twin_fold = EnvOn("MTG_RING_BEARER_TWIN_FOLD", true);
                std::vector<int> offered;
                for (int index : legal)
                {
                    const auto& chosen = state.battlefield[index];
                    if (s_bearer_twin_fold)
                    {
                        const bool twin = std::any_of(offered.begin(), offered.end(), [&](int rep)
                        {
                            Card same = state.battlefield[rep].card; same.m_number = chosen.card.m_number;
                            return same == chosen.card && LegendCopiesInterchangeable(state, {rep, index});
                        });
                        if (twin) { continue; }
                        offered.push_back(index);
                    }
                    bool legend = false;
                    for (const Permanent& other : state.battlefield)
                    { if (other.controller_index == top->controller_index && other.card.m_number != chosen.card.m_number
                          && other.card.m_name == chosen.card.m_name && PermanentIsLegendary(other)) { legend=true; break; } }
                    for (int keep=1;keep<=(legend ? 2 : 1);++keep)
                    { Choice c; c.kind=Choice::Kind::RingResolve; c.card_number=chosen.card.m_number;
                      c.entry_pin=keep; out.push_back(std::move(c)); }
                }
            }
        }
        else { out.push_back(Choice{}); }
    }
    else
    {
        for (const auto& search : searches)
        {
            Choice choice; choice.kind = Choice::Kind::LandSearch; choice.search_pin = search.search_pin;
            choice.entry_pin = search.entry_pin; choice.shock_choice = search.shock_choice;
            out.push_back(std::move(choice));
        }
    }
    if (enough()) { out.resize(limit); return RankedUpkeepResponses(std::move(out)); }
    const bool spell_restrict = !HumanPlayActive() && !DecisionUnpruned();
    // MTG_PRIORITY_CAST_ANY_GATE (DEFAULT ON; =0 always collects): a provider that rejects every instant cast on this
    // board (OffersAnyPriorityInstantCast false) would discard each collected one below, so the collection is skipped.
    // Identity: the same menu. Cantrips (MTG_CANTRIPS_PREP_CAST_PRUNE) collected and discarded them at every node of
    // every main-preparation walk and at every script replay's validation.
    static const bool s_any_gate = EnvOn("MTG_PRIORITY_CAST_ANY_GATE", true);
    const bool collect_spells = !spell_restrict || !s_any_gate || ResolveProvider(state).OffersAnyPriorityInstantCast(state);
    if (collect_spells)
    for (const Action& action : GameEngine::UpkeepSpellOptions(state))
    {
        // The provider's RESTRICTION (DecisionProvider::OffersPriorityInstantCast). Default true.
        if (spell_restrict && !ResolveProvider(state).OffersPriorityInstantCast(state, action)) { continue; }
        Choice choice; choice.kind = Choice::Kind::Spell; choice.action = action;
        out.push_back(std::move(choice));
        if (enough()) { break; }
    }
    if (enough()) { return RankedUpkeepResponses(std::move(out)); }
    for (const Action& action : GameEngine::UpkeepActivationOptions(state))
    {
        Choice choice; choice.kind = Choice::Kind::Activation; choice.action = action;
        out.push_back(std::move(choice));
    }
    for (const int source_number : GameEngine::UpkeepFirebreathOptions(state))
    {
        Choice choice; choice.kind = Choice::Kind::Firebreath; choice.card_number = source_number;
        out.push_back(std::move(choice));
    }
    if (enough()) { return RankedUpkeepResponses(std::move(out)); }
    // Braid's upkeep mana is spent by the chosen spell or ability's ordinary
    // payment path. Manual source taps clutter the human response menu and do
    // not offer another way to use the expiring Braid mana.
    bool braid_window = false;
    if (HumanPlayActive() && state.phase == Phase::Beginning && state.step == Step::Upkeep)
    {
        for (const Permanent& source : state.battlefield)
        {
            if (source.controller_index != state.active_player_index || source.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(source.card);
            if (d && d->params.cumulative_upkeep_add_red > 0) { braid_window = true; break; }
        }
    }
    if (braid_window) { return RankedUpkeepResponses(std::move(out)); }
    for (const Permanent& source : state.battlefield)
    {
        if (source.controller_index != state.active_player_index || source.card.m_number <= 0) { continue; }
        // Numerical supply belongs to the payer. Native free land taps bank
        // automatically at the selected untap/destruction window, never as
        // source/colour permutations. Unsupported effects keep their old menu.
        // Numerical allocation in the general cast/Ring host is payer-owned.
        // Explicit human manual taps keep the established menu. Triad's existing
        // separate bank/untap timing model retains its own ownership checks.
        if (state.stack_rules_observable && !state.triad_rules_observable
            && control == UpkeepResponseScript::Control::PaymentOwned) { continue; }
        HumanPreTapOffer offer;
        bool offer_set = false;
        if (control == UpkeepResponseScript::Control::PaymentOwned
            && NativePreparationLandPayerOwned(state, source.card.m_number, offer, offer_set)) { continue; }
        if (control == UpkeepResponseScript::Control::PaymentOwned
            && !HumanPlayActive() && !DecisionUnpruned()
            && !ResolveProvider(state).UpkeepManaSourceSearched(state, source)) { continue; }
        if (!offer_set) { offer = HumanPreTapOfferFor(state, source); }
        if (offer.route == HumanPreTapOffer::Route::None) { continue; }
        std::vector<std::string> faces = offer.fed_faces;
        for (const char face : offer.free_faces) { faces.emplace_back(1, face); }
        const auto auras = HumanPreTapAuraFaces(state, source, offer);
        for (const std::string& face : faces)
        {
            std::vector<std::string> tokens{ "tap=" + source.card.m_name.str() + "#"
                + std::to_string(source.card.m_number) + ":" + face };
            for (const auto& aura : auras)
            {
                std::vector<std::string> expanded;
                for (const std::string& token : tokens)
                { for (const char color : aura.faces) { expanded.push_back(token + "+" + color); } }
                tokens = std::move(expanded);
            }
            for (const std::string& token : tokens)
            {
                Choice choice; choice.kind = Choice::Kind::Mana;
                if (!ParseHumanPreTapToken(token, choice.mana)) { continue; }
                // Equal choices must name the same physical source and face.
                // Reject those cheap mismatches before comparing the owned Action;
                // retain full equality for every remaining payload and future field.
                const auto same = [&choice](const Choice& prior)
                {
                    return prior.kind == Choice::Kind::Mana
                        && prior.mana.num == choice.mana.num
                        && prior.mana.color == choice.mana.color && prior == choice;
                };
                if (std::find_if(out.begin(), out.end(), same) == out.end())
                {
                    out.push_back(std::move(choice));
                    if (enough()) { return RankedUpkeepResponses(std::move(out)); }
                }
            }
        }
    }
    return RankedUpkeepResponses(std::move(out));
}

// Is `choice` exactly menu[choice.menu_rank] of this board's menu? Only the entries up to that rank are built.
inline bool UpkeepChoiceOnMenu(const GameState& state, const UpkeepResponseChoice& choice,
    UpkeepResponseScript::Control control)
{
    if (choice.menu_rank < 0) { return false; }
    const auto rank = static_cast<std::size_t>(choice.menu_rank);
    const auto menu = CollectUpkeepResponses(state, control, rank + 1);
    const bool on_menu = rank < menu.size() && menu[rank] == choice;
    static const bool s_verify = EnvOn("MTG_UPKEEP_DRAWN_VERIFY");
    if (s_verify)
    {
        const auto full = CollectUpkeepResponses(state, control);
        if (on_menu != (rank < full.size() && full[rank] == choice))
        { throw std::logic_error("limited upkeep menu differs from the full menu"); }
    }
    return on_menu;
}

enum class UpkeepResponseResult { NeedChoice, Complete, Invalid };
// One already-validated choice. `last`: no further choice follows in this segment, so an
// empty-stack pass (or a lost game) completes it; otherwise either is Invalid. NeedChoice means
// the step applied and the window is still open. The caller owns rank/payload validation: the
// prefix runner below validates against a freshly collected menu; the main-preparation search
// applies a choice drawn from the menu of an identical board.
inline UpkeepResponseResult ApplyUpkeepResponseStep(GameState& state, GameEngine& game,
    const UpkeepResponseChoice& choice, bool last,
    UpkeepResponseScript::Control control = UpkeepResponseScript::Control::Explicit)
{
    using Kind = UpkeepResponseChoice::Kind;
    bool ok = false;
    switch (choice.kind)
    {
        case Kind::Count: return UpkeepResponseResult::Invalid; // cardinality sentinel is never a response
        case Kind::AttackTrigger:
            if (choice.waiting_trigger_index < 0
                || static_cast<std::size_t>(choice.waiting_trigger_index) >= state.waiting_declared_attack_triggers.size()
                || state.waiting_declared_attack_triggers[static_cast<std::size_t>(choice.waiting_trigger_index)] != choice.attack_trigger)
            { return UpkeepResponseResult::Invalid; }
            state.stack.push_back(choice.attack_trigger);
            state.waiting_declared_attack_triggers.erase(state.waiting_declared_attack_triggers.begin()
                + choice.waiting_trigger_index);
            ok = true; break;
        case Kind::SpellResolve:
        {
            if (state.stack.empty() || state.stack.back().type != StackEntry::EntryType::Spell)
            { return UpkeepResponseResult::Invalid; }
            auto& top = state.stack.back();
            const auto* def = CardDatabase::Instance().LookupCached(top.source);
            if (!def) { return UpkeepResponseResult::Invalid; }
            if (def->params.cast_scry > 0) { top.scry_pin=static_cast<std::int8_t>(choice.search_pin); }
            if (def->params.cast_reorder > 0) { top.ponder_keep.reset(); }
            const ScriptedPutBack pb(def->params.put_back_from_hand > 0 ? choice.search_pin : -1);
            const ScriptedReorder reorder(def->params.cast_reorder > 0 ? choice.search_pin : -1);
            const ScriptedLookTake take(def->params.dig_take > 0 ? choice.search_pin : -1);
            ok = game.PassUpkeepPriority(state);
            break;
        }
        case Kind::RingResolve:
        {
            if (state.stack.empty()) { return UpkeepResponseResult::Invalid; }
            auto& top = state.stack.back();
            if (top.trigger_kind != StackEntry::TriggerKind::RingTemptation
                && top.trigger_kind != StackEntry::TriggerKind::RingScry
                && top.trigger_kind != StackEntry::TriggerKind::RingAttackLoot) { return UpkeepResponseResult::Invalid; }
            top.tutor_target = top.trigger_kind == StackEntry::TriggerKind::RingAttackLoot
                ? std::to_string(choice.card_number) : "@R"+std::to_string(choice.card_number);
            top.scry_pin = static_cast<std::int8_t>(choice.search_pin);
            const int saved = state.scripted_legend_keep;
            if (choice.entry_pin > 0) { state.scripted_legend_keep = choice.entry_pin; }
            ok = game.PassUpkeepPriority(state);
            state.scripted_legend_keep = saved;
            break;
        }
        case Kind::Pass:
            if (state.stack.empty())
            { return last ? UpkeepResponseResult::Complete : UpkeepResponseResult::Invalid; }
            if (control == UpkeepResponseScript::Control::PaymentOwned)
            {
                const auto& top = state.stack.back();
                if (top.type == StackEntry::EntryType::Activated
                    && top.activation_kind == StackEntry::ActivationKind::UntapLand)
                {
                    const auto* def = CardDatabase::Instance().LookupCached(top.source);
                    const auto target = std::find_if(state.battlefield.begin(), state.battlefield.end(),
                        [&](const Permanent& p) { return p.card.m_number == top.activation_target_number; });
                    // Recheck at resolution; a changed subtype can make the
                    // selected untap fizzle, in which case banking is not free.
                    if (def && target != state.battlefield.end()
                        && LiteralUntapLandTargetLegal(state, *target, top.controller_index, *def)
                        && CanBankNativePreparationLand(state, top.activation_target_number)
                        && !BankNativePreparationLand(state, top.activation_target_number))
                    { return UpkeepResponseResult::Invalid; }
                }
            }
            ok = game.PassUpkeepPriority(state); break;
        case Kind::Spell: ok = game.AnnounceUpkeepSpell(state, choice.action); break;
        case Kind::Activation: ok = game.ActivateUpkeepResponse(state, choice.action); break;
        case Kind::Firebreath: ok = game.ActivateUpkeepFirebreath(state, choice.card_number); break;
        case Kind::Mana: ok = ApplyEnginePreTap(state, choice.mana).empty(); break;
        case Kind::MiracleAccept: ok = game.AnnounceUpkeepMiracle(state, choice.card_number); break;
        case Kind::MiracleDecline: ok = game.ChooseUpkeepMiracle(state, choice.card_number, false); break;
        case Kind::TutorResolve: ok = game.ResolveUpkeepTutor(state, choice.card_number, choice.action.tutor_target.str()); break;
        case Kind::LandSearch: ok = game.ResolveUpkeepLandSearch(state, choice.search_pin, choice.entry_pin, choice.shock_choice); break;
    }
    if (!ok) { return UpkeepResponseResult::Invalid; }
    if (!state.declared_attack_priority_numbers.empty())
    { RefreshDeclaredAttackMembership(state, state.active_player_index); }
    if (SelfHasLost(state) || OpponentHasLost(state))
    { return last ? UpkeepResponseResult::Complete : UpkeepResponseResult::Invalid; }
    return UpkeepResponseResult::NeedChoice;
}
// A prefix runner for the shared host. NeedChoice is an uncovered decision,
// never a scored state. The search can branch lazily on the returned owned menu;
// the viewer can return it to the human. There is no depth/width/sequence cap.
inline UpkeepResponseResult ApplyUpkeepResponsePrefix(GameState& state, GameEngine& game,
    const UpkeepResponseScript& script, std::vector<UpkeepResponseChoice>* next = nullptr,
    std::size_t* cursor = nullptr, bool segment_complete = false, bool next_first_only = false)
{
    if (!GameEngine::OwnedResponseWindow(state))
    { return UpkeepResponseResult::Invalid; }
    if (cursor && *cursor > script.choices.size()) { return UpkeepResponseResult::Invalid; }
    for (std::size_t i = cursor ? *cursor : 0; i < script.choices.size(); ++i)
    {
        const auto& choice = script.choices[i];
        if (!UpkeepChoiceOnMenu(state, choice, script.control)) { return UpkeepResponseResult::Invalid; }
        if (cursor) { *cursor = i + 1; } // nested observers see the exact remaining prefix
        const bool last = i + 1 == script.choices.size();
        // segment_complete lets an empty-stack pass close a segment mid-script; a lost game still
        // requires the last choice.
        const bool pass_closes = segment_complete && choice.kind == UpkeepResponseChoice::Kind::Pass
            && state.stack.empty();
        const auto step = ApplyUpkeepResponseStep(state, game, choice, last || pass_closes, script.control);
        if (step != UpkeepResponseResult::NeedChoice) { return step; }
    }
    if (next) { *next = CollectUpkeepResponses(state, script.control, next_first_only); }
    return UpkeepResponseResult::NeedChoice;
}

// ONE choice DRAWN from CollectUpkeepResponses(board, control) applied to `state`, an exact copy of that
// board, under the same context scope as the collection: the complete one-choice script. Equal to
// ApplyUpkeepResponsePrefix(state, game, {{choice}, control}) by construction. The prefix runner opens with
// OwnedResponseWindow (true: the menu is non-empty only in an owned window) and re-collects the menu to check
// menu[rank] == choice (true: the same pure function of the same board), then takes this exact step with
// last = true. A searcher that loops over its menu therefore paid one full re-collection PER CHILD -- O(M^2)
// in the menu width M. With a stolen Thrumming Stone the menu holds every ripple-pin spell variant, and
// the re-collections (vectors large enough for jemalloc's oversize arena, >= 8 MiB, whose pages go straight
// back to the kernel on free) made Triple s2216192 gi191 spend 1,432 s in the kernel on 946M page faults (docs/design/
// triple-preparation-branching-20261218-claude.md). The main-preparation search already applies a drawn choice
// this way (ApplyUpkeepResponseStep, same argument). MTG_UPKEEP_DRAWN_VERIFY=1 (default OFF; diagnostic)
// re-collects and throws on a mismatch, i.e. it runs the old validation and checks the argument above.
inline UpkeepResponseResult ApplyDrawnUpkeepResponse(GameState& state, GameEngine& game,
    const UpkeepResponseChoice& choice, UpkeepResponseScript::Control control)
{
    static const bool s_verify = EnvOn("MTG_UPKEEP_DRAWN_VERIFY");
    if (s_verify)
    {
        if (!GameEngine::OwnedResponseWindow(state))
        { throw std::logic_error("drawn upkeep response: not an owned window"); }
        const auto menu = CollectUpkeepResponses(state, control);
        if (choice.menu_rank < 0 || static_cast<std::size_t>(choice.menu_rank) >= menu.size()
            || menu[static_cast<std::size_t>(choice.menu_rank)] != choice)
        { throw std::logic_error("drawn upkeep response: not drawn from this board's menu"); }
    }
    return ApplyUpkeepResponseStep(state, game, choice, true, control);
}

// HUMAN PRIORITY MENUS OFFER ONLY WHAT THE REAL STEP CAN ANNOUNCE (Cantrips Claude-play sweep 2026-12-27, flag 1).
// CollectUpkeepResponses' Spell section is a priority-only CollectActions, which does not certify payment
// (UpkeepSpellOptions checks the pool only for Comet Storm), so an upkeep / in-response window listed Lightning
// Bolt with no land, Brainstorm with only {R} floating, and so on. Picking one made the real step Invalid and the
// replay died ("uncovered or invalid upkeep response sequence", "uncovered human main priority decision").
// The test is the real step itself: ApplyUpkeepResponseStep (AnnounceUpkeepSpell -> CastPrioritySpell, the
// ordinary cast and payer; ActivateUpkeepResponse for an activation) on a COPY, every play hook quiet (no prompt,
// no event, no drop report), with a logger-less caster -- the UpkeepFirebreathOptions / PrepareHumanCommit trial
// pattern. So a {U} the payer can still reach (MTG_PREPAY_WILD_DEFER moving an earlier generic pip off a blue
// unit) is offered, and a cast the payer refuses is not. Only Spell and Activation entries carry a payment;
// every other entry is returned as is.
// HUMAN PLAY ONLY: applied where a human chooser is about to see the menu (g_play_upkeep_response_chooser), never
// in autonomous play or inside a search, so batch play is byte-identical. The survivors KEEP their menu_rank (the
// full menu's ordinal), so a re-collecting validator (ApplyUpkeepResponsePrefix) still matches them; only the
// human-facing index (the vector position) is compacted.
inline bool HumanPriorityChoiceAnnounceable(const GameState& state, const UpkeepResponseChoice& choice,
                                            UpkeepResponseScript::Control control)
{
    using Kind = UpkeepResponseChoice::Kind;
    if (choice.kind != Kind::Spell && choice.kind != Kind::Activation) { return true; }
    GameState trial = state;
    struct DredgeTrialGuard
    {
        DredgeChooser* saved = g_dredge_chooser;
        DredgeTrialGuard() { g_dredge_chooser = nullptr; }
        ~DredgeTrialGuard() { g_dredge_chooser = saved; }
    } dredge_guard;
    ComboOffApplyPause co_quiet;
    RevealLogPause quiet;
    std::vector<std::string> drops, reasons;
    PlayDropSinkScope drop_scope(&drops, &reasons);
    AIEngine caster(MulliganProfile::DefaultProfile(), 0);
    GameEngine engine(caster);
    return ApplyUpkeepResponseStep(trial, engine, choice, /*last=*/true, control) != UpkeepResponseResult::Invalid;
}
inline std::vector<UpkeepResponseChoice> HumanPriorityOffer(const GameState& state,
    std::vector<UpkeepResponseChoice> menu, UpkeepResponseScript::Control control)
{
    std::erase_if(menu, [&](const UpkeepResponseChoice& choice)
    { return !HumanPriorityChoiceAnnounceable(state, choice, control); });
    return menu;
}

// Discovery is tied to one crossing board. Copies/nested forecasts cannot publish
// their menus into an enclosing crossing's first uncovered choice.
struct UpkeepResponseProbe
{
    const GameState* target = nullptr;
    std::vector<UpkeepResponseChoice>* first_offer = nullptr;
    bool* invalid = nullptr;
    // The script cursor at which the response window now open on `target` started (RunUpkeepResponses writes it on
    // entry). Choices before it closed earlier windows of the same crossing; see nativepriorityfold.
    std::size_t* window_start = nullptr;
};
inline thread_local UpkeepResponseProbe g_upkeep_response_probe;

// A terminal crossing cannot certify a forecast suffix which it never used.
inline bool ResponseCrossingConsumed(const GameState& state)
{
    if (state.scripted_upkeep_responses
        && state.upkeep_response_cursor != state.scripted_upkeep_responses->choices.size())
    {
        if (g_upkeep_response_probe.target == &state && g_upkeep_response_probe.invalid)
        { *g_upkeep_response_probe.invalid = true; }
        return false;
    }
    return true;
}

inline bool HasTriadUpkeepSource(const GameState& state)
{
    if (!state.triad_rules_observable) { return false; }
    for (const auto& source : state.battlefield)
    {
        if (source.controller_index != state.active_player_index || source.def_absent || source.pay_sac_eaten) { continue; }
        const auto* def = CardDatabase::Instance().LookupCached(source.card);
        if (def && def->params.upkeep_triad_exile_free_play) { return true; }
    }
    return false;
}
// The owned host can win with burn or a cast payoff before drawing. General
// non-owned pre-draw timing needs its own banking model; do not open it here.
inline bool HasPreDrawLibraryInstant(const GameState& state)
{
    if (!state.HasOwnedStackRules()) { return false; }
    for (const Card& card : state.ActivePlayer().hand)
    {
        const auto* def = CardDatabase::Instance().LookupCached(card);
        if (def && def->card.IsInstant()) { return true; }
    }
    return false;
}
inline bool HasTriadPriorityWindow(const GameState& state)
{
    if (state.scripted_upkeep_responses || HasPreDrawLibraryInstant(state)) { return true; }
    // Braid of Fire makes mana that can only be spent before this upkeep ends.
    // The existing owned priority menu searches instant casts and exposes them
    // to the viewer; open it even when no Triad trigger is on the stack.
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index || p.def_absent) { continue; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(p.card);
        if (def && def->params.cumulative_upkeep_add_red > 0) { return true; }
    }
    return std::any_of(state.stack.begin(),state.stack.end(),[](const auto& entry)
    { return entry.type == StackEntry::EntryType::Triggered
          && (entry.trigger_kind == StackEntry::TriggerKind::UpkeepTriad
              || entry.trigger_kind == StackEntry::TriggerKind::NextTurnUpkeepDraw); });
}

// Cleanup is one segment of the owned crossing stream. Its empty-stack pass
// advances the cursor; the final upkeep window owns exact stream closure.
inline bool RunUpkeepResponses(GameState& state, GameEngine& game, bool allow_provider_default,
                               bool preserve_crossing_suffix = false)
{
    if (g_upkeep_response_probe.target == &state && g_upkeep_response_probe.window_start)
    { *g_upkeep_response_probe.window_start = state.upkeep_response_cursor; }
    UpkeepResponseScript empty;
    if (allow_provider_default) { empty.control = UpkeepResponseScript::Control::PaymentOwned; }
    const auto control = state.scripted_upkeep_responses
        ? state.scripted_upkeep_responses->control : empty.control;
    std::vector<UpkeepResponseChoice> offer;
    // The provider default beyond the searched window reads only menu[0] (DefaultUpkeepResponseTakesFirst), so its
    // offers are built first_only. A human chooser and the search's first-offer probe get the whole menu.
    const bool first_only = !g_play_upkeep_response_chooser && allow_provider_default
        && !(g_upkeep_response_probe.target == &state && g_upkeep_response_probe.first_offer)
        && ResolveProvider(state).DefaultUpkeepResponseTakesFirst();
    const auto result = ApplyUpkeepResponsePrefix(state, game,
        state.scripted_upkeep_responses ? *state.scripted_upkeep_responses : empty,
        &offer, &state.upkeep_response_cursor, preserve_crossing_suffix, first_only);
    if (result == UpkeepResponseResult::Invalid)
    {
        if (g_upkeep_response_probe.target == &state && g_upkeep_response_probe.invalid)
        { *g_upkeep_response_probe.invalid = true; }
        return false;
    }
    if (result == UpkeepResponseResult::NeedChoice)
    {
        if (g_upkeep_response_probe.target == &state && g_upkeep_response_probe.first_offer)
        { *g_upkeep_response_probe.first_offer = std::move(offer); return false; }
        if (!g_play_upkeep_response_chooser && !allow_provider_default) { return false; }
        // A human sees only the entries the real step can announce (HumanPriorityOffer; human play only).
        if (g_play_upkeep_response_chooser) { offer = HumanPriorityOffer(state, std::move(offer), control); }
        // Explicit human selection or the provider policy beyond the searched window.
        // No width/sequence cap and no fallback choice in a searched crossing.
        for (;;)
        {
            const int rank = g_play_upkeep_response_chooser
                ? (*g_play_upkeep_response_chooser)(state, offer)
                : ResolveProvider(state).DefaultUpkeepResponse(state, offer);
            if (rank < 0 || static_cast<std::size_t>(rank) >= offer.size()) { return false; }
            // `offer` is this board's menu under `control` (collected just above, or after the previous step), so
            // the choice is DRAWN from it: ApplyDrawnUpkeepResponse is the one-choice prefix minus its re-collection
            // (see its comment). The prefix runner used to collect the menu twice per step here, once to re-validate
            // and once for the next offer; Triple 2HG s2008 gi6 spent ~25% of the game in these collections.
            const auto step = ApplyDrawnUpkeepResponse(state, game, offer[static_cast<std::size_t>(rank)], control);
            if (step == UpkeepResponseResult::Invalid) { return false; }
            if (step == UpkeepResponseResult::Complete) { break; }
            offer = CollectUpkeepResponses(state, control, first_only);
            if (g_play_upkeep_response_chooser) { offer = HumanPriorityOffer(state, std::move(offer), control); }
        }
    }
    if (!preserve_crossing_suffix)
    {
        state.scripted_upkeep_responses = {};
        state.upkeep_response_cursor = 0;
        state.scripted_upkeep_tutor = -1;
    }
    return true;
}
