// s12fix-vote3 (logs/duel/s12fix-vote3.md): set11 FIX-QUEUE items 37 and 38.
//   * #37 (AB__vADK__Cyclone__MBurn__00 r4 seq 51): the sound bound against the steps after it -- the dropping leader
//     (NcK.h LeadEligible / BoundLeader, s12fix-cyc), the idle-yield re-admission (SumOnlyCut / IdleLeadAtTop /
//     YieldReadmitSet, MTG_NCK_BOUND_YIELD_READMIT) and the lever guard (BoundValueCutsAllowed, MTG_NCK_BOUND_LEVER_GUARD).
//   * #38 (AB__CH__Cyclone__MBurn__00 r2 seq 21-26): the seed re-solve survives the NC draw count
//     (ExecDropResolve.h PhaseReentryWanted, MTG_NC_SEED_RESOLVE_KEEP).
#include <doctest/doctest.h>

#include "ai/ExecDropResolve.h"
#include "ai/NcK.h"

#include <cstddef>
#include <string>
#include <vector>

namespace
{
constexpr int kMax = 15;
constexpr int kNw = kMax + 1;

// One vote, every cell scored: the bound as AIEngine runs it (a leader among the eligible candidates, the idle pass never
// cut, every other candidate cut when CannotBeat), then the aggregate's DroppingFilter and Pick. Returns the candidate
// played. `elig[c]` = LeadEligible; `drops[c]` = the root plan dropped a declared cast.
int PlayVote(const std::vector<std::vector<int>>& v, const std::vector<char>& elig, const std::vector<char>& drops,
             std::size_t pass, int now, std::vector<char>* cut_out = nullptr)
{
    const std::size_t n = v.size();
    int lead = -1;
    nck::Agg la;
    for (std::size_t c = 0; c < n; ++c)
    {
        if (elig[c] == 0) { continue; }
        const nck::Agg a = nck::Aggregate(v[c], kMax);
        if (lead < 0 || nck::Better(a, la)) { lead = static_cast<int>(c); la = a; }
    }
    std::vector<char> cut(n, 0);
    const std::vector<char> known(v[0].size(), 1);
    for (std::size_t c = 0; c < n; ++c)
    {
        if (static_cast<int>(c) == lead || c == pass) { continue; }
        if (lead >= 0 && nck::CannotBeat(la, v[c], known, now, kMax)) { cut[c] = 1; }
    }
    std::vector<std::size_t> idx;
    std::vector<char> dr;
    for (std::size_t c = 0; c < n; ++c)
    {
        if (cut[c] != 0) { continue; }
        idx.push_back(c);
        dr.push_back(drops[c]);
    }
    std::vector<std::vector<int>> agg;
    std::vector<std::size_t> ai;
    for (std::size_t j : nck::DroppingFilter(dr)) { agg.push_back(v[idx[j]]); ai.push_back(idx[j]); }
    if (cut_out != nullptr) { *cut_out = cut; }
    const int p = nck::Pick(agg, kMax);
    return p < 0 ? -1 : static_cast<int>(ai[static_cast<std::size_t>(p)]);
}
}  // namespace

TEST_CASE("s12fix-vote3 #37: seq 51 -- a dropping leader no longer cuts every land drop (the pass is not the lone survivor)")
{
    const int N = kNw;
    // AB__vADK__Cyclone__MBurn__00 r4 seq 51 (int13j, 16 worlds, Cyclone on one land, T4). Cands 0 and 3 declare Seething
    // Song on two lands (a dropped cast); 1, 2, 5, 6 are the land plans; 4 is the idle pass. Per-world win turns as traced.
    const std::vector<std::vector<int>> v{
        { 5, 5, 5, 5, 5, 5, 5, N, 5, 5, 5, N, 5, N, 5, 5 },   // 0 {Mountain + Song + Ponder}  (drops)
        { 6, 5, 7, 5, 6, 6, 6, N, N, 6, 6, N, 5, N, 5, N },   // 1 {Mountain}
        { 6, 6, 5, 6, 6, 6, 6, N, 6, 6, 6, N, 5, N, N, N },   // 2 {Mountain + Curator}
        { 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, N, 5, N, 5, 5 },   // 3 {Island + Song + Ponder}    (drops)
        { N, N, 8, N, N, 7, 7, N, N, 7, 7, N, N, N, 7, N },   // 4 <pass>
        { 6, 5, 6, 5, 6, 6, 6, N, N, 6, 6, N, N, N, N, N },   // 5 {Island}
        { 6, 6, 5, 5, 6, 5, 6, N, 5, 6, 6, N, 5, N, N, N },   // 6 {Island + Curator}
    };
    const std::vector<char> drops{ 1, 0, 0, 1, 0, 0, 0 };
    // The defect (every candidate may lead): cand 3 leads, the bound cuts the land plans 1, 2, 5, 6 (and here 0 too: in the
    // game its cells were its own worlds' proposals, never cut), the filter removes the dropping cand 3, and the idle pass
    // is PLAYED -- no land on one land.
    std::vector<char> cut;
    CHECK(PlayVote(v, { 1, 1, 1, 1, 1, 1, 1 }, drops, 4, 4, &cut) == 4);
    CHECK(cut == std::vector<char>{ 1, 1, 1, 0, 0, 1, 1 });
    // The fix (MTG_NCK_BOUND_CLEAN_LEAD; a known dropping line is not LeadEligible): a clean land plan leads, is kept, and
    // wins the vote.
    std::vector<char> elig(v.size(), 0);
    for (std::size_t c = 0; c < v.size(); ++c) { elig[c] = nck::LeadEligible(true, true, drops[c]) ? 1 : 0; }
    const int played = PlayVote(v, elig, drops, 4, 4);
    CHECK(played != 4);
    CHECK(drops[static_cast<std::size_t>(played)] == 0);
    CHECK(played == 6);   // {Island + Curator}: 11/16, the best summed turn of the clean plans (the leader)
}

TEST_CASE("s12fix-vote3 #37: a sum-only cut is re-admitted as the idle yield's rival")
{
    // A land-only plan is Pick's choice; its extension (same land + Curator) wins as many worlds one turn later, so the
    // bound cut it on the summed key alone -- and the yield (MTG_NCK_IDLE_LANDONLY) could never play it.
    const std::vector<std::vector<int>> v{
        { kNw, kNw, 6, 6 },   // 0 <pass>
        { 5, 5, 6, 6 },       // 1 {Mountain}            land-only, 4/4, sum 22: Pick and the bound's leader
        { 5, 6, 6, 6 },       // 2 {Mountain + Curator}  4/4, sum 23
    };
    const std::vector<char> known(4, 1);
    const nck::Agg lead = nck::Aggregate(v[1], kMax);
    REQUIRE(nck::CannotBeat(lead, v[2], known, 3, kMax));
    CHECK(nck::SumOnlyCut(lead, v[2], known, 3, kMax));
    // A cut on worlds won, or an absent cut, is not sum-only.
    CHECK_FALSE(nck::SumOnlyCut(lead, { 5, kNw, 6, 6 }, known, 3, kMax));
    CHECK_FALSE(nck::SumOnlyCut(lead, { 5, -1, 6, 6 }, known, 3, kMax));
    // Unscored worlds count as wins this turn: a candidate that can still reach the leader is not cut at all.
    CHECK_FALSE(nck::CannotBeat(lead, { 5, 6, kNw, kNw }, { 1, 1, 0, 0 }, 3, kMax));

    const std::vector<char> bounded{ 0, 0, 1 }, bsum{ 0, 0, 1 };
    const std::vector<double> bwins{ 0.0, 0.0, lead.wins };
    const std::vector<char> keep{ 1, 1, 0 }, idle{ 1, 1, 0 }, may{ 0, 1, 1 };
    double wmax = 0.0;
    CHECK(nck::IdleLeadAtTop(v, keep, idle, kMax, &wmax));
    CHECK(wmax == doctest::Approx(4.0));
    const std::vector<std::size_t> ra = nck::YieldReadmitSet(bounded, bsum, bwins, wmax, true, may);
    REQUIRE(ra.size() == 1);
    CHECK(ra[0] == 2);
    // Scored in full, it is the yield's rival of the land-only pick (the same land and something more).
    const std::vector<char> ext{ 0, 0, 1 };
    CHECK(nck::IdleRival(v, 1, { 1, 1, 1 }, { 1, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, kMax, {}, -1, &ext) == 2);
    // ...and Pick still plays the leader: the re-admitted candidate cannot win the vote on its own.
    CHECK(nck::Pick(v, kMax) == 1);

    // Not re-admitted: the yield cannot run (the only kept idle candidate, the pass at 2/4, is below a 4/4 cast plan) ...
    const std::vector<std::vector<int>> v2{ v[0], v[1], v[2], { 5, 5, 5, 5 } };
    CHECK_FALSE(nck::IdleLeadAtTop(v2, { 1, 0, 0, 1 }, { 1, 1, 0, 0 }, kMax, &wmax));
    CHECK(wmax == doctest::Approx(4.0));
    CHECK(nck::YieldReadmitSet({ 0, 0, 1, 0 }, { 0, 0, 1, 0 }, { 0, 0, 4, 0 }, wmax, false, { 0, 1, 1, 1 }).empty());
    // ... the cut was on worlds won (or against a leader below the top) ...
    CHECK(nck::YieldReadmitSet(bounded, { 0, 0, 0 }, bwins, 4.0, true, may).empty());
    CHECK(nck::YieldReadmitSet(bounded, bsum, { 0.0, 0.0, 3.0 }, 4.0, true, may).empty());
    // ... or it can never be a rival (a first main with a searched main 2 admits land-only rivals only; the idle pass).
    CHECK(nck::YieldReadmitSet(bounded, bsum, bwins, 4.0, true, { 0, 1, 0 }).empty());
    // A candidate no longer bounded is not re-admitted twice.
    CHECK(nck::YieldReadmitSet({ 0, 0, 0 }, bsum, bwins, 4.0, true, may).empty());
}

TEST_CASE("s12fix-vote3 #37: the lever guard keeps only the absent cut under a non-(1)(2) first key")
{
    CHECK(nck::BoundValueCutsAllowed(true, false, false));    // the defaults: value cuts as before
    CHECK_FALSE(nck::BoundValueCutsAllowed(true, true, false));   // MTG_NCK_ALIVE_LAMBDA on
    CHECK_FALSE(nck::BoundValueCutsAllowed(true, false, true));   // MTG_NCK_LIFE_TWIN_POOL on
    CHECK(nck::BoundValueCutsAllowed(false, true, true));     // MTG_NCK_BOUND_LEVER_GUARD=0: the old cuts
}

TEST_CASE("s12fix-vote3 #38: a seed re-solve re-enters the phase even when the cycled card was already known")
{
    using execdrop::PhaseReentryWanted;
    using execdrop::ReentryAfterPass;
    // AB__CH__Cyclone__MBurn__00 r2: the pass cycled Street Wraith (a searched seed), drew the Mountain Ponder had shown
    // (known at the decision: zero unknown draws) and asked for the seed re-solve. Before: the NC draw count replaced the
    // request and the phase ended -- no land drop.
    ReentryAfterPass p;
    p.nc_redraw = true;
    p.take_turn = true;          // TakeTurn returns true with m_seed_resolve set
    p.new_unknown_draws = 0;
    p.seed = true;
    CHECK(PhaseReentryWanted(p, true));
    CHECK_FALSE(PhaseReentryWanted(p, false));   // MTG_NC_SEED_RESOLVE_KEEP=0: the old loss
    // A window ended the game: nothing more is played.
    ReentryAfterPass over = p;
    over.turn_over = true;
    CHECK_FALSE(PhaseReentryWanted(over, true));
    // The other requests and the unknown-draw rule are unchanged.
    ReentryAfterPass q;
    q.nc_redraw = true;
    q.take_turn = true;
    CHECK_FALSE(PhaseReentryWanted(q, true));    // nc: the return value is replaced by the draw count
    q.new_unknown_draws = 1;
    CHECK(PhaseReentryWanted(q, true));
    ReentryAfterPass w;
    w.nc_redraw = true;
    w.bp = true;
    CHECK(PhaseReentryWanted(w, true));
    w.bp = false; w.drop = true;
    CHECK(PhaseReentryWanted(w, true));
    w.drop = false; w.window = true;
    CHECK(PhaseReentryWanted(w, true));
    // Off nc_redraw (goldfish, clairvoyant) TakeTurn's return decides, as before.
    ReentryAfterPass g;
    g.take_turn = true;
    CHECK(PhaseReentryWanted(g, true));
    g.take_turn = false;
    CHECK_FALSE(PhaseReentryWanted(g, true));
}
