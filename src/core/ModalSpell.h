#pragma once
// P4 (control decks, = R6; docs/design/duel-control-response-architecture.md section 8): THE MODAL MODE-MASK --
// ONE variant enumerator and ONE resolver for every "choose one / two / one or more" card with distinct modes
// (CardParams::modal_modes): Cryptic Command, Archmage's Charm, Sublime Epiphany, Dawn Charm, Promise of Power,
// Farewell. The data half (ModalMode, ModalPlan) is core/ModalPlan.h.
//
// WHO CALLS WHAT (lockstep):
//   * TurnSolver::CollectActions emits one CastFromHand variant per plan EnumerateModalPlans returns (shared
//     hand_index: mutually exclusive), Action::modal = the plan; the plan rides CastRiders into the rollout's apply_one
//     and the executor's StackEntry::modal, and BOTH resolve it through ResolveModalSpell -- the same body.
//   * The duel menus (OpponentResponses.cpp, ModalOptions / the modal answers) enumerate with a ModalCtx describing the
//     window's object, and split each plan into the option's closures (resolve / resolve_own / counter).
//
// NO GREEDY PICK: every legal subset and every legal per-mode target is its own variant; the provider may only ORDER
// (and, behind default-OFF levers with the USER's agreement, restrict -- none exists yet). The only folds here are
// SOUND (design 8.3, default ON, search only -- human play is offered every legal plan):
//   1. target identity: permanents identical in full state are one target (CastTriggerTargetFoldKey; never by name);
//   2. a mode with no legal target is not choosable (CR 601.2c / 700.2 -- the rule, not a prune);
//   3. a counter mode against an UNCOUNTERABLE spell does nothing, so {C} + rest == rest wherever rest is itself a
//      legal subset (dropped); and {C, Y} == {T, Y} when Cryptic's tap is provably a no-op at resolution;
//   4. outcome identity: a mode whose target an EARLIER mode of the same plan removes (Sublime: bounce X, then copy X
//      -- CR 608.2b, the copy does nothing) is identical to the plan without it, when that plan is a legal subset;
//   5. a steal of a permanent the caster already controls changes nothing; dropped when the card's always-legal
//      self draw dominates it (TargetPlayerDraws and a library that covers the draw).
// No cap on the subset count (they are small: Sublime's worst is 31 masks before targets). At a finite budget the
// width is the search's to price; at unlimited budget every plan is admitted.
#include "SpellEffects.h"
#include "ModalPlan.h"

#include <algorithm>
#include <string>
#include <vector>

// P9 HOOK (Dawn Charm's "Regenerate target creature"): the regeneration SHIELD state (Permanent shield, consumed at
// the destroy / lethal-damage chokepoints) is package P9's, written on another base. Until it is integrated the mode
// has no effect to resolve, so it is NOT offered (a variant that does nothing would be a lie the search could pick).
// The integrator flips this to true and fills ModalGrantRegenShield below with P9's shield grant. Stated in Dawn
// Charm's oracle bracket as PROVISIONAL.
inline constexpr bool kModalRegenerateWired = false;
inline void ModalGrantRegenShield(GameState& state, int bf_index)
{
    (void)state;
    (void)bf_index;   // P9: ++state.battlefield[bf_index].<regen shield>  (see the note above)
}

// What the window offers the counter modes, and the duel's target restrictions. Default = our own turn / goldfish:
// no opposing object on the stack, so every counter mode has no legal target (CR 601.2c -- faithful, not a deferral).
struct ModalCtx
{
    int  controller = 0;                 // the caster's player index in the state enumerated on
    bool human = false;                  // human play: every legal plan, no search folds
    bool opp_draw = false;               // TargetPlayerDraws may target the opponent (provider-admitted; human: true)
    bool spell_target = false;           // an opposing spell is the window's object (CounterSpell's target)
    bool spell_uncounterable = false;    // ...and it can't be countered (a legal target; the mode does nothing)
    bool spell_targets_caster = false;   // ...and it targets the caster as a player (CounterSpellThatTargetsYou)
    bool ability_target = false;         // an opposing ability object (CounterAbility): none until the S1/G1 points
    unsigned bounce_sides = 3;           // bit 0: the caster's permanents, bit 1: the opponent's (duel: opponent only)
    bool allow_steal = true;             // the duel: false (a control change does not cross the channel yet: C8)
    bool allow_copy = true;
    bool opp_can_add_creature = true;    // rule 3's Cryptic tap fold: could the opponent add a creature before the
                                         // spell resolves? (true = not provable; the fold stays off)
};

// The card's index of the first mode of kind `m`, -1 if it has none.
inline int ModalModeIndex(const CardDefinition& def, ModalMode m)
{
    for (std::size_t i = 0; i < def.params.modal_modes.size(); ++i)
    { if (def.params.modal_modes[i] == m) { return static_cast<int>(i); } }
    return -1;
}

inline int ModalBfIndexOf(const GameState& s, int number)
{
    if (number <= 0) { return -1; }
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}

// Is permanent `p` a legal target of mode `m` for `controller` right now (cast time AND resolution, CR 608.2b)?
inline bool ModalPermanentTargetLegal(const GameState& s, const CardDefinition& def, ModalMode m, int controller,
                                      const Permanent& p)
{
    if (!SpellCanTargetPermanent(s, controller, p)) { return false; }
    switch (m)
    {
        case ModalMode::BouncePermanent: return true;
        case ModalMode::BounceNonland: return !p.card.IsLand();
        case ModalMode::TokenCopyOwnCreature:
            return p.controller_index == controller && (p.card.IsCreature() || p.is_animated);
        case ModalMode::GainControlNonlandMvLe:
            return !p.card.IsLand() && def.params.modal_steal_max_mv >= 0
                && p.card.m_mana_cost.ManaValue() <= def.params.modal_steal_max_mv;
        case ModalMode::RegenerateTargetCreature: return p.card.IsCreature() || p.is_animated;
        default: return false;
    }
}

// The legal target values of mode i (ModalPlan::tgt encoding); {0} for an untargeted mode; empty = not choosable.
inline std::vector<int> ModalModeTargets(const GameState& s, const CardDefinition& def, int i, const ModalCtx& c)
{
    const ModalMode m = def.params.modal_modes[static_cast<std::size_t>(i)];
    std::vector<int> out;
    switch (m)
    {
        case ModalMode::CounterSpell:
            if (c.spell_target) { out.push_back(0); }
            return out;
        case ModalMode::CounterSpellThatTargetsYou:
            if (c.spell_target && c.spell_targets_caster) { out.push_back(0); }
            return out;
        case ModalMode::CounterAbility:
            if (c.ability_target) { out.push_back(0); }
            return out;
        case ModalMode::TargetPlayerDraws:
            out.push_back(0);
            if (c.opp_draw) { out.push_back(1); }
            return out;
        case ModalMode::RegenerateTargetCreature:
            if (!kModalRegenerateWired) { return out; }   // P9 hook (above)
            [[fallthrough]];
        case ModalMode::BouncePermanent:
        case ModalMode::BounceNonland:
        case ModalMode::TokenCopyOwnCreature:
        case ModalMode::GainControlNonlandMvLe:
        {
            if (m == ModalMode::TokenCopyOwnCreature && !c.allow_copy) { return out; }
            if (m == ModalMode::GainControlNonlandMvLe && !c.allow_steal) { return out; }
            // Rule 5: a steal of our own permanent is a no-op, dominated by the self draw while the library covers it.
            bool own_steal_dominated = false;
            if (m == ModalMode::GainControlNonlandMvLe && !c.human
                && ModalModeIndex(def, ModalMode::TargetPlayerDraws) >= 0)
            {
                own_steal_dominated = static_cast<int>(s.players[static_cast<std::size_t>(c.controller)].library.size())
                                      >= def.params.modal_target_player_draws;
            }
            std::vector<int> linked;
            if (!c.human) { LandfallTargetLinks(s, linked); }
            std::vector<std::uint64_t> keys;
            for (const Permanent& p : s.battlefield)
            {
                if (!ModalPermanentTargetLegal(s, def, m, c.controller, p)) { continue; }
                if (m == ModalMode::BouncePermanent || m == ModalMode::BounceNonland)
                {
                    const unsigned side = p.controller_index == c.controller ? 1u : 2u;
                    if ((c.bounce_sides & side) == 0) { continue; }
                }
                if (m == ModalMode::GainControlNonlandMvLe && p.controller_index == c.controller && own_steal_dominated)
                { continue; }
                if (!c.human)
                {
                    std::uint64_t k = 0;   // rule 1: identical permanents are one target
                    if (CastTriggerTargetFoldKey(s, p, k, &linked) && k != 0)
                    {
                        if (std::find(keys.begin(), keys.end(), k) != keys.end()) { continue; }
                        keys.push_back(k);
                    }
                }
                out.push_back(p.card.m_number);
            }
            return out;
        }
        default:
            out.push_back(0);   // untargeted
            return out;
    }
}

// Cryptic's tap mode is provably a no-op AT RESOLUTION (rule 3): the caster's opponents control no untapped creature
// (animated included) and nothing can add one before the spell resolves.
inline bool ModalTapInert(const GameState& s, const ModalCtx& c)
{
    if (c.opp_can_add_creature) { return false; }
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index != c.controller && (p.card.IsCreature() || p.is_animated) && !p.tapped) { return false; } }
    return true;
}

inline int ModalPopcount(unsigned m)
{
    int n = 0;
    for (; m != 0; m &= m - 1) { ++n; }
    return n;
}

// EVERY legal plan (design 8.2): subsets of size min..max whose chosen modes all have a legal target, times the
// per-mode target product, after the sound folds. ORDER (ordering only): plans holding a counter mode first, then by
// mask and target in enumeration order. An entwined face (modal_entwined) has exactly the all-modes subset.
inline void EnumerateModalPlans(const GameState& s, const CardDefinition& def, const ModalCtx& c,
                                std::vector<ModalPlan>& out)
{
    out.clear();
    const int n = static_cast<int>(def.params.modal_modes.size());
    if (n == 0 || n > kMaxModalModes) { return; }
    const int lo = def.params.modal_entwined ? n : def.params.modal_choose_min;
    const int hi = def.params.modal_entwined ? n : def.params.modal_choose_max;
    std::vector<std::vector<int>> cand(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) { cand[static_cast<std::size_t>(i)] = ModalModeTargets(s, def, i, c); }
    const int ci = ModalModeIndex(def, ModalMode::CounterSpell);
    const int ti = ModalModeIndex(def, ModalMode::TapAllOppCreatures);
    const bool c_noop = c.spell_target && c.spell_uncounterable;
    const bool t_noop = ti >= 0 && ModalTapInert(s, c);
    auto size_ok = [&](unsigned mask) { const int k = ModalPopcount(mask); return mask != 0 && k >= lo && k <= hi; };
    auto legal = [&](unsigned mask)
    {
        if (!size_ok(mask)) { return false; }
        for (int i = 0; i < n; ++i) { if ((mask & (1u << i)) != 0 && cand[static_cast<std::size_t>(i)].empty()) { return false; } }
        return true;
    };
    std::vector<ModalPlan> counters, rest;
    for (unsigned mask = 1; mask < (1u << n); ++mask)
    {
        if (!legal(mask)) { continue; }
        if (!c.human && ci >= 0 && c_noop && (mask & (1u << ci)) != 0)
        {
            // Rule 3: the uncounterable target makes C a no-op. Dropped when the rest is a legal plan; Cryptic's
            // {C, Y} also folds into {T, Y} when the tap is provably a no-op too.
            const unsigned without = mask & ~(1u << ci);
            if (legal(without)) { continue; }
            if (t_noop && (mask & (1u << ti)) == 0 && legal(without | (1u << ti))) { continue; }
        }
        // The per-mode target product (odometer over the chosen targeted modes).
        std::vector<int> modes;
        for (int i = 0; i < n; ++i) { if ((mask & (1u << i)) != 0) { modes.push_back(i); } }
        std::vector<std::size_t> pos(modes.size(), 0);
        while (true)
        {
            ModalPlan p;
            p.mask = static_cast<std::uint8_t>(mask);
            for (std::size_t k = 0; k < modes.size(); ++k)
            { p.tgt[static_cast<std::size_t>(modes[k])] = cand[static_cast<std::size_t>(modes[k])][pos[k]]; }
            // Rule 4: a later permanent mode aimed at what an earlier bounce removed does nothing.
            bool dup = false;
            if (!c.human)
            {
                for (std::size_t a = 0; a < modes.size() && !dup; ++a)
                {
                    const ModalMode ma = def.params.modal_modes[static_cast<std::size_t>(modes[a])];
                    if (ma != ModalMode::BouncePermanent && ma != ModalMode::BounceNonland) { continue; }
                    const int gone = p.tgt[static_cast<std::size_t>(modes[a])];
                    for (std::size_t b = a + 1; b < modes.size(); ++b)
                    {
                        const ModalMode mb = def.params.modal_modes[static_cast<std::size_t>(modes[b])];
                        const bool perm_mode = mb == ModalMode::TokenCopyOwnCreature
                                            || mb == ModalMode::GainControlNonlandMvLe
                                            || mb == ModalMode::RegenerateTargetCreature;
                        if (perm_mode && gone != 0 && p.tgt[static_cast<std::size_t>(modes[b])] == gone
                            && legal(mask & ~(1u << modes[b])))
                        { dup = true; break; }
                    }
                }
            }
            if (!dup)
            {
                bool has_counter = false;
                for (int i : modes)
                { if (ModalModeCounters(def.params.modal_modes[static_cast<std::size_t>(i)])) { has_counter = true; } }
                (has_counter ? counters : rest).push_back(p);
            }
            std::size_t k = 0;
            for (; k < modes.size(); ++k)
            {
                if (++pos[k] < cand[static_cast<std::size_t>(modes[k])].size()) { break; }
                pos[k] = 0;
            }
            if (k == modes.size()) { break; }
        }
    }
    out.reserve(counters.size() + rest.size());
    out.insert(out.end(), counters.begin(), counters.end());
    out.insert(out.end(), rest.begin(), rest.end());
}

// The all-modes plan an entwined face resolves when it arrives unpinned (every targeted mode at its first legal
// target), and the general unpinned default: the FIRST plan of EnumerateModalPlans (the provider's order). Reachable
// only from a cast route that does not fan the modes (a free / graveyard cast: package P5 owes the fan-out there);
// every hand cast carries its searched plan. This is the playout policy, never a choice inside the search window
// when the routes are complete.
inline ModalPlan ModalDefaultPlan(const GameState& s, const CardDefinition& def, int controller)
{
    ModalCtx c;
    c.controller = controller;
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s, def, c, plans);
    return plans.empty() ? ModalPlan{} : plans.front();
}

// A human-readable description of a plan ("counter target spell + draw a card", "return Forest to hand + ...").
inline std::string ModalPlanLabel(const GameState& s, const CardDefinition& def, const ModalPlan& p, int controller)
{
    auto name_of = [&](int num) -> std::string
    {
        const int i = ModalBfIndexOf(s, num);
        if (i < 0) { return "?"; }
        const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
        return (q.controller_index == controller ? std::string("your ") : std::string("opponent's "))
             + q.card.m_name.str();
    };
    std::string out;
    for (std::size_t i = 0; i < def.params.modal_modes.size(); ++i)
    {
        if (!p.Has(static_cast<int>(i))) { continue; }
        if (!out.empty()) { out += " + "; }
        const int t = p.tgt[i];
        switch (def.params.modal_modes[i])
        {
            case ModalMode::CounterSpell: out += "counter target spell"; break;
            case ModalMode::CounterSpellThatTargetsYou: out += "counter target spell that targets you"; break;
            case ModalMode::CounterAbility: out += "counter target ability"; break;
            case ModalMode::BouncePermanent:
            case ModalMode::BounceNonland: out += "return " + name_of(t) + " to its owner's hand"; break;
            case ModalMode::TapAllOppCreatures: out += "tap all opposing creatures"; break;
            case ModalMode::YouDraw: out += "draw " + std::to_string(def.params.modal_you_draw); break;
            case ModalMode::TargetPlayerDraws:
                out += (t == 1 ? std::string("opponent draws ") : std::string("you draw "))
                     + std::to_string(def.params.modal_target_player_draws);
                break;
            case ModalMode::TokenCopyOwnCreature: out += "token copy of " + name_of(t); break;
            case ModalMode::GainControlNonlandMvLe: out += "gain control of " + name_of(t); break;
            case ModalMode::PreventAllCombatDamage: out += "prevent all combat damage"; break;
            case ModalMode::RegenerateTargetCreature: out += "regenerate " + name_of(t); break;
            case ModalMode::DrawCardsLoseLife:
                out += "draw " + std::to_string(def.params.modal_draw_cards) + ", lose "
                     + std::to_string(def.params.modal_lose_life) + " life";
                break;
            case ModalMode::CreateTokenPtEqualsHandSize: out += "X/X token (X = hand size)"; break;
            case ModalMode::ExileAllArtifacts: out += "exile all artifacts"; break;
            case ModalMode::ExileAllCreatures: out += "exile all creatures"; break;
            case ModalMode::ExileAllEnchantments: out += "exile all enchantments"; break;
            case ModalMode::ExileAllGraveyards: out += "exile all graveyards"; break;
        }
    }
    return out;
}

// Farewell's exile modes (P2 wrote these bodies on wip/ctl-p2 as ResolveExileAllModes; PORTED here because this
// branch does not carry P2 -- the INTEGRATOR keeps ONE copy: this one calls the same primitives, so either may
// delegate to the other). Live types, both controllers; exile, so indestructible / regeneration do not help, tokens
// cease to exist, leave triggers fire through ResolveCastTriggerTargets' exile route.
inline void ModalExileAllOfType(GameState& state, int controller, const std::string& src, ModalMode m)
{
    std::vector<int> nums;
    for (const Permanent& p : state.battlefield)
    {
        const bool hit = (m == ModalMode::ExileAllCreatures && (p.card.IsCreature() || p.is_animated))
                      || (m == ModalMode::ExileAllArtifacts && p.card.HasType(CardType::Artifact))
                      || (m == ModalMode::ExileAllEnchantments && PermanentIsEnchantmentNow(p, state));
        if (hit) { nums.push_back(p.card.m_number); }
    }
    if (!nums.empty()) { ResolveCastTriggerTargets(state, controller, src, nums, /*destroy=*/false); }
}
inline void ModalExileAllGraveyards(GameState& state)
{
    for (Player& pl : state.players)
    {
        for (Card& c : pl.graveyard) { state.exile.push_back(std::move(c)); }
        pl.graveyard.clear();
        pl.gy_size_at_turn_start = 0;   // DESCEND's snapshot cannot point past the emptied zone (Worldfire's clamp)
    }
}

// Is a chosen targeted mode's target still legal at resolution (CR 608.2b)? Counter modes are the duel driver's (it
// moves the countered object), so they count as legal here; a player target is always legal.
inline bool ModalTargetStillLegal(const GameState& s, const CardDefinition& def, int i, const ModalPlan& p,
                                  int controller)
{
    const ModalMode m = def.params.modal_modes[static_cast<std::size_t>(i)];
    if (ModalModeCounters(m) || m == ModalMode::TargetPlayerDraws) { return true; }
    const int bi = ModalBfIndexOf(s, p.tgt[static_cast<std::size_t>(i)]);
    return bi >= 0 && ModalPermanentTargetLegal(s, def, m, controller, s.battlefield[static_cast<std::size_t>(bi)]);
}

// THE ONE RESOLVER (design 8.2): the executor (EffectHandler) and the rollout (apply_one) both call this with the
// cast's plan. Printed order (CR 700.2 / 608.2c); each targeted mode re-checks its target (608.2b: an illegal one does
// nothing); if EVERY target is illegal the spell does nothing at all (no untargeted mode either). Counter modes are a
// no-op here (goldfish: never chosen; duel: the driver's move). `which` = the modes to apply (the duel splits a plan
// across its two states; the engine passes all).
inline void ResolveModalSpell(GameState& state, int controller, const CardDefinition& def, const ModalPlan& plan_in,
                              const std::string& src, unsigned which = 0xFFu)
{
    const int n = static_cast<int>(def.params.modal_modes.size());
    if (n == 0) { return; }
    ModalPlan plan = plan_in;
    if (plan.Empty()) { plan = ModalDefaultPlan(state, def, controller); }   // unpinned route only (see above)
    if (plan.Empty()) { return; }
    bool any_target = false, any_legal = false;
    for (int i = 0; i < n; ++i)
    {
        if (!plan.Has(i) || !ModalModeTargeted(def.params.modal_modes[static_cast<std::size_t>(i)])) { continue; }
        any_target = true;
        if (ModalTargetStillLegal(state, def, i, plan, controller)) { any_legal = true; }
    }
    if (any_target && !any_legal)
    {
        if (g_play_event_sink && !g_tap_speculating)
        { EmitPlayEvent(state.turn_number, "trigger", src + ": every target is gone -- it does nothing"); }
        return;
    }
    bool bounced = false;
    for (int i = 0; i < n; ++i)
    {
        if (!plan.Has(i) || (which & (1u << i)) == 0) { continue; }
        const ModalMode m = def.params.modal_modes[static_cast<std::size_t>(i)];
        const int t = plan.tgt[static_cast<std::size_t>(i)];
        switch (m)
        {
            case ModalMode::CounterSpell:
            case ModalMode::CounterSpellThatTargetsYou:
            case ModalMode::CounterAbility:
                break;   // the duel driver's (Option::counter); never chosen off a window
            case ModalMode::BouncePermanent:
            case ModalMode::BounceNonland:
                if (ModalTargetStillLegal(state, def, i, plan, controller))
                {
                    (void)ReturnPermanentToOwnersHand(state, ModalBfIndexOf(state, t), src);
                    bounced = true;
                }
                break;
            case ModalMode::TapAllOppCreatures:
            {
                int k = 0;
                for (Permanent& p : state.battlefield)
                {
                    if (p.controller_index == controller || !(p.card.IsCreature() || p.is_animated) || p.tapped) { continue; }
                    p.tapped = true;
                    ++k;
                }
                if (g_play_event_sink && !g_tap_speculating)
                { EmitPlayEvent(state.turn_number, "trigger", src + ": taps " + std::to_string(k) + " opposing creature(s)"); }
                break;
            }
            case ModalMode::YouDraw:
                TrickDraw(state, controller, def.params.modal_you_draw);
                break;
            case ModalMode::TargetPlayerDraws:
                if (t == 0) { TrickDraw(state, controller, def.params.modal_target_player_draws); }
                else { opponentdeck::ForcedDraw(state, def.params.modal_target_player_draws); }
                break;
            case ModalMode::TokenCopyOwnCreature:
            {
                if (!ModalTargetStillLegal(state, def, i, plan, controller)) { break; }
                // Copiable values only (CR 707.2): the permanent's card (a copy's card is already what it copies).
                const Card src_card = state.battlefield[static_cast<std::size_t>(ModalBfIndexOf(state, t))].card;
                const int first_new = state.next_token_number;
                CreateTokenCopyOfCard(state, controller, src_card);
                // The token's OWN enter triggers (CR 603.6a). KNOWN GAP (stated): an enter trigger with a searched
                // sub-choice takes the provider's pick (no ETB pin on the copy yet) -- P5 pins Gearhulk / Snapcaster.
                for (int num = first_new; num < state.next_token_number; ++num)
                {
                    const int bi = ModalBfIndexOf(state, num);
                    if (bi < 0 || state.battlefield[static_cast<std::size_t>(bi)].card.m_name != src_card.m_name) { continue; }
                    FireOwnEtbTriggers(state, controller, bi, std::string(), -1);
                }
                break;
            }
            case ModalMode::GainControlNonlandMvLe:
            {
                if (!ModalTargetStillLegal(state, def, i, plan, controller)) { break; }
                // Permanent, no untap (Archmage's Charm; Kiora III untaps), owner unchanged, sick by control (CR 302.6).
                Permanent& q = state.battlefield[static_cast<std::size_t>(ModalBfIndexOf(state, t))];
                if (q.controller_index == controller) { break; }
                q.controller_index         = controller;
                q.gained_control_this_turn = true;
                q.skip_next_untap          = false;
                if (g_play_event_sink && !g_tap_speculating)
                { EmitPlayEvent(state.turn_number, "trigger", src + ": gains control of " + q.card.m_name.str()); }
                break;
            }
            case ModalMode::PreventAllCombatDamage:
                // CR 615.12: when damage can't be prevented this turn, the fog does nothing.
                if (!state.damage_cant_be_prevented_this_turn) { state.combat_damage_prevented_this_turn = true; }
                break;
            case ModalMode::RegenerateTargetCreature:
                if (ModalTargetStillLegal(state, def, i, plan, controller))
                { ModalGrantRegenShield(state, ModalBfIndexOf(state, t)); }   // P9 hook
                break;
            case ModalMode::DrawCardsLoseLife:
            {
                TrickDraw(state, controller, def.params.modal_draw_cards);
                const int life = def.params.modal_lose_life;
                Player& pl = state.players[static_cast<std::size_t>(controller)];
                if (life > 0 && !(state.own_death_live && pl.life <= 0))
                {
                    pl.life -= life;   // life LOSS (CR 119.3), not damage
                    if (g_play_event_sink && !g_tap_speculating)
                    { EmitPlayEvent(state.turn_number, "lifeloss", src + ": you lose " + std::to_string(life) + " life"); }
                    if (state.dmg_events_armed && controller == state.active_player_index) { dmgev::SbaCheckpoint(state); }
                }
                break;
            }
            case ModalMode::CreateTokenPtEqualsHandSize:
            {
                // X = cards in hand NOW (after an entwined draw), locked at creation (CR 608.2h); staged entries are
                // not in the hand. X = 0 makes a 0/0 that the SBA removes.
                int x = 0;
                for (const Card& h : state.players[static_cast<std::size_t>(controller)].hand) { if (!h.m_is_staged) { ++x; } }
                CreateToken(state, controller, x, x, def.params.modal_token_subtypes, def.params.modal_token_color,
                            def.params.modal_token_keywords);
                break;
            }
            case ModalMode::ExileAllArtifacts:
            case ModalMode::ExileAllCreatures:
            case ModalMode::ExileAllEnchantments:
                ModalExileAllOfType(state, controller, src, m);
                break;
            case ModalMode::ExileAllGraveyards:
                ModalExileAllGraveyards(state);
                break;
        }
    }
    if (bounced) { (void)SweepOrphanedAuras(state); }   // CR 704.5m after the last bounce (a safe point)
}

// ============================================================================================================
// P5 TORRENTIAL GEARHULK -- the shared recast decision. Both resolutions (the executor's
// EffectHandler::ResolveEtbGyFreeCast, the rollout's drain_etb_free_casts kGyRecast branch) and the plan-time post-pass
// (TurnSolver CollectActions, "#GH") read these, so the worlds agree by construction.
//
// The castable graveyard copies NOW: GyRecastCandidates (instants, no X, a legal target, SpellEffects.h) minus a modal
// instant with no legal plan (CR 601.2c: it cannot be cast).
inline std::vector<int> GyRecastCastableNow(const GameState& s, int controller)
{
    std::vector<int> out;
    const std::vector<Card>& gy = s.players[static_cast<std::size_t>(controller)].graveyard;
    for (int g : GyRecastCandidates(s, controller))
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(g)]);
        if (d == nullptr) { continue; }
        if (!d->params.modal_modes.empty())
        {
            ModalCtx c;
            c.controller = controller;
            std::vector<ModalPlan> plans;
            EnumerateModalPlans(s, *d, c, plans);
            if (plans.empty()) { continue; }
        }
        out.push_back(g);
    }
    return out;
}

// The recast the trigger makes, read off its pin against the LIVE graveyard:
//   * "GH||"         -> decline (gy_index -1, pinned).
//   * "GH|<name>|.." -> the most recent castable copy named <name> with the pinned plan (identical copies are one target:
//                       a sound identity fold). The name gone from the graveyard by resolution = the target is illegal,
//                       the trigger does nothing (CR 608.2b) -> gy_index -1.
//   * ""             -> the UNPINNED base (an instant that reaches the graveyard EARLIER IN THE SAME PLAN than the
//                       Gearhulk cast's enumeration saw: the Timeless Witness convention). The playout policy: the most
//                       recent castable copy, a modal one at ModalDefaultPlan; the caller still asks the provider's
//                       TakeFreeCast (and, in human play, the free-cast chooser). Beyond the window only, since every
//                       pick the enumeration could see is its own pinned variant.
struct GyRecastPick
{
    int gy_index = -1;
    ModalPlan plan;
    bool pinned = false;
};
inline GyRecastPick ResolveGyRecastPick(const GameState& s, int controller, const std::string& pin)
{
    GyRecastPick out;
    const std::vector<Card>& gy = s.players[static_cast<std::size_t>(controller)].graveyard;
    const std::vector<int> cands = GyRecastCastableNow(s, controller);
    if (pin.empty())
    {
        if (cands.empty()) { return out; }
        out.gy_index = cands.back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(out.gy_index)]);
        if (d != nullptr && !d->params.modal_modes.empty()) { out.plan = ModalDefaultPlan(s, *d, controller); }
        return out;
    }
    out.pinned = true;
    std::string name;
    ModalPlan mp;
    if (!DecodeGyRecastPin(pin, name, mp) || name.empty()) { return out; }
    for (auto it = cands.rbegin(); it != cands.rend(); ++it)
    {
        if (gy[static_cast<std::size_t>(*it)].m_name.str() != name) { continue; }
        out.gy_index = *it;
        const CardDefinition* d = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(*it)]);
        // A modal card always carries its plan (the post-pass pins one per plan); an empty one can only come from a
        // hand-built pin -- the default then, stated rather than resolving no modes.
        if (d != nullptr && !d->params.modal_modes.empty() && mp.Empty()) { mp = ModalDefaultPlan(s, *d, controller); }
        out.plan = mp;
        break;
    }
    return out;
}
