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

// P9 HOOK (Dawn Charm's "Regenerate target creature"), WIRED at the control-deck pre-merge: the mode's resolution is
// P9's GrantRegenShield (+1 shield on the target, consumed at the destroy / lethal-damage chokepoints, CR 701.15), so
// the mode is offered.
inline constexpr bool kModalRegenerateWired = true;
inline void ModalGrantRegenShield(GameState& state, int bf_index)
{
    if (bf_index < 0 || bf_index >= static_cast<int>(state.battlefield.size())) { return; }
    (void)GrantRegenShield(state, state.battlefield[static_cast<std::size_t>(bf_index)].card.m_number);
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
        // W1-6 Drown in Dreams' {X} modes: both players are legal targets; WHICH X each takes is the cast's X axis
        // (CollectActions' modal-X branch: DrawXCandidates / MillXCandidates per target restrict there, so an X set
        // that is empty for a target simply emits no variant for it).
        case ModalMode::TargetPlayerDrawsX:
        case ModalMode::TargetPlayerMillsX:
            out.push_back(0);
            out.push_back(1);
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
            case ModalMode::DestroyAllArtifacts: out += "destroy all artifacts"; break;          // Austere Command
            case ModalMode::DestroyAllEnchantments: out += "destroy all enchantments"; break;
            case ModalMode::DestroyAllCreaturesMvLe3: out += "destroy all creatures with MV 3 or less"; break;
            case ModalMode::DestroyAllCreaturesMvGe4: out += "destroy all creatures with MV 4 or greater"; break;
            case ModalMode::TargetPlayerDrawsX:   // W1-6 (X is the cast's, shown with it)
                out += (t == 1 ? std::string("opponent draws X") : std::string("you draw X"));
                break;
            case ModalMode::TargetPlayerMillsX:
                out += (t == 1 ? std::string("opponent mills ") : std::string("you mill "))
                     + (def.params.modal_mill_x_multiplier > 1 ? std::to_string(def.params.modal_mill_x_multiplier) : std::string())
                     + "X";
                break;
        }
    }
    return out;
}

// Farewell's exile modes. ONE copy (control-deck pre-merge): P2's ResolveExileAllModes (SpellEffects.h) holds the
// bodies -- live types through DestroyAllMatches, the same predicates this port used -- and these two entry points
// delegate one mode at a time, so ResolveModalSpell keeps its printed order (each mode reads the board the one before
// left). Exile, so indestructible / regeneration do not help, tokens cease to exist, leave triggers fire through
// ResolveCastTriggerTargets' exile route.
inline void ModalExileAllOfType(GameState& state, int controller, const std::string& src, ModalMode m)
{
    const std::uint8_t bit = m == ModalMode::ExileAllArtifacts    ? kExileAllArtifacts
                           : m == ModalMode::ExileAllCreatures    ? kExileAllCreatures
                           : m == ModalMode::ExileAllEnchantments ? kExileAllEnchantments
                                                                  : std::uint8_t{0};
    if (bit != 0) { ResolveExileAllModes(state, controller, src, bit); }
}
inline void ModalExileAllGraveyards(GameState& state)
{
    ResolveExileAllModes(state, /*controller=*/0, std::string(), kExileAllGraveyards);   // touches no permanent
}

// AUSTERE COMMAND's destroy-all modes (Indestructible Control, 2026-12-28). Does mode `m` take permanent `q` as it
// resolves? Live types through DestroyAllMatches (an animated land / a Tezzeret-animated artifact is a creature, under
// Enchanted Evening every permanent is an enchantment). The MV cut is the PERMANENT's mana value (CR 202.3: a token
// that is not a copy and a land have MV 0 -- a Tezzeret 4/4 Darksteel Citadel is a creature with MV 0, taken by the
// "3 or less" mode if it were not indestructible; a token copy has its original's MV, carried on the copy's card).
inline bool ModalDestroyAllTakes(const GameState& state, const Permanent& q, ModalMode m)
{
    switch (m)
    {
        case ModalMode::DestroyAllArtifacts: return DestroyAllMatches(state, q, CardParams::kDestroyAllArtifact);
        case ModalMode::DestroyAllEnchantments: return DestroyAllMatches(state, q, CardParams::kDestroyAllEnchantment);
        case ModalMode::DestroyAllCreaturesMvLe3:
        case ModalMode::DestroyAllCreaturesMvGe4:
        {
            if (!DestroyAllMatches(state, q, CardParams::kDestroyAllCreature)) { return false; }
            const int mv = q.card.m_mana_cost.ManaValue();
            return m == ModalMode::DestroyAllCreaturesMvLe3 ? mv <= 3 : mv >= 4;
        }
        default: return false;
    }
}
// One destroy-all mode: one simultaneous destroy (CR 701.7) of every permanent it takes, both sides, through P2's
// DestroyAllTogether (indestructible read for every permanent before any leaves; regeneration allowed -- Austere
// does not say "can't be regenerated"). Modes apply in printed order, each reading the board the one before left
// (an artifact creature destroyed by "destroy all artifacts" is gone before a creature mode reads the board).
inline int ModalDestroyAllOfMode(GameState& state, int controller, const std::string& src, ModalMode m)
{
    std::vector<int> nums;
    for (const Permanent& q : state.battlefield)
    {
        if (ModalDestroyAllTakes(state, q, m)) { nums.push_back(q.card.m_number); }
    }
    const bool creatures = m == ModalMode::DestroyAllCreaturesMvLe3 || m == ModalMode::DestroyAllCreaturesMvGe4;
    return DestroyAllTogether(state, controller, nums, src, /*cant_regenerate=*/false,
                              creatures ? "creature(s)" : "permanent(s)");
}
// Does `plan` choose a destroy-all mode?
inline bool ModalPlanDestroysAll(const CardDefinition& def, const ModalPlan& plan)
{
    for (std::size_t i = 0; i < def.params.modal_modes.size(); ++i)
    {
        if (plan.Has(static_cast<int>(i)) && ModalModeDestroysAll(def.params.modal_modes[i])) { return true; }
    }
    return false;
}
// THE PRE-FLOAT AXIS for a modal destroy-all (P2's "DF" / "DN", SpellEffects.h "THE PRE-FLOAT AXIS"): the untapped
// mana sources of `controller` that some chosen destroy mode would take (indestructible ones stay, so they are not
// doomed: a Darksteel Citadel keeps its mana for later). Read on the board as the spell would resolve -- for the
// emission gate (empty = no NO-FLOAT twin) and for the FLOAT resolution. A source taken by any chosen mode is doomed
// (an earlier mode can only remove permanents, never save one).
inline std::vector<int> ModalDestroyAllDoomedOwnSources(const GameState& state, int controller,
                                                        const CardDefinition& def, const ModalPlan& plan)
{
    std::vector<int> out;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller || p.tapped || p.def_absent || DestroyLeavesInPlace(state, p)) { continue; }
        bool taken = false;
        for (std::size_t i = 0; i < def.params.modal_modes.size() && !taken; ++i)
        {
            if (!plan.Has(static_cast<int>(i)) || !ModalModeDestroysAll(def.params.modal_modes[i])) { continue; }
            taken = ModalDestroyAllTakes(state, p, def.params.modal_modes[i]);
        }
        if (!taken) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || d->params.produces.empty()) { continue; }
        out.push_back(p.card.m_number);
    }
    return out;
}
// Both worlds call this IMMEDIATELY BEFORE ResolveModalSpell (EffectHandler's modal branch, TurnSolver apply_one):
// with a destroy-all mode chosen, FLOAT ("DF", or unpinned -- beyond the horizon, the playout policy) taps every
// doomed untapped source of ours into the float through g_lock_prefloat_hook (the payer's own pre-tap route); NO-FLOAT
// ("DN") leaves them. The sound all-or-none fold of P2 (integration plan section 8). An empty plan resolves the
// default plan (ResolveModalSpell's unpinned route), so this reads the same default.
inline void ModalDestroyAllPrefloat(GameState& state, int controller, const CardDefinition& def,
                                    const ModalPlan& plan_in, const std::string& pin)
{
    if (!def.params.modal_destroy_all || g_lock_prefloat_hook == nullptr) { return; }
    bool flt = true;   // unpinned: beyond the horizon (the playout policy) -- a doomed source's mana is free
    DestroyAllPinFloat(pin, flt);
    if (!flt) { return; }
    const ModalPlan plan = plan_in.Empty() ? ModalDefaultPlan(state, def, controller) : plan_in;
    if (!ModalPlanDestroysAll(def, plan)) { return; }
    // Tezzeret's -6 emblem: a doomed artifact source tapped for the float becomes tapped (see ResolveDestroyAll).
    const std::vector<int> art_before = ArtifactTapEmblemBefore(state, controller);
    for (int num : ModalDestroyAllDoomedOwnSources(state, controller, def, plan)) { g_lock_prefloat_hook(state, controller, num); }
    ResolveArtifactTapEmblemTaps(state, controller, art_before);
}

// Is a chosen targeted mode's target still legal at resolution (CR 608.2b)? Counter modes are the duel driver's (it
// moves the countered object), so they count as legal here; a player target is always legal.
inline bool ModalTargetStillLegal(const GameState& s, const CardDefinition& def, int i, const ModalPlan& p,
                                  int controller)
{
    const ModalMode m = def.params.modal_modes[static_cast<std::size_t>(i)];
    if (ModalModeCounters(m) || m == ModalMode::TargetPlayerDraws
        || m == ModalMode::TargetPlayerDrawsX || m == ModalMode::TargetPlayerMillsX) { return true; }   // a player
    const int bi = ModalBfIndexOf(s, p.tgt[static_cast<std::size_t>(i)]);
    return bi >= 0 && ModalPermanentTargetLegal(s, def, m, controller, s.battlefield[static_cast<std::size_t>(bi)]);
}

// THE ONE RESOLVER (design 8.2): the executor (EffectHandler) and the rollout (apply_one) both call this with the
// cast's plan. Printed order (CR 700.2 / 608.2c); each targeted mode re-checks its target (608.2b: an illegal one does
// nothing); if EVERY target is illegal the spell does nothing at all (no untargeted mode either). Counter modes are a
// no-op here (goldfish: never chosen; duel: the driver's move). `which` = the modes to apply (the duel splits a plan
// across its two states; the engine passes all). `x` (W1-6) = the cast's X for the {X} modes (Drown in Dreams); both
// engine callers pass the cast's chosen_x, and 0 (the default) leaves an {X} mode doing nothing (CR 107.3).
inline void ResolveModalSpell(GameState& state, int controller, const CardDefinition& def, const ModalPlan& plan_in,
                              const std::string& src, unsigned which = 0xFFu, int x = 0)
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
            case ModalMode::TargetPlayerDrawsX:
                // W1-6 Drown in Dreams: the caster draws X (an over-draw loses, TrickDraw's MarkLostOnDraw), or the
                // opponent's forced draw (the deck-out kill) -- TargetPlayerDraws' two bodies at the cast's X.
                if (x > 0)
                {
                    if (t == 0) { TrickDraw(state, controller, x); }
                    else { opponentdeck::ForcedDraw(state, x); }
                }
                break;
            case ModalMode::TargetPlayerMillsX:
                // W1-6 Drown in Dreams: "mills twice X" -- the shared MillPlayerLibrary (the opponent's mill through
                // opponentdeck::MillToGraveyard: an emptied library is their deck-out at the next draw).
                if (x > 0)
                {
                    const int who = t == 0 ? controller : 1 - controller;
                    const int milled = MillPlayerLibrary(state, who, x * def.params.modal_mill_x_multiplier);
                    if (g_play_event_sink && !g_tap_speculating)
                    {
                        EmitPlayEvent(state.turn_number, "trigger",
                                      src + ": " + (t == 0 ? std::string("you mill ") : std::string("the opponent mills "))
                                      + std::to_string(milled));
                    }
                }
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
                const int qi = ModalBfIndexOf(state, t);
                if (state.battlefield[static_cast<std::size_t>(qi)].controller_index == controller) { break; }
                // W3-CC: through the one control-change core (SpellEffects.h ApplyControlChange: sickness by control,
                // skip_next_untap cleared, no untap; in a duel the taken projection is hydrated, our own lent card
                // taken back is ours again).
                ApplyControlChange(state, qi, controller, /*untap=*/false);
                const Permanent& q = state.battlefield[static_cast<std::size_t>(qi)];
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
            case ModalMode::DestroyAllArtifacts:        // Austere Command (untargeted, both sides)
            case ModalMode::DestroyAllEnchantments:
            case ModalMode::DestroyAllCreaturesMvLe3:
            case ModalMode::DestroyAllCreaturesMvGe4:
                (void)ModalDestroyAllOfMode(state, controller, src, m);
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
