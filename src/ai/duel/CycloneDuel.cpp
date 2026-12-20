#include "CycloneDuel.h"
// Unpredictable Cyclone duel overrides (see CycloneDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

#include "../../core/GameLogger.h"
#include "../../core/SpellEffects.h"

#include <algorithm>

const char* CycloneDuel::DuelName() const { return "CycloneDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool CycloneDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Unpredictable Cyclone";
}

// ---- WP13: TOXIC DELUGE (USER ruling 2, 2026-12-06, verbatim in duel-audit-round2.md) --------------------------------
// "Toxic Deluge should indeed be unpruned with a real opponent." / "If they have no creatures, though, it can remain
// pruned." / "I wouldn't search X most of the time. Usually you just want to wipe everything on their end. The only
// counterexamples are cases where the life cost is heavy for less benefit, say if we need to pay a lot extra to kill
// one less-threatening creature or if our own creatures are at risk."
//
// The card's sweep is modelled (CardParams::pay_x_life_all_creatures_minus_x), so the duel casts it. A CAPABILITY; the
// goldfish CycloneProvider keeps the 2026-10-27 ruling (never cast), so goldfish Cyclone is byte-identical.
bool CycloneDuel::CastsModelledInertCard(const CardDefinition& def) const
{
    return def.params.pay_x_life_all_creatures_minus_x;
}

namespace
{
// Does anyone but `controller` control a creature (Opalescence-animated enchantments count: the type static makes them
// creatures; a man-land animated this turn counts too)?
bool OpposingCreature(const GameState& s, int controller)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller && (p.card.IsCreature() || p.is_animated)) { return true; }
    }
    return false;
}
}   // namespace

// Ruling 2's prune: the Deluge is not offered while the opponent controls no creature. Every other card keeps the
// goldfish provider's answer. A human Cyclone keeps the cast (the viewer is never narrowed).
bool CycloneDuel::OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const
{
    if (def.params.pay_x_life_all_creatures_minus_x)
    {
        if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::XSpell)) { return true; }
        return OpposingCreature(s, controller);
    }
    return DuelBase<CycloneProvider>::OffersCastNow(s, controller, def);
}

// Ruling 2's X set, a RESTRICTION of the engine's menu `xs` (AllCreaturesMinusXCandidates: the smallest X per distinct
// death set, up to the X that kills every creature; payable X only reach the action list). The search branches over
// what is left; nothing here picks one.
//   * X_all: the smallest engine X that kills EVERY opposing creature ("usually you just want to wipe everything on
//     their end"; the max opposing lethal toughness, read off the predicted death sets so lords, life-dependent
//     toughness and damage already marked are counted).
//   * X_spare: only when X_all also kills creatures of ours -- the LARGEST lower opposing breakpoint (an engine X at
//     which some opposing creature first dies) that kills strictly fewer of ours than X_all and at least one of
//     theirs ("or if our own creatures are at risk"). One such X, per the ruling's "a lower breakpoint".
//   * X_all not payable (X <= life - 1): the largest payable opposing breakpoint instead (agent default: the
//     ruling does not cover an unaffordable wipe; the most of their board the life allows).
// Every other X (X = 0, own-only breakpoints, a partial wipe that spares nothing of ours) is dropped. If the engine
// menu holds no opposing breakpoint at all, it is left unchanged.
// MTG_UNPRUNE=xspell (or MTG_UNPRUNED) restores the engine's menu. Never called in human play (every X is offered).
void CycloneDuel::SweepXCandidates(const GameState& s, int controller, const CardDefinition& def,
                                   std::vector<int>& xs) const
{
    if (!def.params.pay_x_life_all_creatures_minus_x || xs.empty()) { return; }
    if (DecisionUnpruned(UnprunedGate::XSpell)) { return; }
    int opp_total = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller && p.card.IsCreature()) { ++opp_total; }
    }
    if (opp_total == 0) { return; }
    const int life = s.players[static_cast<std::size_t>(controller)].life;
    auto controller_of = [&](int num) -> int
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p.controller_index; } }
        return -1;
    };
    struct Row { int x; int opp; int own; bool opp_break; };
    std::vector<Row> rows;
    GameState scratch = s;
    std::vector<int> dead;
    int prev_opp = 0;
    std::vector<int> sorted = xs;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    for (int x : sorted)
    {
        if (x <= 0) { continue; }
        (void)AllCreaturesMinusXDeaths(s, controller, x, scratch, dead);
        Row r{ x, 0, 0, false };
        for (int n : dead)
        {
            const int c = controller_of(n);
            if (c == controller) { ++r.own; }
            else if (c >= 0)     { ++r.opp; }
        }
        r.opp_break = r.opp > prev_opp;
        prev_opp = std::max(prev_opp, r.opp);
        rows.push_back(r);
    }
    const Row* all = nullptr;
    for (const Row& r : rows) { if (r.opp >= opp_total) { all = &r; break; } }
    std::vector<int> keep;
    if (all != nullptr && all->x <= life - 1)
    {
        keep.push_back(all->x);
        if (all->own > 0)
        {
            const Row* spare = nullptr;
            for (const Row& r : rows)
            {
                if (r.x >= all->x) { break; }
                if (r.opp_break && r.opp > 0 && r.own < all->own) { spare = &r; }
            }
            if (spare != nullptr) { keep.push_back(spare->x); }
        }
    }
    else
    {
        const Row* best = nullptr;
        for (const Row& r : rows)
        {
            if (r.x > life - 1) { break; }
            if (r.opp_break && r.opp > 0) { best = &r; }
        }
        if (best != nullptr) { keep.push_back(best->x); }
    }
    if (keep.empty()) { return; }
    std::sort(keep.begin(), keep.end());
    xs = std::move(keep);
}
