#pragma once
// W3-R3: THE EXCHANGE (docs/design/duel-control-response-architecture.md section 3, WP-C5). One recursive search over a
// small driver-side stack of objects with priority passed per CR 117.3b-d, which replaces the one-level window search
// (DuelChannel.cpp SearchResponse: the responder's option, then the active side's answer, every leaf scored).
//
// THE TREE (3.2). A node holds the stack (duelresp::ExStack: object 0 = the window's own object, then the options pushed
// in this exchange), the priority holder (0 = X, the active side; 1 = Y, the responder), how many passes in succession
// have been made, and the acts so far. Every node offers PASS first, and pass wins every tie. PASS by the second player
// in succession resolves the top object (117.4); after a resolution the ACTIVE player gets priority (117.3b); after an
// act the same player keeps it (117.3c). When both pass with only object 0 left, the node is a LEAF: the window's
// continuation runs and the whole-position forecast scores it (the Space's Leaf). A root is {holder Y, passes 1}: X put
// object 0 there and passed (the own-object fold, stack-priority Q4), or held priority first in a step and passed (G6).
//
// RESOLUTION (3.2, 3.5). Gone objects (countered while on the stack) are skipped. A counter whose target is gone, or an
// object whose targets_legal fails, FIZZLES (608.2b): no effect, no draw, its card leaves as countered. Otherwise the
// object's resolution choices open CHOICE NODES of their deciders (a legacy tax counter's payment is synthesized: the
// countered object's controller decides "do not pay" / "pay {N}"), then its effects run (`resolve` in X's state,
// `resolve_own` queued for Y's), its counter marks its target gone (object 0: the window's `countered`), its card leaves
// (Option::leave), the creature SBA runs (per resolution when the limits say so), and its follow-ups open a choice node.
//
// THE FLATTENING RULE (3.5's ordering rule, "pass wins ties" applied to payment): when the holder's PASS leads straight
// to a choice node of the SAME player (X passes, the responder's tax counter resolves, X decides whether to pay; X
// passes, the responder's Chain Lightning copy resolves, X decides whether to copy back), that choice is part of the
// holder's decision: its default candidate (do not pay / decline) sits at PASS's position and its other candidates rank
// AFTER the holder's acts. That is exactly where the one-level window listed the driver-made "pay {N}" answer and the
// copy-backs (after the counters), so the cap-2 tree picks the same leaf on every tie.
//
// LIMITS. Cap 2 (Limits::Cap2) is today's window: Y acts at most once (at the root), X at most once (on top of Y's
// object), no re-priority after a resolution, no stacking, and the creature SBA once at the end (3.10: the cap-2
// identity is THE gate; today's windows must be byte-identical under it). Uncapped (Limits::Uncapped) is the full
// exchange (R5): it needs R4's split wire, so it is not wired to play by R3 -- the units drive it.
//
// TERMINATION (3.3). Every act spends a resource (the provider contract: a menu never offers an action whose cost is
// paid in this exchange). Resolution strictly shrinks the stack; follow-ups come only from resolving objects. A hard
// assert ABORTS (never truncates) when an exchange holds more objects than 2 * (hands + graveyards + battlefield) + 8:
// a provider bug, not a cut.
//
// TRANSPOSITION (3.6, a sound fold, default ON). A leaf is memoised on X's leaf state (BoardHash, confirmed by
// BoardsEqual), Y's tracked state (or, untracked, the exact sequence of Y-side closures), the window outputs (countered,
// remap / drop targets, departures, added projections are derived from X's state), and the root act. Equal keys give
// equal scores by construction (same state, same seeds, deterministic forecast), so a hit takes the stored score.
// `scored` counts every leaf, a hit included (the [duel-resp] leaves= field is unchanged); `transposed` counts hits.
//
// A Space supplies what is window-specific: the menus, the leaf score, the SBA, the owner-side application. The window
// driver (DuelRunner.cpp GenericWindowY / FovCounterStep) is one Space; the units are another.
#include "../ai/duel/DuelResponse.h"
#include "DuelChannel.h"   // FovScore
#include "DuelHuman.h"     // W3-R45 / R4: HumanAsk (the duel_priority frame)

#include <climits>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct GameState;

namespace duel
{
namespace exch
{
using duelresp::ExObj;
using duelresp::ExStack;
using duelresp::Option;
using duelresp::ResChoice;
using OptPtr = std::shared_ptr<const Option>;

// A NON-OWNING handle on an option whose storage the caller keeps alive for the whole exchange (a window's menu).
inline OptPtr Ref(const Option& o) { return OptPtr(std::shared_ptr<void>(), &o); }

// ---- THE LIMITS ------------------------------------------------------------------------------------------------------
// `cap` is a constructor argument of the exchange, used by the gate and the units (3.10). It is NOT a manifest key or a
// lever. W3-R45 / R5: play is uncapped for engine sides, with depth waves (SetMaxActs, a price inert at unlimited budget).
// W3-R9: uncapped for a window with a HUMAN side too (every human node is asked: AskHumanAt). Cap2 remains only where
// the real application plays one answer (the Force of Vigor counter step, R5-FOV; the active side's after-blockers put),
// both named deferrals in DuelRunner.cpp; the cap-2 identity leftovers are deleted.
struct Limits
{
    int max_acts = 2;            // acts per exchange
    bool stacking = false;       // 117.3c: the holder may act again right after its own act
    bool repriority = false;     // 117.3b: acts after a resolution
    bool sba_each = false;       // 704.3: the creature SBA after each resolution (false: once at the leaf, today's)
    bool track_owner = false;    // keep Y's state per node (deeper Y menus, Y-side legality and choices)
    bool price_by_decider = false;   // D4: each real decision priced and levered by its DECIDER (the Space reads it)
    static Limits Cap2() { return Limits{}; }
    static Limits Uncapped()
    {
        Limits l;
        l.max_acts = INT_MAX;
        l.stacking = true;
        l.repriority = true;
        l.sba_each = true;
        l.track_owner = true;
        l.price_by_decider = true;
        return l;
    }
    bool IsCap2() const { return max_acts <= 2 && !stacking && !repriority; }
};

// ---- ZONES (D2) -----------------------------------------------------------------------------------------------------
enum Dest : int { kGraveyard = 0, kHand = 1, kLibraryTop = 2, kExile = 3, kNowhere = -1 };
// hand -> Player::casting of player `p` in `g`. False (nothing moved) when the card is not in that hand.
bool CastToStack(GameState& g, int p, int number);
// S1 (duel-stage2-dragonstorm.md; CR 702.40a: storm counts every spell cast this turn, by ANY player). The option `o`
// acted in the ACTIVE side's state `x` is a spell being cast (Option::spell_def or cast_def set: a response or an answer
// spell; an ability, a put, a special action and a copy leave both null): count it in x.duel_exch_casts_this_turn, the
// part of the storm count the shared cast sites never see. Nothing else reads the field (StormCount), so the Irencrag
// budget (casts_remaining_this_turn) and every spells_cast_this_turn reader are untouched. MTG_DUEL_STORM_ANY_CASTER
// (DEFAULT ON, a rules fix); =0 = no count. Returns whether it counted.
bool NoteExchangeCast(GameState& x, const Option& o);
// Player::casting -> `dest` (a Dest) for player `p` in `g`; kNowhere = the card ceases to exist. A library-top card is
// public knowledge (m_public_known under duelhook::t_track_public, as Memory Lapse's answer). False when not there.
bool LeaveCasting(GameState& g, int p, int number, int dest);
// Where a counter sends what it counters (Option::counter; None = the graveyard).
int CounterDest(const Option& o);
// The leave override of an object's card (Option::leave) applied to `dest`: ExileAlways -> exile; ExileIfGraveyard ->
// exile when `dest` is the graveyard; None -> kNowhere (no card).
int LeaveDest(Option::Leave l, int dest);

// ---- THE NODE -------------------------------------------------------------------------------------------------------
// A candidate at a node. act >= 0: the holder's menu entry `act`; act < 0: PASS, followed (choice >= 0) by the flattened
// choice candidate `choice` of the choice node the pass leads to; at a choice node: choice = the candidate.
struct Cand
{
    int act = -1;
    int choice = -1;
    std::string label;   // for a human and the log ("pass", the option's label, "pay {1}", ...)
    bool IsPass() const { return act < 0 && choice <= 0; }
};

// A Y-side effect, in path order: queued as an owner op on the real path (ApplyResponses), the scorer's probe_owner_ops
// on a leaf, and applied to the tracked Y state in the search (Space::ApplyOwner).
struct YOp
{
    enum class Kind : std::uint8_t { Pay, Pitch, ResolveOwn, Fn };
    Kind kind = Kind::Pay;
    OptPtr opt;                              // Pay / Pitch / ResolveOwn
    std::function<void(GameState&)> fn;      // Fn: a casting move, a choice's owner part
    int sig = 0;                             // Fn: an identity for the transposition key (0 = not comparable)
};

// A choice node in progress (3.5 / follow-ups).
struct Pending
{
    // W3-R9 / R9b: Own = THE RESPONDER'S OWN RESOLUTION CHOICE (duelresp::OwnerChoose inside the resolving object's
    // resolve_own: Brainstorm's put-back, Long-Term Plans' card, a cycling scry, Cyclone's free cast). Opened only when
    // the exchange tracks Y's state (Limits::track_owner): a probe runs resolve_own on a copy of Y's state with the picks
    // so far scripted and records the next OwnerChoose that has a choice (n > 1); each one is a choice node of Y. The
    // object's Res choices (rc / picks, all made) are carried along, so FinishResolve applies both.
    enum class Kind : std::uint8_t { None, Res, Follow, Own };
    Kind kind = Kind::None;
    int decider = -1;                                    // 0 = X, 1 = Y
    ExObj obj;                                           // the object resolving (Res, Own) / that resolved (Follow)
    std::shared_ptr<const std::vector<ResChoice>> rc;    // Res: its choices, made in order
    std::size_t rc_at = 0;                               // Res: the choice this node makes
    std::vector<int> picks;                              // Res: the candidates picked so far
    std::shared_ptr<const std::vector<Option>> follow;   // Follow: the follow-up options
    bool may = true;                                     // Follow: "decline" is candidate 0
    std::vector<int> own_picks;                          // Own: the responder's resolution picks made so far, in order
    int own_n = 0;                                       // Own: the candidates of the choice this node makes
    std::string own_what;                                // Own: what it decides (OwnerChoice::what)
    std::shared_ptr<const std::function<std::string(int)>> own_describe;   // Own: candidate i (human, log); shared
    int N() const;                                       // the candidates at this node
};

// What the leaf's continuation needs (GenericWindow's apply_pair outputs).
struct Fin
{
    bool countered = false;      // object 0 was countered (the window's site.countered)
    int obj0_dest = kGraveyard;  // ...and where it goes (MoveCounteredSpell's dest: 0 graveyard, 1 hand, 2 library top)
    bool remap = false;          // a Y act asked for the spell's targets to be re-found (Option::remap_spell_targets)
    std::vector<int> drop;       // targets made illegal by a resolved Y object (Option::drop_spell_targets)
    std::vector<int> departed;   // resolve_with_departures' report
    bool departures = false;     // a resolve_with_departures ran
    int x_dmg = 0;               // life X lost to Y's resolving objects (RespCtx::x_window_dmg)
    // Life Y paid as a COST of its own acts, in Y's tracked state (a pain land tapped for a flashed Hexcatcher), and the
    // part of it Y's projections (Option::pay_active) mirrored into X's view of Y. The driver books the difference into
    // X's view (s8fix-burn2 item 3b). 0 / 0 with Y untracked. Not part of SameFin (the real path reads it once).
    int y_cost_life = 0;
    int y_cost_life_seen = 0;
    int chain_last = -1;         // the chain_hit of the last chain copy that resolved; -1 when the last was countered
};

struct Node
{
    ExStack st;
    int holder = 1;              // 0 = X, 1 = Y
    int passes = 1;              // 0 or 1 passes in succession so far
    int acts = 0;                // acts so far (follow-ups and choices are not acts)
    bool just_acted = false;     // the holder holds priority because it just acted (117.3c)
    bool resolved_any = false;   // an object resolved in this exchange (117.3b re-priority)
    bool leaf = false;           // both passed with only object 0 left, or a game-over SBA
    bool terminal = false;       // ...the game is over
    Pending pend;
    std::vector<YOp> yops;
    Fin fin;
    std::vector<Cand> path;      // every candidate applied from the root (forced ones included)
    int root_act = -1;           // the Y act taken at the window's root (its menu index), -1 = none yet
    int max_level = 0;
    int next_ord = 1;            // the next pushed object's ordinal (> 1: something was pushed in this exchange)
    int acts_x = 0;              // ...of the acts, X's
};
// The root of a window: object 0 on the stack, `holder` to act with `passes` passes made (default: Y, after X passed).
Node RootNode(int holder = 1, int passes = 1);
// The decider at `n` (a choice node's, else the holder).
inline int Decider(const Node& n) { return n.pend.kind != Pending::Kind::None ? n.pend.decider : n.holder; }

// ---- THE SPACE (what a window supplies) -----------------------------------------------------------------------------
class Space
{
public:
    virtual ~Space() = default;
    // The holder's acts at `n` (pass excluded; called only when the limits admit an act). `y` = Y's state at the node
    // when the limits track it, else null. Must be a deterministic function of (x, y, n): the real path calls it again.
    virtual void Menu(const GameState& x, const GameState* y, const Node& n, std::vector<OptPtr>& out) = 0;
    // The value of a leaf from Y's side (larger = better for Y; FovScore's order).
    virtual FovScore Leaf(const GameState& x, const GameState* y, const Node& n) = 0;
    // The creature state-based actions (704.5f-g) after a resolution or at the leaf (`n` = the node it runs at).
    // Default: SbaKillDeadCreatures on X's state.
    virtual void Sba(GameState& x, GameState* y, const Node& n);
    // A game-over check after an SBA inside the exchange (sba_each only). Default: never.
    virtual bool GameOver(const GameState& x, const GameState* y) const;
    // A Y-side op applied to the tracked Y state (search only). Default: Pay / ResolveOwn run the option's closure, Fn
    // runs fn, Pitch does nothing (the window's searched pitch is its own; the Space overrides).
    virtual void ApplyOwner(GameState& y, const YOp& op);
    // X's payment of a tax {n} (the synthesized legacy tax choice). Defaults: opresp::CanPayGenericActive / PayGeneric.
    virtual bool XCanPay(const GameState& x, int n) const;
    virtual void XPay(GameState& x, int n) const;
    // Y's state for an option's on_resolve_push / res_choices / targets_legal when the limits do not track it (the
    // window's owner state; may be null).
    virtual const GameState* OwnerView() const { return nullptr; }
    // Is object 0 a SPELL (the window's cast spell, AfterCast)? Read only by the counter-loot trigger (Baral, Chief of
    // Compliance: "Whenever a spell or ability you control counters a SPELL"): a counter of object 0 at an S1 trigger
    // point counters an ability, and the Force of Vigor step / the active put have no object 0 at all. Default false;
    // the window driver says true at an AfterCast window.
    virtual bool Obj0IsSpell() const { return false; }
    // Follow-ups the DRIVER builds for an object that resolved without its own on_resolve_push (R3b: the Chain Lightning
    // copy-backs of a responder's copy), and who decides them (-1 = none). Default: none.
    virtual std::vector<Option> FollowUps(const GameState& x, const ExObj& resolved, int& decider, bool& may);
    // What a leaf's score depends on beyond the states, the Y-side ops and Fin (the transposition key): GenericWindow's
    // scorer reads the ROOT act's after_resolve (EtbTrigger) and the ALWAYS-SWEEP rule reads the root act, so its Space
    // returns the root act there. Default: the root act (always safe; it only costs hits across root acts).
    virtual int LeafClass(const Node& n) const { return n.root_act; }
};

// ---- THE SEARCH -----------------------------------------------------------------------------------------------------
// The root-only rules of the window (ALWAYS-SWEEP's tie winners, EE; race ties): applied at the node Search is called
// on when Y decides there, exactly as SearchResponse applied them. wins_ties takes the candidate's MENU index (Cand::act).
struct RootRules
{
    bool race_ties = false;
    std::function<bool(int act)> wins_ties;
    // s12fix-levers #42 (MTG_DUEL_ENDSTEP_USE_TIE, DEFAULT OFF; set only at the opponent's END-STEP window): a candidate
    // whose menu option spends only what our untap restores (duelresp::Option::untap_restored). When the selection would
    // keep PASS, such a candidate EXACTLY TIED with pass on the race keys (FovScore::RaceLess both ways false: outcome,
    // won, tier, clock, clock2) and not below it in the full order is taken instead (the best of them by the full order,
    // ties the earlier). The race-tie rule exists because a cast spends cards the keys below the race do not price; an
    // untap-restored use spends nothing that survives the untap, so at the end step "use it" is never worse than "lose
    // it". Nothing else moves: a candidate that beats pass on the race keys, or is below pass, is untouched.
    std::function<bool(int act)> untap_use;
};
struct Result
{
    int best = 0;                    // index into cands
    std::vector<Cand> cands;         // the decider's candidates at the searched node (pass first)
    std::vector<std::vector<int>> pv;   // per candidate: the decisions below it on the line found (decision nodes only)
    std::vector<FovScore> vals;      // their values (Y's side)
    FovScore best_score, pass_score;
    int demoted = 0;                 // race ties: the candidate that beat pass only below the race keys (0 = none)
    int untap_tie = 0;               // s12fix-levers #42: the untap-restored candidate taken over a tied pass (0 = none)
    int scored = 0;                  // leaves (memo hits included)
    int transposed = 0;              // ...of them, memo hits
    int max_level = 0;               // the deepest act level reached
};
// Several samples of one REAL decision (3.7): the decider's candidates are its own (aligned by index across samples);
// value(cand) = the per-key sum over samples (FovScore::Add, common random numbers); ties: pass, then menu order.
// One sample = Search, byte for byte.
Result Combine(const std::vector<Result>& per_sample, const RootRules& rr, bool decider_is_y);
// s12fix-levers #42: the END-STEP untap-use tie rule on its own (RootRules::untap_use), applied after the race-tie
// selection: returns the candidate index to take over a kept pass, or 0. `best` is the selection's pick so far. Exposed
// for the unit test; Select calls it.
int UntapUseTiePick(const std::vector<Cand>& cands, const std::vector<FovScore>& vals, int best,
                    const std::function<bool(int act)>& untap_use);

class Exchange
{
public:
    Exchange(Space& sp, Limits lim) : sp_(sp), lim_(lim) {}
    // The decider's candidates at `n` (PASS first; flattened choice candidates after the acts).
    std::vector<Cand> Cands(const GameState& x, const GameState* y, const Node& n);
    // Applies candidate `c` at `n`, in place (the caller pauses reveals on a search copy; the real path does not).
    void Apply(GameState& x, GameState* y, Node& n, const Cand& c);
    // Applies the forced steps (a node with one candidate) until a decision node or a leaf.
    void Forward(GameState& x, GameState* y, Node& n);
    // Searches the subtree at `n` (the decider at `n` decides): every candidate valued, minimax below, ties to the
    // earlier candidate; the root rules apply when Y decides at `n`. The memo lives for this call.
    Result Search(const GameState& x, const GameState* y, const Node& n, const RootRules& rr = RootRules{});
    // (Result::pv holds, per candidate, the decisions below it on the line the search found -- the principal variation,
    // one Cands index per decision node. GenericWindow's joint search (nc off) takes X's answer from it, as
    // SearchResponse returned it beside Y's choice.)
    // The number of leaves of the subtree at `n` (no scoring): the decision's price count (FovForecastMs' fc_n). Cap 2:
    // every leaf (today's count); uncapped: distinct leaves after transposition (3.6 "two passes per decision").
    int CountLeaves(const GameState& x, const GameState* y, const Node& n);
    // W3-R45 / R5: every leaf of the subtree, transpositions included (the wave admission's growth test: a level that
    // admits any act strictly adds leaves to this count, so an unchanged count means the tree has nothing deeper).
    int CountLeavesAll(const GameState& x, const GameState* y, const Node& n);
    // W3-R45 / R5: THE DEPTH WAVE (3.8, a PRICE): the acts admitted per exchange from now on (Limits::max_acts). A node
    // whose acts reached it offers only pass (the horizon policy, "both pass from here"), and its choice nodes stay
    // admitted (they sit in the wave of the act that opened them). INT_MAX = every wave (an unlimited budget).
    void SetMaxActs(int k) { lim_.max_acts = k; }
    // The real path from `n`: at each decision node take the next of `decisions` (an index into Cands; candidate 0 when
    // they run out), forced nodes as they come, until a leaf. Applied in place.
    void Follow(GameState& x, GameState* y, Node& n, const std::vector<int>& decisions);
    const Limits& limits() const { return lim_; }
    // The objects an exchange may hold before the structural assert fires (3.3), for states x (and y).
    static int ObjectBound(const GameState& x, const GameState* y);

private:
    FovScore Eval(const GameState& x, const GameState* y, const Node& n, std::vector<int>* pv);
    FovScore LeafValue(const GameState& x, const GameState* y, const Node& n);
    int CountRec(const GameState& x, const GameState* y, const Node& n, std::vector<std::uint64_t>* seen);
    bool ActsAllowed(const Node& n) const;
    void Act(GameState& x, GameState* y, Node& n, const OptPtr& o, int who, bool counts_as_act);
    void Pass(GameState& x, GameState* y, Node& n);
    void ResolveTop(GameState& x, GameState* y, Node& n);
    void BeginResolve(GameState& x, GameState* y, Node& n, const ExObj& top);
    void ResolveTargetTriggers(GameState& x, GameState* y, Node& n);   // S10FIX-RULES item 3
    void FinishResolve(GameState& x, GameState* y, Node& n, const ExObj& top, const Pending* choices);
    // W3-R9 / R9b: the responder's own resolution choices of `top` (Pending::Own) before FinishResolve, or FinishResolve.
    void OwnOrFinish(GameState& x, GameState* y, Node& n, const ExObj& top, const Pending* res);
    bool ProbeOwn(const GameState& y, const ExObj& top, const Pending* res, const std::vector<int>& prefix,
                  Pending& out) const;
    void ApplyChoice(GameState& x, GameState* y, Node& n, int i);
    void LeaveStack(GameState& x, GameState* y, Node& n, const ExObj& o, int dest);
    void AfterResolution(GameState& x, GameState* y, Node& n);
    void PushYOp(GameState* y, Node& n, YOp op);
    int TargetOf(const Node& n, const Option& o, int who) const;
    std::vector<ResChoice> ChoicesOf(const GameState& x, const GameState* y, const Node& n, const ExObj& top) const;

    Space& sp_;
    Limits lim_;
    struct Memo
    {
        std::uint64_t h = 0;
        GameState x;
        std::shared_ptr<const GameState> y;
        std::vector<std::pair<const void*, int>> sig;   // untracked Y: the Y-side closures in order
        Fin fin;
        int leaf_class = -1;
        FovScore f;
    };
    std::vector<Memo> memo_;
    int scored_ = 0, transposed_ = 0, max_level_ = 0;
};

// ---- W3-R45 / R5: THE DEPTH-WAVE ADMISSION (duel-control-response-architecture.md 3.8; a PRICE) ----------------------
// For ONE real decision at `n`: waves 1-2 of the decision (acts up to n.acts + 2: its act and the other side's answer)
// are always admitted; wave k+1 while it adds a leaf (CountLeavesAll grows: an unchanged count means nothing deeper
// exists) and its distinct leaves times `floor_ms` fit `share_ms` (the decider's PlayBudgetMs / (2 * fov_turns)).
// share_ms <= 0 = an unlimited budget: every wave (INT_MAX), nothing counted -- the price is never read. Sets the
// exchange's max_acts (SetMaxActs) and returns it. Monotone: a larger share admits at least the same waves.
int AdmitWaves(Exchange& ex, const GameState& x, const GameState* y, const Node& n, double share_ms, double floor_ms);

// ---- W3-R45 / R4: THE duel_priority ASK FRAME (docs/design/duel-control-response-architecture.md section 10) --------
// The prompt a human gets at an exchange node where it holds priority (or decides a choice node): type "duel_priority",
// option 0 = the node's candidate 0 (pass / the choice's default), then the other candidates by label, in Cands order (so
// the human's pick is a Cands index, as the search's is). The frame's extra keys: "window", "level" (acts so far) and
// "stack" -- the live objects TOP FIRST, each { "ord", "mine" (controlled by the asked player), "name", "num" (its card
// number in its controller's state, 0 = none), "target" (a counter's target ordinal, -1 = none) } -- PUBLIC information
// only, and no `active` state, so the Ask crosses the split as the existing duel_answer does (RemoteHuman).
// W3-R9: asked by GenericWindowY through AskHumanAt below. `decor` (optional) names object 0 (the window's spell or
// trigger: its name and frame number; absent in a step window, which has no object), sets the prompt, adds frame keys
// ("choice": what a choice node decides) and the state the frame shows (a human RESPONDER's asks carry the active side's
// live state, as duel_window did; a human ACTIVE side's never do, so they cross the split).
struct AskDecor
{
    const GameState* active = nullptr;   // HumanAsk::active (null: the asked side's own state)
    bool obj0_present = true;            // object 0 is a real object (false: a step window -- left out of "stack")
    std::string obj0_name;               // its name ("" = "(the window's object)", the R4 default)
    int obj0_num = 0;                    // its number as the frame names it (0 = none)
    std::string prompt;                  // overrides the default prompt when non-empty
    std::string extra_json;              // more frame keys ("\"k\": v" pairs), appended
};
HumanAsk PriorityAsk(duelhook::Window w, const Node& n, const std::vector<Cand>& cands, int asked,
                     const AskDecor* decor = nullptr);

// ---- W3-R9: A HUMAN DECIDER IN THE EXCHANGE (duel-control-response-architecture.md section 10) ------------------------
// The prompt type of the decision at `n` for a human (string literals only: HumanAsk::type is a const char*):
//   a priority node                      -> "duel_priority"
//   a resolution choice (Pending::Res)   -> its ResChoice::ask_type, else "duel_tax_pay" for the synthesized legacy tax
//                                           payment, else "duel_res_choice"
//   a follow-up choice (Pending::Follow) -> "duel_follow_up" (Gearhulk's trigger target / free recast, Snapcaster's
//                                           graveyard target, a Chain Lightning copy-back: the candidates + "decline")
//   the responder's own resolution choice (Pending::Own, R9b) -> "duel_owner_choice" (the existing type)
const char* AskTypeAt(const Node& n);
// ONE REAL DECISION of a HUMAN decider (`asked`: 0 = X, 1 = Y) at `n`, where `cands` = ex.Cands(x, y, n) on the real
// path's states. Never asked with fewer than two candidates (the auto-pass: pass is the only legal action; returns 0).
// At a CHOICE node: one prompt of AskTypeAt(n), the node's candidates in order. At a PRIORITY node: duel_priority with
// pass + the human's acts only; a FLATTENED resolution choice (the pass leads straight to the human's own choice node --
// the tax payment after its pass, a copy-back) is asked as a SECOND prompt of that node's own type after the human
// passes, so the human sees "pass" and then "do not pay / pay {N}", in rules order; the answer is mapped back to the
// flattened candidate's index in `cands` (the search's numbering). Returns an index into `cands`. The human's menu is
// built unpruned (the Space builds it with ExchangeCtx / MenuCtx::human), except the named gaps in tools/play/DECISIONS.md
// ("Named gaps of the human's exchange menus": a human active side's tax counter the responder could pay; a human
// responder's non-counter instants at a deeper node).
int AskHumanAt(Exchange& ex, HumanSide& h, duelhook::Window w, const GameState& x, const GameState* y, const Node& n,
               const std::vector<Cand>& cands, int asked, const AskDecor& decor);

// ---- INVARIANTS -----------------------------------------------------------------------------------------------------
// The `casting` zones of both states are empty (3.1: asserted at every leaf and after every real exchange). Returns
// false when not; the driver aborts in every build (a leak is a driver bug: a card would vanish from the game).
bool CastingEmpty(const GameState& x, const GameState* y);
}  // namespace exch
}  // namespace duel
