#pragma once
// THE DUEL PRIORITY-POINT CENSUS (WP-S0 of docs/design/duel-stack-priority.md section 4). LOGGING ONLY: it counts, per
// duel and per point kind, the priority points the stack plan WOULD open on each side's real turns, and how many of
// them have a positive holder precheck, without constructing a legal menu or searching. Its purpose is to inform the
// cost projection of section 3.9 with measured candidate counts. MTG_DUEL_CENSUS=1 turns it on (default off); the driver
// (DuelRunner.cpp) installs the engine hook (core/DuelCensus.h) on the active side's thread for its real turn and prints
// one [duel-census] line per side at the end of the duel. Play is byte-identical with it on or off: it only reads.
//
// WHAT A POINT IS (section 3.2's table): a STEP point (upkeep, draw, beginning of combat, declare attackers, declare
// blockers, each combat damage step, end step), the point after the active side's SPELL is put on the stack, the
// enters-trigger point of a creature spell with its own enters trigger (today's EtbTrigger window), and a DESCRIPTOR
// point per object the stack plan would put on the stack: a cast trigger, an activated ability (loyalty apart), and a
// trigger of the families the plan lists (enters, landfall, dies, upkeep, attack, chapter). Trigger SOURCES are read off
// each card's oracle text at load (CardDefinition::census, an approximation by regex, stated in the design doc) except
// landfall, which the engine's own watcher walk counts exactly. A trigger of the OTHER side's permanent (a projection in
// the active state) is counted as FOREIGN (the G8 / Q3 set).
//
// THE PRECHECK (no search, no copy of the active state): does the holder appear to hold an instant-speed SPELL it can pay
// for now
// (an Instant or a flash card; mana from its untapped sources whose projection is still untapped in the active state; an
// alternative cost counts as payable), a payable HAND ability (cycling, channel), or a payable non-mana ACTIVATED
// ability of a permanent it can use now (its {T} needs it untapped and not summoning sick)? A fetchland's crack alone is
// reported apart (FETCH). It is a candidate filter, not an exact legal-action count or a formal bound: a tap ability's
// cost test can count mana from the permanent paying {T}, and the oracle traits can omit actions. For the existing
// windows (today's menus) the census also records whether the responder named
// the window (DuelResponseWindows) and whether its menu was non-empty (GenericWindow: the points searched today).
#include "../core/DuelCensus.h"

#include <string>

struct GameState;

namespace duelcensus
{
enum Kind : int
{
    KUpkeep = 0, KDraw, KBeginCombat, KAttackers, KBlockers, KDamage, KEndStep,   // the step points
    KCast, KEtbSpell,                                                           // today's object windows
    KCastTrig, KActivated, KLoyalty,                                            // descriptor points
    KTrigEnters, KTrigEtbWatch, KTrigLandfall, KTrigDies, KTrigUpkeep, KTrigAttack, KTrigChapter,
    kKinds
};
const char* KindName(int k);
inline bool IsStep(int k) { return k <= KEndStep; }

// The holder's approximate precheck. Pre::Any() = a candidate action was found (fetch cracks excluded).
struct Pre
{
    bool spell = false, hand = false, perm = false, fetch = false;
    bool Any() const { return spell || hand || perm; }
};
// The NON-active side: `active` is the active side's real state (the holder's permanents are projections there,
// duel::kProjBase + their number, controller 1), `own` the holder's own state (it is player 0 there).
Pre PrecheckOther(const GameState& active, const GameState& own);
// The ACTIVE side, on its own real state.
Pre PrecheckActive(const GameState& active);

struct Row
{
    long long open = 0;     // points reached
    long long foreign = 0;  // ...of them the other side's triggers (trigger kinds only)
    long long ypre = 0;     // ...at which the non-active side's precheck is positive
    long long yfetch = 0;   // ...at which its only action is a fetch crack
    long long xpre = 0;     // ...at which the active side's precheck is positive (step points only)
    long long yspell = 0, yhand = 0, yperm = 0;   // what made ypre positive (not exclusive)
    long long named = 0;    // today's windows: the responder named the window (its mask), so GenericWindow ran
    long long menu = 0;     // ...and its menu was not empty (a point searched today)
};
struct Tally
{
    Row k[kKinds];
    int turns = 0;    // the active side's real turns
    int yturns = 0;   // ...in which the non-active side's precheck was positive at some point
    int mixed = 0;    // ...positive at some points and negative at others (the precheck folds only within those)
    bool any_pos = false, any_neg = false;
    // W3-R3 (duel-control-response-architecture.md 3.6, the exchange census): the response exchanges searched on this
    // side's real turns, their leaves, the leaves a transposition memo answered, and the deepest act level reached. Its
    // own line ([duel-exch-census], FormatExchange): the [duel-census] line is unchanged.
    struct Exch { long long n = 0, leaves = 0, transposed = 0; int max_level = 0; long long by_level[8] = {}; } ex;
    void BeginTurn() { any_pos = any_neg = false; ++turns; }
    void EndTurn()
    {
        if (any_pos) { ++yturns; }
        if (any_pos && any_neg) { ++mixed; }
    }
    std::string Format() const;
    std::string FormatExchange() const;
};
struct Ctx
{
    const GameState* real = nullptr;   // the active side's real state (the only one counted)
    const GameState* own = nullptr;    // the non-active side's own state (read on the active side's thread while idle)
    Tally* tally = nullptr;
};
inline thread_local Ctx* t_ctx = nullptr;
// The engine hook (core/DuelCensus.h t_census) the driver installs.
void OnEvent(const GameState& s, Ev ev, const EvArgs& a);
// Today's GenericWindow (DuelRunner.cpp): the window `w` (duelhook::Window) was named; its menu was / was not empty.
void OnWindow(int w, bool menu_nonempty);
// W3-R3: an exchange searched at window `w` (duelhook::Window): the deepest act level it reached, its leaves (memo
// hits included) and the memo hits. Logging only (null when the census is off).
void OnExchange(int w, int max_level, long long leaves, long long transposed);
// The census is on for this thread (a tally installed): the exchange's [duel-exch] log lines are written only then.
inline bool Enabled() { return t_ctx != nullptr && t_ctx->tally != nullptr; }
}  // namespace duelcensus
