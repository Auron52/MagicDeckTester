// CONTROL-SCORING STAGE 2: the executor-side schedule log (core/ControlSched.h; the interface spec is
// docs/design/control-inject-harness.md section 11). Read-only: nothing here writes the game state.
#include "ControlSched.h"

#include "GameState.h"
#include "SpellEffects.h"   // g_tap_speculating, g_real_resolution (GameLogger.h), PermAbilityMode

#include <algorithm>
#include <cstdio>
#include <unordered_set>

namespace ctrlsched
{
thread_local const GameState* t_real = nullptr;

namespace
{
struct Tracked
{
    int         number = 0;
    int         ctrl   = 0;
    bool        token  = false;
    std::string name;
};

// What the board, hands and life looked like before a resolve / activate, to say what it hit.
struct Snap
{
    std::vector<std::pair<int, int>> bf;          // (number, controller) of every permanent
    std::vector<int>                 opp_untapped;  // opponent permanents untapped before
    int                              opp_hand = 0;
    int                              opp_life = 0;
    int                              own_hand = 0;
};

struct Pending
{
    std::string card;
    int         number = 0;
    bool        opp_turn = false;
    int         mode   = -1;    // activate: the PermAbilityMode; -1 = resolve
    Snap        snap;
};

struct Ctx
{
    std::unordered_set<std::string> cards;
    std::string                     job;
    int                             gi    = -1;
    long long                       seed  = 0;
    int                             otp   = 0;
    int                             me    = 0;   // our player index (the goldfisher)
    bool                            opp_turn = false;
    std::vector<Tracked>            present;     // listed permanents on the battlefield at the last sync
    std::vector<Pending>            pending;
};

thread_local Ctx                       t_ctx;
thread_local std::vector<std::string>* t_sink = nullptr;

// The full gate: the installed object, the real resolution, no in-place tap speculation.
bool Live(const GameState& s) { return t_real == &s && g_real_resolution && !g_tap_speculating; }

// detail values never contain spaces or commas (a card name inside detail has them replaced by '_').
std::string Field(const std::string& name)
{
    std::string o = name;
    for (char& c : o) { if (c == ' ' || c == ',' || c == '\t') { c = '_'; } }
    return o;
}

void Emit(const GameState& s, bool opp_turn, const std::string& card, int number, const char* event,
          const char* target, const std::string& detail)
{
    char head[256];
    std::snprintf(head, sizeof(head), "[ctrl-sched] job=%s gi=%d seed=%lld otp=%d round=%d side=%s card=",
                  t_ctx.job.c_str(), t_ctx.gi, t_ctx.seed, t_ctx.otp, s.turn_number, opp_turn ? "opp" : "own");
    std::string line = head;
    line += card;
    line += " num=" + std::to_string(number) + " event=" + event + " target=" + target + " detail=" + detail;
    if (t_sink != nullptr) { t_sink->push_back(line); return; }
    std::fprintf(stderr, "%s\n", line.c_str());
}

const char* Side(int ctrl) { return ctrl == t_ctx.me ? "own" : "opp"; }

// Where a card that left the battlefield is now.
const char* Zone(const GameState& s, const Tracked& t)
{
    if (t.token) { return "gone"; }
    for (const Card& c : s.exile) { if (c.m_number == t.number) { return "exile"; } }
    for (const Player& p : s.players)
    {
        for (const Card& c : p.graveyard) { if (c.m_number == t.number) { return "graveyard"; } }
        for (const Card& c : p.hand)      { if (c.m_number == t.number) { return "hand"; } }
    }
    return "other";   // library, or anywhere else
}

Snap Take(const GameState& s)
{
    Snap n;
    n.bf.reserve(s.battlefield.size());
    for (const Permanent& p : s.battlefield)
    {
        n.bf.emplace_back(p.card.m_number, p.controller_index);
        if (p.controller_index != t_ctx.me && !p.tapped) { n.opp_untapped.push_back(p.card.m_number); }
    }
    const int opp = 1 - t_ctx.me;
    n.opp_hand = static_cast<int>(s.players[static_cast<std::size_t>(opp)].hand.size());
    n.opp_life = s.players[static_cast<std::size_t>(opp)].life;
    n.own_hand = static_cast<int>(s.players[static_cast<std::size_t>(t_ctx.me)].hand.size());
    return n;
}

// What changed since `b`: the opponent's / our permanents that left, the opponent's permanents newly tapped, the
// opponent's hand and life change. target = opp if anything of the opponent's changed, else self if any of our
// permanents left, else none. Observation only: whether that is a control effect is the schedule builder's call.
void Diff(const GameState& s, const Snap& b, const char*& target, std::string& detail)
{
    int opp_left = 0, own_left = 0, opp_tapped = 0;
    for (const auto& [num, ctrl] : b.bf)
    {
        bool still = false;
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { still = true; break; } }
        if (still) { continue; }
        if (ctrl == t_ctx.me) { ++own_left; } else { ++opp_left; }
    }
    for (int num : b.opp_untapped)
    {
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_number == num) { if (p.tapped) { ++opp_tapped; } break; } }
    }
    const int opp = 1 - t_ctx.me;
    const int opp_hand = static_cast<int>(s.players[static_cast<std::size_t>(opp)].hand.size()) - b.opp_hand;
    const int opp_life = s.players[static_cast<std::size_t>(opp)].life - b.opp_life;
    target = (opp_left > 0 || opp_tapped > 0 || opp_hand != 0 || opp_life != 0) ? "opp"
           : own_left > 0 ? "self" : "none";
    detail += "opp_left:" + std::to_string(opp_left) + ",own_left:" + std::to_string(own_left)
            + ",opp_tapped:" + std::to_string(opp_tapped) + ",opp_hand:" + std::to_string(opp_hand)
            + ",opp_life:" + std::to_string(opp_life);
}

void SyncImpl(const GameState& s)
{
    std::vector<Tracked> now;
    for (const Permanent& p : s.battlefield)
    {
        if (t_ctx.cards.count(p.card.m_name.str()) == 0) { continue; }
        now.push_back(Tracked{ p.card.m_number, p.controller_index,
                               p.is_token || p.card.m_number >= GameState::kFirstOppSpawnNumber, p.card.m_name.str() });
    }
    // Leaves first (sorted by number), then enters in battlefield order.
    std::vector<Tracked> gone;
    for (const Tracked& t : t_ctx.present)
    {
        const bool still = std::any_of(now.begin(), now.end(), [&](const Tracked& n) { return n.number == t.number; });
        if (!still) { gone.push_back(t); }
    }
    std::sort(gone.begin(), gone.end(), [](const Tracked& a, const Tracked& b) { return a.number < b.number; });
    for (const Tracked& t : gone)
    {
        Emit(s, t_ctx.opp_turn, t.name, t.number, "leave", "none",
             std::string("ctrl:") + Side(t.ctrl) + ",why:left,to:" + Zone(s, t));
    }
    for (const Tracked& n : now)
    {
        const bool was = std::any_of(t_ctx.present.begin(), t_ctx.present.end(),
                                     [&](const Tracked& t) { return t.number == n.number; });
        if (!was) { Emit(s, t_ctx.opp_turn, n.name, n.number, "enter", "none", std::string("ctrl:") + Side(n.ctrl)); }
    }
    t_ctx.present = std::move(now);
}
}  // namespace

void Install(const std::vector<std::string>& cards, const char* job, int gi, long long seed, const GameState& state)
{
    t_ctx = Ctx{};
    t_real = nullptr;
    if (cards.empty()) { return; }
    t_ctx.cards.insert(cards.begin(), cards.end());
    t_ctx.job  = job != nullptr ? job : "-";
    t_ctx.gi   = gi;
    t_ctx.seed = seed;
    t_ctx.otp  = state.on_the_play ? 1 : 0;
    t_ctx.me   = state.active_player_index;
    t_real = &state;
}

void Clear()
{
    t_ctx = Ctx{};
    t_real = nullptr;
}

void Sync(const GameState& s)
{
    if (!Live(s)) { return; }
    SyncImpl(s);
}

OppTurnScope::OppTurnScope(const GameState& s)
{
    if (!On(s)) { return; }
    st = &s;
    prev = t_ctx.opp_turn;
    Sync(s);                 // our turn's last changes are ours
    t_ctx.opp_turn = true;
}

OppTurnScope::~OppTurnScope()
{
    if (st == nullptr) { return; }
    Sync(*st);               // the opponent's turn's changes are its
    t_ctx.opp_turn = prev;
}

int ResolveBegin(const GameState& s, const std::string& card, int number, int controller)
{
    (void)controller;
    if (!Live(s) || t_ctx.cards.count(card) == 0) { return -1; }
    SyncImpl(s);
    Pending p;
    p.card = card;
    p.number = number;
    p.opp_turn = t_ctx.opp_turn;
    p.snap = Take(s);
    t_ctx.pending.push_back(std::move(p));
    return static_cast<int>(t_ctx.pending.size()) - 1;
}

void ResolveEnd(const GameState& s, int token)
{
    if (token < 0 || t_real != &s || token >= static_cast<int>(t_ctx.pending.size())) { return; }
    const Pending p = t_ctx.pending[static_cast<std::size_t>(token)];
    t_ctx.pending.resize(static_cast<std::size_t>(token));
    const char* target = "none";
    std::string detail;
    Diff(s, p.snap, target, detail);
    Emit(s, p.opp_turn, p.card, p.number, "resolve", target, detail);
    SyncImpl(s);
}

int ActivateScope::ActivateBegin(const GameState& s, int controller, int source_id, int mode)
{
    if (mode == static_cast<int>(PermAbilityMode::FadeExileCreature)) { return -1; }   // OnFadeExile logs it
    if (!Live(s)) { return -1; }
    const Permanent* src = nullptr;
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_number == source_id && p.controller_index == controller) { src = &p; break; } }
    if (src == nullptr || t_ctx.cards.count(src->card.m_name.str()) == 0) { return -1; }
    SyncImpl(s);
    Pending p;
    p.card = src->card.m_name.str();
    p.number = source_id;
    p.opp_turn = t_ctx.opp_turn;
    p.mode = mode;
    p.snap = Take(s);
    t_ctx.pending.push_back(std::move(p));
    return static_cast<int>(t_ctx.pending.size()) - 1;
}

void ActivateScope::ActivateEnd(const GameState& s, int token)
{
    if (token < 0 || t_real != &s || token >= static_cast<int>(t_ctx.pending.size())) { return; }
    const Pending p = t_ctx.pending[static_cast<std::size_t>(token)];
    t_ctx.pending.resize(static_cast<std::size_t>(token));
    const char* target = "none";
    std::string detail = "ability:mode" + std::to_string(p.mode) + ",";
    Diff(s, p.snap, target, detail);
    Emit(s, p.opp_turn, p.card, p.number, "activate", target, detail);
    SyncImpl(s);
}

void OnFadeExile(const GameState& s, int controller, int source_number, int target_number, bool linked)
{
    if (!Live(s)) { return; }
    const Permanent* src = nullptr;
    const Permanent* hit = nullptr;
    for (const Permanent& p : s.battlefield)
    {
        if (p.card.m_number == source_number && p.controller_index == controller) { src = &p; }
        if (p.card.m_number == target_number) { hit = &p; }
    }
    if (src == nullptr || hit == nullptr || t_ctx.cards.count(src->card.m_name.str()) == 0) { return; }
    SyncImpl(s);
    const bool self = hit->controller_index == t_ctx.me;
    const bool token = hit->is_token || hit->card.m_number >= GameState::kFirstOppSpawnNumber;
    const std::string detail = std::string("ability:fade_exile,hit:") + std::to_string(target_number)
                             + ",hit_card:" + Field(hit->card.m_name.str())
                             + ",hit_ctrl:" + Side(hit->controller_index)
                             + ",hit_self:" + (target_number == source_number ? "1" : "0")
                             + ",linked:" + (linked ? "1" : "0") + ",token:" + (token ? "1" : "0")
                             + ",fade_left:" + std::to_string(src->fade_counters);
    Emit(s, t_ctx.opp_turn, src->card.m_name.str(), source_number, "activate", self ? "self" : "opp", detail);
}

void FinishGame(const GameState& s)
{
    if (t_real != &s) { return; }
    SyncImpl(s);
    for (const Tracked& t : t_ctx.present)
    {
        Emit(s, t_ctx.opp_turn, t.name, t.number, "leave", "none", std::string("ctrl:") + Side(t.ctrl) + ",why:game_end");
    }
    t_ctx.present.clear();
}

void SetSinkForTest(std::vector<std::string>* sink) { t_sink = sink; }
}  // namespace ctrlsched
