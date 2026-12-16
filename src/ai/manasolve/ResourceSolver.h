#pragma once
// PROTOTYPE A of the mana-payment redesign spike: the RESOURCE-TIME SOLVER
// (docs/design/unified-mana-payment-solver.md §6, §9.2 row A). Registered as MTG_MANA_SHADOW=resource.
//
// The default-off augment path reads these verdicts. The resource flow reads a const board; conditional bills
// additionally require isolated strict and SAFE engine replays. The caller's board is never mutated.
//
// SHAPE (one sentence per part; the .cpp's section headers follow the same order):
//   * BOARD MODEL   -- every untapped source the controller has, as a Source: lanes of units (colour mask, tags,
//                      per-unit objective cost), a kind (plain / filter / pay-sacrifice), the time it is available.
//   * FORWARD PASS  -- walks the line's steps in order; each step's card goes through ONE effect function per
//                      mechanic (EffectOf*), which adds sources, floats, Aura windows or cost reductions for LATER
//                      steps, and the step's bill becomes demand nodes.
//   * FLOW          -- supply lanes -> demand nodes, an edge when the lane exists by the demand's time and its
//                      colours / tags satisfy the pip; feasibility = every demand saturated (a min-cost max-flow).
//   * CHOICE SEARCH -- the non-flow mechanics (a land Aura host's tap window, a filter's mode and activation time),
//                      enumerated depth-first with the relaxed network (every choice at its most generous value at
//                      once) as the bound. Every entry is an EXTRA-SEARCH use and is recorded in Stats::uses.
//   * ORDER         -- Fixed, or NearestPayable: the anchor if it pays, else enabler permutations with plain steps
//                      last, nearest (fewest inversions) first, then plain steps pulled back toward their anchor slot.
//   * OBJECTIVE     -- §11 Q1's default order as lexicographic per-unit costs on the flow: one-shots, attackers,
//                      life, energy, haste {C} on a non-creature, then the provider's rank.
//   * MEMO          -- one per thread; key = the serialized model + line, so whatever the solver reads is keyed.
#include "LineQuery.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace manasolve
{

std::unique_ptr<IPaySolver> MakeResourceSolver();

// Fixed-order refinement, also used after a conflicting live certificate. Fixes the
// existing resource choices and cast order, then refines a flow's physical
// activation fees against prefix life. A completing strict/SAFE witness is
// required; exhaustion remains Unmodeled until life-event coverage is complete.
Verdict ResourceLifeBudgetPrototype(const LineQuery& q);
// Complete-witness life checks / repairs / additional flows / proved repairs /
// check ns / repair ns. Physical work; repaired verdicts are never model-memoed.
void ResourceLifeBudgetStats(std::array<long long, 6>& out);

// One deterministic default order: inexpensive resource enablers first, haste grants
// before affected dorks, then the approved A-E constraints. Noncast steps are barriers.
// Uses the same one-step resource model as the solver's existing enabler classification.
// A stronger Aura may precede weaker Auras after a fixed-prefix funding proof with a later host tap/untap held.
// At most one complete stronger-first candidate is checked per query; no cast permutations.
std::vector<int> ResourceIdealOrder(const LineQuery& q, int* conflicts = nullptr);

// Diagnostics for tests and the report: the serialized model key of the last Solve on this thread (empty when the
// query was answered before the model was built), and the memo's size.
// AUGMENT'S SCALAR PREFILTER (session 6; in play, before any query is built). A SOUND upper bound on prototype A's
// order-free bound in units: false only when A's augment route could never pay `sel` (the total of the subset's bills
// exceeds the board's supply units plus a generous per-step bound on the supply each step adds). Per (board, cands)
// data are cached (thread-local, keyed by `tag`; a candidate's one-step model is built the first time a subset holding
// it is asked), so an ask costs O(|sel|). `plan_land`: the board gains the plan's greedy land drop (consider's R4
// board): one land's units are added.
// `tag` identifies the (board, cands) the per-candidate data are cached for (Play.cpp: the open AugScope's id).
bool ResourceAugmentMayPay(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool plan_land,
                           bool pre_combat, std::uint64_t tag);
// The coupled cost family needs a fresh engine proof and the ordinary plan's
// existing provider order. This classifies a query; it is not a payability test.
bool ResourceSubsetNeedsBillProof(const std::vector<Action>& acts, const std::vector<int>& sel);
// Extra capacity for the enumerator's scalar ceiling, using the SAME one-step resource summaries as the
// prefilter. All candidates' gains are optimistic together; unsupported interactions return INT_MAX.
// This only lets subsets reach their ordinary gate (and A on an old refusal); it admits no plan itself.
int ResourceAugmentWalkExtra(const GameState& st, const std::vector<Action>& acts, bool pre_combat, std::uint64_t tag,
                            int credited_mana_bound = -1,
                            const std::vector<std::vector<int>>* exclusive_groups = nullptr,
                            std::vector<unsigned char>* unsafe_candidates = nullptr,
                            int* safe_extra = nullptr);
const std::string& ResourceAugmentLastRefusal();   // MTG_AUGMENT_PREFILTER_CHECK diagnostic
// AUGMENT'S FAST MEMO PROBE (session 7): the solver memo's verdict for `sel` (in the plan's order, on `st`), its key
// assembled from per-candidate pieces cached with the prefilter's (same `tag`) instead of building the query. 1 / 0 /
// -1 = Payable / Unpayable / other; -2 = not answered here (a miss; `plan_land` boards, whose land drop depends on the
// subset). A cached hard board obstruction also returns -1, without a line key;
// it cannot answer any nonempty line, while the empty line remains payable.
// Call after ResourceAugmentMayPay for the same tag. ResourceAugmentFastKey: the key it built (diagnostic).
int ResourceAugmentMemoProbe(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool plan_land,
                             std::uint64_t tag, bool ext);
const std::string& ResourceAugmentFastKey();
// The same probe for Solve::consider's LANDED board (session 8): `board` is the board after the undecided plan's greedy
// drop (TurnSolver::BoardWithLandHold), asked as a gate-style line (no plan land). Its per-candidate data live in their
// own slot keyed by `tag` (the caller's (scope, hold) id), so they never evict the prefilter's. `board` must stay alive
// and unchanged while the tag is in use. ResourceAugmentLandedClear drops every slot (the caller's board cache evicted).
int ResourceAugmentMemoProbeOn(const GameState& board, const std::vector<Action>& acts, const std::vector<int>& sel,
                               std::uint64_t tag, bool pre_combat, bool ext);
void ResourceAugmentLandedClear();
// AUGMENT'S SCALED REFUSAL MEMO (Play.cpp AskImpl; exact, see ResourceSolver.cpp for why the key covers everything a
// refusal depends on). On a SCALED board's scope (the prefilter's `tag` on `board`, or the consider board's landed `tag`),
// true = this subset is a remembered model refusal (AskImpl answers -1, as the solve would). `key` is left non-empty when
// the subset is eligible: after a full solve, pass it to ResourceScaledRefusalStore iff ResourceScaledLastModelRefusal().
// Call after ResourceAugmentMayPay / ResourceAugmentMemoProbeOn for the same tag.
bool ResourceScaledRefusalProbe(const GameState& board, const std::vector<Action>& acts, const std::vector<int>& sel,
                                std::uint64_t tag, bool landed, bool pre_combat, bool ext, std::string& key);
bool ResourceScaledLastModelRefusal();   // the last top-level Solve on this thread was a scaled line's model refusal
void ResourceScaledRefusalStore(std::string&& key);
void ResourceScaledRefusalClear();        // per game (Play.cpp GameBegin)
void ResourceScaledRefusalLandedClear();
void ResourceScaledRefusalStats(std::array<long long, 4>& out);   // hits / stores / scope builds / fragment builds
// PURE CONSUMER (augment's subset dominance, Play.cpp; session 8): candidate j of the prefilter's current (board, cands)
// slot -- built, and its one-step model adds no supply (no new source, no growth), untaps / re-taps nothing, grants no
// haste and is no hasteable dork. Call after ResourceAugmentMayPay for the subset holding j.
// MTG_RESOURCE_ORDER_SEARCH (diagnostic): print this thread's per-game ordering census ([resource-order-stats]) and clear it.
void ResourceOrderStatsDump(const char* job, int gi);
void ResourceAugmentPrefilterStats(long long& asks, long long& refused, long long& rebuilds, long long& cand_builds);
// Physical work only (memo hits add nothing), including final-plan certificate verification queries.
void ResourceOutletRetireStats(long long& fires, long long& tries, long long& ns);
// Engine-proved conditional bills: calls / extra solver calls / proofs / relaxed
// passes / proof elapsed ns / extra-solver elapsed ns. Counts physical work only.
void ResourceConditionalBillStats(std::array<long long, 6>& out);
// Scaled-family queries / accepted witnesses / additional complete engine proofs /
// proof elapsed ns. A conditional-bill proof is reused, not run or timed twice.
void ResourceScaledStats(std::array<long long, 4>& out);
void ResourceAuraPriorityStats(long long& probes, long long& hits, long long& ns, long long& complete);

const std::string& ResourceLastModelKey();
std::size_t ResourceMemoSize();
void ResourceMemoClear();
// MTG_MANA_MEM_STATS (diagnostic): this thread's cross-game caches -- names, entry counts, and a full release (call only
// after the thread's last game; BatchRunner measures the allocator's in-use bytes around each release).
int ResourceCacheKinds();
const char* ResourceCacheName(int k);
std::size_t ResourceCacheEntries(int k);
std::size_t ResourceCacheEstBytes(int k);   // the byte caps' estimate (memo, aug parts, aug candidates; else 0)
void ResourceCacheRelease(int k);

}  // namespace manasolve
