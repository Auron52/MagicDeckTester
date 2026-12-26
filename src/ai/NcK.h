#pragma once
// K JOINT SAMPLES PER DECISION (docs/design/duel-nc.md section 7; USER 2026-12-11: "we sample all unknown cards at once a
// certain number of times in order to make our decisions"). A non-clairvoyant duel side decides its main-phase root plan
// on the EXPECTED outcome over K joint samples of everything it cannot see: its own unseen library order (nclib::BlindCopy)
// AND the other side's hidden hand + library (the development forecast's determinisation, duel side). Every candidate
// root plan is scored on the SAME K samples (common random numbers) by the side's own search with its root restricted to
// that plan, and the best aggregate is played. K = 1 is the single-sample engine, byte-identical.
//
// This header holds the engine-side pieces: the per-thread K and sample hook (installed by the duel runner around a
// side's real turn), the ROOT KEY that names a root decision independent of the sample it was found in, the ROOT
// FILTER the search reads at its root, and the pure aggregation (unit-tested: test/unit/test_duel_nck.cpp).
#include "TurnSolver.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace nck
{
// The side's K on this thread (1 = one sample). Set by the duel runner on the side's own thread for its real turn only
// (never on a forecast, window or mulligan thread), so a model of the side inside a forecast decides with one sample.
inline thread_local int t_k = 1;
// Installs joint sample k's duel-side inputs on this thread (the other side's forecast made on determinisation k) and
// clears the per-game search caches that were filled under another sample's forecast. Sample 0 is the K = 1 sample;
// the caller re-installs 0 when it is done. Null outside a duel turn: then only the own library is sampled.
using SampleFn = void (*)(void* ctx, int k);
inline thread_local SampleFn t_sample = nullptr;
inline thread_local void*    t_sample_ctx = nullptr;
inline void InstallSample(int k) { if (t_sample != nullptr) { t_sample(t_sample_ctx, k); } }
// W3-LDF: the duel part of joint sample k's VIEW (the state copy sample k searches): re-deals the other side's hidden
// hand + library that a zone view put into it (duel::ResampleOpponentHidden; a no-op without one). Null outside a duel
// turn; installed by the duel runner beside t_sample.
using ViewSampleFn = void (*)(GameState& view, int k);
inline thread_local ViewSampleFn t_view_sample = nullptr;

// THE ROOT KEY: what the side commits to at the root before the hidden cards are known -- the land decision (with its
// sub-decisions: the fetch target and the face) and the actions in order (card, X, targets). Not the recorded
// breakpoint continuation (bp_choice, breakpoint_actions): under non-clairvoyant play a continuation after a draw is
// re-solved when the draw is seen, so it is not part of the root decision. Every plan that does nothing (no action; no
// land, or the land left to the heuristic) is one key, "<pass>", so the idle pass is one candidate whatever its
// sub-decision axes.
// `root` (the state the plan was found on; null = numbers as they are): an Aura's target that is a card of the side's
// OWN LIBRARY at the root (a land the plan fetches this turn and then enchants: fetch + Utopia Sprawl / Wild Growth) is
// keyed by its NAME, not its card number. Which copy a fetch takes is a fact of the sample (the library order), so by
// number the same decision got a different key on every sample (@44 / @43 / @42) and was dropped as "not playable on
// every sample" -- every fetch-then-Aura plan was excluded at K > 1 (duel-nc.md 6.9). Copies of one card are the same
// decision: an identity fold.
inline std::string TargetKey(int n, const GameState* root)
{
    if (root != nullptr && n > 0)
    {
        const Player& me = root->players[static_cast<std::size_t>(root->active_player_index)];
        for (std::size_t i = 0; i < me.library.size(); ++i)
        {
            const Card& c = me.library.RawAt(i);
            if (c.m_number == n) { return "L:" + c.m_name.str(); }
        }
    }
    return std::to_string(n);
}
inline std::string RootKey(const TurnSolver::Plan& p, const GameState* root = nullptr)
{
    if (p.actions.empty() && (!p.land_decided || p.land_to_play.empty())) { return "<pass>"; }
    std::string s = p.land_decided ? "land=" + p.land_to_play : "land=(heuristic)";
    if (!p.fetch_target.empty()) { s += ">" + p.fetch_target; }
    if (!p.land_face.empty()) { s += "/" + p.land_face; }
    for (const Action& a : p.actions)
    {
        s += " + " + std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str();
        if (a.chosen_x > 0) { s += "(x" + std::to_string(a.chosen_x) + ")"; }
        if (a.enchant_target != 0) { s += "@" + TargetKey(a.enchant_target, root); }
        if (!a.tutor_target.empty()) { s += ">" + a.tutor_target; }
    }
    if (p.legend_keep_turn != 0) { s += " lkeep" + std::to_string(static_cast<int>(p.legend_keep_turn)); }
    if (p.upkeep_legend_keep_choice >= 0) { s += " ulkeep" + std::to_string(static_cast<int>(p.upkeep_legend_keep_choice)); }
    if (p.upkeep_may_draw_choice >= 0) { s += " maydraw" + std::to_string(static_cast<int>(p.upkeep_may_draw_choice)); }   // P25
    return s;
}
inline std::string RootKey(const TurnSolver::SearchLine& l, const GameState* root = nullptr)
{ return l.phases.empty() ? std::string("<none>") : RootKey(l.phases.front().plan, root); }

// THE ROOT FILTER: read at the root of the side's main-phase search only (FSLineWin's outermost node: its plan loop and
// its breakpoint / tranche / Revelation wave loops). `include` = only plans whose key is in `keys`; otherwise every plan
// whose key is NOT in `keys` (the exclusion rounds). Inactive = every plan, byte-identical.
struct RootFilter
{
    bool active = false;
    bool include = true;
    std::vector<std::string> keys;
    const GameState* root = nullptr;   // the root state the keys were made for (RootKey's `root`)
    // Root plans this filter admitted since it was installed (FilterScope resets it). An include filter that admitted
    // a plan proves the candidate is PLAYABLE on the sample, whatever the search then returned (see SampleValue).
    mutable int admitted = 0;
    bool HasKey(const std::string& k) const
    { return std::find(keys.begin(), keys.end(), k) != keys.end(); }
    bool Admit(const TurnSolver::Plan& p) const
    {
        if (!active) { return true; }
        const std::string k = RootKey(p, root);
        bool in = false;
        for (const std::string& x : keys) { if (x == k) { in = true; break; } }
        const bool r = include ? in : !in;
        if (r) { ++admitted; }
        return r;
    }
};
inline thread_local RootFilter t_filter;
struct FilterScope
{
    RootFilter saved;
    FilterScope(bool include, std::vector<std::string> keys, const GameState* root = nullptr) : saved(t_filter)
    {
        t_filter.active = true; t_filter.include = include; t_filter.keys = std::move(keys); t_filter.root = root;
        t_filter.admitted = 0;
    }
    ~FilterScope() { t_filter = saved; }
    FilterScope(const FilterScope&) = delete;
    FilterScope& operator=(const FilterScope&) = delete;
};
// THE LOOKAHEAD ROOT FILTER (the death-turn tie-break's measurement, Agg::surv): an include filter read by
// TurnSolver::SolveWithLookahead at its OUTERMOST root only (outside any rollout). That solve TAKES it -- every solve it
// nests sees it inactive -- drops every root candidate whose key is not in it (counting the admitted ones back into
// `admitted`), and scores the admitted ones as usual, the idle pass included when "<pass>" is a key (it is scored, not
// returned unscored, so its death turn is measured too). Inactive = every candidate, byte-identical. Never read by
// FSLineWin (that is t_filter).
inline thread_local RootFilter t_swl_filter;
struct SwlFilterScope
{
    RootFilter saved;
    SwlFilterScope(std::vector<std::string> keys, const GameState* root = nullptr) : saved(t_swl_filter)
    {
        t_swl_filter.active = true; t_swl_filter.include = true; t_swl_filter.keys = std::move(keys);
        t_swl_filter.root = root; t_swl_filter.admitted = 0;
    }
    ~SwlFilterScope() { t_swl_filter = saved; }
    SwlFilterScope(const SwlFilterScope&) = delete;
    SwlFilterScope& operator=(const SwlFilterScope&) = delete;
};

// COMMON FIDELITY PER SAMPLE (MTG_NCK_COMMON_FIDELITY, heurarm NCK_COMMON_FIDELITY; DEFAULT OFF, a PROPOSAL --
// docs/design/duel-death-rank.md "Robustness proposal"). Under the FIT hybrid shape a search's win turn comes from ONE
// rollout pass whose depth is whatever the leafless probe LEFT budget for, so one sample's candidates can be valued at
// different rollout depths (CEN__MBurn__Merfolk__09 T1, sample 5: Swiftspear d1 no win, idle pass d3 T5).
//  * t_fsh_nest: FullSearchLineHybrid nesting on this thread (FshNestScope, TurnSolver.cpp). Only the OUTERMOST call
//    records or obeys the two values below, so a search nested inside one (an opponent model, a rollout) never does.
//  * t_fit_depth: the depth of the last outermost FIT rollout pass that completed (climb included); 0 = none ran (a
//    verified probe win, a skipped pass, a non-FIT shape). Written always (a plain thread-local store, play unchanged).
//  * t_fit_floor: > 0 raises the outermost FIT pass depth to at least this, clamped to the probe's depth
//    (FloorFitDepth). The pass keeps its overrun ceiling and its step-shallower retry, so it always terminates.
inline thread_local int t_fsh_nest = 0;
inline thread_local int t_fit_depth = 0;
inline thread_local int t_fit_floor = 0;
struct FshNestScope
{
    FshNestScope() { ++t_fsh_nest; }
    ~FshNestScope() { --t_fsh_nest; }
    FshNestScope(const FshNestScope&) = delete;
    FshNestScope& operator=(const FshNestScope&) = delete;
};
// Sets the floor for one search and clears the recorded depth, restoring the floor on exit.
struct FitFloorScope
{
    int saved;
    explicit FitFloorScope(int floor) : saved(t_fit_floor) { t_fit_floor = floor; t_fit_depth = 0; }
    ~FitFloorScope() { t_fit_floor = saved; }
    FitFloorScope(const FitFloorScope&) = delete;
    FitFloorScope& operator=(const FitFloorScope&) = delete;
};
// The FIT pass depth under a floor: never shallower than `floor`, never deeper than the probe's depth `dtop`, never
// shallower than the affordable depth `dpass` the walk chose. floor <= 0 = dpass unchanged.
inline int FloorFitDepth(int dpass, int dtop, int floor)
{
    if (floor <= 0) { return dpass; }
    return std::max(dpass, std::min(floor, dtop));
}
// Which (candidate, sample) values to re-score: `fdepth[c][k]` is the FIT rollout depth behind `values[c][k]` (0 =
// unknown or no pass). On each sample, every present candidate (values >= 0) with a known depth below the deepest known
// depth among that sample's present candidates gets one target, floored at that deepest depth. Unknown depths neither
// set the bar nor get a target. Sample-major order (k, then c), so a caller installs each sample once.
struct FidelityTarget { std::size_t c; std::size_t k; int floor; };
inline std::vector<FidelityTarget> FidelityTargets(const std::vector<std::vector<int>>& fdepth,
                                                   const std::vector<std::vector<int>>& values)
{
    std::vector<FidelityTarget> out;
    std::size_t K = 0;
    for (const std::vector<int>& v : values) { K = std::max(K, v.size()); }
    for (std::size_t k = 0; k < K; ++k)
    {
        auto depth_of = [&](std::size_t c) -> int
        {
            if (c >= values.size() || k >= values[c].size() || values[c][k] < 0) { return 0; }
            if (c >= fdepth.size() || k >= fdepth[c].size()) { return 0; }
            return std::max(0, fdepth[c][k]);
        };
        int top = 0;
        for (std::size_t c = 0; c < values.size(); ++c) { top = std::max(top, depth_of(c)); }
        if (top <= 0) { continue; }
        for (std::size_t c = 0; c < values.size(); ++c)
        {
            const int d = depth_of(c);
            if (d > 0 && d < top) { out.push_back({ c, k, top }); }
        }
    }
    return out;
}

// ONE CANDIDATE'S VALUE ON ONE SAMPLE, from the search with its root restricted to that candidate (`want`): `got` is
// the root key of the line the search returned, `admitted` the plans the root filter admitted.
//  * got == want: the line's win turn.
//  * got == "<none>" and the root admitted the plan: NO WIN on this sample (max_turns + 1). FSLineWin keeps a line only
//    for a plan that wins inside the horizon (its best starts at max_turns + 1, empty), so a playable plan that wins
//    nowhere on this sample comes back as no line at all. It is a sample on which the plan LOSES or stalls -- the
//    sweeper-shaped failure the K aggregate exists to count -- not a plan "not playable on this sample". (Defect found
//    in the fixed-key K = 4 runs, 2026-12-12: these were scored -1 = absent and the candidate dropped; in a decision
//    where one sample loses whatever it does, EVERY candidate was dropped and sample 0's answer played by default.)
//  * otherwise -1, ABSENT: the root never admitted the plan (it names a card only another sample drew, e.g. a card a
//    cantrip in the plan draws), or the search returned a different root (a filter leak; traced under MTG_NCK_TRACE).
inline int SampleValue(const std::string& want, const std::string& got, int win_turn, int admitted, int max_turns)
{
    if (got == want) { return win_turn; }
    if (got == "<none>" && admitted > 0) { return max_turns + 1; }
    return -1;
}

// THE AGGREGATE (one candidate's values on the K samples; win turn, max_turns + 1 = no win in that sample).
// Order: (1) more samples with a win -- the duel's outcome is win / loss, and a sample with no win is the sweeper-shaped
// failure (the plan dies or stalls in that world); (2) then the lower mean win turn, no-win counted as max_turns + 1 (the
// search's own scale: sooner is better, and it is the K = 1 objective when K = 1); (2b) then the later death in the
// samples not won (below; the caller measures it only for candidates tied on (1) and (2)); (3) then the candidate order
// (sample 0's answer first, i.e. the K = 1 choice wins exact ties). Weights (likelihood of each sample, default 1)
// multiply each sample's contribution to every sum.
// (2b) THE DEATH-TURN TIE-BREAK (MTG_DUEL_DEATH_RANK, part of the D-7 valuation; USER ruled ON 2026-12-26: "We should
// try to survive as long as possible"): among candidates EXACTLY tied on (1) and (2), the one that SURVIVES LONGER in
// the samples it does not win ranks first -- the weighted sum, over each candidate's no-win samples, of the turn it
// dies on there (SurvivalTurn). Without it every no-win sample counted the same whatever the death turn, so the
// K = 1 root's DR ordering never reached the K-sample choice. A RANKING only: it never outranks a difference in samples
// won or mean win turn, and it removes no candidate (the idle pass stays scored on every sample). `surv` empty (or a
// sample missing) = alive at the horizon (max_turns + 1), so a candidate without survival data is never ranked down.
struct Agg
{
    double wins = 0.0;   // weighted count of samples with a win
    double sum = 0.0;    // weighted sum of win turns (no win = max_turns + 1)
    double surv = 0.0;   // weighted sum, over the no-win samples, of the survival turn (higher = survives longer)
};
inline Agg Aggregate(const std::vector<int>& wt, int max_turns, const std::vector<double>& w = {},
                     const std::vector<int>& surv = {})
{
    Agg a;
    for (std::size_t k = 0; k < wt.size(); ++k)
    {
        const double wk = k < w.size() ? w[k] : 1.0;
        const int v = wt[k] > max_turns ? max_turns + 1 : wt[k];
        if (v <= max_turns) { a.wins += wk; }
        else { a.surv += wk * (k < surv.size() ? std::min(surv[k], max_turns + 1) : max_turns + 1); }
        a.sum += wk * v;
    }
    return a;
}
inline bool Better(const Agg& a, const Agg& b)
{
    constexpr double eps = 1e-9;
    if (a.wins > b.wins + eps) { return true; }
    if (a.wins < b.wins - eps) { return false; }
    if (a.sum < b.sum - eps) { return true; }
    if (a.sum > b.sum + eps) { return false; }
    return a.surv > b.surv + eps;
}
// (1) and (2) alone: the candidates the death-turn tie-break can separate (the caller computes survival only for these).
inline bool TiedOnWinTurns(const Agg& a, const Agg& b)
{
    constexpr double eps = 1e-9;
    return std::abs(a.wins - b.wins) <= eps && std::abs(a.sum - b.sum) <= eps;
}
// THE SURVIVAL TURN of one no-win sample, from the graded no-win leaf key (TurnSolver::LastCommittedTieBreak, lower =
// better) of the line the side's own lookahead commits on that sample with its root restricted to the candidate:
//   * kTbOwnDeath (the line kills us in our own turn): 0, the worst -- the root's OWN DEATH RANKS LAST;
//   * kTbOppDeathBase - d (DR: the line dies on the opponent's notional turn after our turn d): d;
//   * anything else -- a graded live leaf (alive at the horizon), a win the lookahead found, or no measurement
//     (kTbInvalid: an aborted / ungraded line, or no plan admitted): max_turns + 1, i.e. no evidence of a death.
// The constants mirror leafeval's (static_assert in TurnSolver.cpp).
inline constexpr long long kTbInvalid = 9223372036854775807LL;          // == leafeval::kInvalid
inline constexpr long long kTbOwnDeath = kTbInvalid - 1;                 // == leafeval::kOwnDeath
inline constexpr long long kTbOppDeathBase = kTbInvalid - (1LL << 20);   // == leafeval::kOppDeathBase
inline int SurvivalTurn(long long tb, int max_turns)
{
    if (tb == kTbOwnDeath) { return 0; }
    if (tb <= kTbOppDeathBase && tb >= kTbOppDeathBase - 1000) { return std::min(static_cast<int>(kTbOppDeathBase - tb), max_turns + 1); }
    return max_turns + 1;
}
// Index of the best candidate (values[c][k]). An EXACT tie on (1), (2) and (2b) goes to the lower `tie[c]` (the root's
// own land-drop ORDER among equal plans, see LandTieKey), then to the lower index. -1 when there is none. `tie` empty
// (or shorter than `values`) = every key 0, i.e. the lower index alone. `surv[c][k]` = candidate c's survival turn on
// sample k (read on its no-win samples only); empty / short = alive everywhere (no effect).
inline int Pick(const std::vector<std::vector<int>>& values, int max_turns, const std::vector<double>& w = {},
                const std::vector<int>& tie = {}, const std::vector<std::vector<int>>& surv = {})
{
    int best = -1;
    Agg ba;
    auto key = [&](std::size_t c) { return c < tie.size() ? tie[c] : 0; };
    static const std::vector<int> kNone;
    for (std::size_t c = 0; c < values.size(); ++c)
    {
        const Agg a = Aggregate(values[c], max_turns, w, c < surv.size() ? surv[c] : kNone);
        const bool exact_tie = best >= 0 && !Better(a, ba) && !Better(ba, a);
        if (best < 0 || Better(a, ba) || (exact_tie && key(c) < key(static_cast<std::size_t>(best))))
        { best = static_cast<int>(c); ba = a; }
    }
    return best;
}

// THE EXACT-TIE ORDER (land drop). Inside ONE sample's search, plans of equal value are ordered by the root
// enumeration's land rule (EnumeratePlansWithLand's final sort): the deck's DecisionProvider::LandPlanTieKey when it
// answers, else develop first (a plan that makes the land drop before one that does not) unless the provider banks the
// drop (PreferHoldLandDrop). The K aggregate compares candidates found on DIFFERENT samples, so that order was lost and
// an exact tie went to the candidate order (sample 0's answer first) -- an idle pass or a no-land plan that sample 0
// happened to return kept the tie over an equal plan that makes the drop (docs/design/duel-nc.md 6.10). This restores
// the root's own ORDER for exact ties only: it never outranks a difference in samples won or mean win turn, and it
// removes no candidate (the idle pass stays scored on every sample). `provider_key` = LandPlanTieKey's answer (-1 = no
// opinion); `plays_land` = the candidate plays the drop up front (land decided and named). Lower sorts first.
inline int LandTieKey(int provider_key, bool plays_land, bool provider_hold, bool develop_rule)
{
    if (provider_key >= 0) { return provider_key; }
    if (!develop_rule) { return 0; }
    if (provider_hold) { return plays_land ? 1 : 0; }
    return plays_land ? 0 : 1;
}
}   // namespace nck
