#pragma once
// spd-prunecyc (docs/design/duel-spd-prunecyc.md): the DECK-SPECIFIC speed prunes for Unpredictable Cyclone and Enchanted
// Evening, behind the USER's 2027-01-02 ruling: "an obvious item would be adding as many prunes as we can to simplify our
// choices and only open them up when there are confounding factors in library, hand or battlefield."
//
// What lives here (header-only, no GameState): the pure decision rules the providers call (so the unit tests can pin
// them without a game), the census counters, and THE GATE -- a thin local stand-in for spd-prunefw's shared framework
// (PruneGate / Confounders, MTG_DUEL_PRUNE_CENSUS). When that framework lands, Gate() and the Census are the ONLY two
// things the merge redirects; every call site already has the shape "prune flag, confounder verdict, census count".
//
// Every prune is a PROVIDER restriction (CLAUDE.md NO-GREEDY: a provider may restrict or order; the search still branches
// over what is left), never applied in human play or under the unpruned gate, and never touches "do nothing more".
// All three are LOSSY (a line can become unfindable at any budget), so each is DEFAULT OFF until its census, a held-out
// A/B on the pairings it touches, a large-budget (DPE / d8 b0) check and the USER's agreement (the 2026-12-22 rule).
#include <atomic>
#include <cstdio>
#include <vector>
#include "core/EnvFlags.h"

namespace spdprune
{
// ---- THE CENSUS (MTG_DUEL_PRUNE_CENSUS=1, log only; the name spd-prunefw uses for its census mode) ----------------------
// With the census on and a prune OFF, each site still computes what the prune WOULD remove and counts it, changing
// nothing; with the prune ON it counts what it removed. One `[spd-prune-census]` stderr line at process exit.
inline bool CensusOn()
{
    static const bool on = EnvOn("MTG_DUEL_PRUNE_CENSUS");   // DIAGNOSTIC, default off; log only
    return on;
}
struct Counters
{
    // P1 Ulamog cast-trigger targets (CycloneDuel::CastTriggerTargetRestrict)
    std::atomic<long long> ula_calls{ 0 };          // restriction consulted (a search-side class list of 2+ classes)
    std::atomic<long long> ula_reopen_k1{ 0 };      // reopened: fewer than 2 targetable opposing permanents
    std::atomic<long long> ula_reopen_k2{ 0 };      // reopened: we control a graveyard-shuffle Eldrazi
    std::atomic<long long> ula_classes_in{ 0 };     // classes offered before the prune (calls that did not reopen)
    std::atomic<long long> ula_classes_out{ 0 };    // ... and after it (would-be, when the prune is off)
    std::atomic<long long> ula_width_in{ 0 };       // option count (multisets of 2) before / after, same calls
    std::atomic<long long> ula_width_out{ 0 };
    // P2 Cyclone free-cast decline (CycloneDuel::FreeCastTakeDominated)
    std::atomic<long long> fc_calls{ 0 };           // a hit the base rule did not already prove take-dominated
    std::atomic<long long> fc_new_dominated{ 0 };   // ... that this prune calls take-dominated (decline pin dropped)
    std::atomic<long long> fc_reopen{ 0 };          // ... kept searched by a confounder
    // P3 EE forecast-model Wave windows (EnchantedEveningDuel::FadeExileCreatureTargets)
    std::atomic<long long> eew_calls{ 0 };          // own-main Wave target lists inside a forecast game
    std::atomic<long long> eew_targets_in{ 0 };
    std::atomic<long long> eew_targets_out{ 0 };
    ~Counters()
    {
        if (!CensusOn()) { return; }
        std::fprintf(stderr,
                     "[spd-prune-census] ula_calls=%lld ula_reopen_k1=%lld ula_reopen_k2=%lld ula_classes=%lld->%lld "
                     "ula_width=%lld->%lld fc_calls=%lld fc_new_dominated=%lld fc_reopen=%lld eew_calls=%lld "
                     "eew_targets=%lld->%lld\n",
                     ula_calls.load(), ula_reopen_k1.load(), ula_reopen_k2.load(), ula_classes_in.load(),
                     ula_classes_out.load(), ula_width_in.load(), ula_width_out.load(), fc_calls.load(),
                     fc_new_dominated.load(), fc_reopen.load(), eew_calls.load(), eew_targets_in.load(),
                     eew_targets_out.load());
    }
};
inline Counters& Stats()
{
    static Counters c;
    return c;
}

// ---- THE GATE (local stand-in for spd-prunefw's PruneGate) -------------------------------------------------------------
// apply: remove options now (prune on, no confounder). count: feed the census (prune on, or census mode).
struct Verdict
{
    bool apply = false;
    bool count = false;
};
inline Verdict Gate(bool prune_on, bool reopened)
{
    Verdict v;
    v.apply = prune_on && !reopened;
    v.count = prune_on || CensusOn();
    return v;
}

// ---- P1: ULAMOG'S CAST-TRIGGER TARGETS -----------------------------------------------------------------------------------
// Ulamog, the Ceaseless Hunger exiles two target permanents, Ulamog, the Infinite Gyre destroys one; the engine searches
// the targets as a whole-turn rank over every identity class of BOTH sides (SpellEffects.h CastTriggerTargetClasses),
// and phase 3 gives that axis to every cycle seed whose Cyclone walk can hit an Ulamog. Our own permanents are legal
// targets, so a T8 board of ten land classes of ours and two of theirs is 69 options per plan where 1-3 are lines a
// player would consider (set 11: AB__*__Stompy__Cyclone__01 seq 131-133, root menus of 4,771-6,656 options).
// RULE: keep only the OPPONENT's classes (in the owner-declared threat order the provider already applied), and with
// top_k > 0 only the first max(top_k, kUlamogMaxTargets) of those.
// CONFOUNDERS (any one reopens the full menu):
//   K1 fewer than kUlamogMaxTargets targetable opposing permanents: the trigger must land on ours, and WHICH of ours is a
//      real choice (the engine's own "behind Sterling Grove + Enchanted Evening" case);
//   K2 we control a graveyard-shuffle Eldrazi (Emrakul / Ulamog, the Infinite Gyre: put_into_graveyard_shuffles_graveyard):
//      destroying our own is a refuel line the engine's contract names.
constexpr int kUlamogMaxTargets = 2;   // the deck's largest cast-trigger target count (Ulamog, the Ceaseless Hunger)
struct UlamogFacts
{
    int  opp_targetable = 0;        // opposing permanents the trigger can target (shroud / hexproof excluded)
    bool own_shuffle_eldrazi = false;
};
inline bool UlamogReopenK1(const UlamogFacts& f) { return f.opp_targetable < kUlamogMaxTargets; }
inline bool UlamogReopenK2(const UlamogFacts& f) { return f.own_shuffle_eldrazi; }
inline bool UlamogReopen(const UlamogFacts& f) { return UlamogReopenK1(f) || UlamogReopenK2(f); }
// `opp_class[i]` != 0 when class i (in the provider's order) is the opponent's. Returns the keep mask.
inline std::vector<char> UlamogKeepMask(const std::vector<char>& opp_class, int top_k)
{
    std::vector<char> keep(opp_class.size(), 0);
    const int cap = top_k > 0 ? (top_k < kUlamogMaxTargets ? kUlamogMaxTargets : top_k) : -1;
    int kept = 0;
    for (std::size_t i = 0; i < opp_class.size(); ++i)
    {
        if (opp_class[i] == 0) { continue; }
        if (cap >= 0 && kept >= cap) { break; }
        keep[i] = 1;
        ++kept;
    }
    return keep;
}
// The engine's option count for n targets over classes of sizes `counts` (SpellEffects.h CastTriggerOptionCount's rule,
// restated here so the census and the tests need no GameState).
inline long long OptionCount(const std::vector<int>& counts, int n, std::size_t from = 0)
{
    if (n == 0) { return 1; }
    long long total = 0;
    for (std::size_t i = from; i < counts.size(); ++i)
    {
        for (int take = 1; take <= (n < counts[i] ? n : counts[i]); ++take) { total += OptionCount(counts, n - take, i + 1); }
    }
    return total;
}

// ---- P2: CYCLONE'S FREE CAST -- TAKE, DON'T DECLINE ----------------------------------------------------------------------
// The walk of a creature cycle (Street Wraith, Curator of Mysteries) hits a creature (Emrakul, an Ulamog, Curator, Street
// Wraith); a spare Cyclone's walk hits a Cyclone. Declining sends the hit to the bottom with the walked cards, so taking
// is at least as good unless the permanent itself hurts us. The base rule proves this only for vanilla creatures and the
// replacer, so every creature cycle under a live or held Cyclone carries a DECLINE pin (the seed count doubles).
// CONFOUNDERS (the hit keeps its decline pin):
//   C1 a targeted cast trigger (Ulamog) with fewer targetable opposing permanents than it needs: it would take ours;
//   C2 a legendary hit whose name we already control: the legend rule costs one copy (the base rule's own exception).
struct TakeFacts
{
    bool creature_or_replacer = false;   // the hit is a creature, or an Unpredictable Cyclone (the list's only hit types)
    int  trigger_targets = 0;            // the hit's cast-trigger target count (0 = none)
    int  opp_targetable = 0;
    bool legend_dup = false;
};
inline bool TakeReopen(const TakeFacts& f)
{
    return (f.trigger_targets > 0 && f.opp_targetable < f.trigger_targets) || f.legend_dup;
}
inline bool TakeCandidate(const TakeFacts& f) { return f.creature_or_replacer; }
}  // namespace spdprune
