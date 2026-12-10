// PROTOTYPE D OF THE MANA-SOLVER SPIKE: THE ENGINE-REPLAY LINE SEARCH ("no second model").
// docs/design/unified-mana-payment-solver.md §5.5 (design), §9.2 row D (scope), §9.3 (what the report holds).
//
// THE QUESTION. "Can this plan's line be paid, and how?" -- answered by the ENGINE ITSELF: the plan is applied with
// TurnSolver::ApplyPlan on a copy of the board, and only the outermost PAYMENTS are taken over, through the mana
// oracle's hook (manaoracle::ReplayLine: Realize's single apply and its frontier table, ManaOracle.cpp). Effects,
// costs, reducers, untaps, land Auras, filters, continuations: all of it is the engine's own apply, so there is no
// second description of any card to disagree with.
//
// THE SEARCH, cheapest first, stopping at the FIRST payment script that realises every action:
//   1. the ENGINE'S OWN PAYMENT of the anchor order (one apply; no extra search). The common case.
//   2. MINIMAL-PAYMENT BACKTRACK on the anchor order (extra search, `minpay-backtrack` and its frontier kinds):
//      depth-first, chronological from the engine's first failed payment back to the first payment. At payment j the
//      engine's first j decisions are kept, and each of the oracle's minimal payments of j's bill (MinimalPayments;
//      a tap-ahead's / a tap choice's / a joint prepay's table at those frontiers) is tried with the ENGINE paying
//      everything after it; a child that still fails recurses the same way below its own failure. A frontier whose
//      whole subtree failed is recorded dead, and a later frontier it covers (same key, every resource >=: the
//      oracle's own Pareto premise) is skipped.
//   3. (OrderPolicy::NearestPayable only) OTHER CAST ORDERS (extra search, `order-search`): every other order of the
//      plan's hand casts, each first with the engine's payment, then with the backtrack.
// A frontier with no payment is a dead branch (a first-solution search never needs the oracle's "fail" option).
//
// COMPLETENESS AT LARGE BUDGET. No cap: every apply is PRICED (MTG_REPLAY_APPLY_UNITS units, charged to the query's
// budget when it has one), and a query whose budget runs out answers Capped. With no budget (nullptr) the search runs
// to the end and never answers Capped. Unpayable means: no script over the option tables pays in any order tried.
//
// RELAXATION PREFILTER (Relaxed, and step 0 of Solve): a necessary condition, so it can only refuse a line no
// payment pays. It applies only to a line whose every step is PLAIN -- a hand cast of a card that adds no mana, no
// cost reduction, no untap and no land (CardIsPlainForPrefilter) -- because only then is the board's supply all the
// supply there is and every step's bill its own enumerated cost. Then: the flat total, and Hall's condition over the
// board's colour sets (ColorFeasibility, the enumerator's own Hall test). Any doubt (a scaled land, a filter board, an
// unknown card): no refusal. MTG_REPLAY_PREFILTER=0 turns it off; MTG_REPLAY_PREFILTER_VERIFY=1 runs the full search
// behind every refusal and counts a refusal the search pays (a prefilter defect).
//
// NOTHING HERE CHANGES PLAY. Every apply is on a copy, inside TurnSolver::ObserverIsolationScope (the engine's
// caches, decision epoch and work counters come back as they were), RevealLogPause and ComboOffApplyPause.
//
// Diagnostics (default off): MTG_REPLAY_STATS=1 prints a per-process summary at exit (queries by outcome, applies per
// query, per-kind uses); MTG_REPLAY_TRACE=1 prints one line per query; MTG_REPLAY_VERIFY=1 re-applies every
// certificate float-only (the H4 check, in miniature) and counts a failure.
#include "LineQuery.h"

#include "../ManaOracle.h"
#include "../ManaPayment.h"   // BuildColorFeasibility (the prefilter's Hall test)
#include "../../core/SpellEffects.h"   // IsScaledManaDork, IsScaledManaLand, IsDevotionManaLand, IsBaselineManaSource
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameLogger.h"   // RevealLogPause, ComboOffApplyPause
#include "../../core/HeuristicDefaults.h"   // ResolveHeuristicDefaultsPath

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace manasolve
{
namespace
{
using manaoracle::PayOption;
using manaoracle::ReplayFrontier;
using manaoracle::ReplayLine;

long long ApplyUnits()
{
    static const long long v = std::max(1, EnvInt("MTG_REPLAY_APPLY_UNITS", 40));
    return v;
}
bool PrefilterOn()      { static const bool v = EnvOn("MTG_REPLAY_PREFILTER", true); return v; }
bool PrefilterVerify()  { static const bool v = EnvOn("MTG_REPLAY_PREFILTER_VERIFY"); return v; }
bool OrdersOn()         { static const bool v = EnvOn("MTG_REPLAY_ORDERS", true); return v; }
bool DeadMemoOn()       { static const bool v = EnvOn("MTG_REPLAY_DEAD_MEMO", true); return v; }
bool FrontBoundOn()     { static const bool v = EnvOn("MTG_REPLAY_FRONT_BOUND", true); return v; }
bool OrderFoldOn()      { static const bool v = EnvOn("MTG_REPLAY_ORDER_FOLD", true); return v; }
bool StatsOn()          { static const bool v = EnvOn("MTG_REPLAY_STATS"); return v; }
bool TraceOn()          { static const bool v = EnvOn("MTG_REPLAY_TRACE"); return v; }
// MTG_REPLAY_TRACE_TURN=<t>: trace only queries on turn t (0 = every turn); MTG_REPLAY_TRACE_SITE=<site> likewise.
thread_local bool t_trace = false;
bool TraceQuery(const LineQuery& q)
{
    if (!TraceOn() || q.board == nullptr) { return false; }
    static const int s_turn = EnvInt("MTG_REPLAY_TRACE_TURN", 0);
    static const std::string s_site = [] { const char* e = std::getenv("MTG_REPLAY_TRACE_SITE"); return std::string(e ? e : ""); }();
    if (s_turn > 0 && q.board->turn_number != s_turn) { return false; }
    if (!s_site.empty() && q.site.find(s_site) == std::string::npos) { return false; }
    return true;
}
std::string OptText(const manaoracle::PayOption& o)
{
    if (o.engine) { return "E"; }
    std::string t = "[";
    for (std::size_t i = 0; i < o.taps.size(); ++i)
    { t += (i ? " " : "") + o.taps[i].name + "#" + std::to_string(o.taps[i].num) + ":" + std::to_string(o.taps[i].color); }
    t += "]";
    if (o.stash.Total() > 0) { t += "keep" + std::to_string(o.stash.Total()); }
    return t;
}
bool VerifyOn()         { static const bool v = EnvOn("MTG_REPLAY_VERIFY"); return v; }

long long NowNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ---- the per-process summary (MTG_REPLAY_STATS) ------------------------------------------------------------------
// Outcome buckets: how the query was answered, which is what the scaling question is about.
enum Bucket : int
{
    B_EMPTY = 0,      // the empty line
    B_PREFILTER,      // refused by the relaxation, no apply
    B_ENGINE,         // the engine's own payment of the anchor order paid (1 apply, no extra search)
    B_BACKTRACK,      // found by the minimal-payment backtrack on the anchor order
    B_ORDER_ENGINE,   // found by another order's engine payment
    B_ORDER_BACK,     // found by another order's backtrack
    B_UNPAYABLE,      // the whole search ran out without a payment
    B_CAPPED,         // the budget ran out
    B_UNMODELED,
    B_SINGLE,         // a one-payment query with no plan (tfcs): the payment table
    B_N
};
const char* const kBucketName[B_N] = { "empty", "prefilter", "engine", "backtrack", "order-engine", "order-back",
                                       "unpayable", "capped", "unmodeled", "single" };

struct Hist
{
    // applies per query: log2 buckets 0..30
    std::array<std::atomic<long long>, 32> b{};
    std::atomic<long long> n{0}, sum{0}, max{0}, ns{0};
    void Add(long long applies, long long ns_)
    {
        int k = 0;
        while ((1LL << (k + 1)) <= applies && k < 31) { ++k; }
        b[static_cast<std::size_t>(applies <= 0 ? 0 : k + 1 > 31 ? 31 : k + 1)].fetch_add(1, std::memory_order_relaxed);
        n.fetch_add(1, std::memory_order_relaxed);
        sum.fetch_add(applies, std::memory_order_relaxed);
        ns.fetch_add(ns_, std::memory_order_relaxed);
        long long m = max.load(std::memory_order_relaxed);
        while (applies > m && !max.compare_exchange_weak(m, applies, std::memory_order_relaxed)) {}
    }
};
struct Summary
{
    Hist by_bucket[B_N];
    std::mutex mu;
    std::map<std::string, std::array<long long, 4>> uses;   // kind -> fires, leaves, ns, queries
    std::atomic<long long> verify_fail{0}, verify_ok{0}, pre_refused{0}, pre_wrong{0}, pre_skipped{0};
    std::atomic<long long> post_refused{0}, post_wrong{0}, orders_tried{0}, bound_cuts{0}, dominated{0};
    std::map<std::string, long long> unmodeled;
    std::map<std::string, long long> unbounded;   // why the relaxation did not apply (the first unbounded step)
    ~Summary()
    {
        if (!StatsOn()) { return; }
        long long total = 0;
        for (const Hist& h : by_bucket) { total += h.n.load(); }
        if (total == 0) { return; }
        std::fprintf(stderr, "=== REPLAY SOLVER (prototype D): %lld queries ===\n", total);
        for (int b = 0; b < B_N; ++b)
        {
            const Hist& h = by_bucket[b];
            const long long n = h.n.load();
            if (n == 0) { continue; }
            std::string hist;
            for (std::size_t k = 0; k < h.b.size(); ++k)
            {
                const long long c = h.b[k].load();
                if (c == 0) { continue; }
                hist += " " + (k == 0 ? std::string("0") : "<" + std::to_string(1LL << k)) + ":" + std::to_string(c);
            }
            std::fprintf(stderr, "[replay] %-12s n=%lld (%.2f%%) applies mean=%.1f max=%lld us_mean=%.1f us_total=%lld |%s\n",
                         kBucketName[b], n, 100.0 * static_cast<double>(n) / static_cast<double>(total),
                         static_cast<double>(h.sum.load()) / static_cast<double>(n), h.max.load(),
                         static_cast<double>(h.ns.load()) / 1000.0 / static_cast<double>(n), h.ns.load() / 1000, hist.c_str());
        }
        for (const auto& kv : uses)
        {
            std::fprintf(stderr, "[replay] use %-22s queries=%lld fires=%lld leaves=%lld ms=%lld\n", kv.first.c_str(),
                         kv.second[3], kv.second[0], kv.second[1], kv.second[2] / 1000000);
        }
        std::fprintf(stderr, "[replay] prefilter pre: refused=%lld wrong=%lld (verify) not-plain=%lld; post: refused=%lld "
                             "wrong=%lld; orders tried=%lld; certificate verify ok=%lld FAIL=%lld\n",
                     pre_refused.load(), pre_wrong.load(), pre_skipped.load(), post_refused.load(), post_wrong.load(),
                     orders_tried.load(), verify_ok.load(), verify_fail.load());
        std::fprintf(stderr, "[replay] frontier bound cuts=%lld dead-memo dominated=%lld\n", bound_cuts.load(), dominated.load());
        for (const auto& kv : unmodeled) { std::fprintf(stderr, "[replay] unmodeled %lld x %s\n", kv.second, kv.first.c_str()); }
        std::vector<std::pair<long long, std::string>> ub;
        for (const auto& kv : unbounded) { ub.emplace_back(kv.second, kv.first); }
        std::sort(ub.rbegin(), ub.rend());
        for (std::size_t i = 0; i < ub.size() && i < 15; ++i)
        { std::fprintf(stderr, "[replay] unbounded %lld x %s\n", ub[i].first, ub[i].second.c_str()); }
    }
};
Summary g_summary;

// ---- the relaxation prefilter -----------------------------------------------------------------------------------
// A step is PLAIN when the engine's apply of it can neither add supply nor change a later bill. CONSERVATIVE BY
// CONSTRUCTION, read off the card's raw cards.json parameter KEYS (loaded once): a creature / instant / sorcery that is
// not an artifact, enchantment or planeswalker, not a mana_dork / ritual / mana_rock template, with no parameter key
// naming anything mana-adjacent (kBadKey). Anything else -- a land Aura, a Signet, a reducer, an untapper, a tutor to
// the battlefield, a haste granter, a card the file does not hold -- is not plain, and a line holding one is never
// refused. The land drop is allowed (credited as 2 units of any colour for a Karoo, else 1) when the land is not a
// scaled / devotion / domain land.
const std::map<std::string, bool>& PlainTable()
{
    static const std::map<std::string, bool> t = []
    {
        std::map<std::string, bool> out;
        static const char* const kBadKey[] = {
            "mana", "untap", "treasure", "ritual", "produc", "float", "reduc", "cost_less", "less_per", "discount",
            "affinity", "convoke", "improvise", "delve", "battlefield", "haste", "blink", "flicker", "devotion",
            "domain", "sac", "storage", "energy", "tap_", "copy", "free", "cascade", "storm", "land", "token",
            "clue", "food", "blood", "gold", "powerstone", "alt_cost", "evoke", "emerge", "x_", "kicker", "spell_cost",
            "tutor", "finale", "tooth_and_nail", "wish", "reanimat", "return_to", "cheat", "put_onto", "attach", "equip",
        };
        try
        {
            std::ifstream in(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
            nlohmann::json j;
            in >> j;
            for (const auto& c : j.at("cards"))
            {
                const std::string name = c.value("name", "");
                bool plain = true;
                bool cre = false, sp = false;
                // Any non-land type: an artifact / enchantment that makes mana, reduces a cost or untaps says so in its keys.
                for (const auto& t : c.value("types", nlohmann::json::array()))
                {
                    const std::string ty = t.get<std::string>();
                    if (ty == "Land") { plain = false; }
                    else { cre = cre || ty == "Creature"; sp = true; }
                }
                if (!(cre || sp)) { plain = false; }
                const std::string tmpl = c.value("template", "");
                if (tmpl == "mana_dork" || tmpl == "ritual" || tmpl == "mana_rock") { plain = false; }
                if (c.contains("parameters") && c.at("parameters").is_object())
                {
                    for (const auto& kv : c.at("parameters").items())
                    {
                        std::string k = kv.key();
                        for (char& ch : k) { ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
                        // "nonland" and "combat_damage_token" are not supply: strip before the land / token tests.
                        for (const char* ok : { "nonland", "combat_damage_token" })
                        {
                            for (std::size_t at = k.find(ok); at != std::string::npos; at = k.find(ok)) { k.erase(at, std::strlen(ok)); }
                        }
                        for (const char* b : kBadKey) { if (k.find(b) != std::string::npos) { plain = false; break; } }
                        if (!plain) { break; }
                    }
                }
                out[name] = plain;
            }
        }
        catch (...) { out.clear(); }   // no table: nothing is plain, the prefilter never refuses
        return out;
    }();
    return t;
}
bool CardIsPlainForPrefilter(const CardDefinition* d)
{
    if (d == nullptr) { return false; }
    const auto& t = PlainTable();
    const auto it = t.find(d->card.m_name.str());
    return it != t.end() && it->second;
}
// A board permanent whose yield a creature entering (or anything else a plain step does) could change: a scaled source
// (Priest, Nykthos, Three Tree City, devotion, domain, Reflecting Pool). If one is present the prefilter stands down.
bool BoardHasScaledSource(const GameState& s, int pl)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != pl) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }   // a token: no definition, no mana ability of its own
        // ...and an UNTAPPER on the board (Arbor Elf, Voyaging Satyr): it re-taps a land's whole bundle, so a land Aura
        // the line casts is worth more than its own extra (Jumbo seed 30900035 T6: Utopia Sprawl + Jumbo Cactuar).
        if (IsScaledManaDork(*d) || IsScaledManaLand(*d) || IsDevotionManaLand(*d) || d->params.domain_mana
            || d->params.mana_per_creature_feeder_generic > 0 || d->params.reflecting || d->params.untap_target_land
            || d->params.etb_untap_lands > 0)
        { return true; }
    }
    return false;
}

// THE SUPPLY CREDIT of one step: an UPPER bound on the mana units its apply can add to the phase (counted as `wild`,
// any colour), or -1 when the step is not one this table bounds (then no relaxation applies to the line). Plain: 0.
// The land drop: 2 for a Karoo or a fetch, else its produces_amount (1). A land Aura: its extra mana (land_aura_extra_mana; Utopia Sprawl's 1,
// Overgrowth's 2). A rock / dork: produces_amount (a dork that untaps a land, +1 more). A ritual: its gross float.
// A Treasure maker: its Treasures. An "untap N lands" creature (Peregrine Drake, Cloud of Faeries): N times the
// largest yield a land on this board can reach (1 + every land Aura's extra on the board or in the line).
int StepCredit(const Step& st, int max_land_yield)
{
    const CardDefinition* d = st.def;
    if (d == nullptr) { return -1; }
    const CardParams& p = d->params;
    if (st.kind == StepKind::Land)
    {
        // A fetch (or a land off the top): the land it puts is not known here; any single land is bounded by 2.
        if (!st.pins.fetch_target.empty() || st.pins.land_from_top) { return 2; }
        if (IsScaledManaLand(*d) || IsDevotionManaLand(*d) || p.domain_mana || p.reflecting || p.mana_per_creature_feeder_generic > 0)
        { return -1; }
        return (st.pins.karoo || p.etb_bounce_land) ? 2 : std::max(1, p.produces_amount);
    }
    if (st.kind != StepKind::Cast || st.action.kind != Action::Kind::CastFromHand) { return -1; }
    if (st.action.sacrifice_land || st.action.discard_lands > 0 || st.pins.alt != AltCost::None
        || st.pins.convoke_green + st.pins.convoke_other > 0 || st.pins.x != 0)
    { return -1; }
    if (st.action.ritual_float > 0) { return st.action.ritual_float; }
    if (st.action.rock_mana.Total() > 0) { return st.action.rock_mana.Total(); }
    if (CardIsPlainForPrefilter(d)) { return 0; }
    // Known enabler kinds only; a card carrying anything else mana-adjacent is not bounded here.
    if (!p.reduces_spell_color.empty() || !p.reduces_spell_subtype.empty() || CostFallsAsCreaturesEnter(p)) { return -1; }
    if (IsScaledManaDork(*d)) { return -1; }
    int credit = 0;
    bool known = false;
    if (p.is_land_aura) { credit += std::max(0, p.land_aura_extra_mana); known = true; }
    if (p.mana_rock || d->tmpl == CardTemplate::ManaDork) { credit += std::max(1, p.produces_amount); known = true; }
    if (p.untap_target_land) { credit += max_land_yield; known = true; }
    if (p.etb_untap_lands > 0) { credit += p.etb_untap_lands * max_land_yield; known = true; }
    if (p.creates_treasures > 0 || p.etb_creates_treasures > 0) { credit += p.creates_treasures + p.etb_creates_treasures; known = true; }
    if (IsManaRitual(*d) && st.action.ritual_float <= 0) { return -1; }   // a ritual the enumerator did not size
    return known ? credit : -1;
}

// Is the line BOUNDED -- every step's credit known -- and what is its total credit? False = no relaxation applies.
bool LineCredit(const LineQuery& q, int& credit, std::string* why = nullptr)
{
    credit = 0;
    if (q.board == nullptr || q.steps.empty()) { return false; }
    if (q.has_continuation) { if (why) { *why = "(a breakpoint continuation)"; } return false; }
    if (BoardHasScaledSource(*q.board, q.controller)) { if (why) { *why = "(a scaled source on the board)"; } return false; }
    // The largest yield one land can reach: 1 + every land Aura's extra on the board and in the line.
    int aura_extra = 0;
    for (const Permanent& pm : q.board->battlefield)
    {
        if (pm.controller_index != q.controller) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(pm.card);
        if (d != nullptr && d->params.is_land_aura) { aura_extra += std::max(0, d->params.land_aura_extra_mana); }
    }
    for (const Step& st : q.steps)
    {
        if (st.def != nullptr && st.def->params.is_land_aura) { aura_extra += std::max(0, st.def->params.land_aura_extra_mana); }
    }
    const int max_land_yield = 2 + aura_extra;   // (2: a Karoo / a two-unit land)
    for (const Step& st : q.steps)
    {
        const int c = StepCredit(st, max_land_yield);
        if (c < 0)
        {
            if (why) { *why = std::string(st.kind == StepKind::Land ? "land " : "") + (st.def != nullptr ? st.def->card.m_name.str() : "?"); }
            return false;
        }
        credit += c;
    }
    return true;
}

// Flat + Hall over a demand (`bills`, each a bill the line must still pay) against `s`'s board and float plus `credit`
// wild units. true = refuses (no payment can pay it all).
bool SupplyRefuses(const GameState& s, const std::vector<ManaCost>& bills, int credit)
{
    int mv = 0;
    int pips[5] = { 0, 0, 0, 0, 0 };
    for (const ManaCost& c : bills)
    {
        if (c.hybrid_count > 0) { return false; }   // (hybrid pips: not modelled here -- no refusal)
        pips[0] += c.white; pips[1] += c.blue; pips[2] += c.black; pips[3] += c.red; pips[4] += c.green;
        mv += c.ManaValue();
    }
    if (mv == 0) { return false; }
    // Board-only (no in-hand land-Aura credit: the line's own Auras are credited by LineCredit, and one it does not cast adds nothing).
    const ColorFeasibility cf = BuildColorFeasibility(s, /*noncreature=*/false, nullptr, /*pending_auras=*/false);
    ManaPool cr = s.floating_mana;
    cr.wild += credit;
    if (mv > cf.total + cr.Total()) { return true; }
    if (cf.usable && !cf.PayablePips(pips, cr)) { return true; }
    return false;
}

// The PRE-APPLY form (Relaxed, and step 0 of Solve): the steps' enumerated costs. 1 = refuses, 0 = passes, -1 = n/a.
int PrefilterPre(const LineQuery& q, std::string* why = nullptr)
{
    if (!PrefilterOn()) { return -1; }
    int credit = 0;
    if (!LineCredit(q, credit, why)) { return -1; }
    std::vector<ManaCost> bills;
    for (const Step& st : q.steps) { if (st.kind == StepKind::Cast) { bills.push_back(st.pins.cost); } }
    return SupplyRefuses(*q.board, bills, credit) ? 1 : 0;
}
// The board as the trace prints it: our permanents (tapped marked), the hand, the float.
std::string BoardSummary(const LineQuery& q)
{
    std::string t = "T" + std::to_string(q.board->turn_number) + " site=" + q.site + " board:";
    for (const Permanent& p : q.board->battlefield)
    {
        if (p.controller_index != q.controller) { continue; }
        t += " " + p.card.m_name.str() + "#" + std::to_string(p.card.m_number) + (p.tapped ? "(T)" : "")
           + (p.aura_attached_to != 0 ? "@" + std::to_string(p.aura_attached_to) : "");
    }
    t += " hand:";
    for (const Card& c : q.board->players[static_cast<std::size_t>(q.controller)].hand) { t += " " + c.m_name.str(); }
    t += " float=" + std::to_string(q.board->floating_mana.Total()) + " steps:";
    for (const Step& x : q.steps)
    { t += " " + (x.def ? x.def->card.m_name.str() : x.action.card_name.str()) + (x.pins.aura_host ? "@" + std::to_string(x.pins.aura_host) : "") + "{" + x.pins.cost.ToString() + "}"; }
    return t;
}

// ---- the search --------------------------------------------------------------------------------------------------
struct UseAcc { long long fires = 0, leaves = 0, ns = 0; };

class Search
{
public:
    explicit Search(const LineQuery& q) : m_q(q)
    {
        int c = 0;
        m_credit = (PrefilterOn() && FrontBoundOn() && LineCredit(q, c)) ? c : -1;
        for (const Step& st : q.steps)
        {
            if (st.kind == StepKind::Cast) { m_casts.emplace_back(st.action.card_name.str(), st.pins.cost); }
        }
    }
    bool FrontierRefuses(const ReplayFrontier& front) const
    {
        const GameState& b = ReplayLine::Board(front);
        std::map<std::string, int> in_hand;
        for (const Card& c : b.players[static_cast<std::size_t>(m_q.controller)].hand) { ++in_hand[c.m_name.str()]; }
        std::vector<ManaCost> owed{ ReplayLine::Bill(front) };
        for (const auto& nc : m_casts)
        {
            auto it = in_hand.find(nc.first);
            if (it == in_hand.end() || it->second <= 0) { continue; }
            --it->second;
            owed.push_back(nc.second);
        }
        return SupplyRefuses(b, owed, m_credit);
    }
    long long BoundCuts() const { return m_bound_cuts; }
    long long Dominated() const { return m_dominated; }

    // The engine's own payment of `plan` (one apply). True = clean; `r` is the result for the backtrack.
    bool EngineFirst(ReplayLine& L, ReplayLine::Result& r)
    {
        // The engine's own apply, unhooked: the search's own verdict. Clean = Payable with the EMPTY certificate
        // ("the engine's own payments", Certificate.h). MTG_REPLAY_UNHOOKED_FIRST=0: the hooked all-engine apply only.
        static const bool s_unhooked = EnvOn("MTG_REPLAY_UNHOOKED_FIRST", true);
        if (s_unhooked)
        {
            const ReplayLine::Result u = L.ApplyUnhooked();
            ++m_applies;
            Charge();
            if (u.clean) { m_cert.clear(); return true; }
        }
        r = L.Apply({}, /*engine_tail=*/true);
        ++m_applies;
        Charge();
        if (t_trace)
        {
            std::string d;
            for (const std::string& x : r.drops) { d += " " + x; }
            std::fprintf(stderr, "[replay]   engine-first clean=%d pays=%zu first_fail=%d drops:%s\n", r.clean ? 1 : 0, r.payments,
                         r.first_fail, d.c_str());
        }
        if (r.clean) { m_cert = EngineSteps(r.payments); return true; }
        return false;
    }

    // The minimal-payment backtrack below the engine's failed line `r` (prefix empty). 1 = found, 0 = exhausted,
    // -1 = capped.
    int Backtrack(ReplayLine& L, const ReplayLine::Result& r) { return Dfs(L, {}, r, 0); }

    bool Capped() const { return m_capped; }
    std::vector<PayOption>& Cert() { return m_cert; }
    long long Applies() const { return m_applies; }
    std::map<std::string, UseAcc>& Uses() { return m_uses; }
    std::vector<std::string>& Notes() { return m_notes; }

    void Charge()
    {
        m_units += ApplyUnits();
        if (m_q.budget != nullptr)
        {
            m_q.budget->Consume(ApplyUnits());
            if (m_q.budget->ExhaustedQuiet()) { m_capped = true; }
        }
    }
    long long Units() const { return m_units; }

    static std::vector<PayOption> EngineSteps(std::size_t n)
    {
        std::vector<PayOption> s(n);
        for (PayOption& o : s) { o.engine = true; }
        return s;
    }

private:
    int Dfs(ReplayLine& L, const std::vector<PayOption>& P, const ReplayLine::Result& r, int depth)
    {
        // The failed engine payment, else (a drop not at a payment) the last payment made.
        int f = r.first_fail >= 0 ? r.first_fail : static_cast<int>(r.payments) - 1;
        const int base = static_cast<int>(P.size());
        for (int j = f; j >= base; --j)
        {
            if (m_capped) { return -1; }
            std::vector<PayOption> pre = P;
            for (int k = base; k < j; ++k) { PayOption e; e.engine = true; pre.push_back(e); }
            const ReplayLine::Result fr = L.Apply(pre, /*engine_tail=*/false);
            ++m_applies;
            Charge();
            if (fr.tap_error) { m_notes.push_back("frontier apply: scripted tap refused: " + fr.why); continue; }
            if (!fr.frontier || fr.dead || fr.front == nullptr) { continue; }
            const ReplayFrontier& front = *fr.front;
            if (DeadMemoOn() && L.Dominated(front)) { ++m_dominated; continue; }
            // THE FRONTIER BOUND (the relaxation, again, at payment j; bounded lines only): what must still be paid -- this
            // payment's bill, plus every cast of the line whose card is still in the frontier's hand -- against the
            // frontier board's supply plus the whole line's credit (an over-count for what already resolved: sound).
            if (m_credit >= 0 && std::string(ReplayLine::FrontKind(front)) == "pay" && FrontierRefuses(front))
            { ++m_bound_cuts; continue; }
            std::vector<std::string> unm;
            std::vector<PayOption> opts = L.Options(front, &unm);
            for (std::string& u : unm) { m_notes.push_back(std::move(u)); }
            const std::string kind = std::string(ReplayLine::FrontKind(front)) == "pay"
                ? "minpay-backtrack" : std::string(ReplayLine::FrontKind(front)) + "-backtrack";
            UseAcc& use = m_uses[kind];
            ++use.fires;
            if (t_trace)
            {
                std::string os;
                for (const PayOption& o : opts) { os += " " + OptText(o); }
                std::fprintf(stderr, "[replay]   d%d j%d frontier %s: %zu options:%s\n", depth, j, ReplayLine::FrontText(front).c_str(),
                             opts.size(), os.c_str());
            }
            bool capped_below = false;
            for (const PayOption& o : opts)
            {
                if (m_capped) { return -1; }
                std::vector<PayOption> child = pre;
                child.push_back(o);
                const long long t0 = NowNs();
                const ReplayLine::Result cr = L.Apply(child, /*engine_tail=*/true);
                if (t_trace)
                {
                    std::string d;
                    for (const std::string& x : cr.drops) { d += " " + x; }
                    std::fprintf(stderr, "[replay]     opt %s -> clean=%d pays=%zu first_fail=%d drops:%s\n", OptText(o).c_str(),
                                 cr.clean ? 1 : 0, cr.payments, cr.first_fail, d.c_str());
                }
                ++m_applies;
                ++use.leaves;
                Charge();
                use.ns += NowNs() - t0;
                if (cr.tap_error) { m_notes.push_back("scripted tap refused: " + cr.why); continue; }
                if (cr.clean)
                {
                    m_cert = child;
                    while (m_cert.size() < cr.payments) { PayOption e; e.engine = true; m_cert.push_back(e); }
                    return 1;
                }
                const int sub = Dfs(L, child, cr, depth + 1);
                if (sub == 1) { return 1; }
                if (sub < 0) { capped_below = true; }
            }
            if (!capped_below && DeadMemoOn()) { L.MarkDead(front); }
            if (capped_below) { return -1; }
        }
        return 0;
    }

    const LineQuery&                  m_q;
    std::vector<PayOption>            m_cert;
    long long                         m_applies = 0, m_units = 0, m_dominated = 0, m_bound_cuts = 0;
    int                               m_credit = -1;   // the line's supply credit (LineCredit), -1 = no frontier bound
    std::vector<std::pair<std::string, ManaCost>> m_casts;   // the line's casts: card name, enumerated cost
    bool                              m_capped = false;
    std::map<std::string, UseAcc>     m_uses;
    std::vector<std::string>          m_notes;
};

// The anchor step index of every step of `qv` (a query built from an order variant whose action i came from the
// anchor plan's action src[i]).
std::vector<int> OrderOf(const LineQuery& anchor, const LineQuery& qv, const std::vector<std::size_t>& src)
{
    std::vector<int> out;
    for (const Step& s : qv.steps)
    {
        const int want = s.action_index < 0 ? -1 : static_cast<int>(src[static_cast<std::size_t>(s.action_index)]);
        int at = -1;
        for (std::size_t i = 0; i < anchor.steps.size(); ++i)
        {
            if (anchor.steps[i].action_index == want) { at = static_cast<int>(i); break; }
        }
        out.push_back(at);
    }
    return out;
}

class ReplaySolver final : public IPaySolver
{
public:
    const char* Name() const override { return "replay"; }

    bool Relaxed(const LineQuery& q) override { return PrefilterPre(q) != 1; }

    Verdict Solve(const LineQuery& q) override
    {
        const long long t0 = NowNs();
        t_trace = TraceQuery(q);
        if (t_trace) { std::fprintf(stderr, "[replay] begin %s\n", BoardSummary(q).c_str()); }
        Verdict v;
        long long applies = 0;
        std::map<std::string, UseAcc> uses;
        auto finish = [&](Bucket b)
        {
            v.stats.leaves = applies;
            for (const auto& kv : uses)
            {
                ChoiceUse u;
                u.kind = kv.first; u.fires = static_cast<int>(kv.second.fires); u.leaves = kv.second.leaves; u.ns = kv.second.ns;
                v.stats.uses.push_back(u);
                v.stats.choice_points += static_cast<int>(kv.second.fires);
            }
            const long long ns = NowNs() - t0;
            if (StatsOn())
            {
                g_summary.by_bucket[b].Add(applies, ns);
                std::lock_guard<std::mutex> lk(g_summary.mu);
                for (const auto& kv : uses)
                {
                    auto& a = g_summary.uses[kv.first];
                    a[0] += kv.second.fires; a[1] += kv.second.leaves; a[2] += kv.second.ns; a[3] += 1;
                }
                if (b == B_UNMODELED) { ++g_summary.unmodeled[v.unmodeled_reason]; }
            }
            if (t_trace)
            {
                std::string st;
                for (const Step& x : q.steps) { st += (st.empty() ? "" : "|") + (x.def ? x.def->card.m_name.str() : x.action.card_name.str()); }
                std::fprintf(stderr, "[replay] query T%d site=%s steps=%s verdict=%s bucket=%s applies=%lld us=%lld\n",
                             q.board != nullptr ? q.board->turn_number : -1, q.site.c_str(), st.c_str(), KindName(v.kind),
                             kBucketName[b], applies, ns / 1000);
                t_trace = false;
            }
            return v;
        };
        if (q.steps.empty()) { v.kind = Verdict::Payable; return finish(B_EMPTY); }
        // ONE PAYMENT WITH NO LINE (the H3 `tfcs` site: an outermost TapForCostShared, one Cast step, no plan): there is
        // nothing to replay, so the base solve is the oracle's payment table itself -- payable iff it holds an option
        // (MinimalPayments, stopped at the first). Not extra search. The payer's ambient context (a line hold, a
        // subtype-restricted spell, an ability's source) is not in the query, so the table is the bare bill's.
        if (q.board != nullptr && q.plan == nullptr && q.steps.size() == 1 && q.steps[0].kind == StepKind::Cast)
        {
            TurnSolver::ObserverIsolationScope isolate;
            RevealLogPause quiet;
            std::vector<std::string> unm;
            const Step& st = q.steps[0];
            std::vector<PayOption> opts = manaoracle::MinimalPayments(*q.board, st.pins.cost, !st.action.is_noncreature, &unm,
                                                                      false, false, nullptr, nullptr, 0, /*max_opts=*/1);
            if (!opts.empty())
            {
                v.kind = Verdict::Payable;
                opts[0].what = st.pins.cost.ToString();
                v.cert.script = { opts[0] };
                v.cert.order  = { 0 };
                return finish(B_SINGLE);
            }
            if (!unm.empty()) { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "single payment: " + unm.front(); return finish(B_UNMODELED); }
            v.kind = Verdict::Unpayable;
            v.fail_step = 0;
            return finish(B_SINGLE);
        }
        if (q.board == nullptr || q.plan == nullptr)
        { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "no source plan (a hand-built query)"; return finish(B_UNMODELED); }
        for (const Action& a : q.plan->actions)
        {
            if (a.kind == Action::Kind::ComboRoute)
            { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "a combo-route macro (the oracle's hook does not drive its payments)"; return finish(B_UNMODELED); }
        }
        if (manaoracle::t_hook != nullptr)
        { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "asked inside an oracle apply"; return finish(B_UNMODELED); }

        // Isolation: the engine's caches, epoch and work counters come back as they were; quiet and chooser-free.
        TurnSolver::ObserverIsolationScope isolate;
        ComboOffApplyPause co_quiet;
        RevealLogPause quiet;

        // 0. The relaxation, before any apply.
        std::string unbounded;
        const int pre = PrefilterPre(q, StatsOn() ? &unbounded : nullptr);
        if (pre < 0 && StatsOn())
        {
            g_summary.pre_skipped.fetch_add(1, std::memory_order_relaxed);
            std::lock_guard<std::mutex> lk(g_summary.mu);
            ++g_summary.unbounded[unbounded];
        }
        if (pre == 1)
        {
            if (StatsOn()) { g_summary.pre_refused.fetch_add(1, std::memory_order_relaxed); }
            if (PrefilterVerify())
            {
                Bucket fb = B_UNPAYABLE;
                long long a2 = 0;
                std::map<std::string, UseAcc> u2;
                const Verdict full = SearchAll(q, a2, u2, &fb);
                if (full.kind == Verdict::Payable)
                {
                    g_summary.pre_wrong.fetch_add(1, std::memory_order_relaxed);
                    std::fprintf(stderr, "[replay] PREFILTER-WRONG (pre) site=%s steps=%zu: refused, but the search pays it\n",
                                 q.site.c_str(), q.steps.size());
                }
            }
            v.kind = Verdict::Unpayable;
            v.fail_step = 0;
            return finish(B_PREFILTER);
        }
        Bucket b = B_UNPAYABLE;
        v = SearchAll(q, applies, uses, &b);
        return finish(b);
    }

private:
    // Steps 1-3 of the search (the file comment).
    Verdict SearchAll(const LineQuery& q, long long& applies, std::map<std::string, UseAcc>& uses, Bucket* bucket)
    {
        Verdict v;
        Search s(q);
        auto merge = [&]()
        {
            for (auto& kv : s.Uses())
            {
                UseAcc& a = uses[kv.first];
                a.fires += kv.second.fires; a.leaves += kv.second.leaves; a.ns += kv.second.ns;
            }
            s.Uses().clear();
            if (StatsOn())
            {
                g_summary.bound_cuts.fetch_add(s.BoundCuts(), std::memory_order_relaxed);
                g_summary.dominated.fetch_add(s.Dominated(), std::memory_order_relaxed);
            }
            applies = s.Applies();
            v.stats.units = s.Units();
        };
        auto done_payable = [&](const TurnSolver::Plan* variant, const std::vector<std::size_t>* src, Bucket bk)
        {
            v.kind        = Verdict::Payable;
            v.cert.script = s.Cert();
            if (variant == nullptr)
            {
                for (std::size_t i = 0; i < q.steps.size(); ++i) { v.cert.order.push_back(static_cast<int>(i)); }
            }
            else
            {
                const LineQuery qv = LineQueryFromPlan(*q.board, *variant, q.pre_combat);
                v.cert.order = OrderOf(q, qv, *src);
            }
            merge();
            *bucket = bk;
            if (VerifyOn())
            {
                // The certificate replayed through the hook with no engine tail: it must realise every action.
                ReplayLine L(*q.board, variant != nullptr ? *variant : *q.plan, q.pre_combat);
                const ReplayLine::Result rr = L.Apply(v.cert.script, /*engine_tail=*/false);
                if (rr.clean) { g_summary.verify_ok.fetch_add(1, std::memory_order_relaxed); }
                else
                {
                    g_summary.verify_fail.fetch_add(1, std::memory_order_relaxed);
                    std::fprintf(stderr, "[replay] CERT-VERIFY-FAIL site=%s steps=%zu frontier=%d drops=%zu\n", q.site.c_str(),
                                 q.steps.size(), rr.frontier ? 1 : 0, rr.drops.size());
                }
            }
            return v;
        };
        auto done_capped = [&]()
        {
            v.kind = Verdict::Capped;
            merge();
            *bucket = B_CAPPED;
            return v;
        };
        // 1. The engine's own payment of the anchor order.
        ReplayLine anchor(*q.board, *q.plan, q.pre_combat);
        ReplayLine::Result r0;
        if (s.EngineFirst(anchor, r0)) { return done_payable(nullptr, nullptr, B_ENGINE); }
        if (r0.tap_error) { s.Notes().push_back("engine apply: " + r0.why); }
        // 2. The minimal-payment backtrack on the anchor order.
        {
            const int got = s.Capped() ? -1 : s.Backtrack(anchor, r0);
            if (got == 1) { return done_payable(nullptr, nullptr, B_BACKTRACK); }
            if (got < 0 || s.Capped()) { return done_capped(); }
        }
        // 3. Other cast orders (NearestPayable): each engine-first, then backtracked.
        if (q.order == OrderPolicy::NearestPayable && OrdersOn())
        {
            const long long t0 = NowNs();
            const long long a0 = s.Applies();
            bool found = false, capped = false, any = false;
            Bucket fb = B_ORDER_ENGINE;
            TurnSolver::Plan found_plan;
            std::vector<std::size_t> found_src;
            long long orders = 0;
            ForEachOtherCastOrderSrc(q, [&](const TurnSolver::Plan& p, const std::vector<std::size_t>& src)
            {
                any = true;
                ++orders;
                ReplayLine L(*q.board, p, q.pre_combat);
                ReplayLine::Result r;
                if (s.EngineFirst(L, r)) { found = true; fb = B_ORDER_ENGINE; found_plan = p; found_src = src; return false; }
                if (s.Capped()) { capped = true; return false; }
                const int got = s.Backtrack(L, r);
                if (got == 1) { found = true; fb = B_ORDER_BACK; found_plan = p; found_src = src; return false; }
                if (got < 0 || s.Capped()) { capped = true; return false; }
                return true;
            });
            if (any)
            {
                UseAcc& ou = uses["order-search"];
                ++ou.fires;
                ou.leaves += s.Applies() - a0;
                ou.ns += NowNs() - t0;
                if (StatsOn()) { g_summary.orders_tried.fetch_add(orders, std::memory_order_relaxed); }
            }
            if (found) { return done_payable(&found_plan, &found_src, fb); }
            if (capped) { return done_capped(); }
        }
        v.kind = Verdict::Unpayable;
        v.fail_step = -1;
        merge();
        *bucket = B_UNPAYABLE;
        return v;
    }

    // Every other order of the plan's hand casts, with the source index of every action of the variant (variant action i
    // came from the anchor plan's action src[i]); `visit` returns false to stop. Identical copies fold (multiset
    // permutations). THE PLAIN-LAST FOLD (MTG_REPLAY_ORDER_FOLD, default on; §6.1 of the design doc): a PLAIN cast (one
    // that adds no supply and changes no bill: CardIsPlainForPrefilter) can only gain by moving later, since every unit
    // it could spend earlier still floats later in the phase. So only the ENABLER casts are permuted, and the plain ones
    // follow them in the anchor's relative order. No bound: each order is priced by its applies.
    static long long ForEachOtherCastOrderSrc(const LineQuery& q,
                                              const std::function<bool(const TurnSolver::Plan&, const std::vector<std::size_t>&)>& visit)
    {
        const TurnSolver::Plan& plan = *q.plan;
        std::vector<std::size_t> slots;
        for (std::size_t i = 0; i < plan.actions.size(); ++i)
        {
            const Action& a = plan.actions[i];
            if (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land) { slots.push_back(i); }
        }
        if (slots.size() < 2) { return 0; }
        auto key_of = [&](std::size_t i)
        {
            const Action& a = plan.actions[i];
            return a.card_name.str() + "|" + std::to_string(a.enchant_target) + "|" + std::to_string(a.chosen_x) + "|"
                 + std::to_string(a.kicked ? 1 : 0) + std::to_string(a.kick_count);
        };
        std::vector<std::size_t> ena, pln;
        for (std::size_t i : slots)
        {
            const Action& a = plan.actions[i];
            const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
            const bool plain = OrderFoldOn() && a.ritual_float == 0 && a.rock_mana.Total() == 0 && CardIsPlainForPrefilter(d);
            (plain ? pln : ena).push_back(i);
        }
        std::vector<std::string> orig;
        for (std::size_t i : slots) { orig.push_back(key_of(i)); }
        std::vector<std::size_t> perm = ena;
        const auto less = [&](std::size_t x, std::size_t y) { return key_of(x) < key_of(y); };
        std::sort(perm.begin(), perm.end(), less);
        long long n = 0;
        do
        {
            std::vector<std::size_t> seq = perm;
            seq.insert(seq.end(), pln.begin(), pln.end());
            bool same = true;
            for (std::size_t k = 0; k < seq.size(); ++k) { if (key_of(seq[k]) != orig[k]) { same = false; break; } }
            if (same) { continue; }
            TurnSolver::Plan p = plan;
            std::vector<std::size_t> src(plan.actions.size());
            for (std::size_t i = 0; i < src.size(); ++i) { src[i] = i; }
            for (std::size_t k = 0; k < slots.size(); ++k) { p.actions[slots[k]] = plan.actions[seq[k]]; src[slots[k]] = seq[k]; }
            p.searched_order = true;
            ++n;
            if (!visit(p, src)) { break; }
        } while (std::next_permutation(perm.begin(), perm.end(), less));
        return n;
    }
};

}  // namespace

std::unique_ptr<IPaySolver> MakeReplaySolver() { return std::make_unique<ReplaySolver>(); }

}  // namespace manasolve
