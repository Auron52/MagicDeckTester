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
#include <memory>
#include <string>
#include <vector>

namespace duelresp
{
// ---- W3-R3: THE EXCHANGE'S STACK (docs/design/duel-control-response-architecture.md 3.1-3.2) ------------------------
// The driver-local stack of one exchange (src/duel/DuelExchange.h), NOT GameState::stack. Object 0 is the window's own
// object (PrioritySite::spell / object, or nothing in a step window): it has no Option, and its effects are the engine's,
// run by the window's continuation. Objects 1.. are the options cast or activated during the exchange, bottom to top.
struct Option;
struct ExObj
{
    std::shared_ptr<const Option> opt;   // null for object 0
    int ctrl = 0;                        // 0 = X (the active side), 1 = Y (the responder)
    int ordinal = 0;                     // its position when pushed (0 = the window's object); never reused
    bool gone = false;                   // countered while on the stack: skipped when the stack reaches it
    int target = -1;                     // a COUNTER's target ordinal, fixed when pushed (CR 601.2c); -1 = not a counter
    // S10FIX-RULES item 3 (CR 603.3, 117.3): the "becomes the target" triggers this object caused that are still ON THE
    // STACK ABOVE IT (X-state card numbers of Phantasmal Image copies it targets: PermanentBecomesTarget). They resolve
    // when the stack unwinds to them (Exchange::ResolveTop), not at the push, so the active side can answer while the
    // doomed Image is still there -- e.g. sacrifice it to Vodalian Hexcatcher. Empty for every other object.
    std::vector<int> trig;
};
struct ExStack
{
    std::vector<ExObj> objs;             // bottom (object 0) .. top
    const ExObj* ByOrdinal(int ord) const
    {
        for (const ExObj& o : objs) { if (o.ordinal == ord) { return &o; } }
        return nullptr;
    }
    ExObj* ByOrdinal(int ord)
    {
        for (ExObj& o : objs) { if (o.ordinal == ord) { return &o; } }
        return nullptr;
    }
    // The topmost object that is still on the stack (not gone); null when only gone objects (or none) are left.
    const ExObj* TopLive() const
    {
        for (auto it = objs.rbegin(); it != objs.rend(); ++it) { if (!it->gone) { return &*it; } }
        return nullptr;
    }
};
// W3-R3 (3.5): A CHOICE MADE WHILE AN OBJECT RESOLVES by `decider` (a tax payment, a Fact or Fiction split). The driver
// opens a choice node of the decider (max for Y, min for X: the zero-sum read), candidates 0..n-1 in provider order,
// candidate 0 the default (the horizon policy when the node is not admitted). The application is split by state, as an
// Option's closures are, because Y's state is not at hand on the real path (its side is queued as an owner op):
//   apply_active -- candidate i in X's state (the active side's; may be empty);
//   apply_owner  -- candidate i in Y's own state (player 0 there; run after the turn on the real path; may be empty).
// `stops_counter(i)`: candidate i makes the resolving object's COUNTER do nothing ("unless its controller pays": the
// payment). The object still resolves otherwise (its other effects stand). Empty = never.
// (Design deviation, stated: 3.5 wrote one `apply(X, Y, i)`; the split is what the real path needs.)
struct ResChoice
{
    int decider = 0;                                         // 0 = X, 1 = Y
    std::string what;                                        // "tax {2}", "Fact or Fiction split" (log / human)
    int n = 0;                                               // candidates 0..n-1 (0 = the default)
    std::function<void(GameState& active, int i)> apply_active;
    std::function<void(GameState& owner, int i)> apply_owner;
    std::function<bool(int i)> stops_counter;
    std::function<std::string(int i)> describe;
    // W3-R9: the viewer prompt type when a HUMAN decides this choice (a string literal: "duel_tax_pay", "fof_separate",
    // "fof_pile", ...). Null = the exchange's default (DuelExchange.h AskTypeAt: "duel_res_choice").
    const char* ask_type = nullptr;
};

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
    // s12fix-levers #42 (MTG_DUEL_ENDSTEP_USE_TIE, DEFAULT OFF; a USER tie-break question): the option spends ONLY what
    // our untap restores -- mana and the tap of an untapping permanent (Aether Vial's put of a creature from hand: the
    // card is deployed, not spent; an instant draw or a mana-only cycle: the card replaces itself). No life, no
    // sacrifice, no pitch, no delve, no card spent without a draw. Set by the menu builders (OpponentResponses.cpp: the
    // Vial puts, the mana-only cycles, the end-step Draw-class instants at delve 0) from the option's printed shape, never
    // from hidden cards. Read only by the end-step root rule (exch::RootRules::untap_use); every other reader ignores it.
    bool untap_restored = false;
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
    // (W3-R3 / R3b: CHAIN LIGHTNING'S COPY BACK is no longer an answer with a `resolves_after` hand-off. In the exchange
    // it is a FOLLOW-UP of the responder's copy -- the decision the copy's resolution hands to the player it hit ("that
    // player may pay {R}{R} ... and copy") -- built by the window driver from opresp::ChainCopyBacks and decided at the
    // choice node it opens (DuelExchange.h); its pay_active runs as it is put on the stack, its resolve when it resolves.)
    // A Chain Lightning copy (either side's): the player, an index of the ACTIVE state, whose side the copy damages (who
    // may continue the chain); -1 for every other option. Read by the driver only (PrioritySite::chain_next).
    int chain_hit = -1;

    // ---- W3-R3: THE EXCHANGE FIELDS (duel-control-response-architecture.md 3.1). Every default reproduces the
    // behaviour above, so an option built before R3 means in an exchange exactly what it meant in the one-level window.
    // WHAT KIND OF STACK OBJECT IT IS (Sublime's "counter target activated or triggered ability" reads it; a counterspell
    // needs Spell). Special = a mana ability or a special action: never on the stack (answerable = false). Read through
    // ObjOf(), which derives it when left at Auto: spell_def != nullptr -> Spell, else Activated.
    enum class Obj : std::uint8_t { Auto, Spell, Activated, Triggered, Special };
    Obj obj = Obj::Auto;
    // A COUNTER's target: the ORDINAL of the exchange object it counters (0 = the window's own spell / trigger, k = the
    // k-th object pushed in this exchange). -1 = the legacy meaning: a responder's `counter` targets object 0, an active
    // side's `counters_answered` targets the responder's object it answered (the live top when it is cast). Its
    // destination is `counter` (Graveyard when None: an answer's own Y-side moves sit in its legacy `pay`).
    int counter_target = -1;
    // `resolve_own` (above) IS the design's `resolve_owner`: the RESPONDER's state on resolution, whoever controls the
    // object. For an active side's object it is its effect in Y's state when it resolves (never when it is countered or
    // fizzles). The legacy answers still carry their Y-side effects in `pay` (Remand's back_to_hand): exact while an answer
    // can never be answered (cap 2); they move to resolve_own when the cap is lifted (R5, the D2 migration).
    // WHERE THE CARD GOES WHEN IT LEAVES THE STACK (D2 / CR 702.34a / Gearhulk). The DRIVER moves it, from its
    // controller's Player::casting; no closure does. Only for an option with card_number != 0 (the new shape: the
    // driver also takes the card from the hand into `casting` when it is cast, CastToStack); card_number 0 = the legacy
    // shape (the builder moved the card itself) or no card (an ability, a copy): the driver moves nothing.
    enum class Leave : std::uint8_t { Graveyard, ExileAlways /*flashback*/, ExileIfGraveyard /*Gearhulk*/, None /*copy*/ };
    Leave leave = Leave::Graveyard;
    int card_number = 0;
    // LEGALITY RECHECK ON RESOLUTION (CR 608.2b), in the states the effect applies to (`owner` null when the driver does
    // not track Y's state, i.e. at cap 2). False = every target is illegal: the object does nothing (no draw) and leaves
    // as countered-on-resolution. Empty = untargeted (always resolves). A counter whose target object is gone fizzles
    // without this (the driver checks it).
    std::function<bool(const GameState& active, const GameState* owner, const ExStack& stack)> targets_legal;
    // RESOLUTION FOLLOW-UPS (3.2 / section 6): objects this one puts on the stack when it resolves (an enters trigger,
    // the free recast, a copy), built from the post-resolution states (`owner` as in targets_legal; the driver passes
    // the window's owner state when it does not track Y). Each returned option is a CHOICE of `push_decider` (-1 = this
    // object's controller, 0 = X, 1 = Y): the driver opens a choice node (one child per option, plus "decline" when
    // push_may), never a pick. A chosen follow-up is pushed as an object of the decider (its pay_active / pay run as it
    // is put on the stack) and is not an act (no cap counts it).
    std::function<std::vector<Option>(const GameState& active, const GameState* owner)> on_resolve_push;
    int push_decider = -1;
    bool push_may = true;
    // RESOLUTION CHOICES (3.5): a tax payment, a Fact or Fiction split. A legacy tax counter (tax > 0, no res_choices)
    // gets its payment choice from the driver (decider: the countered object's controller).
    std::function<std::vector<ResChoice>(const GameState& active, const GameState* owner)> res_choices;

    // A responder's option: the permanents it TARGETS, as card numbers in the ACTIVE state (review of duel sweep 2,
    // finding 1). Their "becomes the target" triggers (a Phantasmal Image copy's sacrifice: PermanentBecomesTarget) go on
    // the stack above the option and resolve before any answer to it, so the exchange runs them right after pay_active --
    // before the active side's answer -- and a countered Bolt at an Image still sacrifices it. The option's own resolve
    // keeps its resolution-time check (then a no-op). Empty = it targets no permanent.
    std::vector<int> target_numbers;
};

// W3-R3: the option's stack-object kind (Option::obj; Auto derived).
inline Option::Obj ObjOf(const Option& o)
{
    if (o.obj != Option::Obj::Auto) { return o.obj; }
    if (!o.answerable) { return Option::Obj::Special; }
    return o.spell_def != nullptr ? Option::Obj::Spell : Option::Obj::Activated;
}

// (W3-R3: WP-C3's OwnResolutionRuns is gone with the one-level window. In the exchange an object's `resolve` and
// `resolve_own` run exactly when it RESOLVES -- not when a counter made it gone, not when it fizzles (CR 608.2b); its
// `pay` and `pay_active` always stand (CR 601.2h). DuelExchange.cpp FinishResolve / BeginResolve.)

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
//   * W3-R9 / R9b: INSIDE A WINDOW'S EXCHANGE (Y's state tracked) each such choice of a resolving object's resolve_own is
//     a CHOICE NODE of Y (DuelExchange.h Pending::Own): searched there (a human asked there), and the queued owner op
//     replays the picks scripted, so the real application and every reconstruction agree without asking again;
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
    // STAGE-2 MILL M-C2 (docs/design/duel-stage2-mill.md; MTG_DUEL_EOT_ARCHIVE_TRAP): did the ACTIVE side search its
    // library this turn (Archive Trap's "If an opponent searched their library this turn, you may pay {0}")? 1 = yes,
    // 0 = no, -1 = unknown (a menu built outside the real turn, e.g. a hold forecast): unknown offers only the printed
    // cost. Read off the active side's search_count against its value at the start of the turn (RespCtx::x_search_base).
    int active_searched = -1;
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

// W3-R3 (3.4): ONE NODE OF AN EXCHANGE, as the holder's menu sees it. Public information only: the stack's objects
// (bottom = object 0 .. top), what each is, and who controls it. `owner` is null when the driver does not track Y's state
// (cap 2) -- the default menu then answers only the level-1 / level-2 shapes, which never read it beyond the existing
// contexts. Under nc the driver hands an X-held node Y's MODEL, never Y's real state (3.7).
struct ExchangeCtx
{
    duelhook::Window window = duelhook::Window::EndStep;
    const duelhook::PrioritySite* site = nullptr;
    bool holder_is_active = false;       // X (the active side) holds priority; false = Y (the responder)
    const GameState* active = nullptr;   // X's state at this node (Y's permanents projections; read only)
    const GameState* owner = nullptr;    // Y's state at this node (player 0 there; read only); may be null
    struct Item
    {
        int ordinal = 0;
        int ctrl = 0;                    // 0 = X, 1 = Y
        Option::Obj obj = Option::Obj::Spell;
        const CardDefinition* def = nullptr;   // a spell's card (object 0: the window's spell; null for an ability)
        int number = 0;                  // its card number in its controller's state (0 = none)
        int target = -1;                 // a counter's target ordinal (-1 = not a counter)
        bool gone = false;
        std::string label;
    };
    std::vector<Item> stack;
    int level = 0;                       // acts so far in this exchange
    std::function<bool(int n)> other_can_pay;   // can the OTHER player still pay {n} generic now (CounterCtx's payer_can_pay)
    bool human = false;
    // The level-1 / level-2 shapes, for the default dispatch below: the window's menu context (Y at the root) and the
    // counter context of the Y object on top (X on top of one Y object). Null when the node is neither.
    const MenuCtx* as_menu = nullptr;
    const CounterCtx* as_counter = nullptr;
};
// W3-R3 (C9, 3.9): the bit of an S1 priority-point kind for Responder::DuelExchangeKinds.
constexpr unsigned KindBit(duelhook::PrioritySite::Kind k) { return 1u << static_cast<unsigned>(k); }
// W3-TRIG: the S1 trigger-point kinds of a side's trigger-window mask (RespCtx::trig_mask; opresp::TriggerWindowKinds).
// (TRIG wrote its own duelhook::TrigKindBit, the same value; the W3 pre-merge kept this KindBit.)
constexpr unsigned kTrigKindsMask = KindBit(duelhook::PrioritySite::Kind::CastTrigger)
                                  | KindBit(duelhook::PrioritySite::Kind::InlineTrigger);

// The menu interface, mixed into every duel provider by DuelBase (ai/duel/DuelBase.h); the driver reaches it with a
// dynamic_cast of the side's provider. Every default is empty.
class Responder
{
public:
    // W3-R3 (3.4): THE EXCHANGE MENU, both roles, every node: the holder's legal instant-speed actions, without pass.
    // The DEFAULT is the card-driven dispatch: Y at level 0 with only object 0 on the stack -> DuelResponseMenu (today's
    // menu, unchanged); X with one Y object on top -> DuelCounterMenu (today's answers, its counter_target that object);
    // every deeper node -> opresp::ExchangeMenu (the counter family generalised over the stack; reached only when the
    // driver's limits admit a deeper act, i.e. from R5 on). A deck that overrides DuelResponseMenu / DuelCounterMenu
    // keeps its shape at levels 1-2 through this default; one that needs its own deeper shape overrides this too.
    virtual void DuelExchangeMenu(const ExchangeCtx& c, std::vector<Option>& out) const
    {
        if (c.as_menu != nullptr) { DuelResponseMenu(*c.as_menu, out); return; }
        if (c.as_counter != nullptr) { DuelCounterMenu(*c.as_counter, out); return; }
        DeeperExchangeMenu(c, out);
    }
    // The S1 priority-point kinds (KindBit mask of PrioritySite::Kind, Window excluded) at which this side's
    // DuelExchangeMenu offers something, so GenericWindow opens an exchange there (C9). 0 = none: the S1 points stay
    // closed for this side exactly as before R3.
    virtual unsigned DuelExchangeKinds() const { return 0; }
    // The deeper nodes' menu (see DuelExchangeMenu). Defined in OpponentResponses.cpp (opresp::ExchangeMenu).
    virtual void DeeperExchangeMenu(const ExchangeCtx& c, std::vector<Option>& out) const;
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
    // THE HELD-COUNTER PLAYOUT RULE (s10fix-counterhold; docs/design/duel-counter-hold-value.md option A): as the
    // RESPONDER playing past its search (the window leaf's continuation, MTG_DUEL_LEAF_HELD_COUNTER; the reaction walk's
    // playout beyond the horizon, MTG_DUEL_HOLD_PLAYOUT_THREAT), does this side spend a counter it holds on the active
    // side's spell `spell` (on the stack of `active`; the responder is the other player there)? A judgement, so a
    // provider rule, never read inside a search window. Default false: a provider without the rule never counters there,
    // exactly as before (DuelBase: opresp::PlayoutCounterWorthy, the opponent's declared threat tiers).
    virtual bool PlayoutCounters(const GameState& active, const StackEntry& spell) const
    {
        (void)active;
        (void)spell;
        return false;
    }
    // prunes-cyc item 1 (MTG_DUEL_RETURN_COUNTER_TOP, DEFAULT OFF; USER 2026-12-31 prune item 4): a provider RESTRICTION
    // of the own-turn lookahead's reaction digits (duel/DuelHold.cpp Walk::Events). A counter that RETURNS its spell
    // (Remand, Memory Lapse) replays the whole forecast per struck cast (the H5 counter counterfactual: 26% of Cyclone's
    // forecast units vs EE in s9slow-cyc). With the rule live it is offered only at the forecast turn's ONE highest-scored
    // cast (ties: the earliest); every other point keeps pass, hard counters and every non-counter action. -1 = no rule
    // (the default, and every lever-off run: nothing is restricted); otherwise the cast's score (>= 0, higher struck
    // first: opresp::ReturnCounterThreatScore in DuelBase). `spell` is on the stack of `active` (the forecast side is its
    // controller; the responder is the other player).
    virtual int ReturnCounterThreat(const GameState& active, const StackEntry& spell) const
    {
        (void)active;
        (void)spell;
        return -1;
    }
};
}  // namespace duelresp
