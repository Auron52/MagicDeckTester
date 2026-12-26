#pragma once
// THE VIEWER'S STATED REST (docs/design/viewer-partial-line-payment-2026-12-25.md, step 2; viewer only).
//
// The human commits a turn one segment at a time. Whatever is still planned behind the committing segment -- later
// queued segments, and demand-only entries for objects that do not exist yet (a tutor's target, the permanent a queued
// cast makes, a token, a card returned from the graveyard, a known top card) or for an attack -- reaches the engine
// as a STATED REST: one `rest=` token per item in the commit's "**" list, in the human's order:
//
//     rest=<kind>/<ref>/<cost>/<name>
//
//   kind  cast | land | act | cycle | atk | tok (a token an earlier step makes: it enters, nothing is paid)
//   ref   ""          find the object by NAME (cast: hand, graveyard, library CONTENTS, exile; act / atk: battlefield)
//         "<num>"     the object with that card number (a hand card, a permanent, a graveyard card)
//         "@<k>"      the object rest item k (0-based) puts onto the battlefield
//   cost  ""          cast: the card's own cost; act / cycle: nothing
//         "{3}{T}"    the cost as text; {T} = the object taps as part of the cost
//   name  the card's name (everything after the third '/', so a name may hold '/' or ':')
//
// The line payer's known-rest demand (LinePayProbe.h, MTG_LINE_PAYER_ONECAST / MTG_LINE_PAYER_DEMAND) walks it after
// the segment's last cast: when the payer's own payment strands an item, the line backtracker looks for a payment of
// the segment under which the rest stays payable (TurnSolver.cpp LinePayStatedSteps). It is a DEMAND only: nothing in
// it is performed by the engine, the human still commits each segment, and a deviation forces nothing.
// OPTIONAL OVERRIDE (USER 2026-12-25): with nothing stated the payment is exactly the engine's own default, byte for
// byte -- every reader below tests g_human_stated_rest first, and it is null unless the commit carried a `rest=` token.
// NON-CLAIRVOYANT: every item names a KNOWN object; a library lookup reads the library's contents (the lowest card
// number among the copies with that name), never its order.
#include <string>
#include <vector>

struct GameState;

struct HumanStatedRestItem
{
    char kind = 0;          // 'c' cast, 'l' land, 'a' act, 'y' cycle, 'k' attack, 't' token
    int ref_num = 0;        // > 0: the object's card number
    int ref_item = -1;      // >= 0: the object rest item ref_item makes
    std::string cost;       // as text (may be empty)
    std::string name;
};

inline bool IsHumanStatedRestToken(const std::string& tok) { return tok.compare(0, 5, "rest=") == 0; }

// false (item untouched) for a malformed token or an unknown kind.
inline bool ParseHumanStatedRestToken(const std::string& tok, HumanStatedRestItem& out)
{
    if (!IsHumanStatedRestToken(tok)) { return false; }
    const std::string body = tok.substr(5);
    const std::size_t a = body.find('/');
    if (a == std::string::npos) { return false; }
    const std::size_t b = body.find('/', a + 1);
    if (b == std::string::npos) { return false; }
    const std::size_t c = body.find('/', b + 1);
    if (c == std::string::npos) { return false; }
    const std::string kind = body.substr(0, a), ref = body.substr(a + 1, b - a - 1);
    HumanStatedRestItem it;
    if (kind == "cast") { it.kind = 'c'; }
    else if (kind == "land") { it.kind = 'l'; }
    else if (kind == "act") { it.kind = 'a'; }
    else if (kind == "cycle") { it.kind = 'y'; }
    else if (kind == "atk") { it.kind = 'k'; }
    else if (kind == "tok") { it.kind = 't'; }
    else { return false; }
    if (!ref.empty())
    {
        try
        {
            if (ref[0] == '@') { it.ref_item = std::stoi(ref.substr(1)); }
            else { it.ref_num = std::stoi(ref); }
        }
        catch (...) { return false; }
    }
    it.cost = body.substr(b + 1, c - b - 1);
    it.name = body.substr(c + 1);
    if (it.name.empty()) { return false; }
    out = std::move(it);
    return true;
}

// The stated rest of the commit in progress (null: nothing stated -- every autonomous apply, every rollout, every
// viewer commit without a `rest=` token, every reference saved before 2026-12-25).
inline thread_local const std::vector<HumanStatedRestItem>* g_human_stated_rest = nullptr;
// The board of the human's own apply (ApplyPlanDirect of a plan the viewer's "**" pin made, or a nested apply on the
// same board): the stated rest is read only for payments on it, never by a search or rollout apply on a copy.
inline thread_local const GameState* g_human_stated_rest_board = nullptr;

// Parses the `rest=` tokens of a commit's side-channel list and binds them for the scope (nesting restores).
class HumanStatedRestScope
{
public:
    explicit HumanStatedRestScope(const std::vector<std::string>& ord) : m_prev(g_human_stated_rest)
    {
        for (const std::string& t : ord)
        {
            HumanStatedRestItem it;
            if (ParseHumanStatedRestToken(t, it)) { m_items.push_back(std::move(it)); }
        }
        if (!m_items.empty()) { g_human_stated_rest = &m_items; }
    }
    ~HumanStatedRestScope() { g_human_stated_rest = m_prev; }
    HumanStatedRestScope(const HumanStatedRestScope&) = delete;
    HumanStatedRestScope& operator=(const HumanStatedRestScope&) = delete;
private:
    std::vector<HumanStatedRestItem> m_items;
    const std::vector<HumanStatedRestItem>* m_prev;
};

// ApplyPlanDirect: the human's own apply (`human_plan`: Plan::human_sequence) binds its board; a nested apply on the
// SAME board (a breakpoint continuation) keeps it; any other apply (a search or rollout copy) clears it.
class HumanStatedRestBoardScope
{
public:
    HumanStatedRestBoardScope(const GameState& s, bool human_plan) : m_prev(g_human_stated_rest_board)
    {
        if (g_human_stated_rest == nullptr) { return; }   // nothing stated: untouched
        g_human_stated_rest_board = (human_plan || g_human_stated_rest_board == &s) ? &s : nullptr;
    }
    ~HumanStatedRestBoardScope() { g_human_stated_rest_board = m_prev; }
    HumanStatedRestBoardScope(const HumanStatedRestBoardScope&) = delete;
    HumanStatedRestBoardScope& operator=(const HumanStatedRestBoardScope&) = delete;
private:
    const GameState* m_prev;
};

// Is a stated rest live for payments on `s`?
inline bool HumanStatedRestOn(const GameState& s)
{
    return g_human_stated_rest != nullptr && g_human_stated_rest_board == &s;
}

// ---- THE SEARCH-STATED REST (docs/design/search-informed-demand-2026-12-26.md; step 3 of the mana redesign) ----
// The same channel, filled by the SEARCH instead of the human: the known continuation the search expects after the
// segment being paid (cards in hand, the graveyard, creatures on the battlefield at the decision -- never the library).
// "The search informs the mana system" (USER 2026-12-25): the payer only keeps the items payable where it can; nothing
// is searched by the payer and no search branch is added. Defined in TurnSolver.cpp.
namespace searchrest
{
// MTG_SEARCH_DEMAND (heurarm slot, DEFAULT OFF; TEMPORARY, measurement): NC search states its worlds' continuation.
bool On();
// MTG_SEARCH_DEMAND_TRACE (diagnostic): census lines ([sdemand] / [sdemand-apply]) on stderr.
bool TraceOn();
// The viewer's request: a "**" list token `rest=search/...` asks the engine to state the rest (only when the human
// stated no `rest=` item of their own). Old binaries ignore the token (an unknown kind parses to nothing).
inline bool IsSearchRestRequest(const std::string& tok) { return tok.compare(0, 12, "rest=search/") == 0; }
// A search-stated rest is bound (the items g_human_stated_rest points at came from the search, not the human).
bool Bound();
// No hidden information has appeared on `s` since the bind (no draw, look, shuffle, reported hidden event): only then is
// the search-stated rest still the continuation the worlds proposed. After it the real continuation is re-solved on
// the real draw, with its own known line.
bool StillBlind(const GameState& s);
// Binds a search-stated rest for payments on `s` (RAII, nesting restores): `items` (the viewer's request), or, with
// `items` null, the rest NC search left PENDING for this decision (TurnSolver::ReshuffleAvgChoosePlan, the real board
// only); the pending rest is consumed either way. Inert when there is nothing to state.
class BindScope
{
public:
    BindScope(const GameState& s, bool is_pre_combat, std::vector<HumanStatedRestItem>* items = nullptr);
    ~BindScope();
    BindScope(const BindScope&) = delete;
    BindScope& operator=(const BindScope&) = delete;
    std::size_t Size() const;
private:
    void* m;
};
// The demand walks the search-stated rest ran / that stranded on this thread (census; read around one apply).
struct WalkCounts { long long walks = 0, strands = 0; };
WalkCounts Counts();
}   // namespace searchrest
