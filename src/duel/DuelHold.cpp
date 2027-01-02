// W3-HOLD: our reactions on the notional opponent turn (DuelHold.h; docs/design/duel-hold-vs-deploy.md H2-H3).
#include "DuelHold.h"
#include "DuelExchange.h"
#include "DuelSpeed.h"   // duel-speed: MTG_FCAST_AFFORD / MTG_FCAST_POOL on the counter replays
#include "DuelChannel.h"   // ForecastCounterAlts (the replay's played state)
#include <mutex>
#include "../ai/DecisionProvider.h"
#include "../ai/TurnSolver.h"
#include "../ai/HeuristicArm.h"
#include "../ai/duel/DuelResponse.h"
#include "../ai/duel/OpponentResponses.h"
#include "../cards/CardDatabase.h"
#include "../core/ControlInject.h"
#include "../core/DuelResponseHooks.h"
#include "../core/EnvFlags.h"
#include "../core/SpellEffects.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <utility>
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

// The windows the walk reads: after a cast, after attackers (H3b) and the end step.
constexpr unsigned kHeldBits = WindowBit(Window::AfterCast) | WindowBit(Window::AfterAttackers) | WindowBit(Window::EndStep);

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

// ---- H0/H3 CENSUS REPORT (DuelHold.h) -----------------------------------------------------------------------------------
namespace
{
constexpr int kCensusN = 13;
const char* const kCensusNames[kCensusN] = {
    "hold_turns", "hold_lands", "hold_answer_turns", "fc_events", "react_points", "react_pinned", "react_unpinned",
    "react_taken", "react_struck", "react_folded", "react_replayed", "react_ctr_turns", "react_followups"
};
std::atomic<long long> g_census[kCensusN];
struct CensusPrinter
{
    ~CensusPrinter()
    {
        if (!CensusOn()) { return; }
        std::fprintf(stderr, "[duel-hold] lookahead census:");
        for (int i = 0; i < kCensusN; ++i) { std::fprintf(stderr, " %s=%lld", kCensusNames[i], g_census[i].load()); }
        std::fprintf(stderr, "\n");
    }
};
CensusPrinter s_census_printer;
}  // namespace

// THE REPLAY'S PRICE (DuelHold.h ChargeCtrReplay; logs/duel/slow-cases.md P1). WHY: the reaction crossing that opens a
// replay costs MTG_DUEL_HOLD_REACT_UNITS (2 units), the replay it opens is a whole forecast game of the other side
// (~35-50k units, 6-12 s at a duel's ~210 us/unit in Unpredictable Cyclone's forecasts of Enchanted Evening), and the
// replay ran on a scratch thread, booked as CPU only (BookLazyCpu): the decision's budget never saw it. In set6 those
// replays were ~2/3 of Cyclone's forecasts of Enchanted Evening, the largest single cost of the slowest games. Charged
// here the budget sees what the reaction fan spends, and a binding budget stops a fan the way it stops any other work
// (TurnSolver's turn-complete admission: the hold-now waves still run past the SOFT budget, the hard ceilings stop them).
// A RE-PRICE, never a gate: at an unlimited budget nothing is charged, so every replay a line reads is still read.
// ONCE PER DECISION AND CHAIN (a thread-local set scoped by TurnSolver::DecisionEpoch(), the equip route's shape): the
// replay is computed once per forecast, so a second read in the same decision costs nothing real; and the first read pays
// whether it computed the replay or found it memoised, so the charge is a function of the decision's own reads.
// MTG_CACHE_HIT_CHARGE: what a read pays depends on this per-decision set, so a cacheable computation that reaches it is
// not stored (NoteChargingSubsearch, as the equip route's walk).
void ChargeCtrReplay(const ForecastCounterAlts* ctr, const std::vector<int>& key, long long units)
{
    static const bool on = EnvOn("MTG_DUEL_CTR_REPLAY_CHARGE", true);
    if (!on || ctr == nullptr || units <= 0) { return; }
    SearchBudget* const b = TurnSolver::DecisionBudget();
    if (b == nullptr) { return; }   // unlimited (or no decision frame): inert
    TurnSolver::NoteChargingSubsearch();
    struct Paid
    {
        std::uint64_t epoch = ~0ULL;
        std::set<std::pair<const ForecastCounterAlts*, std::vector<int>>> seen;
    };
    static thread_local Paid paid;
    const std::uint64_t ep = TurnSolver::DecisionEpoch();
    if (paid.epoch != ep) { paid.seen.clear(); paid.epoch = ep; }
    if (!paid.seen.emplace(ctr, key).second) { return; }
    TurnSolver::ChargeReactReplayUnits(b, FcastPriceUnits(units));   // s9slow-cyc item 2 (MTG_FCAST_CPU_PRICE, OFF): x1
}

bool CensusOn()
{
    static const bool on = EnvOn("MTG_DUEL_HOLD_CENSUS");   // DEFAULT OFF (diagnostic)
    return on;
}

CensusSnap CensusTake(const LookaheadCfg& c)
{
    CensusSnap s;
    const long long v[kCensusN] = { c.hold_turns, c.hold_lands, c.hold_answer_turns, c.fc_events, c.react_points,
                                    c.react_pinned, c.react_unpinned, c.react_taken, c.react_struck, c.react_folded,
                                    c.react_replayed, c.react_ctr_turns, c.react_followups };
    for (int i = 0; i < kCensusN; ++i) { s.v[i] = v[i]; }
    return s;
}

void CensusAdd(const CensusSnap& before, const LookaheadCfg& after)
{
    const CensusSnap now = CensusTake(after);
    for (int i = 0; i < kCensusN; ++i)
    {
        const long long d = now.v[i] - before.v[i];
        if (d != 0) { g_census[i].fetch_add(d, std::memory_order_relaxed); }
    }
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
    // s10fix-counterhold: THE THREAT-GATED HELD COUNTER BEYOND THE HORIZON (MTG_DUEL_HOLD_PLAYOUT_THREAT, DEFAULT OFF: a
    // playout rule, so a model change measured by an A/B and adopted by the USER). USER 2026-12-31 on Cyclone's Remand:
    // "Why do forecasts never cast it?" Inside the search window each forecast cast is a searched reaction digit (H3), but
    // that is only the crossings the search pins -- in the passes that decide a duel turn (d1 with a rollout leaf) the
    // FIRST opponent turn after the decision; every later notional opponent turn is the rollout's, unpinned, where the
    // policy was PASS. So a counter that cannot be paid on that first turn (Ponder tapping the second land, a Brainstorm
    // main) or that waits for a later key spell was worth nothing to the vote, the Ponder keep / shuffle chooser and the
    // put-back chooser (they all value lines with the same full-line search). With this lever, an unpinned turn whose
    // menus may hold a counter (opresp::CounterMenuWindows: a counter card or a Hexcatcher) counters a forecast cast with
    // the cheapest offered counter when our provider rates the cast a threat (duelresp::Responder::PlayoutCounters, the
    // window leaf's MTG_DUEL_LEAF_HELD_COUNTER rule: lethal burn, an owner-declared tier >= T1, else mana value >= 4); the
    // tax and model-inert folds stay; nothing at the after-attackers point or the end step (that is MTG_DUEL_HOLD_PLAYOUT's
    // end-step rule, unchanged). A returned counter (Remand) reads the H5 counter counterfactual as a searched one does,
    // charged to the decision's finite budget (ChargeCtrReplay, P1; inert at an unlimited budget). Pinned turns (the
    // search window) are untouched. Off: the walk is never active on an unpinned turn (H4 off), as before.
    static const bool s_threat_env = EnvOn("MTG_DUEL_HOLD_PLAYOUT_THREAT");   // DEFAULT OFF
    threat_ = !pinned_ && !policy_ && r_ != nullptr && heurarm::Flag(heurarm::DUEL_HOLD_PLAYOUT_THREAT, s_threat_env)
           && (opresp::CounterMenuWindows(s) & WindowBit(Window::AfterCast)) != 0;
    active_ = r_ != nullptr && (pinned_ || policy_ || threat_);
    if (active_) { y_lands_ = YLands(s); }
    // H3 census (MTG_DUEL_HOLD_CENSUS, logging only: the windows read costs a hand scan per notional turn): a turn with
    // reaction windows that no fan pinned -- its points play the playout policy (pass).
    static const bool s_census = EnvOn("MTG_DUEL_HOLD_CENSUS");
    if (!active_ && s_census && cfg.forecast != nullptr && HeldWindows(s) != 0) { ++cfg.react_unpinned; }
}

Walk::Walk(GameState& s, LookaheadCfg& cfg, const duelresp::Responder* r, std::vector<int> pin,
           duelhook::ReactProbe* probe)
    : s_(s), cfg_(cfg)
{
    pin_ = std::move(pin);
    pinned_ = !pin_.empty() && pin_[0] == GameState::kOppReactionPinTag;
    probe_ = probe;
    r_ = r;
    active_ = r_ != nullptr && pinned_;
    if (active_) { y_lands_ = YLands(s); }
}

// One reaction digit of `width` candidates (rank 0 = pass / the default). A forced point (width 1) is no digit. `kind`
// is the point's wave weight (core/DuelHooks.h ReactPoint; TurnSolver.cpp "THE REACTION WAVES").
int Walk::Decide(int width, int policy, duelhook::ReactPoint kind)
{
    if (width <= 1) { return 0; }
    ++cfg_.react_points;
    if (probe_ != nullptr) { probe_->sizes.push_back(width); probe_->kinds.push_back(kind); }
    if (!pinned_)   // the playout policy
    {
        ++cfg_.react_unpinned;
        // H4: the playout rule's pick; s10fix-counterhold: the threat-gated counter (Events passes a policy only for a
        // threat; the other points pass 0 under threat_ alone).
        return ((policy_ || threat_) && policy > 0 && policy < width) ? policy : 0;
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
        // S11FIX-LETHAL item 1: its links name permanents in `s_`'s numbering; here every number is the other side's
        // (CrossNumber), or a kicked Tide Shaper / Spreading Seas on our land names no land and islandwalk lapses.
        if (q.islandize_target != 0) { q.islandize_target = CrossNumber(q.islandize_target); }
        if (q.aura_attached_to != 0) { q.aura_attached_to = CrossNumber(q.aura_attached_to); }
        if (q.equipped_to != 0) { q.equipped_to = CrossNumber(q.equipped_to); }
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
    const int pick = cands[ord[static_cast<std::size_t>(Decide(static_cast<int>(cands.size()), 0, duelhook::ReactPoint::Sub))]];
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
// then its resolution in the active state, our resolution choices, the card leaving the stack, its own-state part, and
// the follow-ups its resolution pushes (H3b).
void Walk::Apply(const Option& o, GameState& t)
{
    // OwnerChoose inside a closure (Brainstorm's put-back, a cycling scry, Cyclone's free cast): a further digit.
    const duelresp::OwnerChooser chooser = [this](const GameState&, const duelresp::OwnerChoice& c)
    { return Decide(c.n, 0, duelhook::ReactPoint::Sub); };
    const duelresp::OwnerChooserScope scope(&chooser);
    ++cfg_.react_taken;
    ApplyInner(o, t, 0);
    (void)SbaKillDeadCreatures(t, "W3-HOLD reaction (mirror)");
    (void)SbaKillDeadCreatures(s_, "W3-HOLD reaction");
    MapBack(t);
}

void Walk::ApplyInner(const Option& o, GameState& t, int depth)
{
    if (o.pay_active) { o.pay_active(t); }
    if (o.pay) { o.pay(s_); }
    if (o.card_number != 0) { (void)exch::CastToStack(s_, 0, o.card_number); }
    (void)exch::NoteExchangeCast(t, o);   // S1 (duel-stage2-dragonstorm.md): a reaction spell counts for the active side's storm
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
            const int i = rc.decider == 1 ? Decide(rc.n, 0, duelhook::ReactPoint::Sub) : 0;
            if (rc.apply_active) { rc.apply_active(t, i); }
            if (rc.apply_owner) { rc.apply_owner(s_, i); }
        }
    }
    if (o.card_number != 0) { (void)exch::LeaveCasting(s_, 0, o.card_number, exch::LeaveDest(o.leave, exch::kGraveyard)); }
    if (o.resolve_own) { o.resolve_own(s_); }
    // H3b: RESOLUTION FOLLOW-UPS (DuelResponse.h on_resolve_push: an enters trigger, the free recast, a copy). Each is a
    // choice of its decider among {decline (when push_may), the follow-ups...}, in that order: ours (push_decider -1 =
    // this object's controller = us, or 1) is a digit; the forecast side's (0) takes its default -- decline when it may,
    // else its first -- the opponent model's choice, never ours. A chosen follow-up resolves at once (never answered:
    // one level). The depth bound only guards a provider bug (a legal chain of follow-ups is short: each spends a card or
    // an object's resolution); it is never a cut.
    if (o.on_resolve_push && depth < 8)
    {
        std::vector<Option> fu = o.on_resolve_push(t, &s_);
        if (!fu.empty())
        {
            const int decider = o.push_decider < 0 ? 1 : o.push_decider;
            const int lead = o.push_may ? 1 : 0;
            const int n = static_cast<int>(fu.size()) + lead;
            const int pick = decider == 1 ? Decide(n, 0, duelhook::ReactPoint::Sub) : 0;
            if (pick >= lead)
            {
                ++cfg_.react_followups;
                ApplyInner(fu[static_cast<std::size_t>(pick - lead)], t, depth + 1);
            }
        }
    }
}

// S10FIX MERFOLK (logs/duel/s10fix-merfolk.md item 1; S10__Merfolk__Cyclone__00 seq 36-38). A MODEL COMPLETENESS FIX of
// H5, DEFAULT ON; =0 restores the struck model for graveyard counters (the A/B control arm).
// WHAT WAS WRONG: a counter to the GRAVEYARD (Counterspell, Vodalian Hexcatcher's tax) was read with the H3 STRUCK model
// alone: the countered spell's own permanents never develop and its burn and hits are not taken, but everything the
// forecast side did BECAUSE the spell resolved stays -- the later events of the same turn (a free cast it enabled, the
// spells a ritual's mana paid for, a tutor's or a cantrip's find), the turn's EXTRA turns (ForecastTurn::extra: the
// Emrakul cast trigger) and every later forecast turn. Merfolk's Hexcatcher on Unpredictable Cyclone: the Cyclone is
// struck, yet the Emrakul its cycling trigger cast still lands and its extra turn still annihilates our board, so in the
// one world (of 8) whose forecast found Emrakul every Merfolk line read "no win", the Hexcatcher lines included, and the
// hold / deploy had no value anywhere: Speaker (v=1200) beat Hexcatcher (v=900) on the tie, Cyclone tapped out into a
// Hexcatcher-less board and won (the real Cyclone had exactly 5 lands for its 5-drop: a Hexcatcher counters it).
// THE FIX: a graveyard counter switches the line to the counter counterfactual exactly as a returning counter does: the
// forecast replayed with that spell countered to the graveyard (the recorder already applies destination 0:
// MoveCounteredSpell), so the forecast side's own engine plays the rest of the turn -- and the line -- without it. A TAX
// counter carries its tax in the strike (PackStrike), and the replay lets the spell resolve when the forecast side can
// pay it (StrikeTaxPaid: a ritual's floating mana, a mana creature, the land drop the walk's y_lands_ estimate does not
// count); the walk then reads the counter as doing nothing. Each replay is lazy, memoised per chain and charged to the
// reading decision's finite budget (ChargeCtrReplay, P1: inert at an unlimited budget), deterministic (a pure function of
// the forecast's frozen inputs and the chain). The model-inert fold is unchanged (an inert event's graveyard counter still
// folds into pass), and so is every point's pass-first order: no option is added or removed, only what a taken counter
// does to the line. Without a replay (develop_alt off, a land / addition counterfactual line) the struck model, as before.
static bool GyReplayOn()
{
    static const bool on = EnvOn("MTG_DUEL_HOLD_GY_REPLAY", true);   // DEFAULT ON; =0 disables
    return on;
}

// Our state right after a counter we just applied returned the event's spell (Remand / Sink: hand; Memory Lapse:
// library top): 1 or 2, else 0 (a graveyard counter, or not a counter).
static int ReturnDest(const Option& o)
{
    return o.counter == Option::Counter::Hand ? 1 : o.counter == Option::Counter::LibraryTop ? 2 : 0;
}

// prunes-cyc item 1 (DuelHold.h TopReturnCounterIndex; duelresp::Responder::ReturnCounterThreat). Scores every
// counterable cast of `ft` from `from` on, on ONE mirror of the active side (the menus' own model: the forecast side's
// board at the start of its turn), and returns the highest. A provider with no rule answers -1 on the first cast, and the
// walk then restricts nothing.
int Walk::ReturnCounterTarget(const ForecastTurn& ft, std::size_t from)
{
    std::vector<int> scores(ft.events.size(), -1);
    GameState t;
    bool mirrored = false;
    for (std::size_t j = from; j < ft.events.size(); ++j)
    {
        const ForecastEvent& ev = ft.events[j];
        if (!ev.counterable) { continue; }
        if (!mirrored) { t = MirrorActive(); mirrored = true; }
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = ev.card;
        e.source.m_number = OwnerNumber(ev.card.m_number);
        e.controller_index = 0;
        if (ev.x_value > 0) { e.chosen_x = ev.x_value; }
        const int sc = r_->ReturnCounterThreat(t, e);
        if (sc < 0) { return -1; }   // no rule: nothing restricted
        scores[j] = sc;
    }
    return TopReturnCounterIndex(scores);
}

const ForecastTurn* Walk::Events(const ForecastTurn& ft, const CtrSource& src, TurnReactions& r)
{
    if (!active_) { return &ft; }
    const ForecastTurn* cur = &ft;
    // prunes-cyc item 1 (MTG_DUEL_RETURN_COUNTER_TOP, DEFAULT OFF; USER 2026-12-31: "That makes sense, Even better if it
    // costs a lot because they can replay cheap spells."). A LOSSY provider restriction: a counter that RETURNS its spell
    // and would switch the line to a replay (H5: a whole forecast game per struck cast) is offered at ONE cast per
    // forecast turn, the provider's top threat (mana value first). Pass, hard counters and every other action stay at
    // every point, so "do nothing" and the struck model are untouched. Computed lazily (only when a returning counter
    // is in a menu), over the whole turn, and again over the rest of a replay's turn after a strike switches to it.
    int ret_top = -2;            // -2 = not computed for `cur`; -1 = no restriction
    std::size_t ret_from = 0;
    for (std::size_t i = 0; i < cur->events.size(); ++i)
    {
        const ForecastEvent& ev = cur->events[i];
        y_spent_ += ev.mv;
        if (s_.players[0].HasLost()) { break; }
        const bool inert = ev.produced.empty() && ev.burn <= 0 && ev.hits.empty();   // HOLD-TIE FIX: a removal is live
        // H3b: priority after the cast until we pass; a counter ends the point (its spell is gone).
        const int bound = 2 * static_cast<int>(s_.players[0].hand.size() + s_.battlefield.size()) + 8;
        bool countered = false;
        for (int act = 0; act < bound && !countered && !s_.players[0].HasLost() && !s_.players[1].HasLost(); ++act)
        {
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
                if (o.pitch_count > 1) { continue; }   // a multi-card pitch: not modelled (no card of the small set)
                if (o.counter != Option::Counter::None)
                {
                    if (!ev.counterable) { continue; }   // "can't be countered": a counter would do nothing (CR 101.2)
                    // SOUND FOLDS (DuelHold.h): a tax the forecast side pays does nothing; a counter of a model-inert
                    // event without a rider of its own leaves the state as pass would, minus our card and mana -- unless
                    // it RETURNS the spell and a replay exists (H5): the replay then shows what the forecast side does
                    // with the spell back (its mana next turn, its draw), which is not the pass line.
                    if (o.tax > 0 && y_lands_ - y_spent_ >= o.tax) { ++cfg_.react_folded; continue; }
                    if (inert && !o.resolve_own && !(ReturnDest(o) != 0 && src.ctr != nullptr))
                    { ++cfg_.react_folded; continue; }
                    // prunes-cyc item 1: a returning counter that would replay the forecast, at a cast that is not
                    // this turn's top threat (the provider's rule; -1 = none).
                    if (ReturnDest(o) != 0 && src.ctr != nullptr && src.k >= 1)
                    {
                        if (ret_top == -2) { ret_top = ReturnCounterTarget(*cur, ret_from); }
                        if (ret_top >= 0 && static_cast<std::size_t>(ret_top) != i) { continue; }
                    }
                }
                keep.push_back(&o);
            }
            // H4 playout rule: the cheapest offered counter (a pitch costs no mana but a card: last); never a
            // non-counter after-cast action (pass), as before H3b. s10fix-counterhold (threat_): the same pick, a mana
            // counter only (no pitch: a card-for-card trade the rule does not judge), and only at a cast our provider
            // rates a threat (read on the mirrored active state: the forecast side is player 0, we are player 1).
            int policy = 0, best = 0;
            const bool threat_pick = threat_ && !pinned_ && r_->PlayoutCounters(t, e);
            for (std::size_t q = 0; q < keep.size() && (policy_ || threat_pick); ++q)
            {
                const Option& o = *keep[q];
                if (o.counter == Option::Counter::None) { continue; }
                if (threat_pick && !policy_ && (o.pitch_count > 0 || o.unless_discard_hand)) { continue; }
                const int price = o.pitch_count > 0 ? 1000 : (o.spell_def != nullptr ? o.spell_def->card.m_mana_cost.ManaValue() : 0);
                if (policy == 0 || price < best) { policy = static_cast<int>(q) + 1; best = price; }
            }
            const int rank = Decide(1 + static_cast<int>(keep.size()), policy, duelhook::ReactPoint::Event);
            if (rank == 0) { break; }
            const Option& o = *keep[static_cast<std::size_t>(rank - 1)];
            Apply(o, t);
            if (o.counter == Option::Counter::None) { continue; }   // a Vial put, cycling: the spell still resolves
            countered = true;
            ++cfg_.react_struck;
            // H5: a counter that RETURNS the spell switches the line to the forecast replayed with that strike (the
            // replay's event i is this spell, countered; its later events, combat, end and burn are what the forecast
            // side does instead). Without a replay, or if the replay did not reach this event, the struck model.
            // S10FIX MERFOLK (GyReplayOn): a GRAVEYARD counter replays as well, its tax in the strike.
            const int dest = ReturnDest(o);
            if ((dest != 0 || GyReplayOn()) && src.ctr != nullptr && src.k >= 1)
            {
                std::vector<int> chain = s_.duel_fc_ctr;
                if (chain.empty()) { chain.push_back(src.base); }
                chain.push_back(PackStrike(src.k, ev.seq, dest, GyReplayOn() ? o.tax : 0));
                const std::vector<int> key(chain.begin() + 1, chain.end());
                // duel-speed (MTG_FCAST_AFFORD, DEFAULT OFF; DuelSpeed.h): a replay not yet played is played only when the
                // reading decision can pay for it (its estimate: the forecast's own game units), and with MTG_FCAST_POOL
                // only while the decision's forecast pool covers it; a replay played here is debited from that pool (its
                // budget charge stays P1's, ChargeCtrReplay). Refused: the struck model, as for a counter with no replay.
                // Inert at an unlimited budget (DecisionBudget() null: admitted, nothing debited).
                SearchBudget* const afford_budget = FcastAffordOn() ? TurnSolver::DecisionBudget() : nullptr;
                bool ctr_played = true;
                if (afford_budget != nullptr && !afford_budget->Unlimited())
                {
                    std::lock_guard<std::mutex> lk(src.ctr->mu);
                    ctr_played = src.ctr->done.count(key) != 0;
                }
                if (afford_budget == nullptr || FcastAffordAdmits(afford_budget, ctr_played, src.est_units))
                {
                    long long replay_units = 0;
                    const std::vector<ForecastTurn>& alt = src.ctr->Turns(key, &replay_units);
                    ChargeCtrReplay(src.ctr, key, replay_units);   // P1: the replay's own units (inert when unlimited)
                    if (!ctr_played) { FcastPoolDebit(replay_units); }   // duel-speed: MTG_FCAST_POOL (unarmed: nothing)
                    const std::size_t ki = static_cast<std::size_t>(src.k - 1);
                    const bool same = ki < alt.size() && i < alt[ki].events.size()
                                   && alt[ki].events[i].card.m_name == ev.card.m_name;
                    // S10FIX MERFOLK: the forecast side paid the tax there (StrikeTaxPaid): the counter did nothing -- our
                    // card / Merfolk / mana are spent (Apply above), the spell resolves and this turn reads on as it was
                    // (the replay is this forecast bit for bit: nothing was struck), and no chain is kept.
                    if (same && alt[ki].events[i].tax_paid) { continue; }
                    // The replay reproduced this turn up to this spell (common random numbers): its event i is this card,
                    // countered. Anything else (a replay that diverged earlier) keeps the struck model.
                    if (same && alt[ki].events[i].countered == 1 + dest)
                    {
                        s_.duel_fc_ctr = std::move(chain);
                        cur = &alt[ki];
                        ret_top = -2;          // prunes-cyc item 1: the replay's remaining casts are scored afresh
                        ret_from = i + 1;
                        ++cfg_.react_replayed;
                        break;   // the next iteration of the outer loop reads the replay's event i + 1
                    }
                }
            }
            r.struck.insert(r.struck.end(), ev.produced.begin(), ev.produced.end());
            r.struck_seq.push_back(ev.seq);   // HOLD-TIE FIX: its hits on our permanents never happen
            if (ev.burn > 0) { r.saved_burn += ev.burn; }
        }
    }
    return cur;
}

// H3b: the after-attackers point. The attackers are the forecast side's creatures the hook's combat will attack with
// (untapped, power > 0, no defender: its S0 rule), as battlefield indices of the mirrored active state.
void Walk::AfterAttackers()
{
    if (!active_ || threat_) { return; }   // s10fix-counterhold: the threat rule acts at casts only (all pass here)
    const int bound = 2 * static_cast<int>(s_.players[0].hand.size() + s_.battlefield.size()) + 8;
    for (int act = 0; act < bound && !s_.players[0].HasLost() && !s_.players[1].HasLost(); ++act)
    {
        GameState t = MirrorActive();
        std::vector<int> atk;
        for (int i = 0; i < static_cast<int>(t.battlefield.size()); ++i)
        {
            const Permanent& p = t.battlefield[static_cast<std::size_t>(i)];
            if (p.controller_index == 0 && !p.tapped && (p.card.IsCreature() || p.is_animated)
                && !p.card.HasKeyword(Keyword::Defender) && CombatPowerOf(p, t) > 0)
            { atk.push_back(i); }
        }
        if (atk.empty()) { return; }
        duelhook::PrioritySite site;
        site.window = Window::AfterAttackers;
        site.atk_idx = &atk;
        site.declared_n = static_cast<int>(atk.size());
        duelresp::MenuCtx mc;
        mc.window = Window::AfterAttackers;
        mc.active = &t;
        mc.owner = &s_;
        mc.site = &site;
        std::vector<Option> menu;
        r_->DuelResponseMenu(mc, menu);
        std::vector<const Option*> keep;
        for (const Option& o : menu)
        {
            if (o.counter != Option::Counter::None || o.pitch_count > 1) { continue; }   // nothing to counter here
            keep.push_back(&o);
        }
        const int rank = Decide(1 + static_cast<int>(keep.size()), 0, duelhook::ReactPoint::Attack);
        if (rank == 0) { return; }
        Apply(*keep[static_cast<std::size_t>(rank - 1)], t);
    }
}

void Walk::EndStep()
{
    if (!active_ || threat_) { return; }   // s10fix-counterhold: the threat rule acts at casts only (all pass here)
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
        for (std::size_t q = 0; q < keep.size(); ++q)
        {
            const Option& o = *keep[q];
            const int mv = o.spell_def != nullptr ? o.spell_def->card.m_mana_cost.ManaValue() : 0;
            if (mv > best) { policy = static_cast<int>(q) + 1; best = mv; }
        }
        const int rank = Decide(1 + static_cast<int>(keep.size()), policy_ ? policy : 0, duelhook::ReactPoint::End);
        if (rank == 0) { return; }
        Apply(*keep[static_cast<std::size_t>(rank - 1)], t);
    }
}

bool HoldWindowEotOn()
{
    static const bool on = EnvOn("MTG_DUEL_HOLD_WINDOW_EOT");   // DEFAULT OFF (DuelHold.h)
    return on;
}

int EndStepPlayout(const duelresp::Responder& r, GameState& active, GameState& own)
{
    // The active side's part a touch-own-state-only action may change: its life, poison and permanents (as numbers).
    auto active_sig = [](const GameState& a)
    {
        std::vector<int> v{ a.players[0].life, a.players[0].poison_counters };
        for (const Permanent& p : a.battlefield) { if (p.controller_index == 0) { v.push_back(p.card.m_number); } }
        return v;
    };
    int taken = 0;
    std::vector<std::string> refused;   // labels of actions that would touch the active side (not played)
    const int bound = 2 * static_cast<int>(own.players[0].hand.size() + own.battlefield.size()) + 8;
    for (int k = 0; k < bound && !own.players[0].HasLost() && !active.players[0].HasLost(); ++k)
    {
        duelhook::PrioritySite site;
        site.window = Window::EndStep;
        duelresp::MenuCtx mc;
        mc.window = Window::EndStep;
        mc.active = &active;
        mc.owner = &own;
        mc.site = &site;
        std::vector<Option> menu;
        r.DuelResponseMenu(mc, menu);
        // The rule's order: highest mana value first, ties in menu order (a stable sort of the candidates).
        std::vector<const Option*> cands;
        for (const Option& o : menu)
        {
            if (o.counter != Option::Counter::None || o.pitch_count > 1) { continue; }
            if (std::find(refused.begin(), refused.end(), o.label) != refused.end()) { continue; }
            cands.push_back(&o);
        }
        auto mv = [](const Option* o) { return o->spell_def != nullptr ? o->spell_def->card.m_mana_cost.ManaValue() : 0; };
        std::stable_sort(cands.begin(), cands.end(), [&](const Option* a, const Option* b) { return mv(a) > mv(b); });
        bool applied = false;
        for (const Option* op : cands)
        {
            const Option& o = *op;
            if (o.pitch_count == 1 && !o.pitch_color.empty()) { continue; }   // a pitch is a card choice: not in the rule
            GameState a2 = active, o2 = own;
            const std::vector<int> sig0 = active_sig(a2);
            if (o.pay_active) { o.pay_active(a2); }
            if (o.pay) { o.pay(o2); }
            if (o.card_number != 0) { (void)exch::CastToStack(o2, 0, o.card_number); }
            (void)exch::NoteExchangeCast(a2, o);   // S1: storm counts the reaction spell in the active state
            if (o.resolve_with_departures) { std::vector<int> dep; o.resolve_with_departures(a2, dep); }
            else if (o.resolve) { o.resolve(a2); }
            if (o.res_choices)
            {
                for (const duelresp::ResChoice& rc : o.res_choices(a2, &o2))
                {
                    if (rc.apply_active) { rc.apply_active(a2, 0); }
                    if (rc.apply_owner) { rc.apply_owner(o2, 0); }
                }
            }
            if (o.card_number != 0) { (void)exch::LeaveCasting(o2, 0, o.card_number, exch::LeaveDest(o.leave, exch::kGraveyard)); }
            if (o.resolve_own) { o.resolve_own(o2); }
            (void)SbaKillDeadCreatures(a2, "W3-HOLD end-step playout (active)");
            (void)SbaKillDeadCreatures(o2, "W3-HOLD end-step playout");
            if (active_sig(a2) != sig0) { refused.push_back(o.label); continue; }
            active = std::move(a2);
            own = std::move(o2);
            ++taken;
            applied = true;
            break;
        }
        if (!applied) { break; }
    }
    return taken;
}

// S11FIX-FCAST item 2 (DuelHold.h): the walk's EndStep point with a one-rank pin. Pin {tag, 0} records the point's width
// in the probe and passes; pin {tag, rank} takes that option once, then every later digit (its sub-choices, the
// re-priority point after it) reads 0: the provider's default, then pass. The caller searches the point (one decision
// per priority it takes).
int ForecastEndStepWidth(const GameState& s)
{
    const duelresp::Responder* r = ResponderOf(s);
    if (r == nullptr || (HeldWindows(s) & WindowBit(Window::EndStep)) == 0) { return 1; }
    GameState t = s;
    LookaheadCfg cfg;
    duelhook::ReactProbe probe;
    Walk w(t, cfg, r, { GameState::kOppReactionPinTag, 0 }, &probe);
    w.EndStep();
    return probe.sizes.empty() ? 1 : probe.sizes.front();
}

void ForecastEndStepTake(GameState& s, int rank)
{
    if (rank <= 0) { return; }
    const duelresp::Responder* r = ResponderOf(s);
    if (r == nullptr) { return; }
    LookaheadCfg cfg;
    Walk w(s, cfg, r, { GameState::kOppReactionPinTag, rank }, nullptr);
    w.EndStep();
}
}  // namespace hold
}  // namespace duel
