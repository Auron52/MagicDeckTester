// W3-HOLD: our reactions on the notional opponent turn (DuelHold.h; docs/design/duel-hold-vs-deploy.md H2-H3).
#include "DuelHold.h"
#include "DuelExchange.h"
#include "../ai/DecisionProvider.h"
#include "../ai/duel/DuelResponse.h"
#include "../cards/CardDatabase.h"
#include "../core/ControlInject.h"
#include "../core/DuelResponseHooks.h"
#include "../core/EnvFlags.h"
#include "../core/SpellEffects.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace duel
{
namespace hold
{
namespace
{
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

constexpr unsigned kHeldBits = WindowBit(Window::AfterCast) | WindowBit(Window::EndStep);

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int YLands(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsLand()) { ++n; } }
    return n;
}
}  // namespace

const duelresp::Responder* ResponderOf(const GameState& s)
{
    if (t_lookahead.responder != nullptr) { return t_lookahead.responder; }
    // One dynamic_cast per provider change on this thread (a duel side's thread sees one provider).
    static thread_local const DecisionProvider* last = nullptr;
    static thread_local const duelresp::Responder* resp = nullptr;
    if (s.m_provider != last)
    {
        last = s.m_provider;
        resp = last != nullptr ? dynamic_cast<const duelresp::Responder*>(last) : nullptr;
    }
    return resp;
}

unsigned HeldWindows(const GameState& s)
{
    const duelresp::Responder* r = ResponderOf(s);
    return r == nullptr ? 0u : (r->DuelResponseWindows(s) & kHeldBits);
}

bool ReactLive(const GameState& s)
{
    return duelhook::t_opp_combat == &LookaheadOpponentCombat && t_lookahead.forecast != nullptr && HeldWindows(s) != 0;
}

Walk::Walk(GameState& s, LookaheadCfg& cfg) : s_(s), cfg_(cfg)
{
    pinned_ = !s.scripted_opp_reaction.empty() && s.scripted_opp_reaction[0] == GameState::kOppReactionPinTag;
    if (pinned_) { pin_ = std::move(s.scripted_opp_reaction); }
    s.scripted_opp_reaction.clear();   // consumed: nothing deeper in this line reads this turn's pin
    // The fan's probe belongs to the PINNED turn its crossing stamped: taken once (and cleared, so a rollout nested in
    // the rest of this crossing never reports into it). BoundaryFan::Cross restores the thread-local after the crossing.
    if (pinned_) { probe_ = duelhook::t_react_probe; duelhook::t_react_probe = nullptr; }
    r_ = cfg.forecast != nullptr ? ResponderOf(s) : nullptr;
    // H4 PLAYOUT RULE (DuelHold.h), behind MTG_DUEL_HOLD_PLAYOUT (DEFAULT OFF; a heuristic beyond the horizon).
    static const bool s_playout = EnvOn("MTG_DUEL_HOLD_PLAYOUT");
    policy_ = s_playout && !pinned_;
    active_ = r_ != nullptr && (pinned_ || policy_);
    if (active_) { y_lands_ = YLands(s); }
    // H3 census (MTG_DUEL_HOLD_CENSUS, logging only: the windows read costs a hand scan per notional turn): a turn with
    // reaction windows that no fan pinned -- its points play the playout policy (pass).
    static const bool s_census = EnvOn("MTG_DUEL_HOLD_CENSUS");
    if (!active_ && s_census && cfg.forecast != nullptr && HeldWindows(s) != 0) { ++cfg.react_unpinned; }
}

// One reaction digit of `width` candidates (rank 0 = pass / the default). A forced point (width 1) is no digit.
int Walk::Decide(int width, int policy)
{
    if (width <= 1) { return 0; }
    ++cfg_.react_points;
    if (probe_ != nullptr) { probe_->sizes.push_back(width); }
    if (!pinned_)   // the playout policy
    {
        ++cfg_.react_unpinned;
        return (policy_ && policy > 0 && policy < width) ? policy : 0;
    }
    ++cfg_.react_pinned;
    const std::size_t i = 1 + cursor_++;
    const int rank = i < pin_.size() ? pin_[i] : 0;
    return (rank < 0 || rank >= width) ? 0 : rank;
}

// The ACTIVE side's state at a window of its notional turn, as the real window sees it: the forecast side's permanents
// (our projections in `s_`) as its own (player 0, their owner numbers), our public board projected in as player 1
// (kProjBase + our numbers: what the menu's Unusable / Gone read), both lives.
GameState Walk::MirrorActive()
{
    GameState t;
    t.active_player_index = 0;
    t.turn_number = s_.turn_number;
    t.players[0].life = s_.players[1].life;
    t.players[0].poison_counters = s_.players[1].poison_counters;
    for (const Permanent& p : s_.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        Permanent q = p;
        q.controller_index = 0;
        q.owner_index = 0;
        q.card.m_number = OwnerNumber(p.card.m_number);
        t.battlefield.push_back(std::move(q));
    }
    (void)Project(t, Snapshot(s_));
    mirrored_.clear();
    for (const Permanent& p : s_.battlefield)
    {
        if (p.controller_index == 0 && Find(t, kProjBase + p.card.m_number) >= 0) { mirrored_.push_back(p.card.m_number); }
    }
    return t;
}

// What an applied option did in the mirror, brought back to our state: both lives, the forecast side's permanents it
// removed, ours it destroyed (their dies triggers fire in our state, as the combat hook's mapping does).
void Walk::MapBack(const GameState& t)
{
    s_.players[1].life = t.players[0].life;
    s_.players[0].life = t.players[1].life;
    for (int i = static_cast<int>(s_.battlefield.size()) - 1; i >= 0; --i)
    {
        const Permanent& p = s_.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index != 1 || Find(t, OwnerNumber(p.card.m_number)) >= 0) { continue; }
        s_.battlefield.erase(s_.battlefield.begin() + i);
    }
    std::vector<int> died;
    for (int n : mirrored_) { if (Find(t, kProjBase + n) < 0 && Find(s_, n) >= 0) { died.push_back(n); } }
    if (!died.empty()) { ctrlinject::ApplyOwnerOp(s_, ctrlinject::OwnerOp::Destroy, died); }
}

// A pitch alternative cost (Force of Will): WHICH card of `color` leaves our hand is a digit (cheapest first; one card
// per name: copies are interchangeable).
void Walk::Pitch(const std::string& color)
{
    const Color col = color == "W" ? Color::White : color == "U" ? Color::Blue : color == "B" ? Color::Black
                    : color == "R" ? Color::Red : Color::Green;
    std::vector<int> cands, mv;
    std::vector<std::string> seen;
    for (const Card& c : s_.players[0].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand() || !d->card.HasColor(col)) { continue; }
        const std::string n = c.m_name.str();
        if (std::find(seen.begin(), seen.end(), n) != seen.end()) { continue; }
        seen.push_back(n);
        cands.push_back(c.m_number);
        mv.push_back(d->card.m_mana_cost.ManaValue());
    }
    if (cands.empty()) { return; }
    std::vector<std::size_t> ord(cands.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = i; }
    std::stable_sort(ord.begin(), ord.end(), [&](std::size_t x, std::size_t y) { return mv[x] < mv[y]; });
    const int pick = cands[ord[static_cast<std::size_t>(Decide(static_cast<int>(cands.size())))]];
    Player& me = s_.players[0];
    for (std::size_t i = 0; i < me.hand.size(); ++i)
    {
        if (me.hand[i].m_number != pick) { continue; }
        s_.exile.push_back(me.hand[i]);
        me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(i));
        break;
    }
}

// Cast and resolve one of our options at a point (never answered: one level, DuelHold.h). The order is the
// exchange's for an unanswered object of the responder: its costs in both states, the card onto the stack, its pitch;
// then its resolution in the active state, our resolution choices, the card leaving the stack, its own-state part.
void Walk::Apply(const Option& o, GameState& t)
{
    // OwnerChoose inside a closure (Brainstorm's put-back, a cycling scry, Cyclone's free cast): a further digit.
    const duelresp::OwnerChooser chooser = [this](const GameState&, const duelresp::OwnerChoice& c) { return Decide(c.n); };
    const duelresp::OwnerChooserScope scope(&chooser);
    ++cfg_.react_taken;
    if (o.pay_active) { o.pay_active(t); }
    if (o.pay) { o.pay(s_); }
    if (o.card_number != 0) { (void)exch::CastToStack(s_, 0, o.card_number); }
    if (o.pitch_count == 1 && !o.pitch_color.empty()) { Pitch(o.pitch_color); }
    if (o.resolve_with_departures)
    {
        std::vector<int> departed;
        o.resolve_with_departures(t, departed);
    }
    else if (o.resolve) { o.resolve(t); }
    if (o.res_choices)
    {
        // decider 1 = the responder = us: a digit. decider 0 = the forecast side: its default (candidate 0), the
        // opponent model's choice, never ours.
        for (const duelresp::ResChoice& rc : o.res_choices(t, &s_))
        {
            const int i = rc.decider == 1 ? Decide(rc.n) : 0;
            if (rc.apply_active) { rc.apply_active(t, i); }
            if (rc.apply_owner) { rc.apply_owner(s_, i); }
        }
    }
    if (o.card_number != 0) { (void)exch::LeaveCasting(s_, 0, o.card_number, exch::LeaveDest(o.leave, exch::kGraveyard)); }
    if (o.resolve_own) { o.resolve_own(s_); }
    (void)SbaKillDeadCreatures(t, "W3-HOLD reaction (mirror)");
    (void)SbaKillDeadCreatures(s_, "W3-HOLD reaction");
    MapBack(t);
}

void Walk::Events(const ForecastTurn& ft, TurnReactions& r)
{
    if (!active_) { return; }
    for (const ForecastEvent& ev : ft.events)
    {
        y_spent_ += ev.mv;
        if (!ev.counterable || s_.players[0].HasLost()) { continue; }
        const bool inert = ev.produced.empty() && ev.burn <= 0;
        GameState t = MirrorActive();
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = ev.card;
        e.source.m_number = OwnerNumber(ev.card.m_number);
        e.controller_index = 0;
        if (ev.x_value > 0) { e.chosen_x = ev.x_value; }
        duelhook::PrioritySite site;
        site.window = Window::AfterCast;
        site.spell = &e;
        duelresp::MenuCtx mc;
        mc.window = Window::AfterCast;
        mc.active = &t;
        mc.owner = &s_;
        mc.site = &site;
        std::vector<Option> menu;
        r_->DuelResponseMenu(mc, menu);
        std::vector<const Option*> keep;
        for (const Option& o : menu)
        {
            if (o.counter == Option::Counter::None) { continue; }    // H3b: a non-counter after-cast option
            if (o.pitch_count > 1) { continue; }                     // H3b: a multi-card pitch
            // SOUND FOLDS (DuelHold.h): a tax the forecast side pays does nothing; a counter of a model-inert event
            // without a rider of its own leaves the state as pass would, minus our card and mana.
            if (o.tax > 0 && y_lands_ - y_spent_ >= o.tax) { ++cfg_.react_folded; continue; }
            if (inert && !o.resolve_own) { ++cfg_.react_folded; continue; }
            keep.push_back(&o);
        }
        // H4 playout rule: the cheapest offered counter (a pitch costs no mana but a card: last).
        int policy = 0, best = 0;
        for (std::size_t k = 0; k < keep.size(); ++k)
        {
            const Option& o = *keep[k];
            const int price = o.pitch_count > 0 ? 1000 : (o.spell_def != nullptr ? o.spell_def->card.m_mana_cost.ManaValue() : 0);
            if (policy == 0 || price < best) { policy = static_cast<int>(k) + 1; best = price; }
        }
        const int rank = Decide(1 + static_cast<int>(keep.size()), policy);
        if (rank == 0) { continue; }
        Apply(*keep[static_cast<std::size_t>(rank - 1)], t);
        ++cfg_.react_struck;
        r.struck.insert(r.struck.end(), ev.produced.begin(), ev.produced.end());
        if (ev.burn > 0) { r.saved_burn += ev.burn; }
    }
}

void Walk::EndStep()
{
    if (!active_) { return; }
    // Re-priority after each resolution (CR 117.3b): we may act again until we pass. Each act spends a card, mana or a
    // permanent, so the menu empties; the bound below only guards a provider bug (it is never a cut: no legal sequence
    // of acts is longer).
    const int bound = 2 * static_cast<int>(s_.players[0].hand.size() + s_.battlefield.size()) + 8;
    for (int k = 0; k < bound && !s_.players[0].HasLost() && !s_.players[1].HasLost(); ++k)
    {
        GameState t = MirrorActive();
        duelhook::PrioritySite site;
        site.window = Window::EndStep;
        duelresp::MenuCtx mc;
        mc.window = Window::EndStep;
        mc.active = &t;
        mc.owner = &s_;
        mc.site = &site;
        std::vector<Option> menu;
        r_->DuelResponseMenu(mc, menu);
        std::vector<const Option*> keep;
        for (const Option& o : menu)
        {
            if (o.counter != Option::Counter::None || o.pitch_count > 1) { continue; }   // nothing to counter here; H3b
            keep.push_back(&o);
        }
        // H4 playout rule: the offered action of the highest mana value (ties: menu order).
        int policy = 0, best = -1;
        for (std::size_t k = 0; k < keep.size(); ++k)
        {
            const Option& o = *keep[k];
            const int mv = o.spell_def != nullptr ? o.spell_def->card.m_mana_cost.ManaValue() : 0;
            if (mv > best) { policy = static_cast<int>(k) + 1; best = mv; }
        }
        const int rank = Decide(1 + static_cast<int>(keep.size()), policy);
        if (rank == 0) { return; }
        Apply(*keep[static_cast<std::size_t>(rank - 1)], t);
    }
}
}  // namespace hold
}  // namespace duel
