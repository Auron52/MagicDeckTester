#pragma once
// THE LIFE TWIN: OUR LIFE SPENT FOR NOTHING LOSES THE TIE (logs/duel/s8fix-life.md; set8 duel review theme "self-inflicted
// life": EE died at exactly -1, -1 and 0 in three EE-Merfolk games after paying for fetches and shocks it did not need).
//
// Two root plans are LIFE TWINS when they make the same plays this turn and differ only in the mana base: which land is
// dropped (a shock paid untapped, a painland, Turntimber's 3-life face, a basic), whether a fetch is cracked and for what.
// Concretely (SpellsKey): every declared action except the land drop (PlayLand) and the land-search activations (fetch
// cracks) -- each as its kind, card, X, tutor target and every root-decision axis nck::AppendActionAxes names -- plus the
// plan-level choices that are not about the mana base (tutor pick, sacrifice pins, reflection / attack-hold pins, the tap
// and freshness modes, the banked-hold and dork-release variants), plus whether a land is dropped at all. (The DIG is
// compared as realised, RootCost::dug, not as declared: s9fix-life2 item 2.) An
// Aura's target that is one of OUR LANDS is keyed as "a land" (Utopia Sprawl on the Temple Garden just played vs on the
// Forest just played is the same play on a different mana base); any other target keeps its number. Both plans must
// also have realised the same thing at their root apply: the same dropped-cast status, the same number of spells cast and
// the same dig (whether the apply's cycle / sac-to-draw loop ran).
//
// THE RULE: among life twins that the search scores EXACTLY equal (same win turn, same own-death status, same graded leaf
// where it is live), the one that spent less of our life this turn ranks first -- ahead of Plan::value, whose only
// difference between twins is the fetch crack's generic activation eval (+1, Action::eval = k for a SacLandSearch), and
// ahead of the enumeration order (a shock's paid entry is listed before a basic). The USER's ruling (2026-12-28): "the
// damage should be taken exactly when we need to take it to play our spells". A twin by construction plays the same
// spells, so the life it paid was not needed for them.
//
// WHAT IT IS NOT. Not a heuristic and not a prune: an ORDER among exact ties only -- every plan is still scored, a strictly
// better line (an earlier win, a later death, a better graded leaf) still wins, and a shock that enables a cast is not a
// twin of the line without that cast, so the search keeps deciding whether to hold back (the USER: "the search can make
// the decision as to whether we should hold back to save the life"). Not MTG_DUEL_LIFE_TIE (the USER's open lever): that
// one ranks ANY life spent among ties, including life that bought a different set of plays; this one only compares
// twins. Duel sides only (GameState::duel_hex_search): in a goldfish the life buys or costs nothing against an empty
// seat, so the goldfish order is left exactly as it was.
//
// DEFAULT ON; MTG_LIFE_TWIN_TIE=0 restores the old order at all three sites (SolveWithLookahead's root ranking, the
// FSLineWin pass root, the K-sample vote's exact-tie order). One shared reader here (coding-conventions rule 4).
#include "NcK.h"
#include "TurnSolver.h"
#include "../cards/CardDatabase.h"
#include "../core/EnvFlags.h"
#include "../core/GameState.h"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace lifetwin
{
inline bool TieOn()
{
    static const bool on = EnvOn("MTG_LIFE_TWIN_TIE", true);   // DEFAULT ON; =0 disables (every site)
    return on;
}
// The tie is live on this node: the lever on and a duel side's state.
inline bool TieLive(const GameState& s) { return s.duel_hex_search && TieOn(); }
// THE HOLD (s9fix-life2 item 4; DEFAULT ON, =0 disables; read only where TieLive holds): at a decision's pass root
// (FSLineWin), an in-horizon win whose root apply spent our life does not end the node at once -- the later plans that
// make the same plays (its twins) are still scored, and the progress tie's "leaves the opponent no lower" skip does not
// skip them. Before it the first in-horizon win returned (or held only for opponent-life progress), so the cheaper twin
// the tie order prefers was never measured (S9__Cyclone__Merfolk__01 seq 24: one option scored, Sink into Stupor's land
// face paid 3 life with a basic Island in hand). A tie order's completeness, not a prune: it only adds searches of twins.
inline bool HoldOn()
{
    static const bool on = EnvOn("MTG_LIFE_TWIN_HOLD", true);
    return on;
}

// LEVER MTG_NCK_LIFE_TWIN_POOL (DEFAULT OFF -- it trades a MEASURED per-world difference for life, so it is the USER's
// call). In the K-sample vote, a cheaper life twin takes, on every world, the better of its own value and its pricier
// twin's, so the two read as one decision and the exact-tie order above plays the cheaper one. The premise: the
// difference between two twins' per-world results is the search's noise (a far-horizon T12 against a no-win, one world
// one turn apart), not the land's real effect on the game. It is lossy where that premise is false (the untapped dual
// really does enable next turn's double-white spell). Only fully scored twins are pooled: a twin the sound bound cut has
// no line to play.
inline bool PoolOn()
{
    static const bool on = EnvOn("MTG_NCK_LIFE_TWIN_POOL");   // DEFAULT OFF (the USER's call)
    return on;
}

// A hand or library card's land-ness. Read off its DEFINITION: a hand / library Card is a name-only placeholder
// (DeckLoader::MakePlaceholder) whose own type masks are EMPTY, so `c.IsLand()` is false for every real hand land.
// (s9fix-life2 items 1 and 3: that made every Aura on a land still in hand or library -- Wild Growth / Utopia Sprawl on
// the Temple Garden or the Forest just played, or on the land a fetch finds -- keep its card number in the key, so a
// paid shock + Wild Growth and a basic + Wild Growth were never twins at any of the three sites. The unit test's cards
// carried their full definitions, which hid it.) A card the database does not know keeps its own masks.
inline bool ZoneCardIsLand(const Card& c)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.IsLand() : c.IsLand();
}
// Card number `n` is a land of the side's own (battlefield, hand or library) on `root`.
inline bool OwnLand(const GameState& root, int n)
{
    if (n <= 0) { return false; }
    const int me = root.active_player_index;
    for (const Permanent& q : root.battlefield)
    {
        if (q.card.m_number == n) { return q.controller_index == me && q.card.IsLand(); }
    }
    const Player& pl = root.players[static_cast<std::size_t>(me)];
    for (const Card& c : pl.hand) { if (c.m_number == n) { return ZoneCardIsLand(c); } }
    for (std::size_t i = 0; i < pl.library.size(); ++i)
    {
        const Card& c = pl.library.RawAt(i);
        if (c.m_number == n) { return ZoneCardIsLand(c); }
    }
    return false;
}

// The plan's plays this turn with the mana base taken out (see the header). Order-free over the actions.
inline std::string SpellsKeyText(const TurnSolver::Plan& p, const GameState& root)
{
    std::vector<std::string> toks;
    toks.reserve(p.actions.size());
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::PlayLand || TurnSolver::IsLandSearchActivation(a)) { continue; }
        std::string s = std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str();
        if (a.chosen_x > 0) { s += "(x" + std::to_string(a.chosen_x) + ")"; }
        if (a.enchant_target != 0) { s += OwnLand(root, a.enchant_target) ? std::string("@land") : "@" + std::to_string(a.enchant_target); }
        if (!a.tutor_target.empty()) { s += ">" + a.tutor_target.str(); }
        nck::AppendActionAxes(s, a, &root);
        toks.push_back(std::move(s));
    }
    std::sort(toks.begin(), toks.end());
    std::string k = !p.land_decided ? "Ld" : p.land_to_play.empty() ? "L0" : "L1";
    // s11fix-burn item 4 (nck::ExpiringLandTieOn, MTG_EXPIRING_LAND_TIE): a drop of a staged land that expires this turn
    // is not the same play on another mana base as a drop from hand -- it keeps the hand land for a later turn, where the
    // hand drop loses the staged card. Keyed apart, the hand drop is never the expiring drop's "cheaper twin"
    // (S11__MBurn__EE__01 seq 52: the LUtS-exiled Fiery Islet expired while a Mountain from hand was played).
    if (nck::ExpiringLandTieOn() && nck::ExpiringLandDrop(p, root)) { k += "x"; }
    auto tok = [&k](const char* t, long long v) { k += " #"; k += t; k += std::to_string(v); };
    auto list = [&k](const char* t, const std::vector<int>& v)
    {
        if (v.empty()) { return; }
        k += " #"; k += t;
        for (int x : v) { k += ","; k += std::to_string(x); }
    };
    // NOT the declared dig choice (Plan::dig_choice: the base 2 runs the provider's dig gate, 0 / -1 none). A base
    // whose apply did not dig made exactly the plays of a plan with no dig at all, and a Horizon land (Waterlogged
    // Grove, Fiery Islet) carries the base on every plan that drops it, so keyed by the declaration "Grove + Master
    // dig" was never a twin of "Island + Master" (set9: R13__MBurn__Merfolk__01 seq 29, the exact tie Merfolk died at 0
    // over). What the apply REALLY did is RootCost::dug, compared by Twins (s9fix-life2 item 2).
    tok("tut", p.tutor_choice);
    tok("tap", p.tapmode_choice);
    tok("fresh", p.freshmode_choice);
    tok("fb", p.fb_hold_choice);
    tok("dork", p.atk_dork_release);
    list("sac", p.sac_pins);
    list("refl", p.reflect_targets);
    for (const std::string& s : toks) { k += " + "; k += s; }
    return k;
}
inline std::uint64_t SpellsKey(const TurnSolver::Plan& p, const GameState& root)
{
    return static_cast<std::uint64_t>(std::hash<std::string>{}(SpellsKeyText(p, root)));
}
// MTG_LIFE_TWIN_TRACE (print only, default off): each site prints the two records it compared, so a twin that did not
// pair can be read off a replay (which field differed). Set9 S9__EE__Stompy__02 seq 31 (SolveWithLookahead: two exactly
// tied `spells[Wild Growth]` plans, Temple Garden paid vs Forest, and the paid one kept the tie) is why it exists.
inline bool TraceOn()
{
    static const bool on = EnvOn("MTG_LIFE_TWIN_TRACE");
    return on;
}

// What a root plan realised at its apply, for the twin test. `casts` < 0 = not measured: never a twin.
struct RootCost
{
    std::uint64_t key = 0;   // SpellsKey
    int  life_lost = 0;      // our life the root apply cost (>= 0)
    bool drops = false;      // the root apply dropped a declared cast
    int  casts = -1;         // spells the root apply cast
    bool dug = false;        // the root apply's dig loop ran (a cycle / sac-to-draw: g_apd_last_dug), s9fix-life2 item 2
};
inline bool Twins(const RootCost& a, const RootCost& b)
{
    return a.casts >= 0 && b.casts >= 0 && a.key == b.key && a.drops == b.drops && a.casts == b.casts && a.dug == b.dug;
}
// < 0: `a` ranks first (a twin of `b` that spent strictly less life); > 0: `b` does; 0: no order from this key.
inline int Order(const RootCost& a, const RootCost& b)
{
    if (!Twins(a, b) || a.life_lost == b.life_lost) { return 0; }
    return a.life_lost < b.life_lost ? -1 : 1;
}

// The vote's exact-tie key (AIEngine NC-K): 1 for a candidate that has a cheaper life twin among `rc`, else 0. Folded
// into the cost key's "life spent for nothing" bit (nck::CostTieKey), so it ranks after the land key and the dropped-cast
// key, exactly like nck::WastedLife.
inline std::vector<int> TwinWasteBits(const std::vector<RootCost>& rc)
{
    std::vector<int> out(rc.size(), 0);
    for (std::size_t i = 0; i < rc.size(); ++i)
    {
        for (std::size_t j = 0; j < rc.size(); ++j)
        {
            if (i != j && Order(rc[i], rc[j]) > 0) { out[i] = 1; break; }
        }
    }
    return out;
}

// MTG_NCK_LIFE_TWIN_POOL (above): each candidate's per-world values become the best over itself and every PRICIER twin
// (a lower win turn is better; a negative value -- absent on that world -- is never pooled in either direction).
inline void PoolTwins(std::vector<std::vector<int>>& vals, const std::vector<RootCost>& rc)
{
    const std::vector<std::vector<int>> orig = vals;
    for (std::size_t i = 0; i < rc.size() && i < vals.size(); ++i)
    {
        for (std::size_t j = 0; j < rc.size() && j < orig.size(); ++j)
        {
            if (i == j || Order(rc[i], rc[j]) >= 0) { continue; }   // only a pricier twin j lends its value to i
            for (std::size_t k = 0; k < vals[i].size() && k < orig[j].size(); ++k)
            {
                if (vals[i][k] >= 0 && orig[j][k] >= 0) { vals[i][k] = std::min(vals[i][k], orig[j][k]); }
            }
        }
    }
}

// THE LAND-SWAP TWIN's search (s11fix-vote2 item A; AIEngine NC-K vote, MTG_NCK_LAND_SWAP, DEFAULT ON, =0 off). Moved out
// of AIEngine.cpp unchanged (s12fix-tiefix item 15) so a unit fixture of S11__MBurn__EE__00 seq 31 can exercise it
// directly: the int13k-a repro of that seq no longer reaches the board (the game diverges at EE's T1).
// LandSwapOn: read on every call (not cached) so a unit test can set the flag; the vote reads it once per decision.
inline bool LandSwapOn() { return EnvOn("MTG_NCK_LAND_SWAP", true); }
// For a leader plan `P` of world view `wv` whose land choice costs `p_life` (> 0: the fetch's life, or the root apply's
// life lost and owed), every root plan of `wv`'s own enumeration that makes the same plays (SpellsKey) on ANOTHER land
// group of the hand, in the vote's order (nck::LandSwapOrder: one per group, basics first, then other non-fetch lands,
// then another fetch / target / entry mode). A fetch that costs at least `p_life` is never offered, nor a land from the
// library top or the graveyard. Empty when the lever is off or `p_life` <= 0. Nothing is pruned: the caller ADDS these
// as candidates and scores them on every world.
inline std::vector<nck::LandSwapCand> LandSwapTwins(const GameState& wv, const TurnSolver::Plan& P, int p_life,
                                                    bool is_pre_combat)
{
    if (!LandSwapOn() || p_life <= 0 || !P.land_decided || P.land_to_play.empty()) { return {}; }
    const std::uint64_t sk = SpellsKey(P, wv);
    const std::string pg = nck::LandSwapGroup(P);
    std::vector<nck::LandSwapCand> found;
    for (TurnSolver::Plan& q : TurnSolver::EnumerateMainPlans(wv, is_pre_combat))
    {
        if (!q.land_decided || q.land_to_play.empty() || q.land_from_top || q.land_from_gy) { continue; }
        const CardDefinition* qd = CardDatabase::Instance().Lookup(q.land_to_play);
        const int q_fetch_life = qd != nullptr ? qd->params.land_search_activation_life_cost : 0;
        if (q_fetch_life > 0 && q_fetch_life >= p_life) { continue; }   // cannot be cheaper
        if (SpellsKey(q, wv) != sk) { continue; }
        nck::LandSwapCand lc;
        lc.group = nck::LandSwapGroup(q);
        if (lc.group == pg) { continue; }
        lc.rank = (qd != nullptr && qd->card.HasSupertype(Supertype::Basic)) ? 0 : q_fetch_life > 0 ? 2 : 1;
        lc.plan = std::move(q);
        found.push_back(std::move(lc));
    }
    return nck::LandSwapOrder(std::move(found));
}
}  // namespace lifetwin
