#pragma once
// THE RESPONSE MENUS of the generalised non-active-side windows (WP10a; docs/design/duel-audit-round2.md WP10, round-1
// gap E2). The windows themselves are core/DuelResponseHooks.h (where the engine opens them) and the driver's
// GenericWindow (src/duel/DuelRunner.cpp, which searches them). This header is what a deck's DUEL provider fills:
//   * as the RESPONDER (the other side's turn): DuelResponseWindows -- which windows it may act in, read from its own
//     state before that turn -- and DuelResponseMenu -- its legal instant-speed actions at one window;
//   * as the ACTIVE side: DuelCounterMenu -- its answers to the responder's action (the counter-response).
// "Pass" (do nothing) is never listed: the driver ALWAYS offers it, at every window and for every answer, and it wins
// every tie (CLAUDE.md "DO NOTHING MORE IS ALWAYS AN OPTION"). The menu restricts and orders; the driver SEARCHES what
// is listed (the no-greedy rule: a menu may prune an option, it may not pick one). Every default here is EMPTY, so with
// no deck overriding them (WP10a) no window opens and a duel plays byte for byte as before; 10b (Enchanted Evening) and
// 10c (the opponents) fill them in their <Deck>Duel classes (ai/duel/<Deck>Duel.h).
//
// THE TWO STATES. A window runs on the ACTIVE side's thread against its REAL state, in which the responder's permanents
// are projections (duel::kProjBase + the responder's card number, controller 1) and the responder's hand, library and
// mana pool do not exist. So an action is written as up to three closures:
//   pay_active  -- what its casting changes in the ACTIVE state at once: the responder tapping its projected lands, the
//                  active side paying its own cost for an answer;
//   resolve     -- its effect in the ACTIVE state when it resolves (a creature destroyed, a projection exiled by a Wave,
//                  a pump); skipped when it is countered. Effects on the responder's projections reach the responder's
//                  own state through the channel (Diff / Apply) after the turn, like every other change there;
//   pay         -- what it changes in the RESPONDER's own state (the card leaving its hand, its mana, its library): run on
//                  the responder's thread after the turn (ApplyResponses), and on the window scorer's copy of that state.
//                  Paid even when countered (CR 601.2h: costs are paid on casting).
// Each closure is copied and may run several times (once per scored candidate, then for real), so it must be a pure
// function of the state it is handed and of what it captured by value. After the closures the driver runs the creature
// state-based actions (SbaKillDeadCreatures), so a closure may leave lethal damage marked.
#include "../../core/DuelResponseHooks.h"
#include "../../core/CastLock.h"   // P11: DropLockedCasts below

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace duelresp
{
struct Option
{
    std::string label;                                   // the [duel-resp] log ("Lightning Bolt -> Tarmogoyf")
    std::function<void(GameState& active)> pay_active;   // casting it, in the active side's state (may be empty)
    std::function<void(GameState& active)> resolve;      // resolving it, in the active side's state (may be empty)
    // A destroy option can report targets that LEFT before death triggers return them under the same card number.
    // GenericWindow uses this only to invalidate the pending spell's targets; it invokes this INSTEAD of resolve.
    std::function<void(GameState& active, std::vector<int>& departed)> resolve_with_departures;
    std::function<void(GameState& owner)> pay;           // in the responder's own state, after the turn (may be empty)
    // WP-C3 (Counterspells, 2026-12-24): the responder's OWN-state part of the action's RESOLUTION (Remand's and
    // Dismiss's draw, Brainstorm's draws, a flash creature entering), as opposed to `pay` (its costs). Run after `pay`
    // (and after the answer's own `pay`) ONLY when the active side's answer did not counter it -- before, a countered
    // Remand still drew. A responder's option only (an answer is never answered). May be empty.
    std::function<void(GameState& owner)> resolve_own;
    // A PITCH alternative cost (Force of Will; CardParams::pitch_alt_cost_*): the colour ("W".."G") of the card(s) the
    // responder exiles from its hand as it casts, and how many. WHICH card is the driver's SEARCHED pitch (DuelRunner
    // PitchOp: SearchPitch, memoised, a human asked -- Force of Vigor's route with a colour), run in the responder's
    // state right after `pay`. Empty = no pitch. The life it costs is the option's own `pay_active` (paid once).
    std::string pitch_color;
    int pitch_count = 0;
    // AfterCast, a responder's option only: it counters the spell that opened the window, which goes to this zone of
    // its owner's (the driver moves it: a copy ceases to exist, a flashback spell is exiled). None = not a counter.
    enum class Counter : std::uint8_t { None, Graveyard, Hand, LibraryTop };
    Counter counter = Counter::None;
    // A responder's option the active side may answer (a counter-response is searched for it). False only for what
    // does not use the stack (a mana ability, a special action: CR 605.3a, 116.2); spells and activated or triggered
    // abilities (Aether Vial's put included) can be answered.
    bool answerable = true;
    // An ACTIVE side's answer only: it counters the responder's action, whose `resolve` is then skipped (its `pay` and
    // `pay_active` stand).
    bool counters_answered = false;
    // WP10d. A TAX COUNTER ("counter target spell unless its controller pays {N}": Vodalian Hexcatcher, Mausoleum
    // Wanderer): N > 0 on a responder's AfterCast counter. The driver then offers the active side the answer "pay {N}"
    // whenever it can still pay it (GenericWindow); paying is a searched answer like any other, and not paying is its
    // pass. 0 = an unconditional counter.
    int tax = 0;
    // W1-10 PERPLEX ("counter target spell unless its controller discards their hand"): true on a responder's AfterCast
    // counter of that kind. The driver then offers the active side the answer "discard your hand", searched like "pay
    // {N}" (not discarding is its pass, and the spell is countered). Never set against an empty hand: the counter
    // would do nothing then, so it is not offered at all (CounterLegal's fold). False = no such rider.
    bool unless_discard_hand = false;
    // WP10d. The option is a SPELL being cast (so a counterspell may target it): its card's definition and its number in
    // the caster's own state. Null for an ability, a special action or a put (nothing a counterspell can target).
    const CardDefinition* spell_def = nullptr;
    int spell_number = 0;
    // P11 THE CAST LOCK: the spell this option CASTS when it leaves spell_def unset -- an ACTIVE side's answer (nobody
    // answers an answer, so answers carry no spell_def) or a composite whose cast part is not the answerable object (the
    // flash Hexcatcher cast-and-sacrifice). Read only by DropLockedCasts. Null for abilities, puts, special actions and
    // copies (a copy is not cast, CR 707.10).
    const CardDefinition* cast_def = nullptr;
    // E25 (W1-5): the X chosen for this spell (CR 107.3: X is its chosen value on the stack, so its mana value counts it,
    // CR 202.3e). Read by the active side's answer menu (AnswerOptions -> FactsOf) so an exact-mana-value counter
    // (Spell Snare) sees the spell's real stack mana value. 0 = no X, or X chosen as 0 -- every responder spell cast
    // today (no response menu casts an X spell above 0), so setting it is the job of the first menu that does.
    int spell_x = 0;
    // ORDERING ONLY (E1 with the USER's Q4 amendments, DuelBase::OrderBounceOptions): the opposing permanent this option
    // answers, as its card number in the ACTIVE side's state, and whether the answer is temporary (a bounce). 0 = none.
    // Never read by the driver: the menu stays searched in full.
    int order_target = 0;
    bool order_temporary = false;
    // WP10e, an EtbTrigger option only: its part that acts on the ENTERING creature, run on the active state right after
    // the spell and its inline enters trigger resolved (PrioritySite::after_resolve). May be empty.
    std::function<void(GameState& active)> after_resolve;
    // WP10e: this option, not pass, wins a TIE with pass (and with any option that does not set it). The default (false)
    // keeps "pass wins every tie". Set ONLY by a deck rule the USER gave (Enchanted Evening's loop sweep: "eliminate
    // creatures at the first chance"); the search still decides -- a strictly better pass or option beats it.
    bool wins_ties = false;
    // WP10e, AfterCast / EtbTrigger: after an option moves permanents, the pending spell's permanent targets --
    // battlefield indices -- are re-found by card number (DuelRunner GenericWindow). A target in
    // drop_spell_targets that left stays illegal even if a trigger returned that card number as a new object.
    bool remap_spell_targets = false;
    // AfterCast, a spell with SEVERAL targets that the option makes only PARTLY illegal (Searing Blaze: its creature
    // exiled or blinked by the Wave, its player still there): the active-state card numbers of the permanent targets it
    // made illegal. The spell still resolves for the rest (CR 608.2b); the driver drops these from its fixed-burn pin
    // (DuelRunner DropPinTargets), because a blinked permanent comes back under the SAME card number here although it is
    // a new object the spell cannot reach (CR 400.7). Empty = nothing dropped.
    std::vector<int> drop_spell_targets;
    // CHAIN LIGHTNING'S COPY (the ChainCopy window, core/DuelResponseHooks.h; opresp::ChainCopyMenu / ChainCopyBacks).
    // An ACTIVE side's answer only: it is not a response on the stack but the decision the answered action's resolution
    // hands to the active side (the copy back at the responder: "that player may pay {R}{R} ... and copy"), so its
    // pay_active and resolve run AFTER the answered action resolved (and never when that action was countered).
    bool resolves_after = false;
    // A Chain Lightning copy (either side's): the player, an index of the ACTIVE state, whose side the copy damages (who
    // may continue the chain); -1 for every other option. Read by the driver only (PrioritySite::chain_next).
    int chain_hit = -1;
};

// WP-C3: does a responder's option RESOLVE, given the active side's answer `xo` (null = no answer)? Not when the answer
// counters it (counters_answered) -- unless the answer is the resolution's own hand-off (resolves_after, the Chain
// Lightning copy back), which acts after it. The driver runs the option's `resolve` (active state) and `resolve_own`
// (its own state) only when this is true; its `pay` and `pay_active` always stand (CR 601.2h).
inline bool OwnResolutionRuns(const Option* xo) { return xo == nullptr || !xo->counters_answered || xo->resolves_after; }

// THE RESPONDER'S CHOICES AT RESOLUTION (WP-C2; docs/design/duel-review-set1-plan.md). Some actions carry a decision
// that the rules make WHILE they resolve, after information the window did not have: Brainstorm's put-back (after the
// three draws), Long-Term Plans' card, the Curator of Mysteries scry before a cycling draw, Unpredictable Cyclone's
// "you may cast" of the walk's hit. Such an action's `pay` asks OwnerChoose with the number of candidates and a closure
// applying candidate i to a state; whoever runs the pay decides how the candidate is chosen:
//   * the driver's REAL application of the responder's actions (and every reconstruction of "the responder's state now"
//     within the turn) installs a SEARCHED chooser (DuelRunner: each candidate applied to a copy and played forward by
//     the responder's engine, scored as the Force of Vigor pitch is; memoised for the turn, so every reconstruction
//     agrees with the real one);
//   * a human responder is asked (decision type duel_owner_choice);
//   * with no chooser installed -- the menu's own dry run (which only learns what the action taps) and the window
//     scorer's forecast (FovForecast: the leaf's playout, beyond the window search's horizon) -- candidate 0, the
//     provider's default, is the playout policy.
// The choice never changes what the OTHER side sees during the window (an option whose choice would reach the active
// state leaves its `resolve` empty: what it put onto our battlefield reaches the other side through the channel at the
// end of the turn), so the real choice and the scorer's default cannot disagree about the active state.
struct OwnerChoice
{
    std::string what;                                   // "Brainstorm put-back", "Cyclone free cast", ... (log / human)
    int n = 0;                                          // the candidates, 0..n-1 (0 = the provider's default)
    std::function<void(GameState& own, int i)> apply;   // candidate i, applied to the responder's state (player 0)
    std::function<std::string(int i)> describe;         // candidate i, for a human and the log
};
using OwnerChooser = std::function<int(const GameState& own, const OwnerChoice& c)>;
inline thread_local const OwnerChooser* t_owner_chooser = nullptr;
struct OwnerChooserScope
{
    const OwnerChooser* prev;
    explicit OwnerChooserScope(const OwnerChooser* c) : prev(t_owner_chooser) { t_owner_chooser = c; }
    ~OwnerChooserScope() { t_owner_chooser = prev; }
    OwnerChooserScope(const OwnerChooserScope&) = delete;
    OwnerChooserScope& operator=(const OwnerChooserScope&) = delete;
};
// The candidate `pay` applies (see above). Never out of range.
inline int OwnerChoose(const GameState& own, const OwnerChoice& c)
{
    if (c.n <= 1 || t_owner_chooser == nullptr || !*t_owner_chooser) { return 0; }
    const int k = (*t_owner_chooser)(own, c);
    return k < 0 ? 0 : (k >= c.n ? c.n - 1 : k);
}

// P11 THE CAST LOCK IN THE WINDOWS (core/CastLock.h): drop every option of `out` that CASTS a spell (spell_def, else
// cast_def) which player `who` of `active` -- the active side's state at the window: the responder is player 1 there,
// the active side player 0 -- is locked out of. Abilities, puts, tax payments and every other option stay, and "pass"
// is the driver's. Called by the driver right after a menu is filled (DuelRunner BuildWindowMenu for the responder,
// the counter-menu sites for the active side), so every deck's menu obeys the lock with no per-menu code. Never called
// on the ChainCopy window, whose options are copies (CR 707.10: not cast). A no-op (one mask test) without a lock.
inline void DropLockedCasts(const GameState& active, int who, std::vector<Option>& out)
{
    if (!AnyCastLock(active)) { return; }
    out.erase(std::remove_if(out.begin(), out.end(), [&](const Option& o)
              {
                  const CardDefinition* d = o.spell_def != nullptr ? o.spell_def : o.cast_def;
                  return d != nullptr && CastLocked(active, who, *d, CastWhen::InstantSpeed);
              }), out.end());
}

// The window a responder's menu is asked for.
struct MenuCtx
{
    duelhook::Window window = duelhook::Window::EndStep;
    const GameState* active = nullptr;   // the active side's REAL state at the window (read only; the responder is 1)
    const GameState* owner = nullptr;    // the responder's own state NOW: as before the turn, with the costs of its
                                         // earlier responses this turn paid (read only; the responder is player 0)
    const duelhook::PrioritySite* site = nullptr;   // the attackers / blocks / spell of the window
    // The responder is a HUMAN (its menu is shown, it picks): the provider's heuristic prunes of the responder's own
    // decisions do not apply (human play keeps every legal option). The window runs on the ACTIVE side's thread
    // in-process, where HumanPlayActive() reads false even for a human responder, so the driver says so here.
    bool human = false;
};

// The responder's action the active side is asked to answer.
struct CounterCtx
{
    duelhook::Window window = duelhook::Window::EndStep;
    const GameState* active = nullptr;   // the active side's state with the action cast (its pay_active applied)
    const Option* answering = nullptr;   // the responder's action, on the stack
    const duelhook::PrioritySite* site = nullptr;
    // WP10d: can the RESPONDER (the answered spell's controller) still pay {n} generic now? A tax counter ("unless its
    // controller pays") is offered only when it cannot: the payment costs it nothing it could use on the active side's
    // turn, so paying is the answer it would take (a sound dominance; see CounterResponses). Unset = it cannot pay.
    std::function<bool(int n)> payer_can_pay;
    // WP10d: the responder's own state now (read only; it is player 0 there), e.g. its graveyard for Drown in the Loch's
    // mana-value bound. May be null.
    const GameState* responder = nullptr;
};

// The menu interface, mixed into every duel provider by DuelBase (ai/duel/DuelBase.h); the driver reaches it with a
// dynamic_cast of the side's provider. Every default is empty.
class Responder
{
public:
    virtual ~Responder() = default;
    // The windows (duelhook::WindowBit mask) this side MAY act in during the other side's coming turn, read from its own
    // state (player 0) before that turn. 0 = none: no window opens, nothing is copied, nothing is searched.
    virtual unsigned DuelResponseWindows(const GameState& own) const
    {
        (void)own;
        return 0;
    }
    // Its legal instant-speed actions at one window of the other side's turn, without "pass" (always offered).
    virtual void DuelResponseMenu(const MenuCtx& c, std::vector<Option>& out) const
    {
        (void)c;
        (void)out;
    }
    // As the ACTIVE side: its answers to the responder's action, without "pass" (always offered). One level deep: the
    // responder does not answer an answer (a counter war is not modelled: WP10d gives every deck its counterspells as
    // responses and as answers, but an answer is never itself answered).
    virtual void DuelCounterMenu(const CounterCtx& c, std::vector<Option>& out) const
    {
        (void)c;
        (void)out;
    }
};
}  // namespace duelresp
