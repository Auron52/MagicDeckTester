#pragma once
// DUEL PRIORITY-POINT CENSUS (WP-S0; docs/design/duel-stack-priority.md sections 3.2, 3.9 and 4). LOGGING ONLY.
// The engine reports the EVENTS of the active side's real duel turn at which a priority point would open under the
// stack plan (a step, an object put on the stack: a spell, a trigger, an activated ability); the duel driver's census
// (src/duel/DuelCensus.cpp) turns each into points and asks, with a cheap precheck and no search, whether the
// point's holder could act there. Nothing here changes play: the hook only reads.
// NULL on every goldfish, control, mulligan, search and rollout thread; on a duel side's thread the driver installs it
// for that side's real turn only and only under MTG_DUEL_CENSUS=1 (src/duel/DuelRunner.cpp), and the census itself
// ignores every state but the installed real one (search / scorer copies are other objects). One thread-local
// pointer compare at each site otherwise.
#include <cstdint>
#include <vector>

struct GameState;
struct Card;

namespace duelcensus
{
enum class Ev : std::uint8_t
{
    Upkeep,        // the upkeep step, its triggers resolved (GameEngine::UpkeepTail's end)            -- CR 503
    Draw,          // the draw step after the draw (today's DrawStep window site)                     -- CR 504.2
    BeginCombat,   // beginning of combat after its triggers (today's BeginCombat window site)        -- CR 507
    Attackers,     // declare attackers after their triggers (today's AfterAttackers site); idx       -- CR 508.8
    Blockers,      // declare blockers after the declaration (today's AfterBlockers site)              -- CR 509.6
    Damage,        // combat damage; n = the damage steps (2 with a first-strike step)                -- CR 510.4
    EndStep,       // the end step after its triggers (today's EndStep window site)                   -- CR 513
    Cast,          // the active side's spell (not a copy) about to resolve (today's AfterCast); card -- CR 117.4
    EtbSpell,      // a creature spell with its own enters trigger (today's EtbTrigger window)
    Enters,        // a permanent entered (FireEtbWatchers); card = it, ctrl = its controller
    Landfall,      // n = the landfall watchers that trigger (FireLandfallTriggers' own walk), ctrl
    Dies,          // a creature died (OnCreatureDies); card = it, ctrl = its controller
    Chapter,       // a Saga chapter ability triggered (FireSagaChapter); ctrl
    Loyalty,       // a loyalty ability was activated (ApplyLoyaltyAbility); ctrl
    Activated,     // n non-mana activated abilities were activated (the executor's activation routes)
};
struct EvArgs
{
    const Card* card = nullptr;
    int ctrl = 0;   // the controller in the ACTIVE state: 0 the active side, 1 the other side's projection
    int n = 1;
    const std::vector<int>* idx = nullptr;   // Attackers: the attackers' battlefield indices
};
using Fn = void (*)(const GameState& s, Ev ev, const EvArgs& a);
inline thread_local Fn t_census = nullptr;
inline bool On() { return t_census != nullptr; }
inline void Note(const GameState& s, Ev ev, const EvArgs& a = EvArgs{})
{
    if (t_census != nullptr && a.n > 0) { t_census(s, ev, a); }
}
}  // namespace duelcensus
