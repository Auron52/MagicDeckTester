#pragma once
// CYCLONE ROOT-OPTION CENSUS (idea-cyclone, docs/design/duel-idea-cyclone.md section 2 I3/I4 and section 6).
// MTG_DUEL_CYC_OPT_CENSUS, DEFAULT OFF, LOG ONLY: nothing in play reads anything here.
//
// Question it answers: how much of Unpredictable Cyclone's root menu is the cycle seeds' in-resolution PIN fan-out
// (TurnSolver CollectActions, "SEARCHED CYCLING": per cycler name, finds x pay splits x Curator scry j x Cyclone free-cast
// fc), and how much of that fan-out is DEAD (a pin that cannot change the line):
//   * fc dead: a non-default free-cast pin on a seed whose plan neither has a replacer on our battlefield at the root nor
//     casts one ANYWHERE in the plan -- the walk never runs, so every fc value applies to the same state (I4). The test is
//     deliberately the loose one ("anywhere", not "earlier"): a plan counted dead here is dead under either ordering.
//   * j dead: a Curator scry pin j above the watchers that can really trigger (ours on the battlefield at the root + the
//     watchers the plan casts; TurnSolver's own comment: "a j above the realised N is a duplicate line").
//   * folded: the distinct lines left after mapping each dead pin to its canonical value (fc -> default, j -> min(j, N)).
//     full - folded = root options that are exact duplicates by construction.
//   * visible: distinct nck::RootKey (the vote's candidate key: it drops the free-cast pin and, under the key axes, keeps
//     the scry j and the pay split as tokens) among seed plans: seed / visible = hidden fc variants per vote-visible line.
//
// Emitted from ONE site: FSLineWinBody's outermost pass root (g_fsline_nest == 0, outside rollouts), right after the
// root enumeration, when the active side's deck replaces cycle draws. One line per pass root: an NC-K world search and a
// development forecast each run an iterative-deepening series of passes, so the parser groups by (ctx, T, depth) and
// usually reads the first pass. Run single-threaded (--threads 1) so lines are in game order.
//
// Identity (the brief's bar: "no play change"): every function takes const references and returns values; the only side
// effect is the fprintf to the FILE* it is given. The hook reads the same `pre` list the pass then orders, before any
// ordering, and calls nothing that memoizes. Unit test: test/unit/test_idea_cyclone.cpp ("census ... identity").
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../NcK.h"
#include "../TurnSolver.h"
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"

namespace cycoptcensus
{
// Cyclone's free-cast pin values (core/SpellEffects.h kCycFc*), mirrored so this header does not pull in SpellEffects.h;
// the hook in TurnSolver.cpp static_asserts they match.
constexpr int kFcDefault = -1;
constexpr int kFcChain = 3;
inline bool On()
{
    static const bool v = EnvOn("MTG_DUEL_CYC_OPT_CENSUS");   // DEFAULT OFF; LOG ONLY
    return v;
}

struct Census
{
    long long plans = 0;          // real root plans in the list
    long long lazy = 0;           // put-back clones held lazily (PbLazyLayout::P; not walked)
    long long pass_plans = 0;     // plans with no action and no land (the idle pass and its axes)
    long long seed_plans = 0;     // plans carrying a cycle seed (TurnSolver IsCycleSeed)
    long long other_plans = 0;    // plans with no cycle seed (casts, land-only, pass)
    long long visible = 0;        // distinct nck::RootKey among seed plans
    long long full = 0;           // distinct (RootKey + fc + j + pay split + find) among seed plans
    long long folded = 0;         // ... after mapping dead pins to their canonical value
    long long fc[5] = {};         // seeds by fc: [0] default(-1) [1] decline [2] take [3] take+Remand [4] Remand chain
    long long fc_other = 0;       // an fc value outside the five (should stay 0)
    long long fc_pinned = 0;      // seeds with fc != default: variants that exist only because a replacer is out/held
    long long fc_dead = 0;        // ... of which no replacer is out and the plan casts none
    long long j_unpinned = 0;     // seeds with j = -1
    long long j_hist[9] = {};     // seeds by j = 0..7, [8] = 8+
    long long j_dead = 0;         // seeds with j > the realised watcher count
    long long pay_split = 0;      // seeds with seed_pay_split != 0
    long long finds = 0;          // seeds with a typecycling find (tutor_target)
    bool replacer_out = false;    // a replacer on our battlefield at the root
    bool replacer_held = false;   // a replacer in our hand at the root
    int watchers_bf = 0;          // our Curator-style watchers on the battlefield
    std::map<std::string, long long> by_name;   // seed plans per cycler name
};

inline bool IsReplacerDef(const CardDefinition* d) { return d != nullptr && d->params.cycle_draw_exile_shared_type_freecast; }
inline bool IsWatcherDef(const CardDefinition* d) { return d != nullptr && d->params.cycle_or_discard_trigger_scry > 0; }
inline const CardDefinition* DefOf(const Action& a)
{
    return a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name);
}

// Pure: reads `plans` and `s` only.
inline Census Take(const std::vector<TurnSolver::Plan>& plans, const GameState& s, long long lazy = 0)
{
    Census c;
    c.plans = static_cast<long long>(plans.size());
    c.lazy = lazy;
    const int me = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (IsReplacerDef(d)) { c.replacer_out = true; }
        if (IsWatcherDef(d)) { ++c.watchers_bf; }
    }
    for (const Card& h : s.players[static_cast<std::size_t>(me)].hand)
    {
        if (IsReplacerDef(CardDatabase::Instance().LookupCached(h))) { c.replacer_held = true; }
    }
    std::set<std::string> vis, full, folded;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.empty() && (!p.land_decided || p.land_to_play.empty())) { ++c.pass_plans; }
        const Action* seed = CycleSeedOf(p.actions);
        if (seed == nullptr) { ++c.other_plans; continue; }
        ++c.seed_plans;
        ++c.by_name[seed->card_name.str()];
        bool cast_replacer = false;
        int watchers_cast = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            const CardDefinition* d = DefOf(a);
            if (IsReplacerDef(d)) { cast_replacer = true; }
            if (IsWatcherDef(d)) { ++watchers_cast; }
        }
        const int fcv = seed->ponder_keep;
        if (fcv >= kFcDefault && fcv <= kFcChain) { ++c.fc[fcv - kFcDefault]; }
        else { ++c.fc_other; }
        const bool live = c.replacer_out || cast_replacer;
        const bool fc_pinned = fcv != kFcDefault;
        if (fc_pinned) { ++c.fc_pinned; }
        if (fc_pinned && !live) { ++c.fc_dead; }
        const int jv = seed->devour_count;
        const int n_real = c.watchers_bf + watchers_cast;
        if (jv < 0) { ++c.j_unpinned; }
        else { ++c.j_hist[jv < 8 ? jv : 8]; }
        if (jv > n_real) { ++c.j_dead; }
        if (seed->seed_pay_split != 0) { ++c.pay_split; }
        if (!seed->tutor_target.empty()) { ++c.finds; }
        vis.insert(nck::RootKey(p, &s));   // the vote's own key (it may carry some pins as axes)
        // The seed's pins NEUTRALISED for the full / folded keys, which then name every pin explicitly.
        TurnSolver::Plan q = p;
        for (Action& qa : q.actions)
        {
            if (!IsCycleSeed(qa)) { continue; }
            qa.ponder_keep = kFcDefault;
            qa.devour_count = -1;
            qa.seed_pay_split = 0;
            break;
        }
        const std::string rk = nck::RootKey(q, &s);
        const std::string tail = "|" + seed->tutor_target.str() + "|ps" + std::to_string(seed->seed_pay_split);
        full.insert(rk + "|fc" + std::to_string(fcv) + "|j" + std::to_string(jv) + tail);
        const int fc_c = live ? fcv : kFcDefault;
        const int j_c = jv > n_real ? n_real : jv;
        folded.insert(rk + "|fc" + std::to_string(fc_c) + "|j" + std::to_string(j_c) + tail);
    }
    c.visible = static_cast<long long>(vis.size());
    c.full = static_cast<long long>(full.size());
    c.folded = static_cast<long long>(folded.size());
    return c;
}

// One line, stable field order (the doc's parser keys on these names).
inline std::string Line(const Census& c)
{
    char buf[640];
    std::snprintf(buf, sizeof(buf),
                  "plans=%lld lazy=%lld pass=%lld seed=%lld other=%lld visible=%lld full=%lld folded=%lld "
                  "fc=D%lld/dec%lld/take%lld/tr%lld/chain%lld/x%lld fc_pinned=%lld fc_dead=%lld "
                  "j=-%lld/0:%lld/1:%lld/2:%lld/3:%lld/4:%lld/5+:%lld j_dead=%lld pay_split=%lld finds=%lld "
                  "cyc_out=%d cyc_held=%d watchers_bf=%d",
                  c.plans, c.lazy, c.pass_plans, c.seed_plans, c.other_plans, c.visible, c.full, c.folded,
                  c.fc[0], c.fc[1], c.fc[2], c.fc[3], c.fc[4], c.fc_other, c.fc_pinned, c.fc_dead,
                  c.j_unpinned, c.j_hist[0], c.j_hist[1], c.j_hist[2], c.j_hist[3], c.j_hist[4],
                  c.j_hist[5] + c.j_hist[6] + c.j_hist[7] + c.j_hist[8], c.j_dead, c.pay_split, c.finds,
                  c.replacer_out ? 1 : 0, c.replacer_held ? 1 : 0, c.watchers_bf);
    std::string s = buf;
    s += " names=";
    bool first = true;
    for (const auto& kv : c.by_name)
    {
        if (!first) { s += ','; }
        first = false;
        s += kv.first + ":" + std::to_string(kv.second);
    }
    return s;
}

// The hook's body: `ctx` = "vote" (an NC-K world's search), "fcast" (inside a development forecast game) or "solve";
// `job` / `side` = the batch job and the duel side this thread works for (null -> "-"), so a pooled run stays readable.
inline void Emit(std::FILE* out, const std::vector<TurnSolver::Plan>& plans, const GameState& s, long long lazy,
                 const char* ctx, int pass_depth, const char* job = nullptr, const char* side = nullptr)
{
    if (out == nullptr) { return; }
    const Census c = Take(plans, s, lazy);
    std::fprintf(out, "[cyc-census] job=%s side=%s ctx=%s T%d p%d d%d %s\n", job != nullptr ? job : "-",
                 side != nullptr ? side : "-", ctx, s.turn_number, s.active_player_index, pass_depth, Line(c).c_str());
}
}  // namespace cycoptcensus
