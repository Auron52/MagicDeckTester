#pragma once
// duel-cfcost (2026-12-31): THE COUNTERFACTUAL PREFETCH -- an IDENTITY-CLASS speedup of an NC-K world's own search
// (logs/duel/duel-cfcost.md). USER 2026-12-31: "Ideally the median would be closer to 5 seconds, but we can make do with
// 10 if needed. I also agree that we don't want it taking longer than a minute to make its plays." and "I don't think
// cutting the forecast games or turns is a particularly good idea because it misses too much."
//
// THE PROBLEM. A lookahead line that removed / added / re-dealt something reads a SET counterfactual of the forecast
// (DuelLandForecast.cpp RemovalCounterfactual): a forecast game keyed by the set, played on its FIRST read while the reading
// search waits. One world's search reads its sets one after another, so its wall is its own search plus every set game
// it is the first to read (EE vs Stompy T2: ~100 addition games of ~0.85 s per world, ~90% of the world's wall).
//
// THE PREFETCH (MTG_DUEL_CF_PREFETCH, DEFAULT ON where it can run: the parallel-worlds mode's speculative stage 1, i.e.
// the human route and MTG_DUEL_PAR_WORLDS >= 2; =0 = off). Beside each world's real stage-1 search a DRY TWIN runs the
// same search on its own lane (a discarded parworlds::Lanes: none of its counters or game units are merged back). Each set
// the twin's lines reach is POSTED to a pool of prefetch workers, which play it with the forecast's own maker; the twin
// does not wait (it reads the set's game if it is already played, else what the line would read with no set at all), so
// it runs ahead of the real search at search speed and keeps the workers fed.
//
// WHY THE REAL SEARCH IS BYTE-IDENTICAL. The real read path is unchanged: the set's canonical cache entry is still built by
// exactly the reader that builds it without the prefetch, inside the same std::call_once, with the same `removed`. The only
// change is HOW that build obtains the game: if a prefetched game of the same forecast has the same key AND an EQUAL
// `removed` (every entry's num / dest / pos / at, and every addition's projection compared as a whole Permanent), its
// turns and units are copied instead of calling the maker -- and the maker is a pure function of the forecast's frozen
// inputs and `removed` (it plays on a fresh scratch thread prepared as the forecast's own and charges no budget: the
// LAZYFC contract the main-forecast prefetch and the lanes already rest on). A queued game the reader reaches first is
// taken back and played by the reader itself; an unequal one is ignored. The twin never touches a canonical entry (it only
// looks one up), and every budget, counter and cache it touches is its own lane's. Not under MTG_FCAST_AFFORD (whose
// admission reads whether a game was already played: the twin's alternative / counter reads would move it).
//
// A speculative game nobody reads costs CPU and changes nothing. Workers: MTG_DUEL_CF_PREFETCH_THREADS (value-carrying;
// default = the CPUs this process may run on). Exit line: "[cf-prefetch] ...".
#include <memory>

namespace parworlds { struct Hooks; }

namespace duel
{
namespace cfpf
{
bool On();         // MTG_DUEL_CF_PREFETCH (DEFAULT ON; =0 off)
int Passes();      // MTG_DUEL_CF_PREFETCH_PASSES (value-carrying; default 2): twin passes per world while its search runs
class Pool;
// One vote's prefetch pool (its workers and the games it posted). Construct and destroy on the deciding thread; destroy
// only after every twin posting to it has joined. Destruction drops the games not yet started and joins the running ones.
std::shared_ptr<Pool> NewPool(const parworlds::Hooks* hooks);
// A dry twin's scope on its lane thread: RemovalCounterfactual posts to `pool` instead of playing, and never waits.
class DryScope
{
public:
    explicit DryScope(Pool* pool);
    ~DryScope();
    DryScope(const DryScope&) = delete;
    DryScope& operator=(const DryScope&) = delete;
    long long Posted() const;   // games this scope posted so far (new to the pool)
private:
    Pool* m_prev;
    long long m_posted0;
};
// The per-vote line (MTG_DUEL_DCOST=1, LOG ONLY).
void LogVote(const Pool& pool, int k);
}  // namespace cfpf
}  // namespace duel
