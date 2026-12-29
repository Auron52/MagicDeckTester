#pragma once
// DUEL INSTANT-SPEED RESPONSE WINDOW (docs/design/duel-s1-plan.md section 6 item 7; manifest "respond", set on the
// RESPONDING side). The duel driver (src/duel/DuelRunner.cpp) installs these on the ACTIVE side's helper thread for its
// real turn only; each hook checks that it is handed the installed REAL state (never a search, rollout or bottoming
// copy). Null (one thread-local pointer compare) on every goldfish, control and mulligan thread. Kept apart from
// DuelHooks.h, which SpellEffects.h includes, so only its call sites see it.
#include "GameState.h"

#include <cstdint>
#include <functional>
#include <vector>

struct CardDefinition;

namespace duelhook
{
// The attacker's real combat, after the declare-attackers triggers and before blocks (GameEngine): the defender may
// exile attackers with its Parallax Wave (searched jointly with its blocks). May rewrite atk_idx / declared_n; returns
// true iff the attacker's state changed (its committed line is then dropped).
using CombatRespFn = bool (*)(GameState& s, std::vector<int>& atk_idx, int exalted_bonus, int& declared_n);
inline thread_local CombatRespFn t_combat_response = nullptr;
// A cycling ability of the active side whose draw a replacer (Unpredictable Cyclone) would replace, just before the
// replacement applies (AIEngine's executor): the other side may respond (Force of Vigor on the replacer). Returns true
// iff the active state changed (the executor drops its committed line).
using CycleRespFn = bool (*)(GameState& s, const CardDefinition& cycled);
inline thread_local CycleRespFn t_cycle_response = nullptr;
// The active side's real END STEP, after its "at the beginning of the end step" triggers and before its cleanup
// (GameEngine::RunTurnFrom): the other side may cast Force of Vigor (duel-fov-audit.md section 7). Returns true iff the
// active state changed (the executor drops its committed line).
using EndStepRespFn = bool (*)(GameState& s);
inline thread_local EndStepRespFn t_end_step_response = nullptr;

// ---- GENERALISED NON-ACTIVE-SIDE WINDOWS (WP10a; docs/design/duel-audit-round2.md WP10, round-1 gap E2) -------------
// Five priority points of the ACTIVE side's real turn at which the OTHER side (the responder) may act at instant speed,
// and the active side may answer that action (its counter-response). The engine only opens the window; the duel driver
// (src/duel/DuelRunner.cpp GenericWindow) asks the responder's duel provider for its MENU (ai/duel/DuelResponse.h), and
// when the menu is not empty SEARCHES {pass} + the menu, with "pass" always a candidate. Null on every goldfish, control,
// mulligan, search and rollout thread; on a duel side's thread the driver installs it only for the real turn, and only
// while the responder's provider names at least one window (DuelResponseWindows, read before the turn): with every menu
// empty (the WP10a default) no window opens and a duel plays byte for byte as before.
//   BeginCombat    : the beginning-of-combat step, after its triggers, before attackers are declared (CR 507).
//   AfterAttackers : the declare-attackers step, after its triggers (CR 508.8), before the existing Wave / Force window.
//   AfterBlockers  : the declare-blockers step, after the declaration and its triggers, before combat damage (CR 509.6).
//   EndStep        : the end step, after its triggers and the existing Force of Vigor window, before cleanup (CR 513).
//   AfterCast      : each spell the active side cast, on the stack with its cast triggers resolved, just before it
//                    resolves (CR 117.4: both players pass with it on top). A counter keeps it from resolving.
//   DrawStep       : (WP10d) the draw step, after the draw, before the first main phase (CR 504.2): the last point at
//                    which the other side can act before the active side casts a sorcery-speed spell (Ranger-Captain
//                    of Eos's "your opponents can't cast noncreature spells this turn"). Last in the enum so the
//                    other windows keep their bits.
//   EtbTrigger     : (WP10e) a creature spell of the active side whose card has its own enters trigger
//                    (CardDefinition::self_etb_trigger), right after its AfterCast window and before it resolves. It
//                    stands for the priority the responder gets while that trigger waits on the stack (CR 603.3,
//                    117.3d): the engine enters the creature and resolves its trigger inline, so a response is split in
//                    two -- what it does to the board the creature enters (an option's `resolve`, applied now) and what
//                    it does to the creature itself (PrioritySite::after_resolve, applied as soon as the spell and its
//                    trigger have resolved; the trigger resolves with last-known information, CR 603.10a / 608.2h, so
//                    removing the creature only after it is the same outcome for every trigger that does not read the
//                    creature's own presence). A counter is not offered here (the spell is already resolving).
//                    Simplification, stated: "whenever another creature enters" watchers of the board's OTHER creatures
//                    that the response removes do not trigger (in the rules they trigger on the enter and resolve with
//                    last-known information). A creature with no enters trigger opens no such window: the responder's
//                    next priority is the next spell's AfterCast window (its costs already paid -- a cost reducer cannot
//                    be removed before it applies), begin combat, or the end step.
//                    (cand11: both WP10d's DrawStep and WP10e's EtbTrigger were added last; DrawStep keeps bit 5,
//                    EtbTrigger takes bit 6.)
//   ChainCopy      : (the Chain Lightning copy; docs/design/duel-small-set-cross-audit.md "Chain Lightning's missing copy")
//                    the active side's Chain Lightning (CardParams::chain_lightning_copy), or a copy of it, has just
//                    dealt its damage to the responder or a permanent the responder controls, inside its resolution
//                    (SpellEffects.h ContinueChainLightning, through duelhook::ChainCopyPriority): "that player ... may
//                    pay {R}{R}. If the player does, they may copy this spell and may choose a new target". Not a
//                    priority point and not a provider's window: the DRIVER builds its menu (pay {R}{R} and copy at
//                    each legal target; opresp::ChainCopyMenu), and the active side's answer to a copy that hits its
//                    own side includes copying it back (opresp::ChainCopyBacks). Its bit is set by the driver
//                    (opresp::ChainCopyWindows), never by DuelResponseWindows. Added last: the other windows keep
//                    their bits.
enum class Window : std::uint8_t { BeginCombat = 0, AfterAttackers, AfterBlockers, EndStep, AfterCast, DrawStep,
                                   EtbTrigger, ChainCopy };
constexpr int kWindowCount = 8;
// The windows a duel provider may name (DuelResponseWindows; the MTG_DUEL_WINDOW_PROBE diagnostic opens all of them):
// every window but the driver's ChainCopy.
constexpr unsigned kProviderWindowMask = (1u << 7) - 1u;
constexpr unsigned WindowBit(Window w) { return 1u << static_cast<unsigned>(w); }
inline const char* WindowName(Window w)
{
    switch (w)
    {
        case Window::BeginCombat:    return "begin-combat";
        case Window::AfterAttackers: return "after-attackers";
        case Window::AfterBlockers:  return "after-blockers";
        case Window::EndStep:        return "end-step";
        case Window::AfterCast:      return "after-cast";
        case Window::DrawStep:       return "draw-step";
        case Window::EtbTrigger:     return "etb-trigger";
        case Window::ChainCopy:      return "chain-copy";
    }
    return "?";
}
// What the engine hands a window (read-only for the window). After a window that changed the board the ENGINE re-finds
// the attackers by card number (RefindAttackers below) and continues with live indices.
struct PrioritySite
{
    // New S1 points use this discriminator. The existing window bitmask applies only to Window.
    enum class Kind : std::uint8_t { Window, Upkeep, CombatDamage, CastTrigger, InlineTrigger };
    Kind kind = Kind::Window;
    Window window = Window::EndStep;
    bool first_strike_step = false;              // CombatDamage: true after first-strike damage, false after regular
    const std::vector<int>* atk_idx = nullptr;   // AfterAttackers / AfterBlockers: the attackers (battlefield indices)
    int declared_n = 0;                          // ...the first declared_n of them were declared (the rest put attacking)
    int exalted_bonus = 0;                       // ...and the combat's exalted bonus (ResolveCombatDamage's argument)
    // AfterBlockers: per attacker k (atk_idx order) its declared blockers' card numbers. A blocker that leaves stays in
    // its row, so its attacker remains BLOCKED (CR 509.1h, 506.4); the row of an attacker that left is dropped.
    const std::vector<std::vector<int>>* blocks = nullptr;
    const StackEntry* spell = nullptr;           // AfterCast / EtbTrigger: the spell about to resolve (already popped)
    const StackEntry* object = nullptr;          // CastTrigger: native; InlineTrigger: virtual descriptor
    bool countered = false;                      // out, AfterCast: the window countered it and moved the card; skip it
    // W3-TRIG (duel-stack-priority.md G2; duel-control-response-architecture.md 3.9 / C9): a CastTrigger / InlineTrigger
    // site that sets this skips the trigger's resolution when the point sets `countered` (CR 701.5a: a countered ability
    // does nothing). A site that does not set it cannot honour a counter, so no menu may offer one there (Sublime
    // Epiphany's "counter target activated or triggered ability" reads it). Set today by the native cast triggers
    // (GameEngine::ResolveStack) and the attack-trigger sites whose resolution follows the point in the same iteration
    // (Adeline / Hero tokens, double team, hone, Utvara, quest counters, exile-top, Goblin Guide, attack land search).
    bool counterable = false;
    // out, EtbTrigger: the chosen response's part that acts on the entering creature, run on the active state right
    // after the spell (and its inline enters trigger) resolved. Empty = none.
    std::function<void(GameState&)> after_resolve;
    // ChainCopy: the resolving Chain Lightning's definition (the copies are copies of it).
    const CardDefinition* chain_def = nullptr;
    // out, ChainCopy: the player (an index of the active state) whose side the window's LAST copy damaged when that
    // player may still continue the chain, i.e. the responder after a copy that hit the responder's side; -1 when the
    // chain is over (nothing taken, the copy countered, or the active side already decided its copy-back in the window).
    int chain_next = -1;
};
// (W3-TRIG's TrigKindBit / kTrigKindsMask lived here; the W3 pre-merge kept W3-R3's duelresp::KindBit, DuelResponse.h,
// and moved the mask beside it as duelresp::kTrigKindsMask.)

// THE PENDING AFTER-RESOLVE (WP10e; EtbTrigger): `fn` runs on whatever state resolves the spell `spell_num` next on this
// thread (GameEngine::ResolveStack, right after EffectHandler::Resolve), then is cleared. Set by the engine from
// PrioritySite::after_resolve for the real game, and by the window scorer's playout thread for its probe. Empty on every
// goldfish, control, mulligan, search and rollout thread.
struct AfterResolve
{
    int spell_num = 0;
    std::function<void(GameState&)> fn;
};
inline thread_local AfterResolve t_after_resolve;
// Returns true iff the active state changed (the executor then drops its committed line, as the windows above do).
using PriorityFn = bool (*)(GameState& s, PrioritySite& site);
inline thread_local PriorityFn t_priority = nullptr;
// THE ACTIVE SIDE'S REAL STATE while t_priority is installed for its real turn (both routes set it beside t_priority:
// DuelRunner's in-process turn, DuelSplit's LocalPeer / RemotePeer), null otherwise. TurnSolver's apply_one reads it
// when a plan is applied to the REAL state (the human commit, AIEngine's main-2 kill scan): there the spell meets the
// other side's real AfterCast window, and the search's Hexcatcher prediction (GameState::duel_hex_search) is never
// applied. Every search / rollout copy has another address, so the prediction stays in the search (lockstep).
inline thread_local const GameState* t_real = nullptr;
// THE GAME ENDED IN A WINDOW (CR 704.5a / 704.5b, 104.3): a response left a player at 0 or less life (or otherwise
// lost), and the state-based-action check that follows it ends the game at once. The window sets this; the engine then
// plays nothing more of the turn: each window site and each step boundary of the turn returns, and the driver restores
// the active state the window recorded at that moment (so whatever the engine did while unwinding never happened).
// Only a window that TOOK a response sets it, so it is false in every goldfish / control game and in every duel turn in
// which no response was taken. The driver clears it after the turn.
inline thread_local bool t_turn_over = false;
inline bool TurnOver() { return t_turn_over; }
// A ChainCopy window changed the active state inside a spell's resolution (duelhook::ChainCopyPriority): the executor
// (GameEngine::ResolveStack) drops its committed line after that resolution, as the other windows do. False on every
// goldfish, control, mulligan, search and rollout thread.
inline thread_local bool t_resolution_changed = false;

// RE-DECIDING A RESOLUTION-TIME PIN INSIDE A RESOLUTION (s8fix-hulk2 item 1; ai/RespRedecide.h). World War Hulk's freed
// creature is cast INSIDE the Saga's resolution (SpellEffects.h CastSagaFreedCreature), never on state.stack, so the
// executor's after-response re-decision in GameEngine::ResolveStack (AIEngine::RedecideAfterResponse) cannot reach a
// freed Ghalta's hold-back. ResolveStack installs this around a duel side's real resolution (RedecideScope): `fn(ctx,
// state, entry, def)` re-decides the entry's Ghalta hold-back in place (true = changed); `responded` = a window on the
// resolving spell itself (the Saga) already changed our state. Null on every goldfish, search, rollout and forecast path.
using RedecideFn = bool (*)(void* ctx, const GameState& s, StackEntry& entry, const CardDefinition& def);
struct Redecide
{
    RedecideFn fn = nullptr;
    void* ctx = nullptr;
    bool responded = false;
};
inline thread_local Redecide t_redecide;
struct RedecideScope
{
    Redecide saved = t_redecide;
    RedecideScope(RedecideFn fn, void* ctx, bool responded) { t_redecide = Redecide{ fn, ctx, responded }; }
    ~RedecideScope() { t_redecide = saved; }
    RedecideScope(const RedecideScope&) = delete;
    RedecideScope& operator=(const RedecideScope&) = delete;
};

// The attackers `nums` (card numbers, in atk_idx order) re-found after a window changed the board: those still on the
// battlefield attacking under the active player's control keep their order; `declared_n` becomes how many of the first
// `declared_before` are left (CR 506.4: a creature removed from combat stops being an attacking creature).
inline void RefindAttackers(const GameState& s, const std::vector<int>& nums, int declared_before, std::vector<int>& atk,
                            int& declared_n)
{
    atk.clear();
    declared_n = 0;
    for (std::size_t k = 0; k < nums.size(); ++k)
    {
        for (std::size_t i = 0; i < s.battlefield.size(); ++i)
        {
            const Permanent& p = s.battlefield[i];
            if (p.card.m_number != nums[k] || p.controller_index != s.active_player_index) { continue; }
            atk.push_back(static_cast<int>(i));
            if (static_cast<int>(k) < declared_before) { ++declared_n; }
            break;
        }
    }
}
}  // namespace duelhook
