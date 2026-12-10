#pragma once
// PROTOTYPE A of the mana-payment redesign spike: the RESOURCE-TIME SOLVER
// (docs/design/unified-mana-payment-solver.md §6, §9.2 row A). Registered as MTG_MANA_SHADOW=resource.
//
// NOTHING HERE CHANGES PLAY. The solver reads a const board and a LineQuery and returns a Verdict; no engine path
// reads it. It never copies or mutates the board.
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

#include <cstdint>
#include <memory>
#include <string>

namespace manasolve
{

std::unique_ptr<IPaySolver> MakeResourceSolver();

// Diagnostics for tests and the report: the serialized model key of the last Solve on this thread (empty when the
// query was answered before the model was built), and the memo's size.
// AUGMENT'S SCALAR PREFILTER (session 6; in play, before any query is built). A SOUND upper bound on prototype A's
// order-free bound in units: false only when A's augment route could never pay `sel` (the total of the subset's bills
// exceeds the board's supply units plus a generous per-step bound on the supply each step adds). Per (board, cands)
// data are built once and cached (thread-local, keyed by a hash of the board and the candidate list), so an ask costs
// O(|sel|). `plan_land`: the board gains the plan's greedy land drop (consider's R4 board): one land's units are added.
// The (board, cands) tag both caches key on: a hash of the state's identity and contents (battlefield numbers, tapped
// and attachment bits, the floating pool, life gained, energy, hand size) and of the candidate list.
std::uint64_t ResourceAugmentTag(const GameState& st, const std::vector<Action>& acts, bool plan_land, bool pre_combat);
bool ResourceAugmentMayPay(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool plan_land,
                           bool pre_combat, std::uint64_t tag);
void ResourceAugmentPrefilterStats(long long& asks, long long& refused, long long& rebuilds);

const std::string& ResourceLastModelKey();
std::size_t ResourceMemoSize();
void ResourceMemoClear();

}  // namespace manasolve
