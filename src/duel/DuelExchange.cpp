// W3-R3: THE EXCHANGE (see DuelExchange.h; docs/design/duel-control-response-architecture.md section 3).
#include "DuelExchange.h"

#include "../ai/BoardIdentity.h"
#include "../ai/duel/OpponentResponses.h"
#include "../core/DuelHooks.h"
#include "../core/EnvFlags.h"   // S1: MTG_DUEL_STORM_ANY_CASTER
#include "../core/GameLogger.h"   // RevealLogPause
#include "../core/SpellEffects.h"  // SbaKillDeadCreatures

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace duel
{
namespace exch
{
// ---- ZONES ------------------------------------------------------------------------------------------------------------
bool CastToStack(GameState& g, int p, int number)
{
    if (number == 0 || p < 0 || p > 1) { return false; }
    Player& pl = g.players[static_cast<std::size_t>(p)];
    for (std::size_t i = 0; i < pl.hand.size(); ++i)
    {
        if (pl.hand[i].m_number != number) { continue; }
        pl.casting.push_back(pl.hand[i]);
        pl.hand.erase(pl.hand.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

bool NoteExchangeCast(GameState& x, const Option& o)
{
    static const bool s_on = EnvOn("MTG_DUEL_STORM_ANY_CASTER", true);   // DEFAULT ON: a rules fix (CR 702.40a)
    if (!s_on || (o.spell_def == nullptr && o.cast_def == nullptr)) { return false; }
    if (x.duel_exch_casts_this_turn < 32767) { ++x.duel_exch_casts_this_turn; }
    return true;
}

bool LeaveCasting(GameState& g, int p, int number, int dest)
{
    if (number == 0 || p < 0 || p > 1) { return false; }
    Player& pl = g.players[static_cast<std::size_t>(p)];
    for (std::size_t i = 0; i < pl.casting.size(); ++i)
    {
        if (pl.casting[i].m_number != number) { continue; }
        Card c = pl.casting[i];
        pl.casting.erase(pl.casting.begin() + static_cast<std::ptrdiff_t>(i));
        switch (dest)
        {
            case kGraveyard:
                // W3 review: as ctrlinject::MoveCounteredSpell sends a countered spell there -- the graveyard-shuffle
                // replacement and the graveyard-entry triggers apply to a card leaving the exchange's stack too.
                if (!MaybeReplaceGraveyardWithLibraryShuffle(g, p, c))
                {
                    pl.graveyard.push_back(c);
                    FireGraveyardEntryTriggers(g, p, c);
                }
                break;
            case kHand:
                // It was on the stack: both players saw it (a Remanded card is public knowledge, nc_known).
                if (duelhook::t_track_public) { c.m_public_known = true; }
                pl.hand.push_back(std::move(c));
                break;
            case kLibraryTop:
                if (duelhook::t_track_public) { c.m_public_known = true; }
                pl.library.insert(pl.library.begin(), std::move(c));
                break;
            case kExile: g.exile.push_back(std::move(c)); break;
            default: break;   // kNowhere: a copy ceases to exist
        }
        return true;
    }
    return false;
}

int CounterDest(const Option& o)
{
    switch (o.counter)
    {
        case Option::Counter::Hand: return kHand;
        case Option::Counter::LibraryTop: return kLibraryTop;
        default: return kGraveyard;
    }
}

int LeaveDest(Option::Leave l, int dest)
{
    switch (l)
    {
        case Option::Leave::None: return kNowhere;
        case Option::Leave::ExileAlways: return kExile;   // CR 702.34a: a flashback card leaving the stack anywhere
        case Option::Leave::ExileIfGraveyard: return dest == kGraveyard ? kExile : dest;   // Gearhulk's rider
        default: return dest;
    }
}

bool CastingEmpty(const GameState& x, const GameState* y)
{
    for (const Player& p : x.players) { if (!p.casting.empty()) { return false; } }
    if (y != nullptr) { for (const Player& p : y->players) { if (!p.casting.empty()) { return false; } } }
    return true;
}

// ---- NODES ------------------------------------------------------------------------------------------------------------
int Pending::N() const
{
    switch (kind)
    {
        case Kind::Res: return (rc != nullptr && rc_at < rc->size()) ? std::max(1, (*rc)[rc_at].n) : 1;
        case Kind::Follow: return (follow != nullptr ? static_cast<int>(follow->size()) : 0) + (may ? 1 : 0);
        case Kind::Own: return std::max(1, own_n);
        default: return 1;
    }
}

Node RootNode(int holder, int passes)
{
    Node n;
    ExObj o0;
    o0.ordinal = 0;
    o0.ctrl = 0;
    n.st.objs.push_back(o0);
    n.holder = holder;
    n.passes = passes;
    return n;
}

static std::string ChoiceLabel(const Pending& p, int i)
{
    if (p.kind == Pending::Kind::Res && p.rc != nullptr && p.rc_at < p.rc->size())
    {
        const ResChoice& c = (*p.rc)[p.rc_at];
        return c.describe ? c.describe(i) : c.what + " #" + std::to_string(i);
    }
    if (p.kind == Pending::Kind::Own)
    { return (p.own_describe && *p.own_describe) ? (*p.own_describe)(i) : p.own_what + " #" + std::to_string(i); }
    if (p.kind == Pending::Kind::Follow)
    {
        const int k = i - (p.may ? 1 : 0);
        if (k < 0) { return "decline"; }
        if (p.follow != nullptr && k < static_cast<int>(p.follow->size())) { return (*p.follow)[static_cast<std::size_t>(k)].label; }
    }
    return "#" + std::to_string(i);
}

// ---- W3-R9 / R9b: THE RESPONDER'S RESOLUTION CHOICES, SCRIPTED ---------------------------------------------------------
// The OwnerChoose calls inside one resolve_own run (duelresp::OwnerChoose reaches the chooser only for a choice with
// n > 1): the first `picks.size()` take `picks` in order. In CAPTURE mode (the probe) the first call beyond them is
// recorded and answered 0, as is every later one. Otherwise (the queued owner op, on every reconstruction of Y's state and
// on the real application) a call beyond them goes to the chooser installed around it -- the driver's searched OwnerPick,
// or none (candidate 0) -- so a state that somehow offers one more choice than the exchange saw still gets a decision.
namespace
{
struct OwnerScript
{
    std::vector<int> picks;
    std::size_t at = 0;
    bool capture = false;
    bool captured = false;
    duelresp::OwnerChoice cap;   // what / n / describe of the captured call (its apply is not kept)
};
// W3-R9 review: takes the resolve_own CLOSURE, not the Option: the queued owner op runs long after the window's menu
// (whose options the exchange holds through NON-OWNING exch::Ref handles) is gone, so it must own a copy of the closure
// (as OwnerOpsOf copies a ResolveOwn op's closure), never dereference the option.
void RunOwnScripted(const std::function<void(GameState&)>& resolve_own, GameState& g, OwnerScript& sc)
{
    const duelresp::OwnerChooser* const prev = duelresp::t_owner_chooser;
    const duelresp::OwnerChooser ch = [&sc, prev](const GameState& gs, const duelresp::OwnerChoice& c) -> int
    {
        if (sc.at < sc.picks.size()) { return sc.picks[sc.at++]; }
        ++sc.at;
        if (sc.capture)
        {
            if (!sc.captured)
            {
                sc.captured = true;
                sc.cap.what = c.what;
                sc.cap.n = c.n;
                sc.cap.describe = c.describe;
            }
            return 0;
        }
        return (prev != nullptr && *prev) ? (*prev)(gs, c) : 0;
    };
    const duelresp::OwnerChooserScope scope(&ch);
    resolve_own(g);
}
}  // namespace

// ---- THE SPACE'S DEFAULTS ---------------------------------------------------------------------------------------------
void Space::Sba(GameState& x, GameState* y, const Node& n)
{
    (void)y;
    (void)n;
    (void)SbaKillDeadCreatures(x, "a duel response");
}
bool Space::GameOver(const GameState& x, const GameState* y) const
{
    (void)x;
    (void)y;
    return false;
}
void Space::ApplyOwner(GameState& y, const YOp& op)
{
    switch (op.kind)
    {
        case YOp::Kind::Pay: if (op.opt != nullptr && op.opt->pay) { op.opt->pay(y); } break;
        case YOp::Kind::ResolveOwn: if (op.opt != nullptr && op.opt->resolve_own) { op.opt->resolve_own(y); } break;
        case YOp::Kind::Fn: if (op.fn) { op.fn(y); } break;
        case YOp::Kind::Pitch: break;   // the window's searched pitch is its own (the Space overrides)
    }
}
bool Space::XCanPay(const GameState& x, int n) const { return opresp::CanPayGenericActive(x, n); }
void Space::XPay(GameState& x, int n) const { (void)opresp::PayGenericActive(x, n); }
std::vector<Option> Space::FollowUps(const GameState& x, const ExObj& resolved, int& decider, bool& may)
{
    (void)x;
    (void)resolved;
    decider = -1;
    may = true;
    return {};
}

// ---- THE TREE ---------------------------------------------------------------------------------------------------------
int Exchange::ObjectBound(const GameState& x, const GameState* y)
{
    std::size_t n = x.battlefield.size();
    for (const Player& p : x.players) { n += p.hand.size() + p.graveyard.size(); }
    if (y != nullptr)
    {
        n += y->battlefield.size();
        for (const Player& p : y->players) { n += p.hand.size() + p.graveyard.size(); }
    }
    return static_cast<int>(2 * n + 8);
}

bool Exchange::ActsAllowed(const Node& n) const
{
    if (n.pend.kind != Pending::Kind::None || n.leaf) { return false; }
    if (n.acts >= lim_.max_acts) { return false; }
    if (!lim_.stacking && n.just_acted) { return false; }
    if (!lim_.repriority && n.resolved_any) { return false; }
    return true;
}

std::vector<Cand> Exchange::Cands(const GameState& x, const GameState* y, const Node& n)
{
    std::vector<Cand> out;
    if (n.leaf) { return out; }
    if (n.pend.kind != Pending::Kind::None)
    {
        const int k = n.pend.N();
        for (int i = 0; i < k; ++i)
        {
            Cand c;
            c.choice = i;
            c.label = ChoiceLabel(n.pend, i);
            out.push_back(std::move(c));
        }
        return out;
    }
    // THE FLATTENING RULE (header): does PASS lead straight to a choice node of this same holder?
    Cand pass;
    pass.label = "pass";
    std::vector<Cand> extra;
    {
        GameState px = x;
        std::unique_ptr<GameState> py;
        if (y != nullptr) { py = std::make_unique<GameState>(*y); }
        Node pn = n;
        RevealLogPause pause;   // a look-ahead copy, also on the real path: never the real game's events
        Pass(px, py.get(), pn);
        if (!pn.leaf && pn.pend.kind != Pending::Kind::None && pn.pend.decider == n.holder)
        {
            const int k = pn.pend.N();
            pass.choice = 0;
            for (int i = 1; i < k; ++i)
            {
                Cand c;
                c.choice = i;
                c.label = ChoiceLabel(pn.pend, i);
                extra.push_back(std::move(c));
            }
        }
    }
    out.push_back(std::move(pass));
    if (ActsAllowed(n))
    {
        std::vector<OptPtr> menu;
        sp_.Menu(x, y, n, menu);
        for (std::size_t k = 0; k < menu.size(); ++k)
        {
            Cand c;
            c.act = static_cast<int>(k);
            c.label = menu[k] != nullptr ? menu[k]->label : std::string("?");
            out.push_back(std::move(c));
        }
    }
    for (Cand& c : extra) { out.push_back(std::move(c)); }
    return out;
}

void Exchange::Apply(GameState& x, GameState* y, Node& n, const Cand& c)
{
    n.path.push_back(c);
    if (n.pend.kind != Pending::Kind::None)
    {
        ApplyChoice(x, y, n, c.choice < 0 ? 0 : c.choice);
        return;
    }
    if (c.act >= 0)
    {
        std::vector<OptPtr> menu;
        sp_.Menu(x, y, n, menu);
        if (c.act >= static_cast<int>(menu.size()) || menu[static_cast<std::size_t>(c.act)] == nullptr)
        {
            std::fprintf(stderr, "[duel-exch] FATAL: act %d not on the holder's menu (%zu) -- the menu is not "
                                 "deterministic\n", c.act, menu.size());
            std::abort();
        }
        if (n.root_act < 0 && n.holder == 1 && n.acts == 0) { n.root_act = c.act; }
        Act(x, y, n, menu[static_cast<std::size_t>(c.act)], n.holder, /*counts_as_act=*/true);
        return;
    }
    const int holder = n.holder;
    Pass(x, y, n);
    if (c.choice >= 0)
    {
        if (n.pend.kind == Pending::Kind::None || n.pend.decider != holder)
        {
            std::fprintf(stderr, "[duel-exch] FATAL: a flattened pass found no choice node of its holder\n");
            std::abort();
        }
        ApplyChoice(x, y, n, c.choice);
    }
}

void Exchange::PushYOp(GameState* y, Node& n, YOp op)
{
    if (y != nullptr && lim_.track_owner)
    {
        // W3 review: the tracked Y state is always a COPY (Y's real state takes the ops on its own thread later), also
        // on the real path -- its reveals, events and human choosers are never the real game's.
        RevealLogPause pause;
        sp_.ApplyOwner(*y, op);
    }
    n.yops.push_back(std::move(op));
}

int Exchange::TargetOf(const Node& n, const Option& o, int who) const
{
    if (o.counter_target >= 0) { return o.counter_target; }
    if (who == 1 && o.counter != Option::Counter::None) { return 0; }   // legacy: a responder's counter of object 0
    if (who == 0 && o.counters_answered)
    {
        // legacy: an active side's answer counters the responder's object it answers (the live top of Y's)
        for (auto it = n.st.objs.rbegin(); it != n.st.objs.rend(); ++it)
        {
            if (!it->gone && it->ordinal != 0 && it->ctrl == 1) { return it->ordinal; }
        }
    }
    return -1;
}

void Exchange::Act(GameState& x, GameState* y, Node& n, const OptPtr& o, int who, bool counts_as_act)
{
    const Option& op = *o;
    std::vector<int> trig;   // S10FIX-RULES item 3: its pending "becomes the target" triggers (ExObj::trig)
    // The card first (D2), so a pitch or a cost never takes the card being cast (CR 601.2a / 601.2h).
    if (who == 0)
    {
        if (op.card_number != 0) { (void)CastToStack(x, 0, op.card_number); }
        if (op.pay_active) { op.pay_active(x); }
        // A legacy answer's Y-side effect (Remand's back_to_hand): in Y's state, in today's order (after Y's costs).
        if (op.pay) { YOp q; q.kind = YOp::Kind::Pay; q.opt = o; PushYOp(y, n, std::move(q)); }
    }
    else
    {
        const int y_seen0 = x.players[1].life;
        const int y_life0 = (y != nullptr && lim_.track_owner) ? y->players[0].life : 0;
        if (op.pay_active) { op.pay_active(x); }
        if (op.card_number != 0)
        {
            const int card = op.card_number;
            YOp q;
            q.kind = YOp::Kind::Fn;
            q.fn = [card](GameState& g) { (void)CastToStack(g, 0, card); };
            q.sig = card * 16 + 15;
            PushYOp(y, n, std::move(q));
        }
        if (op.pay) { YOp q; q.kind = YOp::Kind::Pay; q.opt = o; PushYOp(y, n, std::move(q)); }
        for (int i = 0; !op.pitch_color.empty() && i < std::max(1, op.pitch_count); ++i)
        {
            YOp q;
            q.kind = YOp::Kind::Pitch;
            q.opt = o;
            PushYOp(y, n, std::move(q));
        }
        n.fin.y_cost_life_seen += y_seen0 - x.players[1].life;
        if (y != nullptr && lim_.track_owner) { n.fin.y_cost_life += y_life0 - y->players[0].life; }
        if (op.remap_spell_targets) { n.fin.remap = true; }   // apply_pair: read from the Y act whatever resolves
        // Duel sweep 2 fix 4 (1), moved here from the one-level apply_pair (PREMERGE-INT): the option's "becomes the
        // target" triggers (Option::target_numbers; a Phantasmal Image copy's sacrifice) go on the stack ABOVE it, so a
        // countered Bolt at an Image still sacrifices it. S10FIX-RULES item 3 (S10__Merfolk__MBurn__00 seq 52-54): they
        // used to resolve right here, before the active side had priority, so Merfolk could not answer Searing Blaze by
        // sacrificing the doomed Image to Vodalian Hexcatcher and paid with its real Hexcatcher instead. They now wait
        // on the stack (ExObj::trig) and resolve when it unwinds to them (ResolveTop). Only a trigger that does
        // something is queued (TargetTriggerPending): every other target keeps the old shape exactly.
        for (int tn : op.target_numbers) { if (TargetTriggerPending(x, tn)) { trig.push_back(tn); } }
    }
    // S1: a spell cast through the exchange counts for storm in the active side's state (either side's cast).
    (void)NoteExchangeCast(x, op);
    ExObj e;
    e.opt = o;
    e.ctrl = who;
    e.ordinal = n.next_ord++;
    e.target = TargetOf(n, op, who);
    e.trig = std::move(trig);
    n.st.objs.push_back(std::move(e));
    if (counts_as_act)
    {
        ++n.acts;
        if (who == 0) { ++n.acts_x; }
        n.max_level = std::max(n.max_level, n.acts);
        n.holder = who;      // 117.3c: the player who acted receives priority
        n.passes = 0;
        n.just_acted = true;
    }
    if (static_cast<int>(n.st.objs.size()) > ObjectBound(x, y))
    {
        std::fprintf(stderr, "[duel-exch] FATAL: %zu objects on an exchange's stack exceed the structural bound %d (a "
                             "menu offered an action whose cost was already paid; last: %s)\n",
                     n.st.objs.size(), ObjectBound(x, y), op.label.c_str());
        std::abort();
    }
}

void Exchange::Pass(GameState& x, GameState* y, Node& n)
{
    n.just_acted = false;
    if (n.passes >= 1) { ResolveTop(x, y, n); return; }   // both passed in succession (117.4)
    n.holder = 1 - n.holder;
    n.passes = 1;
}

void Exchange::AfterResolution(GameState& x, GameState* y, Node& n)
{
    (void)x;
    (void)y;
    n.holder = 0;   // 117.3b: the ACTIVE player receives priority after a resolution
    n.passes = 0;
    n.just_acted = false;
}

void Exchange::ResolveTop(GameState& x, GameState* y, Node& n)
{
    while (n.st.objs.size() > 1)
    {
        // S10FIX-RULES item 3: the "becomes the target" triggers above this object resolve first, as their own
        // resolution (a countered object's too: they are independent of it), and priority follows (117.3b).
        if (!n.st.objs.back().trig.empty()) { ResolveTargetTriggers(x, y, n); return; }
        if (!n.st.objs.back().gone) { break; }
        n.st.objs.pop_back();   // countered while waiting
    }
    if (n.st.objs.size() <= 1)
    {
        // Both passed with only object 0 left: the LEAF. Cap 2 runs the creature SBA here, once, as apply_pair did (and
        // only when something was pushed: a pass leaf never ran it).
        if (!lim_.sba_each && n.next_ord > 1) { sp_.Sba(x, y, n); }
        n.leaf = true;
        return;
    }
    const ExObj top = n.st.objs.back();
    n.st.objs.pop_back();
    n.resolved_any = true;
    BeginResolve(x, y, n, top);
}

// S10FIX-RULES item 3: the top object's pending "becomes the target" triggers resolve (a Phantasmal Image copy still
// there is sacrificed; one the active side already sacrificed as a cost does nothing), then the active player gets
// priority (117.3b). Not counted as an object resolving for the no-re-priority limit (resolved_any): under that limit
// the old shape -- answering after the Image is gone -- stays reachable too.
void Exchange::ResolveTargetTriggers(GameState& x, GameState* y, Node& n)
{
    const std::vector<int> trig = std::move(n.st.objs.back().trig);
    n.st.objs.back().trig.clear();
    // A departure shifts X's battlefield: the window's spell re-finds its index targets by card number.
    for (int tn : trig) { if (PermanentBecomesTarget(x, tn)) { n.fin.remap = true; } }
    if (lim_.sba_each) { sp_.Sba(x, y, n); }
    AfterResolution(x, y, n);
}

std::vector<ResChoice> Exchange::ChoicesOf(const GameState& x, const GameState* y, const Node& n, const ExObj& top) const
{
    const Option& o = *top.opt;
    if (o.res_choices) { return o.res_choices(x, y); }
    if (o.unless_discard_hand && top.target >= 0)
    {
        // W1-10 PERPLEX ("counter target spell unless its controller discards their hand"), ported onto the exchange
        // (W3-R3 moved the WP10d "pay {N}" reply here; the Perplex package had synthesized its reply beside it in the old
        // one-level answer lists). The countered object's controller decides AT RESOLUTION, searched like the tax payment:
        // 0 = keep the hand (the object is countered), 1 = discard the whole hand (the counter does nothing). Offered
        // whenever X is the controller -- an empty hand can be "discarded" too (it costs nothing and stops the counter),
        // so it is never folded away here. Y's menu never builds this counter against an empty hand (CounterLegal's
        // fold); a Y object is never this counter's target (AnswerOptions does not offer DiscardHand to X).
        int payer = 0;
        if (top.target != 0)
        {
            const ExObj* t = n.st.ByOrdinal(top.target);
            payer = t != nullptr ? t->ctrl : 1;
        }
        if (payer != 0) { return {}; }
        ResChoice c;
        c.decider = 0;
        const std::size_t held = x.players[0].hand.size();
        c.what = "discard hand (" + std::to_string(held) + ")";
        c.n = 2;
        c.apply_active = [](GameState& g, int i) { if (i == 1) { (void)DiscardEntireHand(g, 0, "Perplex"); } };
        c.stops_counter = [](int i) { return i == 1; };
        c.describe = [held](int i)
        {
            return i == 1 ? "discard your hand (" + std::to_string(held) + (held == 1 ? " card)" : " cards)")
                          : std::string("do not discard");
        };
        return { c };   // ask_type null = "duel_res_choice" for a human decider
    }
    if (o.tax <= 0 || top.target < 0) { return {}; }
    // A LEGACY TAX COUNTER ("unless its controller pays {N}"): the payment is the countered object's controller's choice.
    // Object 0 is X's; a Y object's controller is Y, whose payment the legacy builders never offer (THE PRUNES: X's tax
    // answers exist only when Y cannot pay), so there is nothing to choose.
    int payer = 0;
    if (top.target != 0)
    {
        const ExObj* t = n.st.ByOrdinal(top.target);
        payer = t != nullptr ? t->ctrl : 1;
    }
    if (payer != 0) { return {}; }
    ResChoice c;
    c.decider = 0;
    const int tax = o.tax;
    c.what = "tax {" + std::to_string(tax) + "}";
    c.n = sp_.XCanPay(x, tax) ? 2 : 1;   // "pay" only when X can pay it now (today's pay answer's condition)
    const Space* sp = &sp_;
    c.apply_active = [sp, tax](GameState& g, int i) { if (i == 1) { sp->XPay(g, tax); } };
    c.stops_counter = [](int i) { return i == 1; };
    c.describe = [tax](int i) { return i == 1 ? "pay {" + std::to_string(tax) + "}" : std::string("do not pay"); };
    c.ask_type = "duel_tax_pay";   // W3-R9: a human payer's prompt
    return { c };
}

void Exchange::BeginResolve(GameState& x, GameState* y, Node& n, const ExObj& top)
{
    const Option& o = *top.opt;
    const GameState* yv = y != nullptr ? y : sp_.OwnerView();
    // 608.2b: a counter whose target is gone (or object 0 already countered) does nothing; so does an object whose
    // every target is illegal now.
    bool fizzle = false;
    if (top.target == 0) { fizzle = n.fin.countered; }
    else if (top.target > 0)
    {
        const ExObj* t = n.st.ByOrdinal(top.target);
        fizzle = t == nullptr || t->gone;
    }
    if (!fizzle && o.targets_legal && !o.targets_legal(x, yv, n.st)) { fizzle = true; }
    if (fizzle)
    {
        if (o.chain_hit >= 0) { n.fin.chain_last = -1; }
        LeaveStack(x, y, n, top, kGraveyard);   // countered on resolution: no effect, no draw (Dismiss)
        if (lim_.sba_each) { sp_.Sba(x, y, n); }
        AfterResolution(x, y, n);
        return;
    }
    const std::vector<ResChoice> rc = ChoicesOf(x, yv, n, top);
    if (!rc.empty())
    {
        Pending p;
        p.kind = Pending::Kind::Res;
        p.obj = top;
        p.rc = std::make_shared<const std::vector<ResChoice>>(rc);
        while (p.rc_at < p.rc->size() && (*p.rc)[p.rc_at].n <= 1) { p.picks.push_back(0); ++p.rc_at; }
        if (p.rc_at < p.rc->size())
        {
            p.decider = (*p.rc)[p.rc_at].decider;
            n.pend = std::move(p);
            return;
        }
        OwnOrFinish(x, y, n, top, &p);
        return;
    }
    OwnOrFinish(x, y, n, top, nullptr);
}

// W3-R9 / R9b (duel-control-response-architecture.md 3.5, U3): the responder's OwnerChoose choices inside the resolving
// object's resolve_own become CHOICE NODES of Y here, when the exchange tracks Y's state; at a window's real resolution
// they used to be searched only afterwards (the real application's OwnerPick), and every search inside the window took
// candidate 0 (the provider's default) even at an unlimited budget -- so a window decision that depends on the put-back
// was not complete. Admitted with the wave of the act that put the object on the stack (a choice node is not an act),
// so at --budget-ms 0 every candidate is searched. Untracked (cap 2: the Force of Vigor counter step, the active put):
// unchanged, the legacy owner op.
void Exchange::OwnOrFinish(GameState& x, GameState* y, Node& n, const ExObj& top, const Pending* res)
{
    if (lim_.track_owner && y != nullptr)
    {
        Pending p;
        if (ProbeOwn(*y, top, res, {}, p))
        {
            n.pend = std::move(p);
            return;
        }
    }
    FinishResolve(x, y, n, top, res);
}

bool Exchange::ProbeOwn(const GameState& y, const ExObj& top, const Pending* res, const std::vector<int>& prefix,
                        Pending& out) const
{
    if (top.opt == nullptr || !top.opt->resolve_own) { return false; }
    GameState g = y;
    RevealLogPause pause;   // a probe copy: never the real game's events
    // FinishResolve's order: the object's resolution choices' Y-side parts come before its resolve_own.
    if (res != nullptr && res->rc != nullptr)
    {
        for (std::size_t j = 0; j < res->picks.size() && j < res->rc->size(); ++j)
        {
            const ResChoice& c = (*res->rc)[j];
            if (c.apply_owner) { c.apply_owner(g, res->picks[j]); }
        }
    }
    OwnerScript sc;
    sc.picks = prefix;
    sc.capture = true;
    RunOwnScripted(top.opt->resolve_own, g, sc);
    if (!sc.captured || sc.cap.n <= 1) { return false; }
    out = res != nullptr ? *res : Pending{};
    out.kind = Pending::Kind::Own;
    out.decider = 1;   // OwnerChoose decides in the responder's own state: Y's choice
    out.obj = top;
    out.own_picks = prefix;
    out.own_n = sc.cap.n;
    out.own_what = sc.cap.what;
    // Shared, not copied per node: a describe closure may hold a whole GameState (Brainstorm's put-back labels).
    if (sc.cap.describe) { out.own_describe = std::make_shared<const std::function<std::string(int)>>(sc.cap.describe); }
    else { out.own_describe.reset(); }
    return true;
}

void Exchange::ApplyChoice(GameState& x, GameState* y, Node& n, int i)
{
    Pending p = n.pend;
    n.pend = Pending{};
    if (i < 0 || i >= p.N()) { i = 0; }
    if (p.kind == Pending::Kind::Res)
    {
        p.picks.push_back(i);
        ++p.rc_at;
        while (p.rc_at < p.rc->size() && (*p.rc)[p.rc_at].n <= 1) { p.picks.push_back(0); ++p.rc_at; }
        if (p.rc_at < p.rc->size())
        {
            p.decider = (*p.rc)[p.rc_at].decider;
            n.pend = std::move(p);
            return;
        }
        const ExObj obj = p.obj;
        OwnOrFinish(x, y, n, obj, &p);
        return;
    }
    if (p.kind == Pending::Kind::Own)
    {
        // W3-R9 / R9b: the responder's next resolution choice of the same resolve_own, or the resolution itself.
        p.own_picks.push_back(i);
        Pending next;
        if (y != nullptr && ProbeOwn(*y, p.obj, &p, p.own_picks, next))
        {
            n.pend = std::move(next);
            return;
        }
        const ExObj obj = p.obj;
        FinishResolve(x, y, n, obj, &p);
        return;
    }
    // A FOLLOW-UP choice: the chosen object goes on the stack as the decider's (its costs paid as it is put there); not
    // an act. Then the active player receives priority (117.3b).
    const int k = i - (p.may ? 1 : 0);
    if (k >= 0 && p.follow != nullptr && k < static_cast<int>(p.follow->size()))
    {
        const OptPtr fo(p.follow, &(*p.follow)[static_cast<std::size_t>(k)]);   // aliasing: keeps the list alive
        Act(x, y, n, fo, p.decider, /*counts_as_act=*/false);
    }
    AfterResolution(x, y, n);
}

void Exchange::FinishResolve(GameState& x, GameState* y, Node& n, const ExObj& top, const Pending* choices)
{
    const Option& o = *top.opt;
    bool stopped = false;
    if (choices != nullptr && choices->rc != nullptr)
    {
        for (std::size_t j = 0; j < choices->picks.size() && j < choices->rc->size(); ++j)
        {
            const ResChoice& c = (*choices->rc)[j];
            const int pk = choices->picks[j];
            if (c.apply_active) { c.apply_active(x, pk); }
            if (c.apply_owner)
            {
                const std::function<void(GameState&, int)> fn = c.apply_owner;
                YOp q;
                q.kind = YOp::Kind::Fn;
                q.fn = [fn, pk](GameState& g) { fn(g, pk); };
                q.sig = 0;   // not comparable (the transposition key then needs the tracked Y state)
                PushYOp(y, n, std::move(q));
            }
            if (c.stops_counter && c.stops_counter(pk)) { stopped = true; }
        }
    }
    // Its effects: in X's state, then in Y's (queued). X's life lost to a Y object is the window's x_dmg.
    const int life0 = x.players[0].life;
    if (top.ctrl == 1) { n.fin.drop.insert(n.fin.drop.end(), o.drop_spell_targets.begin(), o.drop_spell_targets.end()); }
    // Duel sweep 2 fix 4 (3), moved here from the one-level apply_pair (PREMERGE-INT): a Chain Lightning copy whose
    // target left as it became the target FIZZLES (CR 608.2b; opresp::t_chain_copy_resolved == 0): it does not resolve,
    // so nobody may copy it on -- no copy-back follow-up, and the chain passes to nobody (the executor's
    // ContinueChainLightning is skipped the same way).
    opresp::t_chain_copy_resolved = -1;
    if (o.resolve_with_departures)
    {
        o.resolve_with_departures(x, n.fin.departed);
        n.fin.departures = true;
    }
    else if (o.resolve) { o.resolve(x); }
    const bool copy_fizzled = o.chain_hit >= 0 && opresp::t_chain_copy_resolved == 0;
    if (top.ctrl == 1 && x.players[0].life < life0) { n.fin.x_dmg += life0 - x.players[0].life; }
    if (o.resolve_own)
    {
        YOp q;
        q.opt = top.opt;
        if (choices != nullptr && choices->kind == Pending::Kind::Own)
        {
            // W3-R9 / R9b: its resolution choices were the exchange's choice nodes: the op replays them (scripted) on the
            // tracked state here, the scorer's probes, every reconstruction of Y's state and the real application.
            // W3-R9 review: the closure is COPIED here (top.opt may be a non-owning Ref into the window's menu, gone by
            // the time the real application and the turn's reconstructions run this op).
            const std::function<void(GameState&)> ro = o.resolve_own;
            const std::vector<int> picks = choices->own_picks;
            q.kind = YOp::Kind::Fn;
            q.fn = [ro, picks](GameState& g)
            {
                OwnerScript sc;
                sc.picks = picks;
                RunOwnScripted(ro, g, sc);
            };
            q.sig = 0;   // not comparable untracked (an Own node exists only with Y's state tracked: keyed by its board)
        }
        else { q.kind = YOp::Kind::ResolveOwn; }
        PushYOp(y, n, std::move(q));
    }
    // Its counter. `countered_spell`: the counter LANDED on a SPELL (not stopped by a payment, not an ability's counter;
    // a counter whose target was already gone fizzled in BeginResolve and never gets here) -- Baral's trigger below.
    bool countered_spell = false;
    if (top.target >= 0 && !stopped)
    {
        if (top.target == 0)
        {
            n.fin.countered = true;
            n.fin.obj0_dest = CounterDest(o);
            countered_spell = sp_.Obj0IsSpell();
        }
        else if (ExObj* t = n.st.ByOrdinal(top.target))
        {
            countered_spell = t->opt != nullptr && duelresp::ObjOf(*t->opt) == Option::Obj::Spell;
            t->gone = true;
            if (t->opt != nullptr && t->opt->chain_hit >= 0) { n.fin.chain_last = -1; }
            LeaveStack(x, y, n, *t, CounterDest(o));
        }
    }
    if (o.chain_hit >= 0) { n.fin.chain_last = copy_fizzled ? -1 : o.chain_hit; }
    LeaveStack(x, y, n, top, kGraveyard);
    if (lim_.sba_each)
    {
        sp_.Sba(x, y, n);
        if (sp_.GameOver(x, y))
        {
            n.leaf = true;
            n.terminal = true;
            return;
        }
    }
    // Its follow-ups: a choice node of their decider.
    const GameState* yv = y != nullptr ? y : sp_.OwnerView();
    int dec = -1;
    bool may = true;
    std::vector<Option> fu;
    if (o.on_resolve_push)
    {
        fu = o.on_resolve_push(x, yv);
        dec = o.push_decider >= 0 ? o.push_decider : top.ctrl;
        may = o.push_may;
    }
    else if (!copy_fizzled) { fu = sp_.FollowUps(x, top, dec, may); }   // a fizzled copy hands on no copy-back
    // BARAL, CHIEF OF COMPLIANCE (CardParams::counters_spell_may_loot): "Whenever a spell or ability you control counters a
    // spell, you may draw a card. If you do, discard a card." A triggered ability of the COUNTER'S controller: a follow-up
    // choice node of that player -- decline (candidate 0: the "may", decided as the trigger is put on the stack) or the
    // trigger, a Triggered object that resolves after both pass: it draws, then the discard is that player's searched
    // choice (opresp::CounterLootFollowUps). Every counter kind lands here (hard, Remand, Memory Lapse, an unpaid tax, a
    // modal counter mode, Hexcatcher / Wanderer's counter ABILITIES). Only when no other follow-up is pending: none is
    // today for a counter (no option sets on_resolve_push; Space follow-ups are Chain Lightning copy-backs only).
    if (countered_spell && fu.empty())
    {
        fu = opresp::CounterLootFollowUps(x, top.ctrl);
        if (!fu.empty())
        {
            dec = top.ctrl;
            may = true;
        }
    }
    if (!fu.empty() && dec >= 0)
    {
        Pending p;
        p.kind = Pending::Kind::Follow;
        p.decider = dec;
        p.obj = top;
        p.follow = std::make_shared<const std::vector<Option>>(std::move(fu));
        p.may = may;
        n.pend = std::move(p);
        return;
    }
    AfterResolution(x, y, n);
}

void Exchange::LeaveStack(GameState& x, GameState* y, Node& n, const ExObj& o, int dest)
{
    if (o.opt == nullptr || o.opt->card_number == 0) { return; }   // legacy shape, an ability or a copy: no card here
    const int card = o.opt->card_number;
    const int d = LeaveDest(o.opt->leave, dest);
    if (o.ctrl == 0)
    {
        (void)LeaveCasting(x, 0, card, d);
        return;
    }
    YOp q;
    q.kind = YOp::Kind::Fn;
    q.fn = [card, d](GameState& g) { (void)LeaveCasting(g, 0, card, d); };
    q.sig = card * 16 + (d + 2);
    PushYOp(y, n, std::move(q));
}

// ---- THE SEARCH -------------------------------------------------------------------------------------------------------
static bool SameFin(const Fin& a, const Fin& b)
{
    return a.countered == b.countered && a.obj0_dest == b.obj0_dest && a.remap == b.remap && a.drop == b.drop
        && a.departed == b.departed && a.departures == b.departures;
}

FovScore Exchange::LeafValue(const GameState& x, const GameState* y, const Node& n)
{
    ++scored_;
    if (!CastingEmpty(x, y))
    {
        std::fprintf(stderr, "[duel-exch] FATAL: a card is still in a casting zone at a leaf (a driver bug)\n");
        std::abort();
    }
    // The transposition key (header). Untracked Y: the Y-side closures in order; an incomparable one disables the key.
    bool keyable = true;
    std::vector<std::pair<const void*, int>> sig;
    if (y == nullptr)
    {
        for (const YOp& op : n.yops)
        {
            if (op.kind == YOp::Kind::Fn)
            {
                if (op.sig == 0) { keyable = false; break; }
                sig.emplace_back(nullptr, op.sig);
            }
            else { sig.emplace_back(op.opt.get(), static_cast<int>(op.kind)); }
        }
    }
    const int cls = sp_.LeafClass(n);
    std::uint64_t h = 0;
    if (keyable)
    {
        h = boardid::BoardHash(x);
        if (y != nullptr) { h = boardid::Mix(h, boardid::BoardHash(*y)); }
        for (const Memo& m : memo_)
        {
            if (m.h != h || m.leaf_class != cls || m.sig != sig || !SameFin(m.fin, n.fin)) { continue; }
            if ((m.y != nullptr) != (y != nullptr)) { continue; }
            if (!boardid::BoardsEqual(m.x, x)) { continue; }
            if (y != nullptr && !boardid::BoardsEqual(*m.y, *y)) { continue; }
            ++transposed_;
            return m.f;
        }
    }
    const FovScore f = sp_.Leaf(x, y, n);
    if (keyable)
    {
        Memo m;
        m.h = h;
        m.x = x;
        if (y != nullptr) { m.y = std::make_shared<const GameState>(*y); }
        m.sig = std::move(sig);
        m.fin = n.fin;
        m.leaf_class = cls;
        m.f = f;
        memo_.push_back(std::move(m));
    }
    return f;
}

FovScore Exchange::Eval(const GameState& x, const GameState* y, const Node& n, std::vector<int>* pv)
{
    if (n.leaf) { return LeafValue(x, y, n); }
    max_level_ = std::max(max_level_, n.max_level);
    const std::vector<Cand> cs = Cands(x, y, n);
    const bool maxer = Decider(n) == 1;
    FovScore best;
    bool have = false;
    std::vector<int> best_pv;
    for (std::size_t k = 0; k < cs.size(); ++k)
    {
        GameState cx = x;
        std::unique_ptr<GameState> cy;
        if (y != nullptr) { cy = std::make_unique<GameState>(*y); }
        Node cn = n;
        {
            RevealLogPause pause;   // the probes' reveals are not the real game's
            Apply(cx, cy.get(), cn, cs[k]);
        }
        std::vector<int> child_pv;
        const FovScore v = Eval(cx, cy.get(), cn, pv != nullptr ? &child_pv : nullptr);
        // Ties keep the earlier candidate (pass first) for both sides.
        if (!have || (maxer ? best < v : v < best))
        {
            best = v;
            have = true;
            if (pv != nullptr)
            {
                best_pv.clear();
                if (cs.size() > 1) { best_pv.push_back(static_cast<int>(k)); }
                best_pv.insert(best_pv.end(), child_pv.begin(), child_pv.end());
            }
        }
    }
    if (pv != nullptr) { *pv = std::move(best_pv); }
    return best;
}

// The decider's choice from per-candidate values: SearchResponse's selection, byte for byte, when Y decides (its root
// rules included); the minimum, ties to the earlier candidate, when X decides.
static void Select(Result& r, const RootRules& rr, bool maxer)
{
    r.best = 0;
    r.demoted = 0;
    if (r.vals.empty()) { return; }
    r.pass_score = r.vals[0];
    r.best_score = r.vals[0];
    auto wins = [&](int k)
    {
        if (!rr.wins_ties || k <= 0 || k >= static_cast<int>(r.cands.size())) { return false; }
        const int act = r.cands[static_cast<std::size_t>(k)].act;
        return act >= 0 && rr.wins_ties(act);
    };
    for (int k = 1; k < static_cast<int>(r.vals.size()); ++k)
    {
        const FovScore& v = r.vals[static_cast<std::size_t>(k)];
        if (maxer)
        {
            const bool tie_win = wins(k) && !(r.best != 0 && wins(r.best)) && !(v < r.best_score);
            if (r.best_score < v || tie_win) { r.best_score = v; r.best = k; }
        }
        else if (v < r.best_score) { r.best_score = v; r.best = k; }
    }
    if (maxer && rr.race_ties && r.best != 0 && !wins(r.best) && !r.pass_score.RaceLess(r.best_score))
    {
        r.demoted = r.best;
        r.best = 0;
        r.best_score = r.pass_score;
    }
    r.untap_tie = 0;
    if (maxer && rr.untap_use)
    {
        const int k = UntapUseTiePick(r.cands, r.vals, r.best, rr.untap_use);
        if (k > 0)
        {
            r.untap_tie = k;
            if (r.demoted == k) { r.demoted = 0; }
            r.best = k;
            r.best_score = r.vals[static_cast<std::size_t>(k)];
        }
    }
}

int UntapUseTiePick(const std::vector<Cand>& cands, const std::vector<FovScore>& vals, int best,
                    const std::function<bool(int act)>& untap_use)
{
    if (best != 0 || !untap_use || vals.empty()) { return 0; }
    const FovScore& pass = vals[0];
    int pick = 0;
    for (int k = 1; k < static_cast<int>(vals.size()) && k < static_cast<int>(cands.size()); ++k)
    {
        const int act = cands[static_cast<std::size_t>(k)].act;
        if (act < 0 || cands[static_cast<std::size_t>(k)].choice > 0 || !untap_use(act)) { continue; }
        const FovScore& v = vals[static_cast<std::size_t>(k)];
        const bool race_tie = !v.RaceLess(pass) && !pass.RaceLess(v);
        if (!race_tie || v < pass) { continue; }
        if (pick == 0 || vals[static_cast<std::size_t>(pick)] < v) { pick = k; }
    }
    return pick;
}

Result Exchange::Search(const GameState& x, const GameState* y, const Node& n, const RootRules& rr)
{
    memo_.clear();
    scored_ = 0;
    transposed_ = 0;
    max_level_ = n.max_level;
    Result r;
    if (n.leaf)
    {
        r.cands.push_back(Cand{});
        r.vals.push_back(LeafValue(x, y, n));
    }
    else
    {
        r.cands = Cands(x, y, n);
        r.vals.resize(r.cands.size());
        r.pv.resize(r.cands.size());
        for (std::size_t k = 0; k < r.cands.size(); ++k)
        {
            GameState cx = x;
            std::unique_ptr<GameState> cy;
            if (y != nullptr) { cy = std::make_unique<GameState>(*y); }
            Node cn = n;
            {
                RevealLogPause pause;
                Apply(cx, cy.get(), cn, r.cands[k]);
            }
            r.vals[k] = Eval(cx, cy.get(), cn, &r.pv[k]);
        }
    }
    Select(r, rr, Decider(n) == 1);
    r.scored = scored_;
    r.transposed = transposed_;
    r.max_level = max_level_;
    memo_.clear();
    return r;
}

Result Combine(const std::vector<Result>& per_sample, const RootRules& rr, bool decider_is_y)
{
    Result r;
    if (per_sample.empty()) { return r; }
    r.cands = per_sample.front().cands;
    r.vals = per_sample.front().vals;
    for (std::size_t s = 1; s < per_sample.size(); ++s)
    {
        const Result& q = per_sample[s];
        for (std::size_t k = 0; k < r.vals.size() && k < q.vals.size(); ++k) { r.vals[k].Add(q.vals[k]); }
        r.scored += q.scored;
        r.transposed += q.transposed;
        r.max_level = std::max(r.max_level, q.max_level);
    }
    r.scored += per_sample.front().scored;
    r.transposed += per_sample.front().transposed;
    r.max_level = std::max(r.max_level, per_sample.front().max_level);
    Select(r, rr, decider_is_y);
    return r;
}

int AdmitWaves(Exchange& ex, const GameState& x, const GameState* y, const Node& n, double share_ms, double floor_ms)
{
    if (share_ms <= 0.0)
    {
        ex.SetMaxActs(INT_MAX);
        return INT_MAX;
    }
    int k = n.acts + 2;
    ex.SetMaxActs(k);
    int all = ex.CountLeavesAll(x, y, n);
    for (;;)
    {
        ex.SetMaxActs(k + 1);
        const int all2 = ex.CountLeavesAll(x, y, n);
        if (all2 == all) { break; }   // nothing deeper: the whole tree is admitted
        if (static_cast<double>(ex.CountLeaves(x, y, n)) * floor_ms > share_ms) { break; }
        ++k;
        all = all2;
    }
    ex.SetMaxActs(k);
    return k;
}

HumanAsk PriorityAsk(duelhook::Window w, const Node& n, const std::vector<Cand>& cands, int asked, const AskDecor* decor)
{
    HumanAsk a;
    a.type = "duel_priority";
    const std::string wn = duelhook::WindowName(w);
    a.prompt = n.pend.kind != Pending::Kind::None ? std::string("Choose (") + wn + ")"
                                                  : std::string("You have priority (") + wn + "). Respond?";
    if (decor != nullptr && !decor->prompt.empty()) { a.prompt = decor->prompt; }
    for (std::size_t k = 0; k < cands.size(); ++k)
    {
        std::string l = cands[k].label;
        if (k == 0 && l.empty()) { l = "Pass"; }
        a.options.push_back(HumanOption{ l, {} });
    }
    if (a.options.empty()) { a.options.push_back(HumanOption{ "Pass", {} }); }
    a.default_index = 0;
    nlohmann::json st = nlohmann::json::array();
    for (auto it = n.st.objs.rbegin(); it != n.st.objs.rend(); ++it)
    {
        if (it->gone) { continue; }
        // W3-R9: object 0 of a step window is no object (nothing was cast); a countered object 0 has left the stack.
        if (it->ordinal == 0 && decor != nullptr && (!decor->obj0_present || n.fin.countered)) { continue; }
        nlohmann::json o;
        o["ord"] = it->ordinal;
        o["mine"] = it->ctrl == asked;
        if (it->opt != nullptr)
        {
            o["name"] = it->opt->label;
            o["num"] = it->opt->card_number != 0 ? it->opt->card_number : it->opt->spell_number;
        }
        else
        {
            o["name"] = (decor != nullptr && !decor->obj0_name.empty()) ? decor->obj0_name
                                                                         : std::string("(the window's object)");
            o["num"] = decor != nullptr ? decor->obj0_num : 0;
        }
        o["target"] = it->target;
        st.push_back(std::move(o));
    }
    a.extra_json = std::string("\"window\": ") + nlohmann::json(wn).dump() + ", \"level\": " + std::to_string(n.acts)
                 + ", \"stack\": " + st.dump();
    // W3-R9 review: what the viewer's priority stops key on (index.html duelPriorityAutoPass): "held" = the asked player
    // holds priority because it just acted (CR 117.3c: the "hold priority" stop), not because an object resolved or the
    // other player passed; "as_responder" = the asked player is the window's responder (the step stops name the
    // OPPONENT's steps, so they never auto-pass a human active side).
    a.extra_json += std::string(", \"held\": ") + (n.pend.kind == Pending::Kind::None && n.just_acted ? "true" : "false")
                  + ", \"as_responder\": " + (asked == 1 ? "true" : "false");
    if (n.pend.kind == Pending::Kind::Res && n.pend.rc != nullptr && n.pend.rc_at < n.pend.rc->size())
    { a.extra_json += ", \"choice\": " + nlohmann::json((*n.pend.rc)[n.pend.rc_at].what).dump(); }
    else if (n.pend.kind == Pending::Kind::Own)   // W3-R9 / R9b
    { a.extra_json += ", \"choice\": " + nlohmann::json(n.pend.own_what).dump(); }
    if (decor != nullptr)
    {
        if (!decor->extra_json.empty()) { a.extra_json += ", " + decor->extra_json; }
        a.active = decor->active;
    }
    return a;
}

// ---- W3-R9: A HUMAN DECIDER ---------------------------------------------------------------------------------------------
const char* AskTypeAt(const Node& n)
{
    switch (n.pend.kind)
    {
        case Pending::Kind::Res:
            if (n.pend.rc != nullptr && n.pend.rc_at < n.pend.rc->size() && (*n.pend.rc)[n.pend.rc_at].ask_type != nullptr)
            { return (*n.pend.rc)[n.pend.rc_at].ask_type; }
            return "duel_res_choice";
        case Pending::Kind::Follow: return "duel_follow_up";
        case Pending::Kind::Own: return "duel_owner_choice";   // R9b: the existing prompt of the responder's choice
        default: return "duel_priority";
    }
}

int AskHumanAt(Exchange& ex, HumanSide& h, duelhook::Window w, const GameState& x, const GameState* y, const Node& n,
               const std::vector<Cand>& cands, int asked, const AskDecor& decor)
{
    if (cands.size() <= 1) { return 0; }   // the auto-pass: nothing but pass is legal
    auto ask = [&h](HumanAsk a, int nopts)
    {
        const int k = h.Ask(a);
        return k < 0 ? 0 : (k >= nopts ? nopts - 1 : k);
    };
    // W3-R9 review: a choice node's prompt names what it decides ("Brainstorm put-back (end-step): which?", as OwnerPick
    // and the second prompt below phrase it), unless the caller set one.
    auto what_of = [](const Node& m) -> std::string
    {
        if (m.pend.kind == Pending::Kind::Res && m.pend.rc != nullptr && m.pend.rc_at < m.pend.rc->size())
        { return (*m.pend.rc)[m.pend.rc_at].what; }
        if (m.pend.kind == Pending::Kind::Own) { return m.pend.own_what; }
        return std::string();
    };
    if (n.pend.kind != Pending::Kind::None)
    {
        HumanAsk a = PriorityAsk(w, n, cands, asked, &decor);
        a.type = AskTypeAt(n);
        const std::string what = what_of(n);
        if (decor.prompt.empty() && !what.empty()) { a.prompt = what + " (" + duelhook::WindowName(w) + "): which?"; }
        return ask(std::move(a), static_cast<int>(cands.size()));
    }
    // A PRIORITY node: pass + the acts; the flattened choice candidates (act < 0, choice > 0) wait for the pass.
    std::vector<int> idx;
    std::vector<Cand> first;
    bool flat = false;
    for (std::size_t k = 0; k < cands.size(); ++k)
    {
        if (k == 0 || cands[k].act >= 0)
        {
            idx.push_back(static_cast<int>(k));
            first.push_back(cands[k]);
            if (k == 0) { first.back().label = "Pass"; first.back().choice = -1; }
        }
        else { flat = true; }
    }
    if (first.size() > 1)
    {
        const int pick = ask(PriorityAsk(w, n, first, asked, &decor), static_cast<int>(first.size()));
        if (pick > 0) { return idx[static_cast<std::size_t>(pick)]; }
    }
    if (!flat) { return 0; }
    // The human passed: the choice node the pass leads to (its own, by the flattening rule), asked as itself.
    GameState px = x;
    std::unique_ptr<GameState> py;
    if (y != nullptr) { py = std::make_unique<GameState>(*y); }
    Node pn = n;
    {
        RevealLogPause pause;   // a look-ahead copy: never the real game's events
        Cand pass;              // act -1, choice -1: the pass alone (Apply leaves the choice node open)
        ex.Apply(px, py.get(), pn, pass);
    }
    if (pn.pend.kind == Pending::Kind::None || pn.leaf) { return 0; }
    const std::vector<Cand> cc = ex.Cands(px, py.get(), pn);
    if (cc.size() <= 1) { return 0; }
    HumanAsk b = PriorityAsk(w, pn, cc, asked, &decor);
    b.type = AskTypeAt(pn);
    {
        // The choice's own prompt (the root's "Respond at ...?" no longer applies once the human passed).
        const std::string what = what_of(pn);
        b.prompt = what.empty() ? std::string("Choose (") + duelhook::WindowName(w) + ")"
                                : what + " (" + duelhook::WindowName(w) + "): which?";
    }
    const int i = ask(std::move(b), static_cast<int>(cc.size()));
    if (i <= 0) { return 0; }
    for (std::size_t k = 0; k < cands.size(); ++k)
    {
        if (cands[k].act < 0 && cands[k].choice == i) { return static_cast<int>(k); }
    }
    return 0;
}

int Exchange::CountRec(const GameState& x, const GameState* y, const Node& n, std::vector<std::uint64_t>* seen)
{
    if (n.leaf)
    {
        if (seen == nullptr) { return 1; }
        std::uint64_t h = boardid::BoardHash(x);
        if (y != nullptr) { h = boardid::Mix(h, boardid::BoardHash(*y)); }
        h = boardid::Mix(h, static_cast<std::uint64_t>(n.fin.countered) | (static_cast<std::uint64_t>(n.yops.size()) << 1));
        if (std::find(seen->begin(), seen->end(), h) != seen->end()) { return 0; }
        seen->push_back(h);
        return 1;
    }
    int total = 0;
    for (const Cand& c : Cands(x, y, n))
    {
        GameState cx = x;
        std::unique_ptr<GameState> cy;
        if (y != nullptr) { cy = std::make_unique<GameState>(*y); }
        Node cn = n;
        {
            RevealLogPause pause;
            Apply(cx, cy.get(), cn, c);
        }
        total += CountRec(cx, cy.get(), cn, seen);
    }
    return total;
}

int Exchange::CountLeaves(const GameState& x, const GameState* y, const Node& n)
{
    // Cap 2 (the Force of Vigor counter step and the active put, R5-FOV): every leaf, the one-level window's
    // price. Uncapped: distinct leaves after transposition (3.6 "two passes per decision").
    if (lim_.IsCap2()) { return CountRec(x, y, n, nullptr); }
    std::vector<std::uint64_t> seen;
    return CountRec(x, y, n, &seen);
}

int Exchange::CountLeavesAll(const GameState& x, const GameState* y, const Node& n) { return CountRec(x, y, n, nullptr); }

void Exchange::Forward(GameState& x, GameState* y, Node& n)
{
    while (!n.leaf)
    {
        const std::vector<Cand> cs = Cands(x, y, n);
        if (cs.size() != 1) { return; }
        Apply(x, y, n, cs.front());
    }
}

void Exchange::Follow(GameState& x, GameState* y, Node& n, const std::vector<int>& decisions)
{
    std::size_t at = 0;
    while (!n.leaf)
    {
        const std::vector<Cand> cs = Cands(x, y, n);
        int k = 0;
        if (cs.size() > 1)
        {
            k = at < decisions.size() ? decisions[at] : 0;
            ++at;
            if (k < 0 || k >= static_cast<int>(cs.size())) { k = 0; }
        }
        Apply(x, y, n, cs[static_cast<std::size_t>(k)]);
    }
}
}  // namespace exch
}  // namespace duel
