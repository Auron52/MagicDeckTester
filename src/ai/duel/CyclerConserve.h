#pragma once
// CYCLER CONSERVATION (idea-cyclone, docs/design/duel-idea-cyclone.md section 3; the open USER question "Cyclone cycler
// conservation", option (b) of logs/duel/s12fix-cyc.md Q2 / s11fix-cyc item 4). MTG_NCK_CYCLER_CONSERVE, DEFAULT OFF:
// a tie-break ORDER the USER owns, never a prune.
//
// The defect class (set 9-11 reviews, "cycler burned before a Cyclone"): with no Unpredictable Cyclone on the
// battlefield, a deck whose cycle draws Cyclone replaces cycles Street Wraith (2 life) or Curator of Mysteries ({U}) for
// one random card, spending a free walk trigger it will want later. In the three set-11 instances the K-world vote had
// the cycle and the hold EQUAL on worlds won (8/8 and 8/8 twice; S11__Cyclone__EE__01 seq 9: cycle T7 T5 T7 T6 T6 T6 T6
// T6, pass T7 T5 T6 T7 T6 T6 T7 T7) and the summed win turn (49 vs 51) picked the cycle. The cost of the spent fuel (a
// later walk trigger) lies beyond the 2-3 turn forecast, so no world can price it. USER 2026-12-26: "We should be
// optimizing for win% not win turn."; USER 2026-10-28 (goldfish cycler rule): "I like to keep Street Wraith for Cyclone
// when that is an option".
//
// THE RULE (ON): after the vote's Pick, when the pick's root plan makes a CONSERVABLE CYCLE (below) and another kept
// candidate is the SAME plan without it (its hold twin: the plan with one or more of those cycles removed), wins EXACTLY
// as many worlds, is present on every world, and the pick is not consistently better than it (nck::IdleConsistent: better
// in >= 2 worlds and worse in none -- the USER's "consistent direction from futures"), the hold twin is played instead.
// And the idle yield (nck::IdleRival) does not yield the idle pass / a land-only pick back to a play holding a conservable
// cycle (holdhint::kCyclerConserve). ORDER among candidates equal on worlds won only: nothing is removed, every candidate
// is still scored on every world, a difference in worlds won always decides, and "do nothing more" is untouched.
//
// CONSERVABLE CYCLE: a plan action cycling (Action::Kind::DigDraw, not a land sacrifice) a NONLAND card with a cycling
// cost that is not itself a cycle-draw replacer (Unpredictable Cyclone's own cycling is USER prune item 6's business)
// and is not typecycling, made while no replacer is live -- none on our battlefield at the root and none cast earlier in
// the plan (the same "live" test as nck::WalkCycleLife). Not conservable when the deck has no cycle-draw replacement
// (GameState::deck_has_cycle_draw_replacement), or the top of our library is KNOWN to us (Library::KnownAt(0): the cycle
// then draws a card we chose -- the duel Deluge cycler rule's case, CycloneDuel::CycleSeedAdmissionSets).
//
// Inert when off (every function below returns "nothing" and the call sites skip): byte-identical play.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "../NcK.h"
#include "../TurnSolver.h"
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"

namespace cycconserve
{
inline bool On()
{
    static const bool v = EnvOn("MTG_NCK_CYCLER_CONSERVE");   // DEFAULT OFF (USER-owned tie order); =1 on
    return v;
}
inline bool IsReplacer(const CardDefinition* d) { return d != nullptr && d->params.cycle_draw_exile_shared_type_freecast; }
// Walk fuel: a nonland card with a cycling cost, not a replacer itself, not a typecycler (a typecycle draws nothing).
inline bool IsFuel(const CardDefinition* d)
{
    return d != nullptr && d->params.cycling_cost.has_value() && !d->card.IsLand() && !IsReplacer(d)
        && d->params.cycling_search_subtype.empty();
}
inline bool ReplacerOut(const GameState& s, int me)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        if (IsReplacer(CardDatabase::Instance().LookupCached(p.card))) { return true; }
    }
    return false;
}
// The indices (into p.actions) of the plan's conservable cycles, in plan order. Pure on the plan and the root view `s`
// (active player = the side); does not read the flag (the call sites do).
inline std::vector<std::size_t> ConservableCycles(const TurnSolver::Plan& p, const GameState& s)
{
    std::vector<std::size_t> out;
    if (!s.deck_has_cycle_draw_replacement) { return out; }
    const int me = s.active_player_index;
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    if (pl.library.size() > 0 && pl.library.KnownAt(0)) { return out; }
    bool live = ReplacerOut(s, me);
    for (std::size_t i = 0; i < p.actions.size(); ++i)
    {
        const Action& a = p.actions[i];
        const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name);
        if (a.kind == Action::Kind::CastFromHand && IsReplacer(d)) { live = true; continue; }   // cast before the cycle
        if (a.kind != Action::Kind::DigDraw || a.dig_sacrifice || live || !IsFuel(d)) { continue; }
        out.push_back(i);
    }
    return out;
}
inline bool HasConservableCycle(const TurnSolver::Plan& p, const GameState& s) { return !ConservableCycles(p, s).empty(); }
// The root keys of `p`'s hold twins: `p` with each non-empty subset of its conservable cycles removed (the first 3
// considered: at most 7 subsets), each also with the searched dig axis cleared (the hold twin of a cycle is the plan that
// does not dig either). A cycle walk's post-reveal cast-trigger pin (nck::CttIsPostReveal) is cleared when no cycle seed
// is left, as the twin's own key never carries it. Keys are made on `s` (nck::RootKey's root). Empty when none applies.
inline std::vector<std::string> HoldKeys(const TurnSolver::Plan& p, const GameState& s)
{
    std::vector<std::size_t> at = ConservableCycles(p, s);
    std::vector<std::string> out;
    if (at.empty()) { return out; }
    if (at.size() > 3) { at.resize(3); }
    const bool ctt_post = nck::CttIsPostReveal(p);
    auto add = [&out](std::string k) { if (std::find(out.begin(), out.end(), k) == out.end()) { out.push_back(std::move(k)); } };
    for (unsigned m = 1; m < (1u << at.size()); ++m)
    {
        TurnSolver::Plan q = p;
        for (std::size_t b = at.size(); b-- > 0;)
        {
            if ((m >> b) & 1u) { q.actions.erase(q.actions.begin() + static_cast<std::ptrdiff_t>(at[b])); }
        }
        if (ctt_post && CycleSeedOf(q.actions) == nullptr) { q.cast_trigger_target_choice = -1; }
        add(nck::RootKey(q, &s));
        if (q.dig_choice > 0) { q.dig_choice = 0; add(nck::RootKey(q, &s)); }
    }
    return out;
}
// The candidate the vote's pick `lead` yields to, or -1. `keys[c]` = candidate c's root key (made on the same root as
// `hold_keys`); `hold_keys` = HoldKeys of the lead's plan; `keep[c]` == 0 excludes c (empty = all kept). A rival must be
// a hold twin, present on every world (no value < 0), win exactly as many worlds as the lead, and not be consistently
// beaten by it (nck::IdleConsistent(lead, rival): the lead better in >= 2 worlds and worse in none). Among several, the
// best by nck::Better. Pure; unit-tested.
inline int ConserveRival(const std::vector<std::vector<int>>& values, int lead, const std::vector<std::string>& keys,
                         const std::vector<std::string>& hold_keys, const std::vector<char>& keep, int max_turns)
{
    constexpr double eps = 1e-9;
    if (lead < 0 || static_cast<std::size_t>(lead) >= values.size() || hold_keys.empty()) { return -1; }
    const std::size_t L = static_cast<std::size_t>(lead);
    const nck::Agg la = nck::Aggregate(values[L], max_turns);
    int best = -1;
    nck::Agg ba;
    for (std::size_t c = 0; c < values.size() && c < keys.size(); ++c)
    {
        if (c == L || (c < keep.size() && keep[c] == 0)) { continue; }
        if (std::find(hold_keys.begin(), hold_keys.end(), keys[c]) == hold_keys.end()) { continue; }
        bool absent = false;
        for (int v : values[c]) { absent = absent || v < 0; }
        if (absent || values[c].size() != values[L].size()) { continue; }
        const nck::Agg a = nck::Aggregate(values[c], max_turns);
        if (std::abs(a.wins - la.wins) > eps) { continue; }
        if (nck::IdleConsistent(values[L], values[c], max_turns)) { continue; }
        if (best < 0 || nck::Better(a, ba)) { best = static_cast<int>(c); ba = a; }
    }
    return best;
}
// The sound bound (AIEngine, MTG_NCK_BOUND) compares candidates on worlds won AND summed win turn; this order puts a hold
// twin ahead of its cycling plan on equal worlds won whatever the summed turn, so under the flag a hold twin is exempt
// from the bound (scored on every world like the idle pass), or the bound could cut it before the order sees it.
// `keys[c]` / `hold_keys_of[c]` as above, per candidate. Returns per candidate 1 = some candidate's hold twin.
inline std::vector<char> HoldTwinMask(const std::vector<std::string>& keys,
                                      const std::vector<std::vector<std::string>>& hold_keys_of)
{
    std::vector<char> out(keys.size(), 0);
    for (const std::vector<std::string>& hk : hold_keys_of)
    {
        for (std::size_t c = 0; c < keys.size(); ++c)
        {
            if (out[c] == 0 && std::find(hk.begin(), hk.end(), keys[c]) != hk.end()) { out[c] = 1; }
        }
    }
    return out;
}

// ==== s12fix-deck3 item 3 (set 11 FIX-QUEUE #41; logs/duel/s12fix-deck3.md): A MAIN-PHASE CYCLE THAT COULD WAIT FOR THE
// OPPONENT'S END STEP. MTG_NCK_EOT_CYCLE_LAST, DEFAULT OFF (a USER-owned tie order, never a prune).
// ctl__Cyclone__Merfolk__01 r1 seq 8: T1 Island, then Curator of Mysteries cycled at sorcery speed ({U}: the last mana),
// chosen over T1 Ponder on a summed-win-turn edge (Curator 6/8 T5 nw T8 T7 T7 T7 T9 nw, Ponder 6/8 T6 nw T8 T8 T8 T7 T7
// nw). Cycling is an instant-speed ability, and the duel already offers it at the opponent's END STEP
// (OpponentResponses.cpp section 6): cycled there, the card drawn arrives for the same turn of ours, the mana stays up
// through the opponent's turn, and we see that turn first. The own-turn search cannot price that timing (its lines hold no
// off-turn window), so the main-phase cycle wins ties it should not.
// DEFERRABLE (EotDeferrableCycle, on the root view `s`): the plan cycles walk fuel (IsFuel: a nonland cycler that is not
// the replacer, not a typecycler) with NO cycle-draw replacer live (ReplacerOut at the root, or cast earlier in the plan:
// a Cyclone walk's free cast is a sorcery-speed payoff this turn, the USER's exception), the land drop is already spent
// (made this turn, or made by the plan before the cycle, so a drawn land could not be played), no ritual in the plan,
// and nothing is left to cast what the cycle draws: the plan's mana spent (every declared action's cost but the land drop
// and fetch cracks) reaches the side's mana this turn (holdhint::TurnMana's read: untapped production + one for a land
// drop the plan makes). Its top of library must not be KNOWN (a known top is the Deluge cycler rule's case).
// THE RULE (ON): after the vote's Pick (and the cycler conservation order), when the pick's root plan holds a deferrable
// cycle and another kept candidate WITHOUT one wins exactly as many worlds, is present on every world, and the pick is not
// consistently better than it (nck::IdleConsistent), the best such candidate by nck::Better is played instead. ORDER among
// equal-wins candidates only: a difference in worlds won always decides, every candidate is still scored, and "do nothing
// more" is untouched. CENSUS (MTG_NCK_EOT_CYCLE_CENSUS=1, print only, either lever state): one stderr line per firing,
// "[eotcyc] job=.. T.. pick=.. rival=.. applied=0|1".
inline bool EotCycleLastOn() { return EnvOn("MTG_NCK_EOT_CYCLE_LAST"); }        // DEFAULT OFF; read per call (unit tests)
inline bool EotCycleCensusOn() { return EnvOn("MTG_NCK_EOT_CYCLE_CENSUS"); }    // print only
// `mana` = the side's mana this turn before the plan (AvailableManaPool total + 1 when the plan makes the land drop and
// none was made this turn); the caller computes it (HoldHints.h's TurnMana shape) so this stays pure.
inline bool EotDeferrableCycle(const TurnSolver::Plan& p, const GameState& s, int mana)
{
    if (!s.deck_has_cycle_draw_replacement) { return false; }
    const int me = s.active_player_index;
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    if (pl.library.size() > 0 && pl.library.KnownAt(0)) { return false; }
    const bool plan_drop = p.land_decided && !p.land_to_play.empty();
    if (pl.lands_played_this_turn == 0 && !plan_drop) { return false; }   // a drawn land could still be the drop
    bool live = ReplacerOut(s, me);
    bool fuel_cycle = false;
    int spent = 0;
    for (const Action& a : p.actions)
    {
        const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name);
        if (a.kind == Action::Kind::PlayLand || TurnSolver::IsLandSearchActivation(a)) { continue; }
        if (a.kind == Action::Kind::CastFromHand && IsReplacer(d)) { live = true; }
        if (d != nullptr && d->params.ritual_floating_mana > 0) { return false; }
        if (!a.free_cast) { spent += a.cost.ManaValue(); }
        if (a.kind == Action::Kind::DigDraw && !a.dig_sacrifice && !live && IsFuel(d)) { fuel_cycle = true; }
        if (a.kind == Action::Kind::DigDraw && live) { return false; }   // a walk this turn: the USER's exception
    }
    return fuel_cycle && spent >= mana;
}
// The candidate the pick `lead` yields to, or -1. `deferrable[c]` = EotDeferrableCycle of candidate c's root plan; `keep[c]`
// == 0 excludes c (empty = all kept). Pure; unit-tested.
inline int EotCycleRival(const std::vector<std::vector<int>>& values, int lead, const std::vector<char>& deferrable,
                         const std::vector<char>& keep, int max_turns)
{
    constexpr double eps = 1e-9;
    if (lead < 0 || static_cast<std::size_t>(lead) >= values.size() || static_cast<std::size_t>(lead) >= deferrable.size()
        || deferrable[static_cast<std::size_t>(lead)] == 0)
    { return -1; }
    const std::size_t L = static_cast<std::size_t>(lead);
    const nck::Agg la = nck::Aggregate(values[L], max_turns);
    int best = -1;
    nck::Agg ba;
    for (std::size_t c = 0; c < values.size() && c < deferrable.size(); ++c)
    {
        if (c == L || deferrable[c] != 0 || (c < keep.size() && keep[c] == 0)) { continue; }
        bool absent = false;
        for (int v : values[c]) { absent = absent || v < 0; }
        if (absent || values[c].size() != values[L].size()) { continue; }
        const nck::Agg a = nck::Aggregate(values[c], max_turns);
        if (std::abs(a.wins - la.wins) > eps) { continue; }
        if (nck::IdleConsistent(values[L], values[c], max_turns)) { continue; }
        if (best < 0 || nck::Better(a, ba)) { best = static_cast<int>(c); ba = a; }
    }
    return best;
}
}   // namespace cycconserve
