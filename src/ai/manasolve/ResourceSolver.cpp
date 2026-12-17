// PROTOTYPE A: the resource-time solver. See ResourceSolver.h and docs/design/unified-mana-payment-solver.md §6.
// Used by the default-off mana-solver spike; ordinary admission still answers first.
//
// WHERE EACH MECHANIC LIVES (the flexibility record, §9.3 item 5). Every mechanic's mana knowledge is in ONE
// function below; nothing else in the file names a card parameter:
//   BoardSourceOf      -- what an untapped permanent on the board yields per tap (plain lands, duals, Karoos, rocks,
//                         dorks, pain faces, energy faces, scaled dorks, Treasures, restricted mana, filters, and the
//                         land Auras ALREADY on it)
//   EffectOfLandDrop   -- a land played in the line (its own yield, enters-tapped, Karoo, filter)
//   EffectOfLandAura   -- a land Aura cast in the line: one AuraArrival on its host (Wild Growth, Overgrowth,
//                         Fertile Ground, Trace of Abundance, Utopia Sprawl with its pinned colour)
//   EffectOfManaPermanent -- a rock / dork cast in the line
//   EffectOfRitual     -- a ritual's float
//   EffectOfReducer    -- a subtype / colour cost reducer, applied to later bills
//   EffectOfTreasureMaker -- an ETB Treasure maker
//   EffectOfSacForMana -- a declared SacForMana (Lotus Bloom, Generator Servant): the pinned float, source consumed
//   FodderSourceOf    -- one body converted through the payer's live sacrifice outlet
//   CastUnmodeled      -- the explicit list of in-line effects NOT modelled yet, each with its reason
// and the CHOICE KINDS (extra search, reported separately), in GroupsFor:
//   aura-window        -- which of a host's land-Aura windows it taps in (before / between / after its Auras)
//   filter-mode        -- a conversion source's mode (free {C} or fed) and, if fed, the step it is activated at
//   untap-select       -- which eligible lands receive another tap
//   colour-pick        -- the colour of a whole single-colour bundle
//   outlet-retire      -- when an outlet may sacrifice itself; earlier cuts only if the late cut fails
#include "ResourceSolver.h"
#include "Certificate.h"

#include "../DecisionProviders.h"
#include "../EscStats.h"
#include "../ManaPayment.h"
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"
#include "../../core/SpellEffects.h"

#include <algorithm>
#include <bit>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <unordered_map>
#include <unordered_set>

namespace manasolve
{
// LineQuery.cpp: the one step LineQueryFromPlan builds for a plan holding only `action` (land decided, no land,
// searched order), up to Step::anchor_approx -- without the plan copy and the query around it. Declared here, not in
// LineQuery.h, because only the augment summaries below use it.
Step SingleActionStep(const GameState& state, const Action& action);
namespace
{
using Mask = unsigned;
constexpr Mask kAnyColour = 0x1Fu;   // W U B R G (Color ordinals 0..4)
constexpr Mask kAllMana   = 0x3Fu;   // ...and {C} (ordinal 5)
constexpr Mask kColourless = 1u << 5;
inline Mask Bit(int c) { return 1u << c; }

// ---- TIME --------------------------------------------------------------------------------------------
// A resource is available from a time; a demand happens at a time; an edge exists when avail <= time.
// Position p (in the REALISED order) owns the times [p*kSub, p*kSub + kSub): sources created by step p-1 are there
// from p*kSub, the k-th fed filter activated during p's payment takes its feed at p*kSub+2k+1 and yields at
// p*kSub+2k+2 (so it never feeds itself, and an earlier filter can feed a later one), and p's own bill is at the end.
constexpr int kSub = 64;
constexpr int kMaxFed = 28;
constexpr int kReserveTime = 1 << 29;
inline int TAfter(int pos) { return (pos + 1) * kSub; }
inline int TPay(int pos) { return pos * kSub + kSub - 1; }
inline int TFeed(int pos, int k) { return pos * kSub + 2 * k + 1; }
inline int TFedOut(int pos, int k) { return pos * kSub + 2 * k + 2; }
inline int PosOfTime(int t) { return t >= kReserveTime ? -1 : t / kSub; }

// ---- OBJECTIVE (§6.4, §11 Q1's default order) as per-unit flow costs, tiers far apart ----------------------
constexpr long long kWOneShot  = 1000000000000LL;
constexpr long long kWAttacker = 1000000000LL;
constexpr long long kWLife     = 1000000LL;
constexpr long long kWEnergy   = 1000LL;
constexpr long long kWHaste    = 10LL;

// ---- THE MODEL --------------------------------------------------------------------------------------------
struct Lane
{
    Mask mask = 0;
    int  cap  = 0;
    long long cost = 0;         // per unit (life / energy faces)
    bool creature_only = false;
    bool snow  = false;
    bool haste = false;          // haste-tagged {C} (Generator Servant)
    int  life  = 0, energy = 0;  // per unit, for the Objective record
    int  role  = 0;              // 0 = the source's own unit; i >= 1 = the i-th any-colour land Aura's bonus (cert);
                                 // -1 = a fixed-colour land Aura's bonus (rides the tap; the PreTap names nothing for it)
    bool wild  = false;          // a `wild` unit already floating (ManaPool::wild: any one colour, or generic)
    int  alt   = 0;              // > 0: one of a set of ALTERNATIVE faces of the same tap (a painland's free {C} vs its
                                 // coloured face): lanes of one group sharing an alt id share ONE cap (their max)
    std::uint16_t subtype = 0;   // creature_only of ONE creature type (a typed Cavern): the bill's card must have it
    bool energy_pool = false;    // a face paid from the player's ENERGY (Aether Hub's colour): all such faces share one
                                 // cap, the energy on hand (RunFlow's energy node)
};
constexpr int kMaxAlt = 8;

// A tap's total units: plain lanes add up, a set of alternative faces counts once (its largest face).
int CapOf(const std::vector<Lane>& ls)
{
    int n = 0; int altcap[kMaxAlt] = {};
    for (const Lane& l : ls)
    {
        if (l.alt <= 0 || l.alt >= kMaxAlt) { n += l.cap; }
        else { altcap[l.alt] = std::max(altcap[l.alt], l.cap); }
    }
    for (int c : altcap) { n += c; }
    return n;
}

struct AuraArrival
{
    int time = 0;                // when the Aura is on the host (TAfter of its cast)
    std::vector<Lane> bonus;
    int aura_num = 0;
    int made_pos = -1;           // order-free model only: the (anchor) position of the step that brings it
};

enum class SrcKind : std::uint8_t { Plain, Filter, Float };
struct ScaledProfile
{
    int time = 0;
    std::array<int, 5> yield{};
    int made_pos = -1;
};

struct Source
{
    int num = 0;                 // Card::m_number (0 = a float / ritual); in-line sources get a synthetic number < 0
    int cert_num = 0;            // the number the certificate taps it by (an in-line card's hand number; 0 = any copy)
    std::string name;
    SrcKind kind = SrcKind::Plain;
    int  avail = 0;
    int  until = std::numeric_limits<int>::max();   // the source leaves (sacrificed as a cost) after this time
    bool attacker = false, one_shot = false, creature = false;
    bool prepass = false;        // a SacForMana float: the apply cracks every one BEFORE any cast (its pre-pass)
    int  any_auras_now = 0;      // any-colour land Auras already on it (cert: PreTap::aura_colors)
    bool land = false;
    bool fodder = false, outlet_body = false; // a body consumed through the selected live sacrifice outlet
    bool tapped_now = false;     // a land tapped before the line: it yields only if an untap event returns it
    std::vector<Lane> lanes;     // Plain / Float: one tap's units. Filter: the free mode's lanes (+ Aura bonus)
    std::vector<AuraArrival> auras;   // land Auras arriving in the line (aura-window choice)
    // Filter (conversion) shape.
    bool free_c = false;
    Mask feed_mask = 0; int feed_amt = 0;
    std::vector<Lane> fed_out;   // the fed mode's output lanes (+ Aura bonus)
    bool fixed_out = false;      // ramp filter: outputs one of EACH colour
    bool scaled = false;
    std::uint16_t scaled_type = 0;
    std::vector<ScaledProfile> profiles; // canonical per-colour fed yields, replaced at each prefix arrival
    bool one_colour = false;     // "X mana of any ONE colour" (Accomplished Alchemist, Somberwald Sage): every unit of a
                                 // tap is one colour -- the colour-pick choice, or one colour fixed when one serves
    int made_pos = -1;           // order-free model only: the (anchor) position of the step that creates it (-1: board)
    const CardDefinition* land_def = nullptr;   // a land: its definition (an untapper's host test reads its subtypes)
    // An UNTAP-TARGET-LAND source (Arbor Elf, Voyaging Satyr: mana_requires_land_subtype): the subtype it re-taps and
    // the bonus units (per colour W U B R G C) of the host class its lanes model; untap_best[0] < 0 = not modelled
    // for growth (several classes, or an any-colour host).
    std::string untap_sub;
    std::array<int, 6> untap_best{ -1, 0, 0, 0, 0, 0 };
};

struct Demand
{
    int  time = 0;
    Mask mask = 0;
    int  amount = 0;
    bool snow = false;
    bool creature = false;       // a creature spell's bill (creature-only units may pay it)
    bool noncreature = false;    // a noncreature spell (haste {C} spent here is wasted)
    int  pos = -1;               // the realised position it belongs to; -1 = reserve
    int  feed_src = -1;          // a filter's feed: the source it feeds
    const Card* card = nullptr;  // the spell paid (a typed creature-only lane checks its subtypes); null = a bare bill
};

struct Reducer { int from_time; std::string subtype, subtype_also; Mask colour = 0; int amount = 1; bool creature_only = false; };

// A choice point (extra search) around the flow.
enum class ChoiceKind : std::uint8_t { AuraWindow, FilterMode, UntapSelect, ColourPick, OutletRetire };
struct Choice
{
    ChoiceKind kind;
    int src;
    std::vector<int> domain;     // AuraWindow: window index (m..0). FilterMode: -1 = free {C}, t >= 0 = fed at pos t.
                                 // UntapSelect: an index into `picks`. ColourPick: a colour ordinal
    int event = -1;              // UntapSelect: UntapEvent; ColourPick: pinned Retap (-1 = initial tap)
    std::vector<std::vector<int>> picks;   // UntapSelect: per domain value, the source indices given a second tap
};
// A single-event untap (Peregrine Drake / Cloud of Faeries "untap up to N lands" on ETB): N lands may tap again
// from `time`. Which lands is the untap-select choice (folded by identical land class).
struct UntapEvent { int time = 0; int n = 0; int made_pos = -1; };
// A PINNED re-tap: one named source untapped at `time` (Crab Umbra / Staff / Seedcradle's "untap target creature").
struct Retap { int src = -1; int time = 0; int n = 1; int made_pos = -1; };

// One flow supply group: one tap of a source in one chosen variant (or a float bundle).
struct Group
{
    int src = -1;
    int avail = 0;
    int cap = 0;
    long long cost = 0;
    std::vector<Lane> lanes;
    int fed_pos = -1, fed_k = -1;   // a fed filter's activation (cert)
    int until = std::numeric_limits<int>::max();
    int tap_deadline = std::numeric_limits<int>::max(); // convert before the outlet disappears; mana can float on
    bool untap = false;             // an untap event's second tap
    bool pinned = false;            // ...of a pinned target (the certificate names it)
    int untap_pos = -1;             // the position after which this second tap exists (cert: the first tap precedes it)
    int colour_event = -1;          // pinned Retap index; its whole-bundle colour is independent of earlier taps
    std::uint64_t no_pos = 0;       // the order-free bound only: bit p = the group cannot pay position p's bills
};

struct LineModel
{
    // Internal invocations retain their declared-action position. Public queries and
    // certificates still execute that action once, with its original repeat count.
    std::vector<Step> event_steps;
    std::vector<int> event_outer_pos;
    struct FixedColour { int src; int event; int colour; };
    std::vector<FixedColour> fixed_colours;
    std::vector<Source> srcs;    // board sources, then in-line ones
    std::vector<Permanent> land_bonuses; // declared amplifiers already resolved in this prefix
    std::vector<Demand> demands;
    std::vector<Choice> choices;
    std::vector<UntapEvent> untaps;
    std::vector<Retap> retaps;
    std::vector<int> fed_k_of;   // per source: its fed-filter ordinal (kFedOut slot), -1 none
    std::vector<int> change_pos; // positions where new supply appears (filter activation candidates)
    int life_line = 0;           // life gained by the line's steps so far (a life-scaled dork's growth)
    int cycling_discount = 0;    // generic cycling reduction made by declared casts, beyond the initial board
    int graveyard_discount = 0; // generic graveyard-cast reduction made by declared casts
    bool hand_cycle_seen = false; // ApplyPlan dispatches only the first seed in a section
    int energy = 0;              // the player's energy on hand (the cap shared by every `energy_pool` face)
    bool enabler_effect[256] = {};
    std::vector<char> pays;      // per position: the step makes an outermost payment (a cast with a non-empty cost)
    std::vector<ManaCost> pay_bills; // actual base bills after prefix effects; native SAFE labels use these
    bool native_bills = false;   // a bill changed, or a hand ability requires an explicit zero-cost payment
    std::vector<std::vector<ManaCost>> extra_bills; // ordered outermost bills inside the same declared action
    std::string refusal_unknown; // a conservative extra cost may not be incurred: failure is not Unpayable
    bool cycle_break = false;    // the order-free bound's cycle-breaking form (Group::no_pos)
    // R15 HASTE GRANTS made by the line's earlier steps (order-free: anywhere in the line): an all-creatures haste
    // lord (Concordant Crossroads), the subtypes of a typed haste lord, an entrant-haste trigger (Surrak and Goreclaw).
    bool haste_all = false, haste_entrants = false;
    std::vector<std::string> haste_subtypes;
    std::vector<std::pair<int, const Card*>> line_creatures;   // (pos, card) of the creatures the line casts so far
    std::string hard_unmodeled;  // non-empty: the line holds something the model cannot answer
    std::vector<std::string> soft_unmodeled;   // supply the model could not value (ignored: Payable stays sound)
    std::size_t omitted_supply_notes = 0; // extras never supplied by this model, as opposed to unresolved dependencies
};

// ---- FLOW: a small min-cost max-flow (successive shortest paths, SPFA) --------------------------------
struct Flow
{
    struct E { int to, cap; long long cost; };
    std::vector<E> e;
    std::vector<std::vector<int>> g;
    explicit Flow(int n) : g(static_cast<std::size_t>(n)) {}
    int Add(int a, int b, int cap, long long cost)
    {
        g[a].push_back(static_cast<int>(e.size())); e.push_back({ b, cap, cost });
        g[b].push_back(static_cast<int>(e.size())); e.push_back({ a, 0, -cost });
        return static_cast<int>(e.size()) - 2;
    }
    // Returns the max flow; minimises cost among max flows when use_cost.
    int Run(int s, int t, bool use_cost, long long* total_cost)
    {
        const int n = static_cast<int>(g.size());
        int flow = 0; long long cost = 0;
        std::vector<long long> dist(static_cast<std::size_t>(n));
        std::vector<int> pe(static_cast<std::size_t>(n));
        std::vector<char> inq(static_cast<std::size_t>(n));
        for (;;)
        {
            std::fill(dist.begin(), dist.end(), std::numeric_limits<long long>::max());
            std::fill(pe.begin(), pe.end(), -1);
            dist[s] = 0;
            std::deque<int> q; q.push_back(s); inq[s] = 1;
            while (!q.empty())
            {
                const int u = q.front(); q.pop_front(); inq[u] = 0;
                for (int id : g[u])
                {
                    const E& ed = e[id];
                    if (ed.cap <= 0) { continue; }
                    const long long nd = dist[u] + (use_cost ? ed.cost : 1);
                    if (nd < dist[ed.to]) { dist[ed.to] = nd; pe[ed.to] = id; if (!inq[ed.to]) { inq[ed.to] = 1; q.push_back(ed.to); } }
                }
            }
            if (pe[t] < 0) { break; }
            int push = std::numeric_limits<int>::max();
            for (int v = t; v != s; v = e[pe[v] ^ 1].to) { push = std::min(push, e[pe[v]].cap); }
            for (int v = t; v != s; v = e[pe[v] ^ 1].to) { e[pe[v]].cap -= push; e[pe[v] ^ 1].cap += push; cost += static_cast<long long>(push) * e[pe[v]].cost; }
            flow += push;
        }
        if (total_cost != nullptr) { *total_cost = cost; }
        return flow;
    }
};

// FEASIBILITY-ONLY max flow (session 7): Dinic's blocking flows on a flat edge list, for the calls that read nothing
// but the flow's value (no costs, no per-edge use: Feasible, the order-free bound, a direct leaf without a certificate).
// The max flow's VALUE is unique, so every verdict is the same as Flow::Run's; the bound's flow was the largest single
// cost of augment on Eldrazi Displacer Flicker (RunFlow ~5% of a game: one SPFA pass per augmenting path).
// MTG_RESOURCE_DINIC=0 restores Flow::Run everywhere.
struct DinicFlow
{
    struct E { int to, cap; };
    int n;
    std::vector<int> from;
    std::vector<E> e;
    explicit DinicFlow(int n_) : n(n_) { from.reserve(256); e.reserve(256); }
    int Add(int a, int b, int cap, long long /*cost*/)
    {
        from.push_back(a); e.push_back({ b, cap });
        from.push_back(b); e.push_back({ a, 0 });
        return static_cast<int>(e.size()) - 2;
    }
    int Run(int s, int t, bool /*use_cost*/, long long* total_cost)
    {
        if (total_cost != nullptr) { *total_cost = 0; }
        thread_local std::vector<int> start, adj, level, it, q;
        start.assign(static_cast<std::size_t>(n) + 1, 0);
        for (int f : from) { ++start[static_cast<std::size_t>(f) + 1]; }
        for (int i = 0; i < n; ++i) { start[static_cast<std::size_t>(i) + 1] += start[static_cast<std::size_t>(i)]; }
        adj.resize(e.size());
        it.assign(start.begin(), start.end() - 1);
        for (std::size_t id = 0; id < e.size(); ++id) { adj[static_cast<std::size_t>(it[static_cast<std::size_t>(from[id])]++)] = static_cast<int>(id); }
        level.resize(static_cast<std::size_t>(n));
        q.resize(static_cast<std::size_t>(n));
        int flow = 0;
        auto dfs = [&](auto&& self, int u, int pushed) -> int
        {
            if (u == t) { return pushed; }
            for (int& k = it[static_cast<std::size_t>(u)]; k < start[static_cast<std::size_t>(u) + 1]; ++k)
            {
                const int id = adj[static_cast<std::size_t>(k)];
                E& ed = e[static_cast<std::size_t>(id)];
                if (ed.cap <= 0 || level[static_cast<std::size_t>(ed.to)] != level[static_cast<std::size_t>(u)] + 1) { continue; }
                const int got = self(self, ed.to, std::min(pushed, ed.cap));
                if (got > 0) { ed.cap -= got; e[static_cast<std::size_t>(id ^ 1)].cap += got; return got; }
            }
            return 0;
        };
        for (;;)
        {
            std::fill(level.begin(), level.end(), -1);
            int qh = 0, qt = 0;
            q[static_cast<std::size_t>(qt++)] = s; level[static_cast<std::size_t>(s)] = 0;
            while (qh < qt)
            {
                const int u = q[static_cast<std::size_t>(qh++)];
                for (int k = start[static_cast<std::size_t>(u)]; k < start[static_cast<std::size_t>(u) + 1]; ++k)
                {
                    const E& ed = e[static_cast<std::size_t>(adj[static_cast<std::size_t>(k)])];
                    if (ed.cap > 0 && level[static_cast<std::size_t>(ed.to)] < 0)
                    { level[static_cast<std::size_t>(ed.to)] = level[static_cast<std::size_t>(u)] + 1; q[static_cast<std::size_t>(qt++)] = ed.to; }
                }
            }
            if (level[static_cast<std::size_t>(t)] < 0) { break; }
            for (int i = 0; i < n; ++i) { it[static_cast<std::size_t>(i)] = start[static_cast<std::size_t>(i)]; }
            while (const int f = dfs(dfs, s, std::numeric_limits<int>::max())) { flow += f; }
        }
        return flow;
    }
};
bool DinicOn() { static const bool v = EnvOn("MTG_RESOURCE_DINIC", true); return v; }

bool LaneServes(const Lane& l, int lane_avail, const Demand& d, int until = std::numeric_limits<int>::max())
{
    if (lane_avail > d.time || d.time > until) { return false; }
    if ((l.mask & d.mask) == 0) { return false; }
    if (d.snow && !l.snow) { return false; }
    if (l.creature_only && !d.creature) { return false; }
    if (l.subtype != 0 && (d.card == nullptr || !d.card->m_subtypes.HasId(l.subtype))) { return false; }
    return true;
}

struct Solved
{
    bool ok = false;
    long long cost = 0;
    // per group, per lane, per demand: units
    std::vector<std::vector<std::vector<std::pair<int, int>>>> use;   // [group][lane] -> (demand, units)
};

// `energy`: the cap shared by every `energy_pool` lane. Those lanes all come from board sources tapped at time 0 with
// one mask, so they are interchangeable: each group's energy face feeds ONE merged node (cap = energy) that serves the
// demands, and the use is split back over the groups afterwards. A face that is not interchangeable (a later group, an
// untap's second tap, a source that leaves, another mask) is dropped -- an under-count, never an over-count.
Solved RunFlow(const std::vector<Group>& groups, const std::vector<Demand>& dem, bool use_cost, bool want_use, int energy)
{
    Solved out;
    int need = 0;
    for (const Demand& d : dem) { need += d.amount; }
    if (need == 0) { out.ok = true; out.use.resize(groups.size()); for (std::size_t i = 0; i < groups.size(); ++i) { out.use[i].resize(groups[i].lanes.size()); } return out; }
    int n = 2;
    std::vector<int> gnode(groups.size()), lbase(groups.size()), abase(groups.size());
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        gnode[i] = n++; lbase[i] = n; n += static_cast<int>(groups[i].lanes.size());
        abase[i] = n; n += kMaxAlt;   // one node per alternative-face set (unused ones stay isolated)
    }
    const int dbase = n; n += static_cast<int>(dem.size());
    const int en_in = n++, en_out = n++;   // the energy pool: merge node, then the shared cap
    Mask en_mask = 0;
    for (const Group& gr : groups) { for (const Lane& ln : gr.lanes) { if (ln.energy_pool && en_mask == 0) { en_mask = ln.mask; } } }
    std::vector<std::pair<int, int>> en_src;   // (group, lane) -> edge id into the merge node
    std::vector<std::pair<int, int>> en_dem;   // (demand, edge id) out of the shared cap
    std::vector<std::vector<std::vector<std::pair<int, int>>>> edge_ids(groups.size());   // [g][lane] -> (demand, edge)
    // The network, built into either flow type (the same edges in the same order).
    auto build = [&](auto& f)
    {
    if (en_mask != 0)
    {
        f.Add(en_in, en_out, std::max(0, energy), 0);
        Lane rep; rep.mask = en_mask;
        for (std::size_t j = 0; j < dem.size(); ++j)
        { if (LaneServes(rep, 0, dem[j])) { en_dem.push_back({ static_cast<int>(j), f.Add(en_out, dbase + static_cast<int>(j), std::max(0, energy), 0) }); } }
    }
    for (std::size_t j = 0; j < dem.size(); ++j) { f.Add(dbase + static_cast<int>(j), 1, dem[j].amount, 0); }
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        const Group& gr = groups[i];
        f.Add(0, gnode[i], gr.cap, 0);
        edge_ids[i].resize(gr.lanes.size());
        int altcap[kMaxAlt] = {};
        for (const Lane& ln : gr.lanes) { if (ln.alt > 0 && ln.alt < kMaxAlt) { altcap[ln.alt] = std::max(altcap[ln.alt], ln.cap); } }
        for (int a = 1; a < kMaxAlt; ++a) { if (altcap[a] > 0) { f.Add(gnode[i], abase[i] + a, altcap[a], 0); } }
        for (std::size_t l = 0; l < gr.lanes.size(); ++l)
        {
            const Lane& ln = gr.lanes[l];
            const int from = (ln.alt > 0 && ln.alt < kMaxAlt) ? abase[i] + ln.alt : gnode[i];
            if (ln.energy_pool)
            {
                if (gr.avail == 0 && !gr.untap && gr.until == std::numeric_limits<int>::max() && ln.mask == en_mask)
                { en_src.push_back({ static_cast<int>(i) * 64 + static_cast<int>(l), f.Add(from, en_in, ln.cap, gr.cost + ln.cost) }); }
                continue;
            }
            f.Add(from, lbase[i] + static_cast<int>(l), ln.cap, gr.cost + ln.cost);
            for (std::size_t j = 0; j < dem.size(); ++j)
            {
                const Demand& d = dem[j];
                if (d.feed_src >= 0 && d.feed_src == gr.src && gr.fed_k >= 0) { continue; }   // never feeds itself
                if (gr.no_pos != 0 && d.pos >= 0 && d.pos < 64 && ((gr.no_pos >> d.pos) & 1u) != 0) { continue; }
                if (!LaneServes(ln, gr.avail, d, gr.until)) { continue; }
                const long long c = (ln.haste && d.noncreature) ? kWHaste : 0;
                edge_ids[i][l].push_back({ static_cast<int>(j), f.Add(lbase[i] + static_cast<int>(l), dbase + static_cast<int>(j), ln.cap, c) });
            }
        }
    }
    };
    if (!use_cost && !want_use && DinicOn())
    {
        DinicFlow df(n);
        build(df);
        out.ok = df.Run(0, 1, false, nullptr) == need;
        return out;
    }
    Flow f(n);
    build(f);
    long long cost = 0;
    const int got = f.Run(0, 1, use_cost, &cost);
    out.ok = got == need;
    out.cost = cost;
    if (want_use && out.ok)
    {
        out.use.resize(groups.size());
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            out.use[i].resize(groups[i].lanes.size());
            for (std::size_t l = 0; l < groups[i].lanes.size(); ++l)
                for (const auto& [j, id] : edge_ids[i][l])
                {
                    const int used = f.e[static_cast<std::size_t>(id) ^ 1].cap;
                    if (used > 0) { out.use[i][l].push_back({ j, used }); }
                }
        }
        // The energy pool's use, split back over its (interchangeable) faces in order.
        std::size_t dj = 0; int dleft = 0;
        for (const auto& [gl, id] : en_src)
        {
            int units = f.e[static_cast<std::size_t>(id) ^ 1].cap;
            while (units > 0 && dj < en_dem.size())
            {
                if (dleft == 0) { dleft = f.e[static_cast<std::size_t>(en_dem[dj].second) ^ 1].cap; if (dleft == 0) { ++dj; continue; } }
                const int u = std::min(units, dleft);
                out.use[static_cast<std::size_t>(gl / 64)][static_cast<std::size_t>(gl % 64)].push_back({ en_dem[dj].first, u });
                units -= u; dleft -= u;
                if (dleft == 0) { ++dj; }
            }
        }
    }
    return out;
}

// ---- BOARD SOURCES: one function per source shape ----------------------------------------------------
Mask MaskOf(const std::vector<Color>& cs) { Mask m = 0; for (Color c : cs) { m |= Bit(static_cast<int>(c)); } return m; }
Mask MaskOfLetters(const std::string& s)
{
    Mask m = 0;
    for (char ch : s)
    {
        const char* hit = std::strchr("WUBRGC", ch);
        if (hit != nullptr && ch != '\0') { m |= Bit(static_cast<int>(hit - "WUBRGC")); }
    }
    return m;
}
int Popcount(Mask m) { return std::popcount(static_cast<unsigned>(m)); }   // <bit>: portable (MSVC has no __builtin_*)
int LowestColour(Mask m) { return m == 0 ? -1 : std::countr_zero(static_cast<unsigned>(m)); }

// The bonus lanes of the land Auras already attached to `land` (in battlefield order: the order
// LandAuraAddToPoolOfLand credits them in, and the order a PreTap's aura_colors are matched).
std::vector<Lane> AuraBonusNow(const GameState& s, const Permanent& land, int& any_auras)
{
    std::vector<Lane> out;
    any_auras = 0;
    if (!land.card.IsLand()) { return out; }
    for (const Permanent& a : s.battlefield)
    {
        if (a.aura_attached_to != land.card.m_number || a.controller_index != land.controller_index) { continue; }
        const CardDefinition* ad = CardDatabase::Instance().LookupCached(a.card);
        if (ad == nullptr || !ad->params.is_land_aura || ad->params.land_aura_extra_mana <= 0) { continue; }
        const std::vector<Color>& prod = LandAuraProducesFor(*ad, a);
        Lane l;
        l.cap = ad->params.land_aura_extra_mana;
        if (prod.empty()) { l.mask = kAnyColour; l.role = ++any_auras; }
        else { l.mask = MaskOf(prod); l.role = -1; }
        out.push_back(l);
    }
    return out;
}

// One tap's lanes from a plain source's produced letters and its own yield (Karoo bundles, Sol Ring, duals).
// Returns false when the yield shape is not one the model knows.
bool PlainLanes(const CardDefinition& d, Mask letters, int own, std::vector<Lane>& lanes, std::string& why)
{
    const CardParams& q = d.params;
    if (own <= 0) { return true; }
    if (own == 1 || Popcount(letters) == 1 || q.produces_any_combination)
    {
        Lane l; l.mask = letters; l.cap = own; lanes.push_back(l); return true;
    }
    if (Popcount(letters) == own)   // a fixed bundle: one of each (Karoo {U}{R})
    {
        for (int c = 0; c < 6; ++c) { if (letters & Bit(c)) { Lane l; l.mask = Bit(c); l.cap = 1; lanes.push_back(l); } }
        return true;
    }
    why = "multi-unit multi-colour source shape: " + d.card.m_name.str();
    return false;
}

// THE FILTER (conversion) mechanic, for a board filter and a filter played in the line alike:
//   is_filter        "{G/U},{T}: Add {G}{G}, {G}{U} or {U}{U}" -- feed one of its colours, two units of its colours;
//   ramp_filter      "{1},{T}: Add {U}{R}" -- feed any unit, one of EACH colour (no free mode);
//   any_color_filter "{1},{T}: Add one mana of any colour" -- feed any unit, one unit (pure fixing);
// plus the free "{T}: Add {C}" mode unless filter_no_free_colorless. The mode and the activation step are the
// filter-mode choice (GroupsFor); the feed is a demand, the outputs a timed supply.
void FilterShape(const CardParams& q, bool snow, Source& src)
{
    src.kind = SrcKind::Filter;
    src.free_c = (q.is_filter || q.any_color_filter) && !q.filter_no_free_colorless;
    const Mask prod = MaskOf(q.produces);
    auto out = [&](Mask m, int cap) { Lane l; l.mask = m; l.cap = cap; l.snow = snow; src.fed_out.push_back(l); };
    src.feed_amt = 1;
    if (q.is_filter) { src.feed_mask = prod; out(prod, 2); }
    else if (q.ramp_filter) { src.feed_mask = kAllMana; src.fixed_out = true; for (int c = 0; c < 6; ++c) { if (prod & Bit(c)) { out(Bit(c), 1); } } }
    else { src.feed_mask = kAllMana; out(prod, 1); }
    if (src.free_c) { Lane l; l.mask = kColourless; l.cap = 1; l.snow = snow; src.lanes.push_back(l); }
}

std::array<int, 5> ScaledProfileOf(const GameState& state, const Permanent& source)
{
    std::array<int, 5> result{};
    const CardDefinition* def = CardDatabase::Instance().LookupCached(source.card);
    if (def != nullptr && IsDevotionManaLand(*def))
    { DevotionAllColors(state, source.controller_index, result.data()); }
    else { result.fill(ScaledManaYieldFor(state, &source, Color::Green)); }
    return result;
}

int ProfileCap(const std::array<int, 5>& profile)
{ return *std::max_element(profile.begin(), profile.end()); }

const std::array<int, 5>& ProfileAt(const Source& source, int time)
{
    const ScaledProfile* result = &source.profiles.front();
    for (const ScaledProfile& profile : source.profiles)
    { if (profile.time <= time) { result = &profile; } }
    return result->yield;
}

void ScaledShape(const GameState& state, const Permanent& permanent, Source& source)
{
    source.kind = SrcKind::Filter;
    source.scaled = true;
    source.scaled_type = permanent.chosen_subtype_id;
    source.free_c = true;
    source.feed_mask = kAllMana;
    source.feed_amt = source.land_def->params.mana_per_creature_feeder_generic;
    const bool snow = permanent.card.HasSupertype(Supertype::Snow);
    Lane free; free.mask = kColourless; free.cap = 1; free.snow = snow;
    source.lanes.push_back(free);
    const auto profile = ScaledProfileOf(state, permanent);
    source.profiles.push_back({ source.avail, profile });
    Lane fed; fed.mask = kAnyColour; fed.cap = ProfileCap(profile); fed.snow = snow;
    source.fed_out.push_back(fed); // relaxation only; a selected mode installs its exact colour and yield
}

int FeedPosition(const Source& source, int mode) { return source.scaled && mode >= 0 ? mode / 5 : mode; }

// THE PAIN mechanic (painlands, City of Brass): a coloured face that deals damage is a life cost per unit (objective
// tier 3). A painland's {C} is painless, so its tap is TWO ALTERNATIVE FACES (one shared cap): {C} free, or a colour.
void PainFaces(const CardParams& q, std::vector<Lane>& lanes)
{
    if (q.tap_self_damage <= 0) { return; }
    std::vector<Lane> split;
    int alt_id = 0;
    for (const Lane& l : lanes)
    {
        Lane hurt = l; hurt.mask = q.tap_self_damage_any_mode ? l.mask : (l.mask & ~kColourless);
        hurt.life = q.tap_self_damage; hurt.cost = kWLife * q.tap_self_damage;
        if (!q.tap_self_damage_any_mode && (l.mask & kColourless))
        {
            Lane free = l; free.mask = kColourless; ++alt_id; free.alt = alt_id; hurt.alt = alt_id;
            split.push_back(free);
        }
        if (hurt.mask != 0) { split.push_back(hurt); }
    }
    lanes.swap(split);
}

// THE CREATURE-ONLY-COLOURS mechanic (Cavern of Souls, Unclaimed Territory: colored_creature_only): {C} for anything,
// or a colour for a creature spell (of the chosen type when typed) -- two ALTERNATIVE faces of one tap. The coloured
// face goes through the engine's restricted creature route (the certificate's Tap::creature_route). `perm` is the
// land on the board (its stored type), or null for a land played in the line (the provider's as-enters pick, with
// the engine's identity fold: a type every creature card has stores nothing).
void CavernFaces(const GameState& s, const CardDefinition& d, const Permanent* perm, std::vector<Lane>& lanes)
{
    const CardParams& q = d.params;
    if (!q.colored_creature_only || q.creature_mana_only) { return; }
    std::uint16_t type = 0;
    if (q.colored_creature_chosen_type && !g_play_legacy_cavern_type)
    {
        if (perm != nullptr) { type = perm->chosen_subtype_id; }
        else
        {
            const int a = s.active_player_index;
            type = ResolveProvider(s).ChosenCreatureSubtypeId(s, a, d);
            if (type != SubtypeRegistry::kNone && AllCreatureCardsHaveSubtype(s, a, type)) { type = 0; }
        }
    }
    const Mask all = MaskOf(q.produces);
    lanes.clear();
    if (all & kColourless) { Lane c; c.mask = kColourless; c.cap = 1; c.alt = 1; lanes.push_back(c); }
    if (all & kAnyColour)
    { Lane k; k.mask = all & kAnyColour; k.cap = 1; k.alt = 1; k.creature_only = true; k.subtype = type; lanes.push_back(k); }
}

// THE ENERGY mechanic (Aether Hub: "{T}: Add {C}. {T}, Pay {E}: Add one mana of any color"; energy_per_colored_tap).
// Two ALTERNATIVE faces: {C} free, or a colour for energy (objective tier 4). Energy is a PLAYER pool: on the board the
// colour faces of every such source share it (`energy_pool`: one capacity node in RunFlow, cap = the energy on hand).
// A source played in the line is funded by its own ETB energy (etb_energy), so its colour face needs no pool; what
// its ETB leaves over is not credited to other sources (an under-count: Payable stays sound).
void EnergyFaces(const CardParams& q, bool on_board, std::vector<Lane>& lanes)
{
    if (q.energy_per_colored_tap <= 0) { return; }
    const Mask all = MaskOf(q.produces);
    lanes.clear();
    if (all & kColourless) { Lane c; c.mask = kColourless; c.cap = 1; c.alt = 1; lanes.push_back(c); }
    if (!on_board && q.etb_energy < q.energy_per_colored_tap) { return; }
    if (all & kAnyColour)
    {
        Lane k; k.mask = all & kAnyColour; k.cap = 1; k.alt = 1; k.energy = q.energy_per_colored_tap;
        k.cost = kWEnergy * q.energy_per_colored_tap; k.energy_pool = on_board;
        if (!on_board || q.energy_per_colored_tap == 1) { lanes.push_back(k); }   // the pool counts units (1 energy each)
    }
}

// THE UNTAP-TARGET-LAND mechanic (Arbor Elf, Voyaging Satyr: "{T}: Untap target Forest"), as the engine models it
// (SpellEffects.h, UNTAP-TARGET-LAND SOURCES): live only while a Forest is controlled; one tap = ONE MORE TAP of a
// Forest, its land-Aura bonus included. The Forest is a choice among the non-dominated bonus classes: one class is a
// fixed bundle; several one-unit classes are alternative faces (Lane::alt); anything else is not built.
bool UntapperHostVariants(const GameState& s, const Permanent& p, const CardDefinition& d)
{
    for (const Permanent& land : s.battlefield)
    {
        if (land.controller_index != p.controller_index || !land.card.IsLand()
            || !LandHasSubtypeNow(s, land, d.params.mana_requires_land_subtype)) { continue; }
        if (land.card.HasSupertype(Supertype::Snow)) { return true; }
        const auto* ld = CardDatabase::Instance().LookupCached(land.card);
        if (ld == nullptr) { return true; }
        for (Color c : EffectiveProducesFor(s, p.controller_index, *ld, &land))
        { if (std::find(d.params.produces.begin(), d.params.produces.end(), c) == d.params.produces.end()) { return true; } }
        bool snow_bonus = false;
        ForEachLandTapBonus(s, p.controller_index, *ld, &land,
            [&](Color, int, bool snow) { snow_bonus |= snow; });
        if (snow_bonus) { return true; }
        for (const Permanent& aura : s.battlefield)
        {
            if (aura.aura_attached_to != land.card.m_number || !aura.card.HasSupertype(Supertype::Snow)) { continue; }
            const auto* ad = CardDatabase::Instance().LookupCached(aura.card);
            if (ad != nullptr && ad->params.is_land_aura && ad->params.land_aura_extra_mana > 0) { return true; }
        }
    }
    return false;
}

bool UntapperLanes(const GameState& s, const Permanent& p, const CardDefinition& d, bool /*snow*/, std::vector<Lane>& lanes, std::string& why)
{
    if (!ManaSubtypeGateLive(s, s.active_player_index, d)) { return true; }   // no Forest: no mana
    // The virtual dork models a host's ordinary colour; mana is produced by the host, not the
    // untapping creature. Uncompiled colour/snow faces remain extra possible supply, never a no.
    if (UntapperHostVariants(s, p, d)) { why = "untap-land host output/provenance variants not compiled: " + d.card.m_name.str(); }
    Lane own; own.mask = MaskOf(d.params.produces); own.cap = 1;
    lanes.push_back(own);
    UntapLandHosts h;
    const int nc = UntapLandHostsOfUncached(s, p, h);
    if (nc == 0) { return true; }
    auto units = [](const ManaPool& b, std::vector<Lane>& out, int alt)
    {
        const int col[6] = { b.white, b.blue, b.black, b.red, b.green, b.colorless };
        for (int c = 0; c < 6; ++c) { if (col[c] > 0) { Lane l; l.mask = Bit(c); l.cap = col[c]; l.role = -1; l.alt = alt; out.push_back(l); } }
    };
    for (int i = 0; i < nc; ++i)
    { if (h.bonus[i].wild > 0) { why = "untapper re-tap of an any-colour land Aura host: " + d.card.m_name.str(); return false; } }
    if (nc == 1) { units(h.bonus[0], lanes, 0); return true; }
    for (int i = 0; i < nc; ++i)
    { if (h.bonus[i].Total() != 1) { why = "untapper with several multi-unit host classes: " + d.card.m_name.str(); return false; } }
    for (int i = 0; i < nc; ++i) { units(h.bonus[i], lanes, 1); }   // ONE re-tap: one class's unit
    return true;
}

const Permanent* CurrentLand(const GameState& s, const Source& src)
{
    if (src.num > 0)
    { for (const Permanent& p : s.battlefield) { if (p.card.m_number == src.num) { return &p; } } }
    return nullptr;
}

void FixedLandBonus(std::vector<Lane>& lanes, Color colour, int amount, bool snow)
{
    Lane l; l.mask = Bit(static_cast<int>(colour)); l.cap = amount; l.role = -1; l.snow = snow;
    lanes.push_back(l);
}

// Global triggers retain their own source's snow provenance (CR106.3/107.4h), independently
// of the land's native lane. The canonical visitor also covers Liliana's granted mana ability.
void LandBonusLanes(const GameState& s, const CardDefinition& ld, const Permanent* land,
                    std::vector<Lane>& out, const std::vector<Permanent>* arrivals = nullptr)
{
    if (!s.deck_has_land_aura) { return; } // the canonical pool-credit guard
    const int ctrl = land != nullptr ? land->controller_index : s.active_player_index;
    ForEachLandTapBonus(s, ctrl, ld, land, [&](Color c, int n, bool snow) { FixedLandBonus(out, c, n, snow); });
    if (arrivals == nullptr) { return; }
    for (const Permanent& a : *arrivals)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(a.card);
        const auto& colours = LandTapBonusColorsFor(*d, a);
        if (colours.size() == 1 && LandTapBonusQualifies(s, d->params, colours[0], a.controller_index, ctrl, ld, land))
        { FixedLandBonus(out, colours[0], d->params.land_tap_bonus, a.card.HasSupertype(Supertype::Snow)); }
    }
}

void BindUntapperBaseline(const GameState& s, const Permanent& p, const CardDefinition& d, Source& src)
{
    UntapLandHosts hosts;
    const int n = UntapLandHostsOfUncached(s, p, hosts);
    if (n > 1 || src.lanes.empty()) { return; }
    src.untap_sub = d.params.mana_requires_land_subtype;
    src.untap_best = { 0, 0, 0, 0, 0, 0 };
    if (n == 1)
    {
        const auto& b = hosts.bonus[0];
        src.untap_best = { b.white, b.blue, b.black, b.red, b.green, b.colorless };
    }
}

// What an untapped board permanent yields. Returns false (with a soft reason) when it is a source the model cannot
// value; true with no lanes when it is not a source at all.
bool BoardSourceOf(const GameState& s, const Permanent& p, Source& src, std::string& why)
{
    const int a = s.active_player_index;
    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
    if (d == nullptr) { return true; }
    const CardParams& q = d->params;
    src.num = p.card.m_number;
    src.cert_num = src.num;
    src.name = p.card.m_name.str();
    src.creature = p.card.IsCreature();
    src.land = p.card.IsLand();
    if (src.land) { src.land_def = d; }
    src.avail = 0;
    const bool snow = p.card.HasSupertype(Supertype::Snow);
    // RESTRICTED mana (creature spells only) is not in the hand-tap offer; model it here as creature-only lanes.
    if (q.creature_mana_only)
    {
        if (!CanTapNow(p, s.battlefield)) { return true; }
        if (!q.mana_only_subtype.empty()) { why = "subtype-restricted mana: " + src.name; return false; }
        Lane l; l.mask = MaskOf(EffectiveProducesFor(s, a, *d, &p)); l.cap = std::max(1, q.produces_amount);
        l.creature_only = true; l.snow = snow;
        src.one_colour = IsSingleColorBurstSource(*d);
        src.lanes.push_back(l);
        return true;
    }
    if (BigSpellOnlySource(q)) { why = "big-spell-only mana: " + src.name; return false; }
    const HumanPreTapOffer o = HumanPreTapOfferFor(s, p);
    using R = HumanPreTapOffer::Route;
    if (o.route == R::None || o.route == R::SacAction) { return true; }   // not a source (SacAction: only as a step)
    int any_auras = 0;
    std::vector<Lane> bonus = AuraBonusNow(s, p, any_auras);
    src.any_auras_now = any_auras;
    for (Lane& l : bonus) { l.snow = snow; }
    LandBonusLanes(s, *d, &p, bonus);
    src.attacker = p.card.IsCreature() && !p.entered_this_turn && s.phase == Phase::PreCombatMain;
    if (!q.mana_requires_land_subtype.empty())
    {
        if (!CanTapNow(p, s.battlefield)) { return true; }
        if (!UntapperLanes(s, p, *d, snow, src.lanes, why)) { return false; }
        // The host class its lanes model (one class, or none): the base for in-line Aura growth (EffectOfLandAura).
        BindUntapperBaseline(s, p, *d, src);
        return true;
    }
    if (q.storage_land || q.domain_mana
        || (q.mana_per_creature_feeder_generic > 0 && !IsScaledManaLand(*d)))
    { why = "source shape not built: " + src.name; return false; }
    if (src.land && IsScaledManaLand(*d) && !LandTypeChangedToIsland(s, p))
    {
        if (!IsDevotionManaLand(*d) && ScaledEntrantCreditArmed())
        { why = "scaled source with armed future-entrant credit"; return false; }
        ScaledShape(s, p, src);
        for (const Lane& b : bonus) { src.lanes.push_back(b); src.fed_out.push_back(b); }
        return true;
    }
    if (o.route == R::PaySac)   // Treasure: one-shot, any colour it offers
    {
        Lane l; l.mask = MaskOfLetters(o.free_faces); l.cap = std::max(1, o.sac_amount); l.snow = snow;
        src.lanes.push_back(l);
        src.one_shot = true;
        return true;
    }
    if (o.route == R::Conversion)
    {
        FilterShape(q, snow, src);
        for (const Lane& b : bonus) { src.lanes.push_back(b); src.fed_out.push_back(b); }
        return true;
    }
    // PLAIN: lands, dorks, rocks, scaled dorks.
    const Mask letters = MaskOfLetters(o.free_faces);
    int own = PermanentManaYield(s, p, *d) - LandAuraBonus(s, p);
    if (IsScaledManaDork(*d)) { own = ScaledDorkCount(s, a, *d); }
    std::vector<Lane> lanes;
    if (IsSingleColorBurstSource(*d))   // X of any ONE colour: one lane; the colour is fixed by BuildLine / the choice
    {
        src.one_colour = true;
        if (own > 0) { Lane l; l.mask = letters; l.cap = own; lanes.push_back(l); }
    }
    else if (!PlainLanes(*d, letters, own, lanes, why)) { return false; }
    // The offer already uses an Island replacement's ability. Do not restore
    // the printed damage it lost; Blood Sun likewise removes a City's trigger.
    if (!LandTypeChangedToIsland(s, p)) { PainFaces(EffectiveLandDef(s, *d).params, lanes); }
    CavernFaces(s, *d, &p, lanes);
    EnergyFaces(q, /*on_board=*/true, lanes);
    for (Lane& l : lanes) { l.snow = snow; }
    src.lanes = lanes;
    for (const Lane& b : bonus) { src.lanes.push_back(b); }
    return true;
}

// A sacrifice outlet turns each legal body into a one-use mana bundle. Use the payer's legality/gates,
// including its rule that a live tap source is tapped instead of eaten. Tapped and summoning-sick bodies
// remain legal fodder. A counted body cannot also support a scaled source at its pre-sacrifice yield.
bool FodderSourceOf(const GameState& s, const Permanent& p, const SacPayOutlet& outlet, Source& src,
                    std::string* why = nullptr)
{
    if (!outlet.valid() || p.controller_index != s.active_player_index) { return false; }
    const int id = p.card.m_number;
    if (id != 0 && (id == g_pay_sac_victim || id == g_pay_sac_spare[0] || id == g_pay_sac_spare[1])) { return false; }
    const CardDefinition* d = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
    if (!IsSacPayFodder(p, d, outlet)) { return false; }
    if (!p.tapped)
    {
        const auto offer = HumanPreTapOfferFor(s, p);
        if (!offer.free_faces.empty() || !offer.fed_faces.empty()) { return false; }
    }
    for (const Permanent& other : s.battlefield)
    {
        if (other.controller_index != s.active_player_index) { continue; }
        const CardDefinition* od = CardDatabase::Instance().LookupCached(other.card);
        if (od != nullptr && IsScaledManaDork(*od) && ScaledDorkCountsCard(p.card, od->params))
        { if (why != nullptr) { *why = "sacrifice fodder changes a counted mana source"; } return false; }
    }
    src.num = p.card.m_number; src.cert_num = src.num; src.name = p.card.m_name.str();
    src.creature = true; src.one_shot = true; src.fodder = true;
    src.outlet_body = p.card.m_number == outlet.source_id;
    src.attacker = !p.entered_this_turn && s.phase == Phase::PreCombatMain;
    Lane lane;
    lane.mask = MaskOf(SacPayOutletColors(outlet.def->params));
    lane.cap = std::max(1, outlet.def->params.sac_outlet_add_mana_amount);
    // The mana comes from the outlet's ability, not the sacrificed body's own tap ability.
    src.one_colour = lane.cap > 1 && std::popcount(lane.mask) > 1;
    src.lanes.push_back(lane);
    return true;
}

// ---- THE LINE: bills and in-line effects, one function per mechanic ---------------------------------------
void AddBill(const ManaCost& c0, int time, int pos, bool creature, bool noncreature, std::vector<Demand>& out,
             const Card* card = nullptr)
{
    ManaCost c = c0;
    int col[6] = { c.white, c.blue, c.black, c.red, c.green, c.colorless };
    std::vector<Mask> hyb;
    for (int h = 0; h < c.hybrid_count; ++h)
    {
        const int x = c.hybrid_pair[h] >> 4, y = c.hybrid_pair[h] & 15;
        if (x >= 0 && x < 6 && col[x] > 0) { --col[x]; }
        hyb.push_back(Bit(x) | Bit(y));
    }
    auto push = [&](Mask m, int amt, bool snow)
    {
        if (amt <= 0) { return; }
        Demand d; d.time = time; d.mask = m; d.amount = amt; d.snow = snow; d.creature = creature; d.noncreature = noncreature; d.pos = pos;
        d.card = card;
        out.push_back(d);
    };
    for (int k = 0; k < 6; ++k) { push(Bit(k), col[k], false); }
    for (Mask m : hyb) { push(m, 1, false); }
    const int snow = std::min<int>(c.snow_pips, c.generic);
    push(kAllMana, snow, true);
    push(kAllMana, c.generic - snow, false);
}

int FindSrc(const LineModel& m, int num)
{
    for (std::size_t i = 0; i < m.srcs.size(); ++i) { if (m.srcs[i].num == num && num != 0) { return static_cast<int>(i); } }
    // An in-line card is known to the plan by its real (hand) number.
    for (std::size_t i = 0; i < m.srcs.size(); ++i) { if (m.srcs[i].num < 0 && m.srcs[i].cert_num == num && num != 0) { return static_cast<int>(i); } }
    return -1;
}

// The Card::m_number an in-line card will have on the battlefield (its hand card's; 0 = not known: a fetched land, a land
// from the library top). The certificate names it, so a second copy on the board is never tapped in its place.
int HandNumber(const GameState& s, const Step& st)
{
    const Player& pl = s.players[static_cast<std::size_t>(s.active_player_index)];
    const std::vector<Card>& hand = pl.hand;
    if (st.kind == StepKind::Land)
    {
        if (st.pins.land_from_top) { return 0; }
        if (!st.pins.fetch_target.empty())   // PerformFetch takes the FIRST library copy of the target (and keeps its number)
        {
            // RawAt: a NON-RECORDING read (IndexCarry). Shadow-only: the number only names a certificate tap.
            for (std::size_t i = 0; i < pl.library.size(); ++i)
            { const Card& c = pl.library.RawAt(i); if (c.m_name.str() == st.pins.fetch_target) { return c.m_number; } }
            return 0;
        }
        for (const Card& c : hand) { if (c.m_name == st.action.card_name) { return c.m_number; } }
        return 0;
    }
    if (st.action.kind != Action::Kind::CastFromHand || st.def == nullptr) { return 0; }
    // Action::hand_index may index the hand as it stands after earlier steps: trust it only when the name matches.
    const int h = st.action.hand_index;
    if (h >= 0 && h < static_cast<int>(hand.size()) && hand[static_cast<std::size_t>(h)].m_name == st.def->card.m_name)
    { return hand[static_cast<std::size_t>(h)].m_number; }
    for (const Card& c : hand) { if (c.m_name == st.def->card.m_name) { return c.m_number; } }
    return 0;
}

// apply_one / cast_by_name choose by name, preferring the earliest-expiring staged copy. Action::hand_index
// belongs to enumeration and is not the cast's physical binding. Advance the declared hand in realised order,
// so two new copies do not both get the first copy's id (Niv gi950004).
const Card* TakeDeclaredHandCard(std::vector<const Card*>& hand, const InternedName& name)
{
    auto best = hand.end();
    for (auto at = hand.begin(); at != hand.end(); ++at)
    {
        const Card& card = **at;
        if (card.m_name != name) { continue; }
        if (best == hand.end() || (card.m_is_staged
            && (!(*best)->m_is_staged || card.m_staged_expiry < (*best)->m_staged_expiry))) { best = at; }
    }
    if (best == hand.end()) { return nullptr; }
    const Card* result = *best;
    hand.erase(best);
    return result;
}

// A land played at `pos`.
void EffectOfLandDrop(const GameState& s, const Step& st, int pos, bool enters_tapped, LineModel& m,
                      const GameState* counts = nullptr)
{
    const CardDefinition* d = st.def;
    if (d == nullptr) { m.hard_unmodeled = "land with no definition"; return; }
    // A FETCH: the land it finds is what yields (the plan pins it); it enters as that land would.
    if (!st.pins.fetch_target.empty())
    {
        d = CardDatabase::Instance().Lookup(st.pins.fetch_target);
        if (d == nullptr) { m.hard_unmodeled = "fetch target unknown: " + st.pins.fetch_target; return; }
    }
    if (!st.pins.land_face.empty() && st.pins.land_face != "front") { m.hard_unmodeled = "MDFC back face land"; return; }
    if (enters_tapped || d->params.etb_bounce_land) { return; }   // no mana this phase (a Karoo's victim may tap first)
    const CardParams& q = d->params;
    Source src;
    src.num = -1000 - pos;   // not on the board yet: a synthetic number
    src.cert_num = HandNumber(s, st);
    src.name = d->card.m_name.str();
    src.avail = TAfter(pos);
    src.land = true;
    src.land_def = d;
    const bool snow = d->card.HasSupertype(Supertype::Snow);
    if (IsScaledManaLand(*d))
    {
        if (!IsDevotionManaLand(*d) && ScaledEntrantCreditArmed())
        { m.soft_unmodeled.push_back("in-line scaled source with armed future-entrant credit"); return; }
        Permanent born;
        born.card = d->card;
        born.card.m_number = src.cert_num > 0 ? src.cert_num : src.num;
        born.controller_index = s.active_player_index;
        if (q.choose_type_on_enter)
        { born.chosen_subtype_id = ResolveProvider(s).ChosenCreatureSubtypeId(s, s.active_player_index, *d); }
        ScaledShape(counts != nullptr ? *counts : s, born, src);
    }
    else if (q.is_filter || q.ramp_filter || q.any_color_filter)
    {
        FilterShape(q, snow, src);
    }
    else
    {
        if (q.storage_land || q.domain_mana || q.reflecting || q.mana_per_creature_feeder_generic > 0)
        { m.soft_unmodeled.push_back("in-line land shape not built: " + src.name); return; }
        std::string why;
        if (!PlainLanes(*d, MaskOf(q.produces), ManaProducedPerTap(*d), src.lanes, why)) { m.soft_unmodeled.push_back(why); return; }
        PainFaces(q, src.lanes);
        CavernFaces(s, *d, nullptr, src.lanes);
        EnergyFaces(q, /*on_board=*/false, src.lanes);
        for (Lane& l : src.lanes) { l.snow = snow; }
    }
    std::vector<Lane> bonus;
    LandBonusLanes(s, *d, nullptr, bonus, &m.land_bonuses);
    src.lanes.insert(src.lanes.end(), bonus.begin(), bonus.end());
    if (src.kind == SrcKind::Filter) { src.fed_out.insert(src.fed_out.end(), bonus.begin(), bonus.end()); }
    if (q.chosen_color_adds_basic_land_type && (!m.land_bonuses.empty() || AnyLandTapBonusLive(s, s.active_player_index)))
    { m.hard_unmodeled = "declared land's chosen type is not bound for its global bonus"; return; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index) { continue; }
        const auto* pd = CardDatabase::Instance().LookupCached(p.card);
        if (pd != nullptr && !pd->params.mana_requires_land_subtype.empty()
            && CardHasSubtype(d->card, pd->params.mana_requires_land_subtype)
            && FindSrc(m, p.card.m_number) < 0)
        { m.soft_unmodeled.push_back("declared land may enable an uncompiled board untapper"); }
    }
    m.srcs.push_back(src);
    m.enabler_effect[pos] = true;
}

// UNTAPPER GROWTH (session 6, Jumbo): an untap-target-land source (Arbor Elf, Voyaging Satyr) re-taps the best host
// of its subtype AT ITS TAP (UntapLandHostsOf, class 0 = the largest bonus), so a land Aura cast on such a host in the
// line grows the untapper's yield exactly as it grows the host's -- the board-time lanes under-counted it (Jumbo T3
// [Wild Growth, Jumbo Cactuar, Arbor Elf]: 7 G modelled, 10 real). When host `h`'s bonus after the arrival COVERS the
// untapper's modelled class (every colour at least as many units), the untapper gains the difference as an arrival
// at `time` (a tap-window choice, as for the host): its re-tap of `h` from then on yields exactly h's units. A host
// that does not cover it, an any-colour bonus or a multi-class untapper is left alone (an under-count: sound).
void UntapperGrowth(const GameState& s, LineModel& m, int h, int time)
{
    static const bool s_on = EnvOn("MTG_RESOURCE_UNTAPPER_GROWTH", true);   // =0: board-time untapper lanes (pre-session 6)
    if (!s_on) { return; }
    const Source& host = m.srcs[static_cast<std::size_t>(h)];
    if (!host.land || host.land_def == nullptr || host.kind != SrcKind::Plain) { return; }
    std::array<int, 6> hb{ 0, 0, 0, 0, 0, 0 };
    auto add = [&](const Lane& l)
    {
        if (l.role == 0) { return true; }                        // the host's own unit (the untapper's own lane)
        if (Popcount(l.mask) != 1) { return false; }             // any-colour / multi-colour bonus: not modelled
        hb[static_cast<std::size_t>(LowestColour(l.mask))] += l.cap;
        return true;
    };
    for (const Lane& l : host.lanes) { if (!add(l)) { return; } }
    for (const AuraArrival& a : host.auras) { for (const Lane& l : a.bonus) { if (!add(l)) { return; } } }
    for (Source& u : m.srcs)
    {
        if (u.untap_sub.empty() || u.untap_best[0] < 0 || u.lanes.empty() || &u == &host) { continue; }
        const Permanent* now = CurrentLand(s, host);
        if (now != nullptr ? !LandHasSubtypeNow(s, *now, u.untap_sub)
                           : !CardHasSubtype(host.land_def->card, u.untap_sub)) { continue; }
        bool covers = true, more = false;
        for (std::size_t c = 0; c < 6; ++c) { if (hb[c] < u.untap_best[c]) { covers = false; } if (hb[c] > u.untap_best[c]) { more = true; } }
        if (!covers || !more) { continue; }
        AuraArrival arr;
        arr.time = time;
        for (std::size_t c = 0; c < 6; ++c)
        {
            if (hb[c] == u.untap_best[c]) { continue; }
            Lane l; l.mask = Bit(static_cast<int>(c)); l.cap = hb[c] - u.untap_best[c]; l.role = -1; l.snow = u.lanes[0].snow;
            arr.bonus.push_back(l);
        }
        u.untap_best = hb;
        u.auras.push_back(arr);
    }
}

// A land Aura cast at `pos` onto its pinned host.
void EffectOfLandAura(const GameState& s, const Step& st, int pos, LineModel& m)
{
    const CardParams& q = st.def->params;
    const int host = st.pins.aura_host;
    int h = FindSrc(m, host);
    if (h < 0) { for (std::size_t i = 0; i < m.srcs.size(); ++i) { if (m.srcs[i].num < 0 && m.srcs[i].cert_num == host && host != 0) { h = static_cast<int>(i); } } }
    if (h < 0)
    {
        // A land played in this line has a synthetic number; the plan pins the real one. Match an in-line land by
        // being the only one (one land drop per turn).
        for (std::size_t i = 0; i < m.srcs.size(); ++i) { if (m.srcs[i].num <= -1000) { h = static_cast<int>(i); } }
        if (h < 0) { return; }   // host tapped, absent or not a source: the Aura adds nothing this phase
    }
    AuraArrival arr;
    arr.time = TAfter(pos);
    Lane l;
    l.cap = q.land_aura_extra_mana;
    if (q.etb_choose_color)
    {
        // Utopia Sprawl: the plan's pinned colour, nothing more. Unpinned (a site's synthetic plan, a playout), the
        // engine takes the provider's pick as the Aura enters (EnterBattlefield's ETB colour route): read it here off
        // the query's board (the provider reads the board, not the line's prefix).
        int c = st.pins.chosen_colour;
        bool in_menu = false;
        for (Color mc : q.land_aura_produces) { if (static_cast<int>(mc) == c) { in_menu = true; } }
        if (!in_menu) { c = ResolveProvider(s).EtbChosenColor(s, s.active_player_index, *st.def); }
        if (c < 0 || c > 4) { m.hard_unmodeled = "land Aura colour not resolvable"; return; }
        l.mask = Bit(c);
        l.role = -1;
    }
    else if (q.land_aura_produces.empty())
    {
        l.mask = kAnyColour;
        int any = m.srcs[static_cast<std::size_t>(h)].any_auras_now;
        for (const AuraArrival& a : m.srcs[static_cast<std::size_t>(h)].auras) { for (const Lane& b : a.bonus) { if (b.role > 0) { ++any; } } }
        l.role = any + 1;
    }
    else { l.mask = MaskOf(q.land_aura_produces); l.role = -1; }
    if (!m.srcs[static_cast<std::size_t>(h)].lanes.empty()) { l.snow = m.srcs[static_cast<std::size_t>(h)].lanes[0].snow; }
    arr.bonus.push_back(l);
    m.srcs[static_cast<std::size_t>(h)].auras.push_back(arr);
    m.enabler_effect[pos] = true;
    UntapperGrowth(s, m, h, arr.time);
}

// The same timed yield-arrival used by an Aura, applied to every qualifying land. Existing
// tap-window and untap choices handle its timing; no cast-order search is introduced.
void EffectOfLandTapBonus(const GameState& s, const Step& st, int pos, LineModel& m)
{
    if (!s.deck_has_land_aura || !s.deck_has_land_tap_bonus)
    { m.hard_unmodeled = "land-tap amplifier query lacks its stamped traits"; return; }
    if (st.def->card.HasSupertype(Supertype::Legendary))
    {
        const auto same = [&](const Permanent& p)
        { return p.controller_index == s.active_player_index && p.card.m_name == st.def->card.m_name; };
        if (std::any_of(s.battlefield.begin(), s.battlefield.end(), same)
            || std::any_of(m.land_bonuses.begin(), m.land_bonuses.end(), same))
        { m.hard_unmodeled = "legendary amplifier replacement is not compiled"; return; }
    }
    Permanent a;
    a.card = st.def->card; a.controller_index = s.active_player_index;
    if (st.def->params.etb_choose_color)
    {
        a.chosen_color = st.pins.chosen_colour;
        if (a.chosen_color < 0 || a.chosen_color >= 5)
        { m.hard_unmodeled = "land-tap amplifier requires a pinned colour"; return; }
    }
    const auto& colours = LandTapBonusColorsFor(*st.def, a);
    if (colours.size() != 1) { m.hard_unmodeled = "land-tap amplifier colour unresolved"; return; }
    m.land_bonuses.push_back(a);
    for (std::size_t h = 0; h < m.srcs.size(); ++h)
    {
        Source& host = m.srcs[h];
        if (!host.land || host.land_def == nullptr) { continue; }
        if (CurrentLand(s, host) == nullptr && host.land_def->params.chosen_color_adds_basic_land_type)
        { m.hard_unmodeled = "declared land's chosen type is not bound for its global bonus"; return; }
        if (!LandTapBonusQualifies(s, st.def->params, colours[0], a.controller_index,
                                  s.active_player_index, *host.land_def, CurrentLand(s, host))) { continue; }
        AuraArrival arr; arr.time = TAfter(pos);
        FixedLandBonus(arr.bonus, colours[0], st.def->params.land_tap_bonus, a.card.HasSupertype(Supertype::Snow));
        host.auras.push_back(arr);
        UntapperGrowth(s, m, static_cast<int>(h), arr.time);
    }
    m.enabler_effect[pos] = true;
    // Gauntlet's separate power boost may grow a power-scaled dork; this arrival models mana only.
    if (st.def->params.chosen_color_pump_power > 0)
    {
        for (const Permanent& p : s.battlefield)
        {
            const auto* d = CardDatabase::Instance().LookupCached(p.card);
            if (p.controller_index == s.active_player_index && d != nullptr && d->params.mana_per_own_power)
            { m.soft_unmodeled.push_back("amplifier's power boost of a scaled mana source"); break; }
        }
    }
}

// R15 (MTG_RESOURCE_HASTE_GRANTS, default ON): a creature dork cast in the line taps the turn it arrives when it has
// haste then (CR 302.6) -- its own keyword, a haste lord of the board that covers it (HasHasteFromLords: the engine's
// own hasted-cast credit, TurnSolver's rock_mana), an entrant-haste trigger of the board (Surrak and Goreclaw:
// "whenever another nontoken creature you control enters ... it gains haste"), or such a grant made by an EARLIER step
// of the line (BuildLine records it; the order-free bound counts a grant anywhere in the line). Elves gi 950093 T4
// (the board's Concordant Crossroads: the engine's apply taps the Archdruid cast in the line, legally); Jumbo gi
// 950027 (Surrak and Goreclaw hastes the in-line Arbor Elf / Voyaging Satyr).
bool HasteGrantsOn() { static const bool v = EnvOn("MTG_RESOURCE_HASTE_GRANTS", true); return v; }
void NoteHasteGrant(const CardDefinition& d, LineModel& m)
{
    const CardParams& q = d.params;
    if (q.grants_haste)
    {
        if (q.affects_all_creatures) { m.haste_all = true; }
        for (const std::string& sub : q.subtypes_affected) { m.haste_subtypes.push_back(sub); }
    }
    if (q.other_nontoken_enters_counter_haste > 0) { m.haste_entrants = true; }
}
// The board's part of it (the dork's keyword, a haste lord, an entrant-haste trigger): read off the board, so the step's
// key carries it (StepKey), as it carries the board-count yield of a scaled one.
bool BoardHastesDork(const GameState& s, const CardDefinition& d)
{
    const int a = s.active_player_index;
    if (d.card.HasKeyword(Keyword::Haste)) { return true; }
    if (HasHasteFromLords(d.card, s.battlefield, a)) { return true; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != a || p.def_absent) { continue; }
        const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card);
        if (pd != nullptr && pd->params.other_nontoken_enters_counter_haste > 0) { return true; }
    }
    return false;
}
bool InlineDorkHasted(const GameState& s, const CardDefinition& d, const LineModel& m)
{
    if (!HasteGrantsOn()) { return false; }
    if (m.haste_all || m.haste_entrants) { return true; }
    for (const std::string& sub : m.haste_subtypes)
    { for (const std::string& cs : d.card.m_subtypes) { if (cs == sub) { return true; } } }
    return BoardHastesDork(s, d);
}

// A rock or dork cast at `pos`.
void EffectOfManaPermanent(const GameState& s, const Step& st, int pos, LineModel& m, int cast_number)
{
    const CardDefinition& d = *st.def;
    const CardParams& q = d.params;
    int own = ManaProducedPerTap(d);
    if (d.card.IsCreature())
    {
        // A dork is summoning sick unless the line or the board hastes it (R15). A hasted SCALED dork taps for the
        // board's count plus itself plus the counted creatures cast before it in this order (ScaledDorkEntryYield's
        // lower bound, extended by the line); later growth is not credited (an under-count: Payable stays sound). A
        // life- or power-scaled one is left out (no supply).
        if (q.gy_land_exile_mana || !InlineDorkHasted(s, d, m)) { return; }
        if (IsScaledManaDork(d))
        {
            if (q.mana_per_life_gained || q.mana_per_own_power) { m.soft_unmodeled.push_back("hasted life/power-scaled dork in line: " + d.card.m_name.str()); return; }
            own = ScaledDorkEntryYield(s, s.active_player_index, d);
            for (const auto& lc : m.line_creatures) { if (lc.first != pos && ScaledDorkCountsCard(*lc.second, q)) { ++own; } }
        }
    }
    if (q.enters_tapped || q.etb_choose_color) { return; }
    Source src;
    src.num = -2000 - pos;
    src.cert_num = cast_number;
    src.name = d.card.m_name.str();
    src.avail = TAfter(pos);
    std::string why;
    if (q.is_filter || q.ramp_filter || q.any_color_filter)   // a Signet / Astrolabe cast in the line: the filter mechanic
    {
        FilterShape(q, d.card.HasSupertype(Supertype::Snow), src);
        m.srcs.push_back(src);
        m.enabler_effect[pos] = true;
        return;
    }
    if (q.sac_for_mana_amount > 0) { m.soft_unmodeled.push_back("in-line sacrifice rock not built: " + src.name); return; }
    if (d.card.IsCreature() && !q.mana_requires_land_subtype.empty())   // a hasted in-line untapper (Arbor Elf): R15
    {
        Permanent u; u.card = d.card; u.controller_index = s.active_player_index;
        if (!UntapperLanes(s, u, d, d.card.HasSupertype(Supertype::Snow), src.lanes, why)) { m.soft_unmodeled.push_back(why); return; }
        if (!why.empty()) { m.soft_unmodeled.push_back(why); }
        if (src.lanes.empty()) { return; }
        src.creature = true;
        BindUntapperBaseline(s, u, d, src);
        m.srcs.push_back(src);
        for (std::size_t h = 0; h < m.srcs.size(); ++h)
        { if (m.srcs[h].land) { UntapperGrowth(s, m, static_cast<int>(h), TAfter(pos)); } }
        m.enabler_effect[pos] = true;
        return;
    }
    if (!PlainLanes(d, MaskOf(q.produces), own, src.lanes, why)) { m.soft_unmodeled.push_back(why); return; }
    m.srcs.push_back(src);
    m.enabler_effect[pos] = true;
}

void EffectOfRitual(const Step& st, int pos, LineModel& m)
{
    const CardParams& q = st.def->params;
    if (q.ritual_float_gy_self_bonus) { m.soft_unmodeled.push_back("ritual graveyard bonus: " + st.def->card.m_name.str()); }
    Source src;
    src.kind = SrcKind::Float;
    src.name = st.def->card.m_name.str();
    src.avail = TAfter(pos);
    Lane l;
    l.cap = q.ritual_floating_mana;
    l.mask = q.ritual_float_color.empty() ? kAnyColour : MaskOfLetters(q.ritual_float_color);
    src.lanes.push_back(l);
    m.srcs.push_back(src);
    m.enabler_effect[pos] = true;
}

void EffectOfReducer(const Step& st, int pos, std::vector<Reducer>& reds, LineModel& m)
{
    const CardParams& q = st.def->params;
    if (!q.reduces_spell_color.empty())
    { Reducer r; r.from_time = TAfter(pos); r.colour = MaskOfLetters(q.reduces_spell_color); reds.push_back(r); }
    if (!q.reduces_spell_subtype.empty())
    {
        if (q.reduces_spell_subtype_colorless_only)
        { m.hard_unmodeled = "reducer variant not built: " + st.def->card.m_name.str(); return; }
        Reducer r; r.from_time = TAfter(pos); r.subtype = q.reduces_spell_subtype; r.amount = q.reduces_spell_subtype_amount;
        r.subtype_also = q.reduces_spell_subtype_also;
        r.creature_only = q.reduces_spell_subtype_creature_only;
        reds.push_back(r);
    }
    m.enabler_effect[pos] = true;
}

void EffectOfTreasureMaker(const Step& st, int pos, LineModel& m)
{
    const int count = st.def->params.etb_creates_treasures + st.def->params.creates_treasures;
    for (int i = 0; i < count; ++i)
    {
        Source src;
        src.name = "Treasure Token";
        src.avail = TAfter(pos);
        src.one_shot = true;
        src.num = -3000 - pos * 8 - i;
        Lane l; l.mask = kAnyColour; l.cap = 1;
        src.lanes.push_back(l);
        m.srcs.push_back(src);
    }
    m.enabler_effect[pos] = true;
}

void EffectOfSacForMana(const GameState& s, const Step& st, int pos, LineModel& m)
{
    const int h = FindSrc(m, st.pins.source_id);
    if (h >= 0) { m.srcs.erase(m.srcs.begin() + h); }   // tapped / sacrificed by the action, never a payment source
    const Permanent* p = nullptr;
    for (const Permanent& x : s.battlefield) { if (x.card.m_number == st.pins.source_id) { p = &x; } }
    const CardDefinition* d = p != nullptr ? CardDatabase::Instance().LookupCached(p->card) : st.def;
    if (d == nullptr) { m.hard_unmodeled = "SacForMana source unknown"; return; }
    const CardParams& q = d->params;
    Source src;
    src.kind = SrcKind::Float;
    src.name = d->card.m_name.str();
    src.avail = TAfter(pos);
    Lane l;
    l.cap = std::max(1, q.sac_for_mana_amount);
    if (st.pins.chosen_colour >= 0) { l.mask = Bit(st.pins.chosen_colour); }
    else if (!q.sac_for_mana_color.empty()) { l.mask = MaskOfLetters(q.sac_for_mana_color); }
    else { m.hard_unmodeled = "SacForMana colour not pinned"; return; }
    l.haste = q.sac_for_mana_grants_haste;
    src.lanes.push_back(l);
    src.prepass = true;
    m.srcs.push_back(src);
    m.enabler_effect[pos] = true;
}

// THE SINGLE-EVENT UNTAP mechanic (Peregrine Drake, Cloud of Faeries): N lands may tap again once the creature has
// entered. Pure supply; which lands is the untap-select choice built in BuildLine.
void EffectOfUntapLands(const Step& st, int pos, LineModel& m)
{
    UntapEvent e; e.time = TAfter(pos); e.n = st.def->params.etb_untap_lands;
    m.untaps.push_back(e);
    m.enabler_effect[pos] = true;
}

// THE ACTIVATION mechanic: an activated ability in the line. Its bill is the cost once per activation (Pins::cost is ONE
// activation for the K-count kinds), and its mana effect is one of: untap a pinned creature (Crab Umbra, Staff,
// Seedcradle Witch -- a pinned re-tap), blink a creature (Displacer, Emiel -- an untapper's ETB untaps lands), sacrifice
// a creature as a cost (Birthing Pod -- the victim's supply ends), or a {T} ability of a mana source (the source is
// spent on the ability). Everything else (equip, pump, loyalty, reveal) has no mana effect.
// K > 1 activations are one position: the untaps of activation k cannot pay activation k+1 (a self-funding loop is
// under-approximated, never over-), so each target is re-tapped once.
// The engine's composite investigate operation attempts a Clue crack after creating its token. Price the
// effective bill, including activation reducers; the shared policy reader supplies the mode/library guards.
std::optional<ManaCost> FusedClueBill(const GameState& s, const Step& st)
{
    if (st.action.kind != Action::Kind::ActivatePermAbility
        || st.action.ability_mode != Action::AbilityMode::TapInvestigate) { return std::nullopt; }
    const ManaCost raw = FusedClueCrackCost(s, s.active_player_index);
    if (raw.ManaValue() == 0 && !raw.has_x) { return std::nullopt; }
    const CardDefinition* clue = CardDatabase::Instance().Lookup("Clue Token");
    if (clue == nullptr) { return std::nullopt; }
    return EffectiveActivationCost(s, s.active_player_index, clue->card, raw);
}

void EffectOfActivation(const GameState& s, const Step& st, int pos, LineModel& m, bool order_free)
{
    using K = Action::Kind;
    const Action& a = st.action;
    // THE UNTAP LOOP (ActivateUntap, chosen_x = kUntapLoopToNeed: "loop until the payoff is funded", ApplyUntapLoop).
    // The count is decided at apply time, not a repeat count: the sentinel was billed literally (2^20 x {2}{U}), so
    // every loop line was refused (AA in play, session 5). The loop fires (ApplyUntapAction > 0) iff its FIRST untap
    // activation is paid; every later one is paid out of what the earlier ones banked (the loop's ops are net
    // positive, or the forced pump's bounded count re-paid as it goes). So: ONE activation's bill and ONE re-tap of
    // the target -- an under-count of what the loop banks. It also spends board supply on later activations, so a
    // step AFTER the loop would be priced against supply the loop may have taken: BuildLine refuses to answer
    // (hard Unmodeled) unless the loop is the line's last step (where LineQuery puts trailing activations).
    static const bool s_loop = EnvOn("MTG_RESOURCE_UNTAP_LOOP", true);   // =0: the sentinel billed literally (pre-session 6)
    const bool untap_loop = s_loop && a.kind == K::ActivateUntap && a.chosen_x >= kUntapLoopToNeed;
    const int k = untap_loop ? 1 : std::max(1, st.pins.activations);
    ManaCost bill = st.pins.cost;
    const bool per_activation = a.kind == K::ActivateBlink || a.kind == K::ActivateUntap;
    if (per_activation && k > 1)
    {
        bill.generic *= k; bill.white *= k; bill.blue *= k; bill.black *= k; bill.red *= k; bill.green *= k; bill.colorless *= k;
        if (bill.hybrid_count > 0 || bill.snow_pips > 0) { m.hard_unmodeled = "repeated activation with hybrid / snow pips"; return; }
    }
    AddBill(bill, TPay(pos), pos, false, true, m.demands);
    if (const auto fused = FusedClueBill(s, st))
    {
        // The fully funded operation has two payments, even if a reducer makes the second {0}.
        // The order-free bound omits the conditional bill: a four-mana investigate can bank its Clue.
        // A failed full solve therefore leaves the banked-token case unresolved, never falsely Unpayable.
        if (!order_free)
        {
            AddBill(*fused, TPay(pos), pos, false, true, m.demands);
            m.extra_bills[static_cast<std::size_t>(pos)].push_back(*fused);
            m.refusal_unknown = "automatic Clue crack may be skipped when it cannot be funded";
        }
    }
    const int src_i = FindSrc(m, st.pins.source_id);
    const int vic_i = FindSrc(m, st.pins.victim_id);
    switch (a.kind)
    {
    case K::ActivateUntap:
    {
        const Permanent* outlet = nullptr;
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == st.pins.source_id) { outlet = &p; } }
        const CardDefinition* od = outlet != nullptr ? CardDatabase::Instance().LookupCached(outlet->card) : nullptr;
        if (od != nullptr && od->card.m_name.str() == "Staff of Domination" && k > 1)
        { m.hard_unmodeled = "Staff of Domination self-untap between activations not built"; return; }
        // The Staff's loop interleaves its {1} self-untap and life-gain ops before / between the untaps (its first
        // bill is not one activation): not built.
        if (untap_loop && a.gy_exile_mode == kUntapStaffTarget)
        { m.hard_unmodeled = "Staff of Domination untap loop not built"; return; }
        if (vic_i >= 0) { m.retaps.push_back(Retap{ vic_i, TAfter(pos), 1 }); m.enabler_effect[pos] = true; }
        break;
    }
    case K::ActivateBlink:
    {
        const Permanent* victim = nullptr;
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == st.pins.victim_id) { victim = &p; } }
        const CardDefinition* vd = victim != nullptr ? CardDatabase::Instance().LookupCached(victim->card) : nullptr;
        if (vd == nullptr) { m.hard_unmodeled = "blink target not on the board"; return; }
        if (vd->params.etb_untap_lands > 0)
        { m.untaps.push_back(UntapEvent{ TAfter(pos), vd->params.etb_untap_lands }); m.enabler_effect[pos] = true; }
        // The blinked creature returns as a new, summoning-sick object: its mana is gone from here on.
        if (vic_i >= 0) { m.srcs[static_cast<std::size_t>(vic_i)].until = std::min(m.srcs[static_cast<std::size_t>(vic_i)].until, TPay(pos)); }
        if (vd->params.etb_creates_treasures > 0 || vd->params.ritual_floating_mana > 0) { m.soft_unmodeled.push_back("blink of a mana-making ETB: " + vd->card.m_name.str()); }
        break;
    }
    case K::ActivatePod:
        if (vic_i >= 0) { m.srcs[static_cast<std::size_t>(vic_i)].until = std::min(m.srcs[static_cast<std::size_t>(vic_i)].until, TPay(pos)); }
        break;
    case K::Equip: case K::ActivatePump: case K::ActivateLoyalty: case K::ActivateRevealTop: case K::AttachAllEquipment:
        break;
    default:
        // A {T} ability of a mana source spends the source's tap on the ability.
        if (src_i >= 0) { m.srcs[static_cast<std::size_t>(src_i)].until = -1; }
        break;
    }
}

void EffectOfHandCycle(const GameState& s, const Step& st, int pos, LineModel& m,
                       std::vector<const Card*>& declared_hand)
{
    if (!IsCycleSeed(st.action) || st.action.dig_sacrifice || st.def == nullptr
        || !st.def->params.cycling_cost.has_value())
    { m.hard_unmodeled = "cycling source/dispatch is not a declared hand seed"; return; }
    if (m.hand_cycle_seen)
    { m.hard_unmodeled = "multiple hand cycling seeds need separate apply sections"; return; }
    m.hand_cycle_seen = true;
    if (st.def->params.cycling_life_cost > 0)
    { m.hard_unmodeled = "cycling needs an ordered life-cost budget"; return; }
    if (st.action.seed_pay_split != 0)
    { m.hard_unmodeled = "cycling payment split has a pre-payment reserve guard"; return; }
    const auto card = std::find_if(declared_hand.begin(), declared_hand.end(), [&](const Card* c)
    { return c->m_name == st.action.card_name && !c->m_is_staged; });
    if (card == declared_hand.end())
    { m.hard_unmodeled = "cycling card is not in the declared unstaged hand"; return; }
    declared_hand.erase(card);
    ManaCost bill = EffectiveCyclingCostFor(s, *st.def);
    bill.generic = std::max(0, bill.generic - m.cycling_discount);
    m.pay_bills[static_cast<std::size_t>(pos)] = bill;
    m.native_bills = true;
    m.pays[static_cast<std::size_t>(pos)] = 1; // even a discounted {0} cycle calls the payer
    AddBill(bill, TPay(pos), pos, false, true, m.demands);
}

// The in-line effects NOT modelled yet. "hard": the line cannot be answered. "soft": an effect that can only ADD
// supply, so a line payable without it is still payable (the certificate does not use it).
void CastUnmodeled(const GameState& s, const Step& st, int pos, LineModel& m)
{
    const CardParams& q = st.def->params;
    const std::string nm = st.def->card.m_name.str();
    auto omitted = [&](const std::string& why)
    {
        m.soft_unmodeled.push_back(why); ++m.omitted_supply_notes; m.enabler_effect[pos] = true;
    };
    // The base spell's Treasure is modelled above. A copy effect may create more; that extra supply remains soft.
    if (q.creates_treasures > 0 && q.solo_target_trick)
    { omitted("possible copied treasure trigger: " + nm); }
    if (q.untap_x_mana_sources) { omitted("untap ritual: " + nm); }
    if (q.cost_less_per_basic_land_type > 0 || q.cost_less_controlled_dragon_mv || q.cost_less_per_life_below_start)
    { if (pos > 0) { m.hard_unmodeled = "dynamic cost after earlier steps: " + nm; } }
    (void)s; (void)pos;
}

// THE SCALER-GROWTH mechanic (Priest of Titania, Elvish Archdruid, Marwyn): a cast that raises what a scaled dork on the
// board makes per tap is a YIELD ARRIVAL on that dork, exactly like a land Aura arriving on its host: the dork taps
// before or after each growth -- the same aura-window choice, no second mechanism.
void EffectOfScalerGrowth(const GameState& s, const Step& st, int pos, LineModel& m)
{
    // Life gained by this cast (ApplyCastLifegain's base amount: the ferocious / landfall upgrades are not credited,
    // an under-count, so Payable stays sound; an opponent-targeted gain is no gain).
    const CardParams& cp = st.def->params;
    const int gain = (cp.cast_lifegain > 0 && !cp.solo_target_trick && (st.def->card.IsInstant() || st.def->card.IsSorcery())
                      && !(cp.cast_lifegain_target_player && st.action.player_target == 1)) ? cp.cast_lifegain : 0;
    const int life0 = s.players[static_cast<std::size_t>(s.active_player_index)].life_gained_this_turn + m.life_line;
    m.life_line += gain;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.tapped) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !IsScaledManaDork(*d)) { continue; }
        const bool life = d->params.mana_per_life_gained;
        if (life ? gain == 0 : !CastGrowsScaledDork(*d, p, *st.def)) { continue; }
        const int h = FindSrc(m, p.card.m_number);
        if (h < 0 || m.srcs[static_cast<std::size_t>(h)].lanes.empty()) { continue; }   // sick or not a source now
        const CardParams& q = d->params;
        int grow = 1;                                            // a subtype-counting dork: one more creature
        if (life) { grow = std::max(1, life0 + gain) - std::max(1, life0); }   // X = life gained, floored at 1
        else if (q.mana_per_own_power)
        { grow = st.def->card.IsCreature() && q.own_creature_enters_self_counters > 0 ? q.own_creature_enters_self_counters : std::max(1, st.def->params.power_bonus); }
        if (grow <= 0) { continue; }
        AuraArrival arr;
        arr.time = TAfter(pos);
        Lane l = m.srcs[static_cast<std::size_t>(h)].lanes[0];
        l.cap = grow; l.role = -1; l.alt = 0;
        arr.bonus.push_back(l);
        m.srcs[static_cast<std::size_t>(h)].auras.push_back(arr);
        m.enabler_effect[pos] = true;
    }
}

bool MatchesReducer(const Reducer& r, const CardDefinition& d)
{
    if (r.colour != 0)
    {
        const ManaCost& c = d.card.m_mana_cost;
        const int col[5] = { c.white, c.blue, c.black, c.red, c.green };
        for (int k = 0; k < 5; ++k) { if ((r.colour & Bit(k)) && col[k] > 0) { return true; } }
        return false;
    }
    if (r.creature_only && !d.card.IsCreature()) { return false; }
    // One reducer, one discount even when both types match: the canonical payer's OR rule.
    return CardHasSubtype(d.card, r.subtype)
        || (!r.subtype_also.empty() && CardHasSubtype(d.card, r.subtype_also));
}

// ---- the solver ----------------------------------------------------------------------------------------
// THE KEY HASH of the model's exact string-keyed caches (the memo, the board parts, augment's part / candidate caches;
// cpu-cut 2026-12-17). Every lookup still compares the WHOLE key on a hash match (std::unordered_map's own equality), so
// a collision costs a compare, never a wrong answer, and no reader iterates these maps in an order that matters (each is
// only found / emplaced / cleared). Two costs of std::hash<std::string> go: (1) it hashes 8 bytes per serial step, and
// these keys run to a kilobyte or more; this one takes 32 bytes per step through two independent 64x64->128 multiplies;
// (2) libstdc++ treats std::hash<std::string> as a SLOW hash, so a table of at most 20 entries is searched by a linear
// scan comparing whole keys (augment's per-part candidate table, the walk widening's hottest lookup). A user hasher is
// "fast", which turns that scan off. operator() is deliberately NOT noexcept: that keeps each node's hash cached (no
// rehash of a long key while walking a bucket, the same node layout kNodeBytes prices).
struct KeyHash
{
    static std::uint64_t Mum(std::uint64_t a, std::uint64_t b)
    {
#if defined(__SIZEOF_INT128__)
        const unsigned __int128 r = static_cast<unsigned __int128>(a) * b;
        return static_cast<std::uint64_t>(r) ^ static_cast<std::uint64_t>(r >> 64);
#else
        const std::uint64_t al = a & 0xffffffffULL, ah = a >> 32, bl = b & 0xffffffffULL, bh = b >> 32;
        const std::uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
        const std::uint64_t mid = (ll >> 32) + (lh & 0xffffffffULL) + (hl & 0xffffffffULL);
        const std::uint64_t lo = (ll & 0xffffffffULL) | (mid << 32);
        const std::uint64_t hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
        return lo ^ hi;
#endif
    }
    static std::uint64_t Rd8(const unsigned char* p) { std::uint64_t w; std::memcpy(&w, p, 8); return w; }
    static std::uint64_t Rd4(const unsigned char* p) { std::uint32_t w; std::memcpy(&w, p, 4); return w; }
    std::size_t operator()(const std::string& s) const   // NOT noexcept (see above)
    {
        constexpr std::uint64_t k0 = 0xa0761d6478bd642fULL, k1 = 0xe7037ed1a0b428dbULL, k2 = 0x8ebc6af09c88c6e3ULL;
        const unsigned char* p = reinterpret_cast<const unsigned char*>(s.data());
        std::size_t n = s.size();
        std::uint64_t h = k0 ^ static_cast<std::uint64_t>(n), g = h;
        while (n > 32)
        {
            h = Mum(Rd8(p) ^ k1, Rd8(p + 8) ^ h);
            g = Mum(Rd8(p + 16) ^ k2, Rd8(p + 24) ^ g);
            p += 32; n -= 32;
        }
        h ^= g;
        while (n > 16) { h = Mum(Rd8(p) ^ k1, Rd8(p + 8) ^ h); p += 16; n -= 16; }
        std::uint64_t a = 0, b = 0;
        if (n >= 8) { a = Rd8(p); b = Rd8(p + n - 8); }
        else if (n >= 4) { a = Rd4(p); b = Rd4(p + n - 4); }
        else if (n > 0) { a = (static_cast<std::uint64_t>(p[0]) << 16) | (static_cast<std::uint64_t>(p[n >> 1]) << 8) | p[n - 1]; }
        return static_cast<std::size_t>(Mum(k1 ^ static_cast<std::uint64_t>(s.size()), Mum(a ^ k1, b ^ h)));
    }
};
template <class V> using KeyMap = std::unordered_map<std::string, V, KeyHash>;

struct AugPartCache;
struct BoardModel
{
    std::vector<Source> srcs;
    std::vector<std::string> soft;
    std::string hard;
    std::vector<char> land_enters_tapped;   // per step (line facts read off the board: part of the key)
    bool wild_float = false;                // the floating pool holds wild units
    SacPayOutlet fodder_outlet;
    std::string key;
    std::size_t board_key_size = 0; // prefix retained when the whole-line key is appended
    // Augment's cross-scope entry for `key` (t_aug_parts), remembered on the board-part cache entry so AugBuild need
    // not hash `key` again on every enumeration (cut 1(a), cpu-cut 2026-12-17). Valid only while aug_gen == t_aug_gen:
    // t_aug_parts loses entries only when it is cleared, and every clear bumps the generation. Read only through the
    // cache entry BoardPart returns; a copy's value is never read.
    mutable AugPartCache* aug_pc = nullptr;
    mutable std::uint64_t aug_gen = 0;
};

void KeyInt(std::string& k, long long v) { k.append(reinterpret_cast<const char*>(&v), sizeof v); }
void KeyStr(std::string& k, const std::string& s) { KeyInt(k, static_cast<long long>(s.size())); k += s; }
// A batched KeyInt / KeyStr writer (cpu-cut 2026-12-17): the same bytes in the same order as the calls it replaces,
// with one string append per up to 32 integers instead of one each (an append is an out-of-line library call plus a
// memcpy call; the board fingerprint and the step fragment write dozens of integers per call). Flush before anything
// else touches `k`; the destructor flushes the rest.
struct KeyW
{
    std::string& k;
    long long b[32];
    int n = 0;
    explicit KeyW(std::string& s) : k(s) {}
    KeyW(const KeyW&) = delete;
    KeyW& operator=(const KeyW&) = delete;
    ~KeyW() { Flush(); }
    void Flush() { if (n > 0) { k.append(reinterpret_cast<const char*>(b), static_cast<std::size_t>(n) * sizeof(long long)); n = 0; } }
    void I(long long v) { if (n == 32) { Flush(); } b[n++] = v; }
    void S(const std::string& s) { I(static_cast<long long>(s.size())); Flush(); k += s; }
};
void KeyLanes(std::string& k, const std::vector<Lane>& ls)
{
    KeyInt(k, static_cast<long long>(ls.size()));
    for (const Lane& l : ls) { KeyInt(k, l.mask | (l.cap << 8) | (l.creature_only << 16) | (l.snow << 17) | (l.haste << 18) | ((l.role & 63) << 20) | (l.alt << 26) | (static_cast<int>(l.wild) << 30)); KeyInt(k, l.cost); KeyInt(k, l.subtype); }
}
void KeyLanes(KeyW& k, const std::vector<Lane>& ls)
{
    k.I(static_cast<long long>(ls.size()));
    for (const Lane& l : ls) { k.I(l.mask | (l.cap << 8) | (l.creature_only << 16) | (l.snow << 17) | (l.haste << 18) | ((l.role & 63) << 20) | (l.alt << 26) | (static_cast<int>(l.wild) << 30)); k.I(l.cost); k.I(l.subtype); }
}

BoardModel BuildBoardPart(const LineQuery& q)
{
    BoardModel bm;
    const GameState& s = *q.board;
    const int a = s.active_player_index;
    bm.fodder_outlet = LiveSacPayOutlet(s, a);
    if (a != q.controller) { bm.hard = "query controller is not the active player"; }
    bm.srcs.reserve(s.battlefield.size() + 2);
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != a) { continue; }
        if (std::find(q.keep_untapped.begin(), q.keep_untapped.end(), p.card.m_number) != q.keep_untapped.end()) { continue; }
        Source src;
        std::string why;
        if (FodderSourceOf(s, p, bm.fodder_outlet, src, &why))
        { bm.srcs.push_back(std::move(src)); continue; }
        if (!why.empty()) { bm.soft.push_back(why); why.clear(); }
        if (p.tapped)
        {
            // An initially tapped source is inactive until a declared untap returns it.
            Permanent u = p; u.tapped = false;
            if (!BoardSourceOf(s, u, src, why) || src.kind != SrcKind::Plain || src.lanes.empty()) { continue; }
            if (!why.empty()) { bm.soft.push_back(why); }
            src.tapped_now = true;
            bm.srcs.push_back(std::move(src));
            continue;
        }
        if (!BoardSourceOf(s, p, src, why)) { bm.soft.push_back(why); continue; }
        if (!why.empty()) { bm.soft.push_back(why); }
        if (src.lanes.empty() && src.fed_out.empty()) { continue; }
        bm.srcs.push_back(std::move(src));
    }
    // The floating pool.
    {
        const ManaPool& f = s.floating_mana;
        const int col[6] = { f.white, f.blue, f.black, f.red, f.green, f.colorless };
        for (int c = 0; c < 6; ++c)
        {
            if (col[c] <= 0) { continue; }
            Source src; src.kind = SrcKind::Float; src.name = "float"; Lane l; l.mask = Bit(c); l.cap = col[c];
            if (c == 5 && s.floating_haste_c > 0) { Lane h = l; h.cap = std::min(col[c], s.floating_haste_c); h.haste = true; l.cap -= h.cap; if (h.cap > 0) { src.lanes.push_back(h); } }
            if (l.cap > 0) { src.lanes.push_back(l); }
            bm.srcs.push_back(src);
        }
        if (f.wild > 0)
        {
            // WILD floating units (a multi-colour tap floated earlier): any one colour or generic each. The certificate's
            // stash is typed and cannot hold one back, so a line with more than one payment answers Unmodeled (BuildLine).
            Source src; src.kind = SrcKind::Float; src.name = "float"; Lane l; l.mask = kAnyColour; l.cap = f.wild; l.wild = true;
            src.lanes.push_back(l);
            bm.srcs.push_back(src);
            bm.wild_float = true;
        }
        const ManaPool& cf = s.floating_creature_mana;
        if (cf.Total() > 0) { bm.soft.push_back("creature-only floating mana"); }
        if (s.floating_bigspell_mana.Total() > 0) { bm.soft.push_back("big-spell floating mana"); }
    }
    for (const Permanent& p : s.battlefield)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.land_tap_bonus > 0 && LandTapBonusColorsFor(*d, p).size() != 1)
        { bm.hard = "land-tap amplifier colour unresolved: " + d->card.m_name.str(); }
    }
    // The board part of the key.
    {
    KeyW kw(bm.key);   // batched (cpu-cut); flushed when this block ends, before board_key_size reads the key
    kw.I(static_cast<long long>(s.phase == Phase::PreCombatMain));
    kw.I(bm.fodder_outlet.source_id);
    kw.S(bm.fodder_outlet.valid() ? bm.fodder_outlet.def->card.m_name.str() : "");
    if (bm.fodder_outlet.valid())
    { kw.I(g_pay_sac_victim); kw.I(g_pay_sac_spare[0]); kw.I(g_pay_sac_spare[1]); }
    kw.S(bm.hard);
    // Existing amplifiers can affect a later land even when no current source qualifies.
    kw.I(s.deck_has_land_aura | (s.deck_has_land_tap_bonus << 1));
    kw.I(s.ActivePlayer().swamp_bbbb_emblem);
    for (const Permanent& p : s.battlefield)
    {
        const auto* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || d->params.land_tap_bonus <= 0) { continue; }
        kw.S(p.card.m_name.str()); kw.I(p.controller_index); kw.I(p.chosen_color);
        kw.I(p.card.HasSupertype(Supertype::Snow));
    }
    kw.I(-12);
    kw.I(static_cast<long long>(bm.soft.size()));
    for (const std::string& w : bm.soft) { kw.S(w); }
    // The energy on hand is the shared cap of every `energy_pool` face (RunFlow); the lanes do not show it, so the memo
    // key must (two boards that differ only in energy answer differently).
    kw.I(s.players[static_cast<std::size_t>(s.active_player_index)].energy_counters);
    // Likewise the life gained this turn when a life-scaled dork is ours: its in-line growth reads it (EffectOfScalerGrowth:
    // max(1, life0 + gain) - max(1, life0)), and its lanes do not show 0 vs 1 (both cap 1). Session 7 found the gap with
    // MTG_AUGMENT_PREFILTER_CHECK (AA gi 9 T6: a line priced off another board's life total).
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.mana_per_life_gained)
        { kw.I(-3); kw.I(s.players[static_cast<std::size_t>(s.active_player_index)].life_gained_this_turn); break; }
    }
    for (const Source& src : bm.srcs)
    {
        kw.I(src.num); kw.S(src.name);
        kw.I(static_cast<int>(src.kind) | (src.attacker << 4) | (src.one_shot << 5) | (src.creature << 6) | (src.free_c << 7) | (src.fixed_out << 8) | (src.land << 9) | (src.tapped_now << 10) | (src.fodder << 11) | (src.outlet_body << 12));
        kw.I(src.feed_mask | (src.feed_amt << 8) | (src.any_auras_now << 16));
        KeyLanes(kw, src.lanes); KeyLanes(kw, src.fed_out);
        if (src.scaled)
        {
            kw.I(src.scaled_type);
            for (int yield : src.profiles.front().yield) { kw.I(yield); }
        }
    }
    }
    bm.board_key_size = bm.key.size();
    return bm;
}

// THE BOARD-PART CACHE: a site asks about many lines on ONE board (the gate's subsets, the walk's prefixes), and the
// board part (every source's lanes, via the hand-tap offer) dominates a small query's cost. It is reused while a cheap
// fingerprint of what BoardSourceOf reads is unchanged: the board object, phase, active player, keeps, each
// permanent's number / controller / tapped / sickness / attachment / chosen colour / counters, and the floating pools.
// MTG_RESOURCE_BOARD_CHECK=1 (default off) rebuilds every hit and reports a mismatch (the fingerprint's validation).
// Written into `k` (cleared first): BoardPart reuses one per-thread buffer, so a call allocates nothing (cpu-cut).
void BoardFingerprintInto(const LineQuery& q, std::string& k)
{
    const GameState& s = *q.board;
    k.clear();
    k.reserve(128 + 64 * s.battlefield.size());   // cpu1043: one allocation (each permanent appends ~6-9 KeyInts)
    KeyW w(k);   // flushed by its destructor at the end
    w.I(reinterpret_cast<long long>(&s));
    w.I(static_cast<int>(s.phase) | (s.active_player_index << 8) | (q.controller << 16));
    w.I(s.turn_number);
    w.I(s.deck_has_islandize);
    w.I(s.deck_has_land_ability_loss);
    w.I(s.deck_has_land_aura | (s.deck_has_land_tap_bonus << 1));
    w.I(s.ActivePlayer().swamp_bbbb_emblem);
    // Outlet legality also reads hand-held death payoffs and temporary payer gates, not just mana sources.
    const SacPayOutlet outlet = LiveSacPayOutlet(s, s.active_player_index);
    w.I(outlet.source_id);
    w.S(outlet.valid() ? outlet.def->card.m_name.str() : "");
    if (outlet.valid())
    { w.I(g_pay_sac_victim); w.I(g_pay_sac_spare[0]); w.I(g_pay_sac_spare[1]); }
    w.I(static_cast<long long>(q.keep_untapped.size()));
    for (int n : q.keep_untapped) { w.I(n); }
    w.I(static_cast<long long>(s.battlefield.size()));
    bool fuel_keyed = false;
    for (const Permanent& p : s.battlefield)
    {
        const auto* def = CardDatabase::Instance().LookupCached(p.card);
        w.I(p.card.m_number);
        w.I(reinterpret_cast<long long>(&p.card.m_name.str()));   // the interned name (a test board reuses numbers)
        // Moving haste Equipment changes tap permission without changing either permanent's other fields.
        const auto equipped = static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.equipped_to));
        w.I(static_cast<long long>(p.temp_haste | (p.is_animated << 1) | (p.pay_sac_eaten << 2) | (p.is_token << 3) | (p.def_absent << 4)
                  | (p.gained_control_this_turn << 5) | (p.card.IsLand() << 6)
                  | (p.card.HasSupertype(Supertype::Snow) << 7) | (p.mana_tap_mark << 8) | (p.mana_flex << 16)
                  | (p.cond_haste << 24) | (equipped << 32)));
        w.I(p.controller_index | (p.tapped << 4) | (p.entered_this_turn << 5) | ((p.chosen_color + 1) << 8) | (static_cast<long long>(p.aura_attached_to) << 16));
        w.I(static_cast<long long>(p.counters.size()) | (static_cast<long long>(p.chosen_subtype_id) << 32));
        for (const auto& c : p.counters) { w.I(static_cast<int>(c.type) | (c.count << 8)); }
        if (s.deck_has_islandize) { w.I(p.islandize_target); }
        // These source counters are stored separately from CounterList. Losing
        // Tendo's last charge removes coloured faces while leaving its {C} tap.
        if (def != nullptr && (def->params.enters_with_mana_counters > 0 || def->params.storage_land))
        {
            const auto charge = static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.charge_counters));
            const auto storage = static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.storage_counters));
            w.I(static_cast<long long>(charge | (storage << 32)));
        }
        // A graveyard-only change can add or remove Deathrite's hand-tap offer.
        // Key the canonical fuel count once, including name-only zone cards.
        if (!fuel_keyed && p.controller_index == s.active_player_index
            && def != nullptr && def->params.gy_land_exile_mana)
        {
            w.I(-4); w.I(GraveyardLandFuel(s, s.active_player_index));
            fuel_keyed = true;
        }
        // A temporary pump can change Marwyn's tap without changing any of
        // the fields above. Reuse the same live yield as source compilation.
        if (p.controller_index == s.active_player_index && def != nullptr && def->params.mana_per_own_power)
        { w.I(ScaledDorkCount(s, s.active_player_index, *def)); }
        if (p.card.IsLand())
        {
            const bool scaled = def != nullptr && IsScaledManaLand(*def);
            w.I(scaled);
            if (scaled)
            {
                // Counter inputs include live card types/costs, linked Island
                // effects, and temporary entrant credit. Reuse the canonical
                // profile instead of maintaining another list of those inputs.
                w.I(ScaledEntrantCreditArmed());
                for (int yield : ScaledProfileOf(s, p)) { w.I(yield); }
            }
        }
    }
    const ManaPool& f = s.floating_mana;
    w.I(f.white | (f.blue << 8) | (f.black << 16) | (static_cast<long long>(f.red) << 24) | (static_cast<long long>(f.green) << 32) | (static_cast<long long>(f.colorless) << 40) | (static_cast<long long>(f.wild) << 48));
    w.I(s.floating_haste_c | (s.floating_creature_mana.Total() << 8) | (s.floating_bigspell_mana.Total() << 16));
    w.I(s.players[static_cast<std::size_t>(s.active_player_index)].life_gained_this_turn);   // life-scaled dorks
    w.I(s.players[static_cast<std::size_t>(s.active_player_index)].energy_counters);         // energy faces
}
std::string BoardFingerprint(const LineQuery& q) { std::string k; BoardFingerprintInto(q, k); return k; }
// Several boards, each under its own fingerprint: the walk widening and the gate alternate between a scope's board and
// its nested scopes' boards, and a single slot rebuilt the outer board on every return (Gods: three in four of the
// widening's board-part rebuilds were a fingerprint already built this game). Same key, same exactness argument as one
// slot; a returned reference stays valid until the next BoardPart call, as before.
thread_local std::string t_board_fp;                         // the current part's fingerprint
thread_local const BoardModel* t_board_cur = nullptr;        // the current part (an entry of t_board_parts)
thread_local KeyMap<BoardModel> t_board_parts;
constexpr std::size_t kBoardPartsMax = 1024;
thread_local long long t_board_hits = 0, t_board_misses = 0;

// The board part (cached, see above): every source, the soft / hard notes and the board half of the key.
const BoardModel& BoardPart(const LineQuery& q)
{
    static const bool check = EnvOn("MTG_RESOURCE_BOARD_CHECK");
    // The fingerprint goes into one per-thread buffer (was a fresh string per call). The miss path copies it into its
    // own key before building: BuildBoardPart is not known never to reach BoardPart, which would reuse the buffer.
    thread_local std::string t_fp_buf;
    std::string& fp = t_fp_buf;
    BoardFingerprintInto(q, fp);
    bool hit = true;
    if (t_board_cur == nullptr || fp != t_board_fp)
    {
        auto it = t_board_parts.find(fp);
        if (it == t_board_parts.end())
        {
            hit = false;
            std::string key = fp;
            if (t_board_parts.size() >= kBoardPartsMax) { t_board_parts.clear(); }
            it = t_board_parts.emplace(std::move(key), BuildBoardPart(q)).first;
            t_board_fp = it->first;
        }
        else { t_board_fp.swap(fp); }
        t_board_cur = &it->second;
    }
    if (hit)
    {
        ++t_board_hits;
        const BoardModel& bm = *t_board_cur;
        if (check)
        {
            const BoardModel fresh = BuildBoardPart(q);
            if (fresh.key != bm.key)
            {
                std::string d;
                const std::size_t n = std::max(fresh.srcs.size(), bm.srcs.size());
                for (std::size_t i = 0; i < n; ++i)
                {
                    const Source* a = i < fresh.srcs.size() ? &fresh.srcs[i] : nullptr;
                    const Source* b = i < bm.srcs.size() ? &bm.srcs[i] : nullptr;
                    std::string ka, kb;
                    if (a != nullptr) { KeyLanes(ka, a->lanes); KeyInt(ka, a->attacker | (a->tapped_now << 1)); }
                    if (b != nullptr) { KeyLanes(kb, b->lanes); KeyInt(kb, b->attacker | (b->tapped_now << 1)); }
                    if (ka != kb || a == nullptr || b == nullptr || a->num != b->num)
                    { d += " [" + (a ? a->name + "#" + std::to_string(a->num) : "-") + " vs " + (b ? b->name + "#" + std::to_string(b->num) : "-") + "]"; }
                }
                if (fresh.soft != bm.soft) { d += " soft"; }
                if (fresh.hard != bm.hard) { d += " hard"; }
                std::fprintf(stderr, "[resource] BOARD-CHECK MISMATCH T%d site=%s%s\n", q.board->turn_number, q.site.c_str(), d.c_str());
            }
        }
    }
    else { ++t_board_misses; }
    return *t_board_cur;
}

// One step's fact (LineFacts, below): 1 = a land step that enters tapped.
char StepEntersTapped(const GameState& s, const Step& st)
{
    if (st.kind != StepKind::Land || st.def == nullptr) { return 0; }
    const CardDefinition* ld = st.pins.fetch_target.empty() ? st.def : CardDatabase::Instance().Lookup(st.pins.fetch_target);
    if (ld == nullptr) { return 0; }
    // The generic predicate prices the ordinary entry. A declared rad
    // mode additionally chooses to enter tapped; it cannot supply mana
    // until an untap. Blood Sun removes that optional replacement.
    const bool chosen_tapped = st.pins.rad_mode > 0 && ld->params.etb_optional_tapped_rad > 0
        && !LandNonManaAbilitiesSuppressed(s);
    return chosen_tapped || LandWouldEnterTapped(s, *ld) ? 1 : 0;
}
// The line facts read off the board (a land step's enters-tapped bit) and the line half of the key.
void LineFacts(const LineQuery& q, std::vector<char>& let)
{
    const GameState& s = *q.board;
    let.assign(q.steps.size(), 0);
    for (std::size_t i = 0; i < q.steps.size(); ++i) { let[i] = StepEntersTapped(s, q.steps[i]); }
}
// The line half of the key, in three parts so augment's fast probe (ResourceAugmentMemoProbe) can assemble the same
// bytes from per-candidate step fragments: the head, one fragment per step (a function of the board and that step
// alone), the tail (the reserve).
// A pay-per-life mana source (Accomplished Alchemist) the active player controls: the ideal order's rule D and its
// Weather the Storm placement run only then (ApplyManaIdealCastArrangement's life_source, the same test).
static bool LifeManaSourceOnBoard(const GameState& s)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.mana_per_life_gained) { return true; }
    }
    return false;
}
void LineKeyHead(const LineQuery& q, const GameState* s, std::string& k)
{
    KeyInt(k, -1);
    KeyInt(k, static_cast<int>(q.order)); KeyInt(k, q.has_continuation);
    KeyInt(k, ManaIdealOrderEnabled()); // pooled arms may share this thread's memo
    // The ideal order's Weather the Storm slot (PlaceStormGain) reads the late arm and this turn's spell count (its
    // storm count, also its life-scaled walk's), so the anchor -- and the certificate order a memo hit returns -- does
    // too. The memo outlives the game and pooled arms share it, so both are key, on the boards where the placement can
    // run. Found 2026-12-13: a wlate game left entries a later wdef game on the same thread replayed (AA 1506053).
    if (ManaIdealOrderEnabled() && s != nullptr && LifeManaSourceOnBoard(*s))
    { KeyInt(k, -6); KeyInt(k, ManaIdealWeatherLateEnabled()); KeyInt(k, s->spells_cast_this_turn); }
}
// Ordinary nonpermanent flashback has one canonical bill and consumes one graveyard copy.
// Retrace costs, permission casts and permanent arrivals stay separate.
bool PlainFlashback(const Step& st)
{
    return st.action.kind == Action::Kind::CastFromGraveyard && st.def != nullptr
        && (st.def->card.IsInstant() || st.def->card.IsSorcery())
        && st.def->params.flashback_cost.has_value() && !st.def->params.retrace
        && st.action.gy_cast_source_id == -1 && st.action.discard_lands == 0
        && st.pins.alt == AltCost::None && !st.action.sacrifice_land
        && st.action.remand_by.empty();
}

void StepKey(const GameState& s, const Step& st, char let, std::string& k)
{
    KeyW w(k);   // flushed by its destructor at the end
    const Pins& p = st.pins;
    w.I(static_cast<int>(st.kind)); w.I(static_cast<int>(st.action.kind) | (st.action.is_noncreature << 16));
    w.S(st.def != nullptr ? st.def->card.m_name.str() : st.action.card_name.str());
    const ManaCost& c = p.cost;
    w.I(c.generic | (c.white << 8) | (c.blue << 16) | (c.black << 24));
    w.I(c.red | (c.green << 8) | (c.colorless << 16) | (c.snow_pips << 24));
    w.I(c.hybrid_count); for (int h = 0; h < c.hybrid_count; ++h) { w.I(c.hybrid_pair[h]); }
    w.I(p.aura_host); w.I(p.chosen_colour); w.I(p.source_id); w.I(static_cast<int>(p.alt));
    if (st.def != nullptr && st.def->params.land_tap_bonus > 0)
    {
        // A later amplifier reads current land types/colour eligibility, even when their present
        // lanes happen to be identical. Keep the exact canonical qualification in this fragment.
        const auto& cp = st.def->params;
        const int c = cp.etb_choose_color ? p.chosen_colour
            : (cp.land_tap_bonus_produces.size() == 1 ? static_cast<int>(cp.land_tap_bonus_produces[0]) : -1);
        w.I(c);
        for (const Permanent& land : s.battlefield)
        {
            if (land.controller_index != s.active_player_index || !land.card.IsLand()) { continue; }
            const auto* ld = CardDatabase::Instance().LookupCached(land.card);
            w.I(land.card.m_number);
            w.I(c >= 0 && ld != nullptr && LandTapBonusQualifies(s, cp, static_cast<Color>(c),
                s.active_player_index, land.controller_index, *ld, &land));
        }
        w.I(-13);
    }
    w.S(p.fetch_target); w.S(p.land_face); w.I(let);
    if (st.kind == StepKind::Land && st.def != nullptr && st.def->params.etb_optional_tapped_rad > 0)
    { w.I(p.rad_mode); }
    w.I(HandNumber(s, st));   // the certificate names in-line cards by number: part of the answer
    if (st.action.kind == Action::Kind::CastFromGraveyard)
    {
        w.I(st.action.gy_cast_source_id); w.I(st.action.discard_lands);
        if (PlainFlashback(st))
        {
            w.S(GraveyardCastSpellCost(*st.def, s).ToString());
            for (const Card& card : s.ActivePlayer().graveyard)
            { if (card.m_name == st.action.card_name) { w.I(card.m_number); } }
            w.I(-7);
        }
    }
    // Binding a later copy reads every same-named copy and its expiry, not just hand_index. Keep that data in the
    // per-candidate fragment too, so augment's fast memo and the full query agree without a full-hand key.
    if ((st.kind == StepKind::Cast && st.def != nullptr
         && (st.def->params.mana_rock || st.def->tmpl == CardTemplate::ManaDork
             || st.def->params.flashback_cost.has_value()
             || (s.deck_has_sac_mana_outlet && st.def->card.IsCreature())))
        || st.action.kind == Action::Kind::DigDraw)
    {
        for (const Card& card : s.players[static_cast<std::size_t>(s.active_player_index)].hand)
        {
            if (card.m_name != st.action.card_name) { continue; }
            w.I(card.m_number); w.I(card.m_is_staged); w.I(card.m_staged_expiry);
        }
        w.I(-5);
    }
    w.I(st.action.player_target);   // an opponent-targeted lifegain grows no life-scaled dork
    // Every other step field the model reads (session 7: the key missed them, so e.g. an untap activation's two targets
    // -- a mana dork and a non-source creature -- shared one memo entry; MTG_AUGMENT_PREFILTER_CHECK found it on AA).
    w.I(p.victim_id); w.I(p.activations | (static_cast<long long>(p.land_from_top) << 32));
    w.I(st.action.chosen_x); w.I(st.action.gy_exile_mode);
    if (st.action.kind == Action::Kind::DigDraw)
    {
        w.I(st.action.dig_sacrifice); w.I(IsCycleSeed(st.action));
        w.I(st.action.ponder_keep); w.I(st.action.devour_count); w.I(st.action.seed_pay_split);
    }
    w.S(st.action.remand_by.str()); w.S(st.action.remand_chain_by.str());
    if (st.action.kind == Action::Kind::ActivatePermAbility
        && st.action.ability_mode == Action::AbilityMode::TapInvestigate)
    {
        const auto fused = FusedClueBill(s, st);
        w.S(fused ? fused->ToString() : "no-fused-payment");
    }
    // R15: an in-line creature dork's supply reads the board outside the sources (a haste lord or trigger; a scaled
    // dork's board count), so its step carries what it reads.
    if (HasteGrantsOn() && st.def != nullptr && st.def->card.IsCreature()
        && (st.def->tmpl == CardTemplate::ManaDork || st.def->params.mana_rock))
    {
        const bool h = BoardHastesDork(s, *st.def);
        w.I((h ? 1 : 0) | (IsScaledManaDork(*st.def) ? (static_cast<long long>(ScaledDorkEntryYield(s, s.active_player_index, *st.def)) << 1) : 0));
    }
}
void LineKeyTail(const LineQuery& q, std::string& k)
{
    for (const ReserveDemand& r : q.reserve.demands)
    { KeyInt(k, r.cost.generic | (r.cost.white << 8) | (r.cost.blue << 16) | (r.cost.black << 24)); KeyInt(k, r.cost.red | (r.cost.green << 8) | (r.cost.colorless << 16) | (r.for_creature << 24)); }
}
void AppendLineKey(const LineQuery& q, const std::vector<char>& let, std::string& k)
{
    LineKeyHead(q, q.board, k);
    for (std::size_t i = 0; i < q.steps.size(); ++i) { StepKey(*q.board, q.steps[i], let[i], k); }
    LineKeyTail(q, k);
}

// THE MODEL OF THE BOARD FOR ONE QUERY: the board part + the line facts, and THE KEY (the board part's + the line's).
BoardModel BuildBoard(const LineQuery& q)
{
    BoardModel bm = BoardPart(q);
    LineFacts(q, bm.land_enters_tapped);
    AppendLineKey(q, bm.land_enters_tapped, bm.key);
    return bm;
}

// Build the line model for one realised order.
// `order_free` builds the ORDER-FREE RELAXATION instead (the prefilter in front of the order search): every in-line
// source, Aura and untap exists from time 0 and every reducer applies to every bill, so supply only grows. If even that
// model is infeasible (its choices left RELAXED), no order of the line pays.
// THE ONE-COLOUR mechanic ("X mana of any ONE colour": Accomplished Alchemist, Somberwald Sage). A tap of more than
// one unit is all one colour. The colours worth trying are the ones some coloured bill asks for (most units first);
// with none, or one, the colour is fixed here (no search). Otherwise the colour-pick choice (GroupsFor restricts the
// source's lanes to the picked colour; undecided = every colour, the relaxed bound).
void RestrictColour(std::vector<Lane>& ls, int c) { for (Lane& l : ls) { if (l.mask & Bit(c)) { l.mask = Bit(c); } } }
void ColourPickFor(LineModel& m, int i, int event = -1)
{
    Source& src = m.srcs[static_cast<std::size_t>(i)];
    if (!src.one_colour || src.lanes.empty()) { return; }
    int total = CapOf(src.lanes);
    for (const AuraArrival& a : src.auras) { total += CapOf(a.bonus); }
    if (total < 2) { return; }   // one unit: any colour, as the flow already treats it
    const Mask mask = src.lanes[0].mask;
    int want[6] = {};
    int window_want[6] = {};
    const bool per_tap = event >= 0 || std::any_of(m.retaps.begin(), m.retaps.end(),
        [&](const Retap& r) { return r.src == i; });
    int from = event >= 0 ? m.retaps[static_cast<std::size_t>(event)].time : src.avail;
    // The default initial tap uses the latest yield window. Earlier bills cannot use that tap,
    // so their coloured pips must not outrank the costs it can actually pay.
    if (event < 0 && !src.auras.empty()) { from = std::max(from, src.auras.back().time); }
    const bool time_priority = per_tap || !src.auras.empty();
    // A last, unused return does not make a tap or a colour choice.
    if (event >= 0 && std::none_of(m.demands.begin(), m.demands.end(),
        [&](const Demand& d) { return d.time >= from; })) { return; }
    int next = kReserveTime;
    for (const Retap& r : m.retaps)
    { if (r.src == i && r.time > from) { next = std::min(next, r.time); } }
    for (const Demand& d : m.demands)
    {
        if (Popcount(d.mask & kAnyColour) >= 5) { continue; }
        for (int c = 0; c < 5; ++c)
        {
            if ((d.mask & mask & Bit(c)) == 0) { continue; }
            want[c] += d.amount;
            if (time_priority && d.time >= from && d.time < next) { window_want[c] += d.amount; }
        }
    }
    std::vector<int> dom;
    for (int c = 0; c < 5; ++c) { if (want[c] > 0) { dom.push_back(c); } }
    std::stable_sort(dom.begin(), dom.end(), [&](int a, int b)
    { return window_want[a] != window_want[b] ? window_want[a] > window_want[b] : want[a] > want[b]; });
    if (dom.size() <= 1)
    {
        const int c = dom.empty() ? LowestColour(mask & kAnyColour) : dom[0];
        if (c < 0) { return; }
        if (per_tap) { m.fixed_colours.push_back({ i, event, c }); return; }
        RestrictColour(src.lanes, c);
        for (AuraArrival& a : src.auras) { RestrictColour(a.bonus, c); }
        return;
    }
    Choice ch; ch.kind = ChoiceKind::ColourPick; ch.src = i; ch.event = event; ch.domain = dom;
    m.choices.push_back(ch);
}

bool NoncombatCostDef(const CardDefinition* def)
{ return def != nullptr && def->params.cost_less_per_opponent_noncombat_damage; }

// These are lower bounds, never independent cost verdicts. Spectacle uses the
// canonical alternate bill when its coloured shape matches; damage reduction can
// remove generic mana. The complete engine replay must realize the selected bill.
std::optional<ManaCost> OptimisticCastBill(const Step& st, const GameState& state)
{
    if (st.kind != StepKind::Cast || st.action.kind != Action::Kind::CastFromHand
        || st.def == nullptr || st.pins.alt != AltCost::None) { return std::nullopt; }
    const CardParams& cp = st.def->params;
    if (!cp.spectacle_cost.has_value() && !cp.cost_less_per_opponent_noncombat_damage)
    { return std::nullopt; }
    ManaCost bill = st.pins.cost;
    if (cp.cost_less_per_opponent_noncombat_damage) { bill.generic = 0; }
    if (cp.spectacle_cost.has_value())
    {
        const ManaCost spectacle = SpectacleLiveCost(*st.def, state);
        ManaCost printed_shape = st.def->card.m_mana_cost, alternate_shape = *cp.spectacle_cost;
        printed_shape.generic = alternate_shape.generic = 0;
        if (printed_shape.ToString() == alternate_shape.ToString())
        { bill.generic = std::min(bill.generic, spectacle.generic); }
        else { bill = ManaCost{}; }   // different coloured modes have only the zero lower bound here
    }
    return bill;
}

// Scope this prototype to the measured coupled damage-discount family. Standalone
// spectacle discovery is another menu expansion; the broad trial failed quality.
// This experiment separates the scopes. It is not a legal-line waiver.
bool CoupledDamageCostLine(const LineQuery& q)
{
    return std::any_of(q.steps.begin(), q.steps.end(), [](const Step& st)
    { return st.kind == StepKind::Cast && st.def != nullptr
        && NoncombatCostDef(st.def); });
}

bool ScaledBoard(const GameState& state)
{
    for (const Permanent& permanent : state.battlefield)
    {
        if (permanent.controller_index != state.active_player_index || !permanent.card.IsLand()) { continue; }
        const auto* def = CardDatabase::Instance().LookupCached(permanent.card);
        if (def != nullptr && IsScaledManaLand(*def) && !LandTypeChangedToIsland(state, permanent)) { return true; }
    }
    return false;
}

bool ScaledLine(const LineQuery& q)
{
    if (q.board == nullptr) { return false; }
    if (ScaledBoard(*q.board)) { return true; }
    return std::any_of(q.steps.begin(), q.steps.end(), [](const Step& step)
    { return step.def != nullptr && IsScaledManaLand(*step.def); });
}

// Candidate profiles reuse the engine's counters on the declared permanent
// prefix. They are witness generation, not a substitute for running enter/death
// effects: every positive scaled-family answer is proved by the complete engine,
// and failure is no verdict. Hidden/triggered entrants and transformed bodies
// remain explicit recovery work rather than an impossibility theorem.
// The counting permanent AdvanceScaledPrefix builds per scaled source: a function of the source's definition, number
// and chosen type and the controller only, so one line build reuses it instead of copying the definition's card again
// at every step.
struct ScaledCounter { const CardDefinition* def; int num; std::uint16_t type; int ctrl; Permanent p; };
void AdvanceScaledPrefix(const GameState& original, const Step& step, int pos, GameState& prefix, LineModel& model,
                         std::vector<ScaledCounter>& counters)
{
    const CardDefinition* def = step.def;
    if (step.kind == StepKind::Land && !step.pins.fetch_target.empty())
    { def = CardDatabase::Instance().Lookup(step.pins.fetch_target); }
    const bool countered = def != nullptr && !step.action.remand_by.empty()
        && step.action.remand_chain_by.empty() && !def->params.cant_be_countered;
    if (def != nullptr && (step.kind == StepKind::Land
        || (step.kind == StepKind::Cast && !countered && def->card.IsPermanentCard()
            && step.pins.alt != AltCost::Adventure && step.pins.alt != AltCost::Evoke
            && step.pins.alt != AltCost::Bestow && step.pins.alt != AltCost::FaceDown)))
    {
        Permanent born;
        born.card = def->card;
        born.card.m_number = HandNumber(original, step);
        if (born.card.m_number == 0 && step.kind == StepKind::Land) { born.card.m_number = -1000 - pos; }
        born.controller_index = original.active_player_index;
        prefix.battlefield.push_back(std::move(born));
    }
    if (step.kind == StepKind::ManaAction && step.action.kind == Action::Kind::SacForMana)
    { std::erase_if(prefix.battlefield, [&](const Permanent& p) { return p.card.m_number == step.pins.source_id; }); }
    for (Source& source : model.srcs)
    {
        if (!source.scaled) { continue; }
        const int number = source.cert_num > 0 ? source.cert_num : source.num;
        const ScaledCounter* counter = nullptr;
        for (const ScaledCounter& c : counters)
        {
            if (c.def == source.land_def && c.num == number && c.type == source.scaled_type
                && c.ctrl == original.active_player_index) { counter = &c; break; }
        }
        if (counter == nullptr)
        {
            Permanent counting;
            counting.card = source.land_def->card;
            counting.card.m_number = number;
            counting.controller_index = original.active_player_index;
            counting.chosen_subtype_id = source.scaled_type;
            counters.push_back({ source.land_def, number, source.scaled_type, original.active_player_index, std::move(counting) });
            counter = &counters.back();
        }
        const auto now = ScaledProfileOf(prefix, counter->p);
        if (now != source.profiles.back().yield)
        { source.profiles.push_back({ TAfter(pos), now }); model.enabler_effect[pos] = true; }
    }
}

// BuildLineCore's scaled prefix board: only its battlefield and active player are ever written (AdvanceScaledPrefix);
// every other field keeps its default. One per nesting depth, reused instead of constructing and destroying a whole
// GameState per line build.
thread_local std::vector<std::unique_ptr<GameState>> t_prefix_pool;
thread_local std::size_t t_prefix_depth = 0;
struct PrefixLease
{
    GameState* g = nullptr;
    PrefixLease() = default;
    PrefixLease(const PrefixLease&) = delete;
    PrefixLease& operator=(const PrefixLease&) = delete;
    GameState* Take(const GameState& s)
    {
        if (t_prefix_pool.size() <= t_prefix_depth) { t_prefix_pool.push_back(std::make_unique<GameState>()); }
        g = t_prefix_pool[t_prefix_depth++].get();
        g->active_player_index = s.active_player_index;
        g->battlefield = s.battlefield;
        return g;
    }
    ~PrefixLease() { if (g != nullptr) { --t_prefix_depth; } }
};

// THE CYCLE-BREAKING ORDER-FREE BOUND (session 6; MTG_RESOURCE_CYCLE_BOUND, default ON). The order-free bound puts
// every in-line supply at time 0, so supply a step brings could pay that step's own bill. In every order a step's
// supply (an in-line source, an Aura's bonus, a scaled dork's growth, an untap event's second taps, a pinned re-tap)
// exists only after its bill, so the bound's groups carry Group::no_pos (never pay the bringing step's bills). ONE
// relaxed flow, no branching: a direct computation (USER 2026-12-10: no order search; the bound is a prefilter only).
// A subset-of-Auras DFS ("one tap per host") would be tighter but is search, so it is not built.
LineModel BuildLineCore(const LineQuery& q, const BoardModel& bm, const std::vector<int>& ord, bool order_free)
{
    LineModel m;
    m.srcs = bm.srcs;
    if (!bm.hard.empty()) { m.hard_unmodeled = bm.hard; return m; }
    m.soft_unmodeled = bm.soft;
    const GameState& s = *q.board;
    PrefixLease prefix_lease;
    GameState* const scaled_prefix = ScaledLine(q) ? prefix_lease.Take(s) : nullptr;
    std::vector<ScaledCounter> scaled_counters;
    const bool incoming_counted = bm.fodder_outlet.valid() && std::any_of(ord.begin(), ord.end(), [&](int si)
    {
        const Step& st = q.steps[static_cast<std::size_t>(si)];
        return st.kind == StepKind::Cast && st.def != nullptr && IsScaledManaDork(*st.def);
    });
    if (incoming_counted)
    {
        // Do not let an unsupported new interaction erase the ordinary mana proof. Keep the old
        // sources, but do not consume bodies whose deaths would change that incoming source's yield.
        std::erase_if(m.srcs, [](const Source& src) { return src.fodder; });
        m.soft_unmodeled.push_back("sacrifice fodder beside a newly entering counted mana source");
    }
    m.energy = s.players[static_cast<std::size_t>(s.active_player_index)].energy_counters;
    std::vector<const Card*> declared_hand;
    for (const Card& card : s.players[static_cast<std::size_t>(s.active_player_index)].hand)
    { declared_hand.push_back(&card); }
    std::vector<const Card*> declared_graveyard;
    if (!order_free && std::any_of(ord.begin(), ord.end(), [&](int i)
        { return PlainFlashback(q.steps[static_cast<std::size_t>(i)]); }))
    { for (const Card& card : s.ActivePlayer().graveyard) { declared_graveyard.push_back(&card); } }
    std::vector<Reducer> reds;
    if (order_free)
    {
        LineModel scratch;
        for (std::size_t i = 0; i < ord.size(); ++i)
        {
            const Step& st = q.steps[static_cast<std::size_t>(ord[i])];
            if (st.kind == StepKind::Cast && st.def != nullptr
                && (!st.def->params.reduces_spell_color.empty() || !st.def->params.reduces_spell_subtype.empty()))
            { EffectOfReducer(st, 0, reds, scratch); }
            if (st.kind == StepKind::Cast && st.def != nullptr)
            {
                m.cycling_discount += std::max(0, st.def->params.reduces_cycling_activation);
                m.graveyard_discount += std::max(0, st.def->params.reduces_graveyard_cast_generic);
            }
        }
        for (Reducer& r : reds) { r.from_time = -1; }
        // R15: the order-free bound credits a haste grant (and a counted creature) made ANYWHERE in the line.
        for (std::size_t i = 0; i < ord.size(); ++i)
        {
            const Step& st = q.steps[static_cast<std::size_t>(ord[i])];
            if (st.kind != StepKind::Cast || st.def == nullptr || st.action.kind != Action::Kind::CastFromHand) { continue; }
            NoteHasteGrant(*st.def, m);
            if (st.def->card.IsCreature()) { m.line_creatures.emplace_back(static_cast<int>(i), &st.def->card); }
        }
    }
    m.pays.assign(ord.size(), 0);
    m.pay_bills.resize(ord.size());
    m.extra_bills.resize(ord.size());
    for (std::size_t pos = 0; pos < ord.size() && m.hard_unmodeled.empty(); ++pos)
    {
        const int ip = static_cast<int>(pos);
        const Step& st = q.steps[static_cast<std::size_t>(ord[pos])];
        m.pays[pos] = (st.kind == StepKind::Cast || st.kind == StepKind::Activation) && (st.pins.cost.ManaValue() > 0 || st.pins.cost.hybrid_count > 0) ? 1 : 0;
        m.pay_bills[pos] = st.pins.cost;
        switch (st.kind)
        {
        case StepKind::Land:
            EffectOfLandDrop(s, st, ip, bm.land_enters_tapped[static_cast<std::size_t>(ord[pos])] != 0, m,
                             scaled_prefix);
            if (!st.pins.land_from_top) { (void)TakeDeclaredHandCard(declared_hand, st.action.card_name); }
            break;
        case StepKind::Cast:
        {
            if (st.def == nullptr && st.action.kind == Action::Kind::CastFromHand)
            {
                // A BARE PAYMENT (the tfcs site: one outermost payment of a bill, no card): only the bill.
                AddBill(st.pins.cost, TPay(ip), ip, !st.action.is_noncreature, st.action.is_noncreature, m.demands);
                break;
            }
            if (st.def == nullptr) { m.hard_unmodeled = "cast with no definition"; break; }
            const bool flashback = PlainFlashback(st);
            if (st.action.kind != Action::Kind::CastFromHand && !flashback)
            { m.hard_unmodeled = "cast kind not built (graveyard / Vial)"; break; }
            // The order-free bound may assume the copy exists: a preceding hand cast
            // can put it there. Only a realized order consumes physical declared copies.
            if (flashback && !order_free && TakeDeclaredHandCard(declared_graveyard, st.action.card_name) == nullptr)
            { m.hard_unmodeled = "flashback copy not in the declared graveyard prefix"; break; }
            const CardParams& cp = st.def->params;
            ManaCost bill = flashback ? GraveyardCastSpellCost(*st.def, s) : st.pins.cost;
            if (flashback) { bill.generic = std::max(0, bill.generic - m.graveyard_discount); }
            if (st.pins.alt == AltCost::FreeCast) { bill = ManaCost{}; }
            for (const Reducer& r : reds)
            { if (r.from_time <= TPay(ip) && MatchesReducer(r, *st.def)) { bill.generic = std::max(0, bill.generic - r.amount); } }
            // THE REMAND RIDER (Action::remand_by): X's cost and the Remand's are ONE bill paid at X's payment, and
            // unless X can't be countered (or a Remand-on-Remand lets it resolve) X goes back to hand and NOTHING of
            // its resolution happens -- a Signet or dork never arrives, an Aura never attaches. The bill is also
            // part Remand (an instant), so it is priced as a noncreature bill (sound: creature-only units refused).
            const bool remanded = !st.action.remand_by.empty();
            const bool countered = remanded && st.action.remand_chain_by.empty() && !cp.cant_be_countered;
            const Card* cast_card = flashback ? nullptr : TakeDeclaredHandCard(declared_hand, st.action.card_name);
            const bool creature = st.def->card.IsCreature() && st.pins.alt != AltCost::Adventure && !remanded;
            m.pay_bills[pos] = bill;
            if (flashback || bill.generic != st.pins.cost.generic || st.pins.alt == AltCost::FreeCast) { m.native_bills = true; }
            AddBill(bill, TPay(ip), ip, creature, !creature, m.demands, &st.def->card);
            if (countered)
            {
                if (cast_card != nullptr) { declared_hand.push_back(cast_card); }
                CastUnmodeled(s, st, ip, m); break;
            }
            if (cp.is_land_aura && cp.land_aura_extra_mana > 0) { EffectOfLandAura(s, st, ip, m); }
            if (cp.land_tap_bonus > 0) { EffectOfLandTapBonus(s, st, ip, m); }
            if ((cp.mana_rock || st.def->tmpl == CardTemplate::ManaDork) && !cp.is_land_aura)
            { EffectOfManaPermanent(s, st, ip, m, cast_card != nullptr ? cast_card->m_number : 0); }
            if (bm.fodder_outlet.valid() && !incoming_counted && st.def->card.IsCreature()
                && st.pins.alt != AltCost::Adventure && st.pins.alt != AltCost::Evoke
                && st.pins.alt != AltCost::Bestow && st.pins.alt != AltCost::FaceDown)
            {
                Permanent born;
                // Hand/library instances may carry only name and identity. The engine instantiates the
                // permanent from its definition too: the hand copy must not erase its printed subtypes.
                born.card = st.def->card;
                born.card.m_number = cast_card != nullptr ? cast_card->m_number : 0;
                born.controller_index = s.active_player_index; born.entered_this_turn = true;
                Source food;
                if (FindSrc(m, born.card.m_number) < 0 && FodderSourceOf(s, born, bm.fodder_outlet, food))
                {
                    food.num = -4000 - ip; food.avail = TAfter(ip);
                    m.srcs.push_back(std::move(food)); m.enabler_effect[ip] = true;
                }
                if (cp.etb_self_creates_tokens > 0)
                { m.soft_unmodeled.push_back("new sacrifice token identities not bound"); }
            }
            else if (!bm.fodder_outlet.valid() && IsSacManaOutlet(cp))
            { m.soft_unmodeled.push_back("in-line sacrifice outlet not built"); }
            if (cp.ritual_floating_mana > 0) { EffectOfRitual(st, ip, m); }
            if ((!cp.reduces_spell_color.empty() || !cp.reduces_spell_subtype.empty()) && !order_free) { EffectOfReducer(st, ip, reds, m); }
            if (cp.etb_creates_treasures > 0 || cp.creates_treasures > 0) { EffectOfTreasureMaker(st, ip, m); }
            if (cp.etb_untap_lands > 0) { EffectOfUntapLands(st, ip, m); }
            if (cp.reduces_cycling_activation > 0)
            {
                if (!order_free) { m.cycling_discount += cp.reduces_cycling_activation; }
                m.enabler_effect[pos] = true;
            }
            if (cp.reduces_graveyard_cast_generic > 0)
            {
                if (!order_free) { m.graveyard_discount += cp.reduces_graveyard_cast_generic; }
                m.enabler_effect[pos] = true;
            }
            EffectOfScalerGrowth(s, st, ip, m);
            CastUnmodeled(s, st, ip, m);
            // A normal hand cast resolves to the graveyard before a later flashback.
            // Exile/buyback/alternative destinations do not supply this receipt.
            if (!order_free && !flashback && cast_card != nullptr && cp.flashback_cost.has_value()
                && (st.def->card.IsInstant() || st.def->card.IsSorcery())
                && st.pins.alt == AltCost::None && !remanded && !cp.rebound
                && !cp.exiles_self_on_resolve && cp.buyback_sacrifice_islands == 0
                && !cp.exile_all_permanents_hands_graveyards)
            { declared_graveyard.push_back(cast_card); }
            if (!order_free)   // R15: later steps see this cast's haste grant and count its body
            {
                NoteHasteGrant(*st.def, m);
                if (st.def->card.IsCreature() && st.pins.alt != AltCost::Adventure) { m.line_creatures.emplace_back(ip, &st.def->card); }
            }
            break;
        }
        case StepKind::ManaAction:
            if (st.action.kind == Action::Kind::SacForMana) { EffectOfSacForMana(s, st, ip, m); }
            else { m.hard_unmodeled = "mana action not built: bank tap"; }
            break;
        case StepKind::Activation:
            if (st.action.kind == Action::Kind::DigDraw) { EffectOfHandCycle(s, st, ip, m, declared_hand); }
            else { EffectOfActivation(s, st, ip, m, order_free); }
            if (st.action.kind == Action::Kind::ActivateUntap && st.action.chosen_x >= kUntapLoopToNeed && pos + 1 != ord.size()
                && EnvOn("MTG_RESOURCE_UNTAP_LOOP", true)
                && m.hard_unmodeled.empty())
            { m.hard_unmodeled = "untap loop before a later step (the loop's later activations spend board supply)"; }
            break;
        case StepKind::Special:
            if (st.action.kind == Action::Kind::Suspend) { AddBill(st.pins.cost, TPay(ip), ip, false, true, m.demands); }
            else { m.hard_unmodeled = "special step not built"; }
            break;
        }
        if (scaled_prefix != nullptr) { AdvanceScaledPrefix(s, st, ip, *scaled_prefix, m, scaled_counters); }
    }
    for (const ReserveDemand& r : q.reserve.demands) { AddBill(r.cost, kReserveTime, -1, r.for_creature, !r.for_creature, m.demands); }
    if (bm.fodder_outlet.valid())
    {
        // An action's named source/victim is not available as an implicit mana sacrifice. Other mana
        // effects on such bodies need their own lifetime model; the old action must still resolve.
        for (Source& src : m.srcs)
        {
            if (!src.fodder) { continue; }
            for (int si : ord)
            {
                const Step& st = q.steps[static_cast<std::size_t>(si)];
                if (src.cert_num > 0 && (st.pins.source_id == src.cert_num || st.pins.victim_id == src.cert_num))
                {
                    src.until = -1;
                    m.refusal_unknown = "a declared action claims sacrifice fodder";
                }
            }
        }
        if (!order_free)
        {
            const auto self = std::find_if(m.srcs.begin(), m.srcs.end(), [](const Source& src)
                { return src.outlet_body && src.until >= 0; });
            if (self != m.srcs.end())
            {
                Choice retire; retire.kind = ChoiceKind::OutletRetire;
                retire.src = static_cast<int>(self - m.srcs.begin());
                for (int p = static_cast<int>(ord.size()) - 1; p >= 0; --p)
                { if (m.pays[static_cast<std::size_t>(p)] != 0) { retire.domain.push_back(p); } }
                if (retire.domain.size() > 1) { m.choices.push_back(std::move(retire)); }
            }
        }
    }
    if (order_free)
    {
        // Record which (anchor) step brings each supply before the times go: the cycle-breaking bound's facts.
        auto made = [](int t) { return t > 0 ? PosOfTime(t) - 1 : -1; };
        for (Source& src : m.srcs)
        {
            src.made_pos = made(src.avail); src.avail = 0;
            for (AuraArrival& a : src.auras) { a.made_pos = made(a.time); a.time = 0; }
            for (std::size_t p = 1; p < src.profiles.size(); ++p)
            { src.profiles[p].made_pos = made(src.profiles[p].time); src.profiles[p].time = 0; }
        }
        for (UntapEvent& e : m.untaps) { e.made_pos = made(e.time); e.time = 0; }
        for (Retap& r : m.retaps) { r.made_pos = made(r.time); }
        static const bool s_cycle = EnvOn("MTG_RESOURCE_CYCLE_BOUND", true);
        m.cycle_break = s_cycle;
    }
    // Choice points and filter activation candidates.
    m.change_pos.push_back(0);
    for (const Source& src : m.srcs)
    {
        if (src.avail > 0) { m.change_pos.push_back(PosOfTime(src.avail)); }
        for (const AuraArrival& a : src.auras) { m.change_pos.push_back(PosOfTime(a.time)); }   // a host's tap grows
        for (const ScaledProfile& profile : src.profiles) { m.change_pos.push_back(PosOfTime(profile.time)); }
    }
    for (const UntapEvent& e : m.untaps) { m.change_pos.push_back(PosOfTime(e.time)); }      // lands tap again
    std::sort(m.change_pos.begin(), m.change_pos.end());
    m.change_pos.erase(std::unique(m.change_pos.begin(), m.change_pos.end()), m.change_pos.end());
    m.fed_k_of.assign(m.srcs.size(), -1);
    int fed_k = 0;
    for (std::size_t i = 0; i < m.srcs.size(); ++i)
    {
        const Source& src = m.srcs[i];
        if (src.kind == SrcKind::Filter)
        {
            Choice c; c.kind = ChoiceKind::FilterMode; c.src = static_cast<int>(i);
            const int first = PosOfTime(src.avail);
            bool first_done = false;
            // Candidates: where new supply appears (a feed may become available), and where an Aura arrives on this
            // filter (its fed tap is worth more after it).
            std::vector<int> cand = m.change_pos;
            for (const AuraArrival& a : src.auras) { cand.push_back(PosOfTime(a.time)); }
            std::sort(cand.begin(), cand.end());
            cand.erase(std::unique(cand.begin(), cand.end()), cand.end());
            for (int p0 : cand)
            {
                int p = std::max(p0, first);
                while (p < static_cast<int>(ord.size()) && m.pays[static_cast<std::size_t>(p)] == 0) { ++p; }   // taps ride a payment
                if (p >= static_cast<int>(ord.size())) { continue; }
                if (src.scaled)
                {
                    const auto& profile = ProfileAt(src, TPay(p));
                    for (int colour = 0; colour < 5; ++colour)
                    {
                        const int mode = p * 5 + colour;
                        if (profile[static_cast<std::size_t>(colour)] > 0
                            && std::find(c.domain.begin(), c.domain.end(), mode) == c.domain.end()) { c.domain.push_back(mode); }
                    }
                }
                else
                {
                    if (std::find(c.domain.begin(), c.domain.end(), p) != c.domain.end()) { continue; }
                    c.domain.push_back(p);
                }
                if (!first_done) { first_done = true; if (src.free_c) { c.domain.push_back(-1); } }
            }
            if (!first_done && src.free_c) { c.domain.push_back(-1); }
            if (src.scaled)
            {
                int needed[5] = {};
                for (const Demand& bill : m.demands)
                {
                    if (Popcount(bill.mask & kAnyColour) >= 5) { continue; }
                    for (int colour = 0; colour < 5; ++colour)
                    { if ((bill.mask & Bit(colour)) != 0) { needed[colour] += bill.amount; } }
                }
                auto score = [&](int mode)
                {
                    if (mode < 0) { return std::pair{ 0, 1 }; }
                    const int colour = mode % 5;
                    return std::pair{ needed[colour], ProfileAt(src, TPay(mode / 5))[static_cast<std::size_t>(colour)] - src.feed_amt };
                };
                std::stable_sort(c.domain.begin(), c.domain.end(), [&](int a, int b) { return score(a) > score(b); });
                c.domain.erase(std::unique(c.domain.begin(), c.domain.end()), c.domain.end());
            }
            if (c.domain.empty()) { c.domain.push_back(-2); }   // never usable
            if (fed_k >= kMaxFed) { m.hard_unmodeled = "more fed filters than the time slots"; }
            m.fed_k_of[i] = fed_k++;
            m.choices.push_back(c);
        }
        if (!src.auras.empty())
        {
            Choice c; c.kind = ChoiceKind::AuraWindow; c.src = static_cast<int>(i);
            for (int w = static_cast<int>(src.auras.size()); w >= 0; --w) { c.domain.push_back(w); }
            m.choices.push_back(c);
        }
        if (!src.tapped_now || src.land) { ColourPickFor(m, static_cast<int>(i)); }
    }
    for (std::size_t r = 0; r < m.retaps.size(); ++r)
    { ColourPickFor(m, m.retaps[r].src, static_cast<int>(r)); }
    // UNTAP-SELECT: per untap event, which lands tap again. Candidates: plain lands (tapped before the line, or
    // available by the event) whose Auras have all arrived by the untap; identical yields fold into one class, and the domain
    // is every count vector over the classes that untaps min(N, candidates) lands (untapping more never hurts).
    for (std::size_t e = 0; e < m.untaps.size(); ++e)
    {
        const UntapEvent& ev = m.untaps[e];
        std::vector<std::vector<int>> cls;   // source indices per class
        std::vector<std::string> keys;
        for (std::size_t i = 0; i < m.srcs.size(); ++i)
        {
            const Source& src = m.srcs[i];
            if (!src.land || src.kind != SrcKind::Plain || src.avail > ev.time) { continue; }
            // A future Aura would need a separate window for this second tap. The approved Aura-first
            // ideal needs only the already-arrived case; preserve the future-window limitation explicitly.
            if (std::any_of(src.auras.begin(), src.auras.end(), [&](const AuraArrival& a) { return a.time > ev.time; })) { continue; }
            std::vector<Lane> lanes = src.lanes;
            for (const AuraArrival& a : src.auras) { lanes.insert(lanes.end(), a.bonus.begin(), a.bonus.end()); }
            std::string k; KeyLanes(k, lanes);
            auto it = std::find(keys.begin(), keys.end(), k);
            if (it == keys.end()) { keys.push_back(k); cls.push_back({ static_cast<int>(i) }); }
            else { cls[static_cast<std::size_t>(it - keys.begin())].push_back(static_cast<int>(i)); }
        }
        // Preserve the original direct choice outside the ideal-order experiment: appending newly
        // eligible classes must not replace a previously working proof. Under the ideal, start
        // with the enlarged host. The full choice search retains the same complete domain.
        auto capacity = [&](const std::vector<int>& c)
        {
            const Source& src = m.srcs[static_cast<std::size_t>(c.front())];
            int cap = CapOf(src.lanes);
            for (const AuraArrival& a : src.auras) { cap += CapOf(a.bonus); }
            return cap;
        };
        std::stable_sort(cls.begin(), cls.end(), [&](const auto& a, const auto& b)
        {
            if (!ManaIdealOrderEnabled())
            {
                const bool new_a = !m.srcs[static_cast<std::size_t>(a.front())].auras.empty();
                const bool new_b = !m.srcs[static_cast<std::size_t>(b.front())].auras.empty();
                return !new_a && new_b;
            }
            return capacity(a) > capacity(b);
        });
        int total = 0; for (const auto& c : cls) { total += static_cast<int>(c.size()); }
        const int want = std::min(ev.n, total);
        Choice ch; ch.kind = ChoiceKind::UntapSelect; ch.event = static_cast<int>(e); ch.src = -1;
        std::vector<int> x(cls.size(), 0);
        std::function<void(std::size_t, int)> rec = [&](std::size_t i, int left)
        {
            if (i == cls.size())
            {
                if (left != 0) { return; }
                std::vector<int> pick;
                for (std::size_t c = 0; c < cls.size(); ++c) { for (int k = 0; k < x[c]; ++k) { pick.push_back(cls[c][static_cast<std::size_t>(k)]); } }
                ch.domain.push_back(static_cast<int>(ch.picks.size()));
                ch.picks.push_back(pick);
                return;
            }
            for (int k = std::min(left, static_cast<int>(cls[i].size())); k >= 0; --k) { x[i] = k; rec(i + 1, left - k); }
            x[i] = 0;
        };
        rec(0, want);
        if (ch.picks.empty()) { continue; }
        m.choices.push_back(ch);
    }
    // AURA-WINDOW DOMINANCE (cost alternative, session 5; MTG_RESOURCE_AURA_DOM, default ON, =0 restores the full
    // domain). Window w taps the host from t_w with its base lanes plus the first w Auras' bonuses; any later window
    // has a superset of those lanes and the same `until`. A lane serves a demand iff avail <= time <= until
    // (LaneServes), so window w can serve something a later window w' cannot only through a demand timed in
    // [t_w, t_w'). With no such demand (a bill, a reserve bill, or ANY feed a fed filter could take, whatever its
    // mode), every flow through w is a flow through w', so w is dropped: SOUND, no verdict changes. Not applied to a
    // host that is re-tapped in the line (Retap: its first tap must come before the untap).
    static const bool s_aura_dom = EnvOn("MTG_RESOURCE_AURA_DOM", true);
    if (s_aura_dom)
    {
        std::vector<int> feed_pos;   // every position a fed filter could take its feed at (any mode)
        for (const Choice& c : m.choices)
        { if (c.kind == ChoiceKind::FilterMode) { for (int v : c.domain) { if (v >= 0) { feed_pos.push_back(FeedPosition(m.srcs[static_cast<std::size_t>(c.src)], v)); } } } }
        for (Choice& c : m.choices)
        {
            if (c.kind != ChoiceKind::AuraWindow || c.domain.size() < 2) { continue; }
            const Source& src = m.srcs[static_cast<std::size_t>(c.src)];
            bool retapped = false;
            for (const Retap& r : m.retaps) { if (r.src == c.src) { retapped = true; break; } }
            if (retapped) { continue; }
            auto t_of = [&](int w) { return w == 0 ? src.avail : std::max(src.avail, src.auras[static_cast<std::size_t>(w - 1)].time); };
            auto needed = [&](int lo, int hi)   // a demand in [lo, hi)
            {
                if (lo >= hi) { return false; }
                for (const Demand& d : m.demands) { if (d.time >= lo && d.time < hi) { return true; } }
                for (int v : feed_pos) { if (v * kSub < hi && (v + 1) * kSub > lo) { return true; } }
                return false;
            };
            std::vector<int> keep;
            int w_hi = -1;
            for (int w : c.domain)   // latest first (m..0)
            {
                if (w_hi < 0 || needed(t_of(w), t_of(w_hi))) { keep.push_back(w); w_hi = w; }
            }
            c.domain = std::move(keep);
        }
    }
    return m;
}

LineModel BuildLine(const LineQuery& q, const BoardModel& bm, const std::vector<int>& ord, bool order_free = false)
{
    auto count = [&](int si)
    {
        const Step& st = q.steps[static_cast<std::size_t>(si)];
        // Pure enchanted / granted self-untaps have the same unit cost each time.
        // Staff self-untaps and pump riders still need their compound event descriptors.
        return st.action.kind == Action::Kind::ActivateUntap && st.action.chosen_x < kUntapLoopToNeed
            && (st.action.gy_exile_mode == kUntapEnchanted || st.action.gy_exile_mode == kUntapSoulbondSelf)
            ? std::max(1, st.pins.activations) : 1;
    };
    if (std::none_of(ord.begin(), ord.end(), [&](int si) { return count(si) > 1; }))
    { return BuildLineCore(q, bm, ord, order_free); }
    std::size_t total = 0;
    for (int si : ord)
    {
        total += static_cast<std::size_t>(count(si));
        // This is the model's existing finite-line capacity, not a truncated repeat.
        if (total > 250)
        { LineModel m; m.hard_unmodeled = "internal resource events exceed finite-line capacity"; return m; }
    }
    LineQuery events = q;
    events.steps.clear(); events.steps.reserve(total);
    std::vector<int> outer;
    outer.reserve(total);
    for (std::size_t p = 0; p < ord.size(); ++p)
    {
        const Step& st = q.steps[static_cast<std::size_t>(ord[p])];
        const int n = count(ord[p]);
        for (int k = 0; k < n; ++k)
        {
            Step event = st;
            if (n > 1) { event.pins.activations = 1; event.action.chosen_x = 1; }
            events.steps.push_back(std::move(event));
            outer.push_back(static_cast<int>(p));
        }
    }
    std::vector<int> event_order(events.steps.size());
    std::iota(event_order.begin(), event_order.end(), 0);
    LineModel m = BuildLineCore(events, bm, event_order, order_free);
    m.event_steps = std::move(events.steps);
    m.event_outer_pos = std::move(outer);
    return m;
}

// The supply groups for an assignment of the choice points: `val[c]` is the chosen domain value, or INT_MIN for an
// undecided choice (RELAXED: every variant at once, which only over-approximates supply and drops feeds).
constexpr int kUndecided = std::numeric_limits<int>::min();
void GroupsFor(const LineModel& m, const std::vector<int>& val, std::vector<Group>& groups, std::vector<Demand>& extra)
{
    groups.clear(); extra.clear();
    int retire_time = kUndecided;
    std::vector<int> choice_of(m.srcs.size(), -1), window_of(m.srcs.size(), -1), colour_of(m.srcs.size(), -1);
    std::vector<int> retap_colour_of(m.retaps.size(), -1);
    for (std::size_t c = 0; c < m.choices.size(); ++c)
    {
        const Choice& ch = m.choices[c];
        if (ch.kind == ChoiceKind::OutletRetire)
        { if (val[c] != kUndecided) { retire_time = val[c] * kSub; } continue; }
        if (ch.kind == ChoiceKind::ColourPick && ch.event >= 0)
        { retap_colour_of[static_cast<std::size_t>(ch.event)] = static_cast<int>(c); continue; }
        if (ch.src >= 0)
        {
            (ch.kind == ChoiceKind::AuraWindow ? window_of : ch.kind == ChoiceKind::ColourPick ? colour_of
                                                                                                : choice_of)[static_cast<std::size_t>(ch.src)] = static_cast<int>(c);
            continue;
        }
        // UNTAP-SELECT: the chosen lands' second tap, from the event on (undecided: every candidate, RELAXED).
        const UntapEvent& ev = m.untaps[static_cast<std::size_t>(ch.event)];
        std::vector<int> who;
        if (val[c] == kUndecided) { for (const auto& p : ch.picks) { for (int i : p) { if (std::find(who.begin(), who.end(), i) == who.end()) { who.push_back(i); } } } }
        else { who = ch.picks[static_cast<std::size_t>(val[c])]; }
        for (int i : who)
        {
            const Source& src = m.srcs[static_cast<std::size_t>(i)];
            Group g; g.src = i; g.avail = std::max(ev.time, src.avail); g.lanes = src.lanes;
            for (const AuraArrival& a : src.auras)
            { if (a.time <= ev.time) { g.lanes.insert(g.lanes.end(), a.bonus.begin(), a.bonus.end()); } }
            g.cost = (src.one_shot ? kWOneShot : 0) + (src.attacker ? kWAttacker : 0);
            g.cap = CapOf(g.lanes);
            g.untap = true;
            g.untap_pos = PosOfTime(ev.time) - 1;
            if (m.cycle_break && ev.made_pos >= 0 && ev.made_pos < 64) { g.no_pos = std::uint64_t{ 1 } << ev.made_pos; }
            groups.push_back(g);
        }
    }
    for (std::size_t i = 0; i < m.srcs.size(); ++i)
    {
        const Source& src = m.srcs[i];
        const long long gcost = (src.one_shot ? kWOneShot : 0) + (src.attacker ? kWAttacker : 0);
        const int ci = choice_of[i];
        if (src.tapped_now) { continue; }   // only an untap event's second tap (below)
        if (src.kind == SrcKind::Filter)
        {
            // A land Aura cast on a filter in the line rides whichever mode it taps for (CreditConversionLandAura). The
            // fed mode's tap time is fixed (its activation), so the Auras already on by then ride it; the free {C}
            // mode's tap time is the aura-window choice, exactly as for a plain host.
            const int v = ci >= 0 ? val[static_cast<std::size_t>(ci)] : -1;
            const int wi = window_of[i];
            const int w = wi >= 0 ? val[static_cast<std::size_t>(wi)] : 0;
            auto bonus_upto = [&](int t, std::vector<Lane>& ls)
            { for (const AuraArrival& a : src.auras) { if (a.time <= t) { ls.insert(ls.end(), a.bonus.begin(), a.bonus.end()); } } };
            if (v == kUndecided || (v == -1 && w == kUndecided))
            {
                Group g; g.src = static_cast<int>(i); g.avail = src.avail; g.cost = gcost;
                g.lanes = src.lanes; g.lanes.insert(g.lanes.end(), src.fed_out.begin(), src.fed_out.end());
                g.cap = std::max(CapOf(src.lanes), CapOf(src.fed_out));
                groups.push_back(g);
                for (const AuraArrival& a : src.auras)
                { Group b; b.src = static_cast<int>(i); b.avail = a.time; b.lanes = a.bonus; b.cap = CapOf(b.lanes); b.cost = gcost; groups.push_back(b); }
                for (std::size_t p = 1; p < src.profiles.size(); ++p)
                {
                    int growth = 0;
                    for (int colour = 0; colour < 5; ++colour)
                    { growth = std::max(growth, src.profiles[p].yield[colour] - src.profiles[p - 1].yield[colour]); }
                    if (growth <= 0) { continue; }
                    Group b; b.src = static_cast<int>(i); b.avail = src.profiles[p].time; b.cost = gcost;
                    Lane lane; lane.mask = kAnyColour; lane.cap = growth;
                    b.lanes.push_back(lane); b.cap = growth;
                    const int made = src.profiles[p].made_pos;
                    if (m.cycle_break && made >= 0 && made < 64) { b.no_pos = std::uint64_t{1} << made; }
                    groups.push_back(std::move(b));
                }
            }
            else if (v == -1)
            {
                Group g; g.src = static_cast<int>(i); g.cost = gcost; g.lanes = src.lanes;
                g.avail = w <= 0 ? src.avail : std::max(src.avail, src.auras[static_cast<std::size_t>(w - 1)].time);
                for (int x = 0; x < w; ++x) { const auto& b = src.auras[static_cast<std::size_t>(x)].bonus; g.lanes.insert(g.lanes.end(), b.begin(), b.end()); }
                g.cap = CapOf(g.lanes);
                groups.push_back(g);
            }
            else if (v >= 0)
            {
                const int k = m.fed_k_of[i];
                const int position = FeedPosition(src, v);
                Group g; g.src = static_cast<int>(i); g.avail = TFedOut(position, k); g.cost = gcost; g.lanes = src.fed_out;
                if (src.scaled)
                {
                    g.lanes[0].mask = Bit(v % 5);
                    g.lanes[0].cap = ProfileAt(src, TFeed(position, k))[static_cast<std::size_t>(v % 5)];
                }
                bonus_upto(TFeed(position, k), g.lanes);
                g.cap = CapOf(g.lanes);
                g.fed_pos = position; g.fed_k = k;
                groups.push_back(g);
                Demand d; d.time = TFeed(position, k); d.mask = src.feed_mask; d.amount = src.feed_amt; d.pos = position; d.feed_src = static_cast<int>(i);
                extra.push_back(d);
            }
            continue;
        }
        const int wi = window_of[i];
        if (src.auras.empty() || wi < 0)
        {
            Group g; g.src = static_cast<int>(i); g.avail = src.avail; g.cost = gcost; g.lanes = src.lanes; g.cap = CapOf(g.lanes);
            groups.push_back(g);
            continue;
        }
        const int v = val[static_cast<std::size_t>(wi)];
        if (v == kUndecided)
        {
            Group g; g.src = static_cast<int>(i); g.avail = src.avail; g.cost = gcost; g.lanes = src.lanes; g.cap = CapOf(g.lanes);
            groups.push_back(g);
            for (const AuraArrival& a : src.auras)
            {
                Group b; b.src = static_cast<int>(i); b.avail = a.time; b.lanes = a.bonus; b.cap = CapOf(b.lanes); b.cost = gcost;
                if (m.cycle_break && a.made_pos >= 0 && a.made_pos < 64) { b.no_pos = std::uint64_t{ 1 } << a.made_pos; }
                groups.push_back(b);
            }
        }
        else
        {
            Group g; g.src = static_cast<int>(i); g.cost = gcost;
            g.avail = v == 0 ? src.avail : std::max(src.avail, src.auras[static_cast<std::size_t>(v - 1)].time);
            g.lanes = src.lanes;
            for (int w = 0; w < v; ++w) { const auto& b = src.auras[static_cast<std::size_t>(w)].bonus; g.lanes.insert(g.lanes.end(), b.begin(), b.end()); }
            g.cap = CapOf(g.lanes);
            groups.push_back(g);
        }
    }
    // PINNED RE-TAPS: each is one more full tap of its target from the untap on.
    for (std::size_t ri = 0; ri < m.retaps.size(); ++ri)
    {
        const Retap& r = m.retaps[ri];
        const Source& src = m.srcs[static_cast<std::size_t>(r.src)];
        for (int k = 0; k < r.n; ++k)
        {
            Group g; g.src = r.src; g.avail = std::max(r.time, src.avail); g.lanes = src.lanes; g.cap = CapOf(g.lanes);
            g.cost = (src.one_shot ? kWOneShot : 0) + (src.attacker ? kWAttacker : 0);
            g.untap = true; g.pinned = true; g.untap_pos = PosOfTime(r.time) - 1;
            g.colour_event = static_cast<int>(ri);
            if (m.cycle_break && r.made_pos >= 0 && r.made_pos < 64) { g.no_pos = std::uint64_t{ 1 } << r.made_pos; }
            groups.push_back(g);
        }
    }
    for (Group& g : groups)
    {
        const Source& src = m.srcs[static_cast<std::size_t>(g.src)];
        g.until = src.until;
        if (src.fodder && retire_time != kUndecided)
        {
            if (g.avail > retire_time) { g.cap = 0; }
            else
            {
                g.tap_deadline = retire_time;
                if (src.outlet_body) { g.avail = std::max(g.avail, retire_time); }
            }
        }
        // Cycle-breaking bound: a source the line creates never pays the bill of the step that creates it.
        const int mp = m.srcs[static_cast<std::size_t>(g.src)].made_pos;
        if (m.cycle_break && mp >= 0 && mp < 64) { g.no_pos |= std::uint64_t{ 1 } << mp; }
        for (const auto& fixed : m.fixed_colours)
        {
            if (fixed.src == g.src && fixed.event == g.colour_event)
            { RestrictColour(g.lanes, fixed.colour); }
        }
        const int ci = g.colour_event >= 0 ? retap_colour_of[static_cast<std::size_t>(g.colour_event)]
                                          : colour_of[static_cast<std::size_t>(g.src)];
        if (ci >= 0 && val[static_cast<std::size_t>(ci)] != kUndecided) { RestrictColour(g.lanes, val[static_cast<std::size_t>(ci)]); }
    }
}

struct SearchStats
{
    long long leaves = 0, nodes = 0;
    long long aura_fires = 0, aura_leaves = 0, filter_fires = 0, filter_leaves = 0;
    long long aura_ns = 0, filter_ns = 0;
    long long untap_fires = 0, untap_leaves = 0, untap_ns = 0;
    long long colour_fires = 0, colour_leaves = 0, colour_ns = 0;
    long long retire_fires = 0, retire_leaves = 0, retire_ns = 0;
    struct FundingTap { int source; int before_step; int colour = -1; };
    std::vector<FundingTap> funding_taps;
    long long priority_probes = 0, priority_complete = 0, priority_ns = 0;
    bool capped = false;
};
thread_local long long t_priority_probes = 0, t_priority_hits = 0, t_priority_ns = 0, t_priority_complete = 0;
thread_local long long t_retire_fires = 0, t_retire_tries = 0, t_retire_ns = 0;

bool Feasible(const LineModel& m, const std::vector<int>& val)
{
    std::vector<Group> gs; std::vector<Demand> extra;
    GroupsFor(m, val, gs, extra);
    // A max flow never exceeds the supply's total cap: when the bills already exceed it, skip the flow (same answer).
    long long need = 0, cap = 0;
    for (const Demand& x : m.demands) { need += x.amount; }
    for (const Demand& x : extra) { need += x.amount; }
    for (const Group& g : gs) { cap += g.cap; }
    if (need > cap) { return false; }
    std::vector<Demand> d = m.demands; d.insert(d.end(), extra.begin(), extra.end());
    return RunFlow(gs, d, false, false, m.energy).ok;
}

// A positive prefix funding witness supplies default tap windows for the full line.
// Rotate existing domains only: the extension retains every previously legal assignment.
void PreferFundingTapWindows(LineModel& m, const std::vector<int>& ord, const SearchStats& ss)
{
    for (const SearchStats::FundingTap& tap : ss.funding_taps)
    {
        auto at = std::find(ord.begin(), ord.end(), tap.before_step);
        if (at == ord.end()) { continue; }
        int pos = static_cast<int>(at - ord.begin());
        if (!m.event_outer_pos.empty())
        {
            const auto event = std::find(m.event_outer_pos.begin(), m.event_outer_pos.end(), pos);
            if (event == m.event_outer_pos.end()) { continue; }
            pos = static_cast<int>(event - m.event_outer_pos.begin());
        }
        for (Choice& ch : m.choices)
        {
            if (ch.src < 0 || m.srcs[static_cast<std::size_t>(ch.src)].cert_num != tap.source) { continue; }
            auto preferred = ch.domain.end();
            if (ch.kind == ChoiceKind::AuraWindow)
            {
                const Source& src = m.srcs[static_cast<std::size_t>(ch.src)];
                preferred = std::find_if(ch.domain.begin(), ch.domain.end(), [&](int w)
                { return (w == 0 ? src.avail : std::max(src.avail, src.auras[static_cast<std::size_t>(w - 1)].time)) <= TPay(pos); });
            }
            else if (ch.kind == ChoiceKind::ColourPick && ch.event < 0 && tap.colour >= 0)
            { preferred = std::find(ch.domain.begin(), ch.domain.end(), tap.colour); }
            if (preferred != ch.domain.end()) { std::rotate(ch.domain.begin(), preferred, preferred + 1); }
        }
    }
}

// Depth-first over the choice points with relaxed pruning. Fills `val` with the first feasible full assignment.
bool Search(const LineModel& m, std::vector<int>& val, std::size_t c, SearchBudget* budget, SearchStats& ss)
{
    ++ss.nodes;
    if (budget != nullptr && !budget->Unlimited() && budget->Exhausted()) { ss.capped = true; return false; }
    if (budget != nullptr) { budget->Consume(1); }
    if (!Feasible(m, val)) { if (c == m.choices.size()) { ++ss.leaves; } return false; }
    if (c == m.choices.size()) { ++ss.leaves; return true; }
    const Choice& ch = m.choices[c];
    const auto t0 = std::chrono::steady_clock::now();
    const long long leaves0 = ss.leaves;
    (ch.kind == ChoiceKind::OutletRetire ? ss.retire_fires : ch.kind == ChoiceKind::AuraWindow ? ss.aura_fires : ch.kind == ChoiceKind::FilterMode ? ss.filter_fires
     : ch.kind == ChoiceKind::ColourPick ? ss.colour_fires : ss.untap_fires) += 1;
    bool found = false;
    // A filter host in its FED mode taps at its activation: its aura window is moot, so only one value is tried.
    bool moot = false;
    if (ch.kind == ChoiceKind::AuraWindow && c > 0 && m.choices[c - 1].kind == ChoiceKind::FilterMode && m.choices[c - 1].src == ch.src)
    { moot = val[c - 1] >= 0; }
    for (int v : ch.domain)
    {
        if (moot && v != ch.domain.front()) { break; }
        val[c] = v;
        if (Search(m, val, c + 1, budget, ss)) { found = true; break; }
        if (ss.capped) { break; }
    }
    if (!found) { val[c] = kUndecided; }
    const long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
    if (ch.kind == ChoiceKind::OutletRetire)
    {
        ss.retire_leaves += ss.leaves - leaves0; ss.retire_ns += ns;
        ++t_retire_fires; t_retire_tries += ss.leaves - leaves0; t_retire_ns += ns;
    }
    else if (ch.kind == ChoiceKind::AuraWindow) { ss.aura_leaves += ss.leaves - leaves0; ss.aura_ns += ns; }
    else if (ch.kind == ChoiceKind::FilterMode) { ss.filter_leaves += ss.leaves - leaves0; ss.filter_ns += ns; }
    else if (ch.kind == ChoiceKind::ColourPick) { ss.colour_leaves += ss.leaves - leaves0; ss.colour_ns += ns; }
    else { ss.untap_leaves += ss.leaves - leaves0; ss.untap_ns += ns; }
    return found;
}

// The certificate for a solved leaf: taps per realised step and the floats set aside.
// A group is TAPPED at the earliest position any of its units pays (or its fed activation); a group serving only the
// reserve is left untapped. Every unit of a tap enters the float then; the stash after a step is the float still
// owed to later steps (or never spent), which is exactly what the step's payment must hold back.
int UnitColour(const Lane& ln, const Demand& d)
{
    if ((ln.mask & d.mask & kColourless) && Popcount(d.mask) > 1) { return 5; }   // a generic pip: {C} first
    return LowestColour(ln.mask & d.mask);
}

void BuildCertificateCore(const LineQuery& q, const LineModel& m, const std::vector<int>& ord, const std::vector<Group>& gs,
                      const std::vector<Demand>& dem, const Solved& sol, Verdict& v)
{
    constexpr int kNever = std::numeric_limits<int>::max();
    const std::size_t n = ord.size();
    Certificate& cert = v.cert;
    cert.order = ord;
    cert.per_step.assign(n, StepPayment{});
    std::vector<std::array<int, 8>> add(n), use(n);   // per position: units entering / leaving the float (6 = haste {C}, 7 = wild)
    for (auto& x : add) { x.fill(0); }
    for (auto& x : use) { x.fill(0); }
    std::vector<std::array<int, 6>> gen_use(n);   // per position: units spent on a GENERIC pip, by colour
    for (auto& x : gen_use) { x.fill(0); }
    int pre[8] = {};   // SacForMana floats: the apply's pre-pass cracks them before the first cast (they float from the start)
    std::vector<std::vector<int>> tap_key(n);   // per position, per tap: its fed-filter ordinal (-1 = a plain tap)
    // The colour of the unit that feeds each fed filter (PreTap::feed_color), from the flow into its feed demand.
    std::vector<int> feed_colour(m.srcs.size(), -1);
    std::vector<std::vector<int>> feed_colours(m.srcs.size());
    for (std::size_t gi = 0; gi < gs.size(); ++gi)
        for (std::size_t l = 0; l < gs[gi].lanes.size(); ++l)
            for (const auto& [j, u] : sol.use[gi][l])
            {
                const Demand& d = dem[static_cast<std::size_t>(j)];
                if (d.feed_src >= 0 && u > 0)
                {
                    const int colour = UnitColour(gs[gi].lanes[l], d);
                    feed_colour[static_cast<std::size_t>(d.feed_src)] = colour;
                    feed_colours[static_cast<std::size_t>(d.feed_src)].insert(
                        feed_colours[static_cast<std::size_t>(d.feed_src)].end(), static_cast<std::size_t>(u), colour);
                }
            }
    for (std::size_t gi = 0; gi < gs.size(); ++gi)
    {
        const Group& g = gs[gi];
        const Source& src = m.srcs[static_cast<std::size_t>(g.src)];
        int pos = kNever;
        for (std::size_t l = 0; l < g.lanes.size(); ++l)
            for (const auto& [j, u] : sol.use[gi][l]) { (void)u; const int p = dem[static_cast<std::size_t>(j)].pos; if (p >= 0) { pos = std::min(pos, p); } }
        if (g.fed_pos >= 0) { pos = std::min(pos, g.fed_pos); }
        if (pos != kNever && g.tap_deadline != kNever) { pos = std::min(pos, PosOfTime(g.tap_deadline)); }
        // A source that is untapped later in the line must be TAPPED by then (its units float), or the untap returns
        // nothing: its first tap goes no later than the untap's step.
        for (const Group& u : gs)
        {
            // Every intermediate tap must precede the NEXT untap, even if its units are banked
            // until later or unused. Otherwise a second Cloud's witness names an untapped land.
            if (u.untap && u.src == g.src && u.untap_pos >= 0 && (!g.untap || u.avail > g.avail))
            { pos = std::min(pos, u.untap_pos); }
        }
        // A float (the starting pool, a ritual, a SacForMana) exists from its own time whether or not it is used.
        const bool is_float = src.kind == SrcKind::Float;
        if (is_float) { pos = src.avail == 0 || src.prepass ? -1 : PosOfTime(src.avail); }
        if (pos == kNever || pos >= static_cast<int>(n)) { continue; }
        TurnSolver::PreTap t; t.name = src.name; t.num = src.cert_num > 0 ? src.cert_num : 0; t.color = -1;
        t.sac_fodder = src.fodder;
        std::vector<int> combo;
        int alt_used[kMaxAlt] = {}, alt_cap[kMaxAlt] = {}, alt_first[kMaxAlt];
        std::fill(std::begin(alt_first), std::end(alt_first), -1);
        for (std::size_t l = 0; l < g.lanes.size(); ++l)
        {
            const Lane& ln = g.lanes[l];
            const bool alt = ln.alt > 0 && ln.alt < kMaxAlt;
            int left = ln.cap;
            auto credit = [&](int colour, int units)
            {
                if (pos >= 0) { add[static_cast<std::size_t>(pos)][static_cast<std::size_t>(colour)] += units; if (ln.haste) { add[static_cast<std::size_t>(pos)][6] += units; } }
                else if (src.prepass) { pre[colour] += units; if (ln.haste) { pre[6] += units; } }
                if (ln.role == 0 && t.color < 0) { t.color = colour; }
                for (int k = 0; k < units; ++k)
                {
                    if (ln.role > 0) { t.aura_colors.push_back(colour); }
                    if (g.fed_k >= 0 && ln.role == 0) { combo.push_back(colour); }
                }
            };
            for (const auto& [j, u] : sol.use[gi][l])
            {
                const Demand& d = dem[static_cast<std::size_t>(j)];
                const int colour = UnitColour(ln, d);
                credit(colour, u);
                left -= u;
                if (d.pos >= 0 && ln.wild) { use[static_cast<std::size_t>(d.pos)][7] += u; }   // a wild unit spent here
                if (d.pos >= 0 && !ln.wild)
                {
                    use[static_cast<std::size_t>(d.pos)][static_cast<std::size_t>(colour)] += u;
                    if (ln.haste) { use[static_cast<std::size_t>(d.pos)][6] += u; }
                    if (((d.mask == kAllMana && !d.snow) || d.mask == Bit(5)) && d.feed_src < 0) { gen_use[static_cast<std::size_t>(d.pos)][static_cast<std::size_t>(colour)] += u; }
                }
                v.obj.life += ln.life * u; v.obj.energy += ln.energy * u;
                if (ln.haste && d.noncreature) { v.obj.haste_c_wasted += u; }
            }
            if (alt)
            {
                // An alternative face: the tap makes ONE face's units, so what is left over is settled once per set,
                // as its first face (the free one: a painland's {C}), below.
                alt_used[ln.alt] += ln.cap - left; alt_cap[ln.alt] = std::max(alt_cap[ln.alt], ln.cap);
                if (alt_first[ln.alt] < 0) { alt_first[ln.alt] = static_cast<int>(l); }
                continue;
            }
            if (left > 0 && !is_float) { credit(LowestColour(ln.mask), left); }
            else if (left > 0 && pos >= 0) { add[static_cast<std::size_t>(pos)][static_cast<std::size_t>(LowestColour(ln.mask))] += left; }
            else if (left > 0 && src.prepass) { pre[LowestColour(ln.mask)] += left; if (ln.haste) { pre[6] += left; } }
        }
        for (int a = 1; a < kMaxAlt; ++a)
        {
            const int left = alt_cap[a] - alt_used[a];
            if (left <= 0 || alt_used[a] > 0 || pos < 0) { continue; }   // a used face is the face (a cap-1 tap)
            const Lane& ln = g.lanes[static_cast<std::size_t>(alt_first[a])];
            add[static_cast<std::size_t>(pos)][static_cast<std::size_t>(LowestColour(ln.mask))] += left;
            if (ln.role == 0 && t.color < 0) { t.color = LowestColour(ln.mask); }
        }
        if (is_float) { continue; }   // floating already / made by its own step: nothing to tap
        if (g.fed_k >= 0 && !src.scaled)
        {
            std::sort(combo.begin(), combo.end());
            if (combo.size() >= 2) { t.combo = combo; t.color = -1; }
            else if (combo.size() == 1) { t.color = combo[0]; }
        }
        else if (g.lanes.size() >= 2 && std::all_of(g.lanes.begin(), g.lanes.end(), [](const Lane& x) { return x.role == 0 && x.alt == 0 && Popcount(x.mask) == 1 && x.cap == 1; }))
        { t.color = LowestColour(g.lanes[0].mask); }   // a fixed bundle (Karoo): any one of its letters yields all of it
        if (g.fed_k >= 0)
        {
            if (src.feed_amt > 1) { t.feed_colors = feed_colours[static_cast<std::size_t>(g.src)]; }
            else { t.feed_color = feed_colour[static_cast<std::size_t>(g.src)]; }
        }
        // Cast ETB untaps carry their selected physical lands in the script below; retain those ids for the second
        // taps too. Activation untaps still use the older name/class replay until their repeated events are modelled.
        if (g.untap && !g.pinned)
        {
            const bool witnessed = g.untap_pos >= 0 && g.untap_pos < static_cast<int>(ord.size())
                && q.steps[static_cast<std::size_t>(ord[static_cast<std::size_t>(g.untap_pos)])].kind == StepKind::Cast;
            if (!witnessed) { t.num = 0; }
        }
        Tap tp; tp.tap = t; tp.units = g.cap;
        for (std::size_t l = 0; l < g.lanes.size(); ++l)   // a unit through a creature-only face: the restricted route
        { if (g.lanes[l].creature_only && !sol.use[gi][l].empty()) { tp.creature_route = true; } }
        cert.per_step[static_cast<std::size_t>(pos)].taps.push_back(tp);
        // Eat other bodies before the selected outlet itself; a fed converter may then spend that float.
        tap_key[static_cast<std::size_t>(pos)].push_back(g.fed_k >= 0 ? g.fed_k + 2 : src.outlet_body ? 1 : 0);
        if (src.one_shot) { ++v.obj.one_shots; }
        if (src.attacker) { ++v.obj.attackers; }
    }
    // Within a step, plain taps first, then the fed filters in fed order: a filter's feed must already float when it
    // is tapped, and filter k may be fed by filter k-1's output.
    for (std::size_t p = 0; p < n; ++p)
    {
        std::vector<Tap>& taps = cert.per_step[p].taps;
        std::vector<std::size_t> idx(taps.size());
        for (std::size_t i = 0; i < idx.size(); ++i) { idx[i] = i; }
        std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return tap_key[p][a] < tap_key[p][b]; });
        std::vector<Tap> sorted; sorted.reserve(taps.size());
        for (std::size_t i : idx) { sorted.push_back(taps[i]); }
        taps.swap(sorted);
    }
    // A {0} equip still makes one (empty) payment in the engine; the per-step rule counts none for an empty cost.
    for (std::size_t p = 0; p < n; ++p)
    {
        const Step& st = q.steps[static_cast<std::size_t>(ord[p])];
        if (st.kind == StepKind::Activation && st.action.kind == Action::Kind::Equip && m.pays[p] == 0) { cert.per_step[p].payments = 1; }
        if (st.action.kind == Action::Kind::DigDraw) { cert.per_step[p].payments = 1; }
    }
    // The stash, position by position, from the starting float on.
    const ManaPool& f0 = q.board->floating_mana;
    // WILD floating units (ManaPool::wild, any one colour or generic) are held back by the stash's own `wild` field.
    int flt[8] = { f0.white, f0.blue, f0.black, f0.red, f0.green, f0.colorless, q.board->floating_haste_c, f0.wild };
    std::vector<char> haste_taken(n, 0);
    for (int c = 0; c < 8; ++c) { flt[c] += pre[c]; }
    for (std::size_t p = 0; p < n; ++p)
    {
        // GENERATOR SERVANT's haste-tagged {C} (SpellEffects.h TakeHasteFloatForCreatureSpell): a CREATURE spell with a
        // generic or {C} pip takes ONE tagged {C} before its payer runs, whichever units the flow gave it; every other
        // spend takes untagged {C} first. The flow's attribution is only the mana; the stash follows the engine's tags.
        // (A creature spell's bill: the CARD decides, so a Remand-ridden creature takes one too.)
        const Step& pst = q.steps[static_cast<std::size_t>(ord[p])];
        const bool creature_bill = pst.kind == StepKind::Cast && pst.def != nullptr && pst.def->card.IsCreature()
                                   && pst.pins.alt != AltCost::Adventure;
        bool generic_pip = false;
        for (const Demand& d : dem)
        {
            if (d.pos != static_cast<int>(p) || d.feed_src >= 0) { continue; }
            if ((d.mask == kAllMana && !d.snow) || d.mask == Bit(5)) { generic_pip = true; }
        }
        auto& u = use[p];
        const bool take = m.pays[p] != 0 && creature_bill && generic_pip && std::min(flt[6], flt[5]) > 0;
        if (take)   // (u[6] may already count a tagged unit the flow spent as a FEED: the take still happens)
        {
            haste_taken[p] = 1;
            if (gen_use[p][5] > 0) { u[6] = std::max(u[6], 1); }   // one {C} it spends on a generic / {C} pip is the tagged one
            else
            {
                // The flow paid its generic pips in colour: the take spends a tagged {C} in place of one such unit X.
                int x = -1;
                for (int c = 0; c < 5 && x < 0; ++c) { if (gen_use[p][static_cast<std::size_t>(c)] > 0) { x = c; } }
                if (x >= 0 && flt[5] + add[p][5] - u[5] >= 1) { --u[static_cast<std::size_t>(x)]; ++u[5]; ++u[6]; }   // a spare {C}: X floats on
                else if (x >= 0)
                {
                    // No spare {C}: the one the take eats was a fed filter's feed (the take runs BEFORE the taps), so that
                    // filter is fed with X instead.
                    for (Tap& t : cert.per_step[p].taps)
                    { if (t.tap.feed_color == 5) { t.tap.feed_color = x; u[6] = std::max(u[6], 1); break; } }
                }
            }
        }
        for (int c = 0; c < 8; ++c) { flt[c] += add[p][static_cast<std::size_t>(c)] - use[p][static_cast<std::size_t>(c)]; }
        // A later spend of a tagged unit the take already used is an untagged one (same mana); a {C} the take used in place
        // of a coloured unit is paid back by that unit (a generic pip either way).
        if (flt[6] < 0) { flt[6] = 0; }
        for (int c = 0; c < 5 && flt[5] < 0; ++c) { while (flt[5] < 0 && flt[c] > 0) { --flt[c]; ++flt[5]; } }
        flt[6] = std::min(flt[6], std::max(0, flt[5]));
        StepPayment& sp = cert.per_step[p];
        if (m.pays[p] == 0) { continue; }   // no payment here: the float simply carries (the checker's per-step rule)
        sp.stash.white = flt[0]; sp.stash.blue = flt[1]; sp.stash.black = flt[2];
        sp.stash.red = flt[3]; sp.stash.green = flt[4]; sp.stash.colorless = flt[5];
        sp.stash_haste = flt[6];
        sp.stash.wild = flt[7];
    }
    // A TAP-AHEAD step (a cast with an ETB "untap N lands", an untap ritual): the engine's apply asks for a tap-ahead
    // entry BEFORE the step's payment (TurnSolver apply_one -> manaoracle::ScriptedTapAhead). The per-step rule has
    // only one entry per cast and puts the stash on it, so a line holding one is certified in the SCRIPT form: the
    // step's taps go ahead, and its payment is served from the float with the stash held back.
    bool tap_ahead = false;
    for (std::size_t p = 0; p < n; ++p)
    {
        const Step& st = q.steps[static_cast<std::size_t>(ord[p])];
        if ((st.kind == StepKind::Cast && st.def != nullptr
             && (st.def->params.etb_untap_lands > 0 || st.def->params.untap_x_mana_sources))
            || st.action.kind == Action::Kind::ActivateUntap)
        { tap_ahead = true; }
    }
    auto payment_label = [&](std::size_t p)
    {
        ManaCost bill = m.pay_bills[p];
        // Both cast worlds take one tagged {C} BEFORE calling the payer. The safe hook sees the remainder,
        // not the full cost whose units the flow already attributed (Niv gi950004: Servant {1}{R} -> {R}).
        if (haste_taken[p] != 0)
        {
            if (bill.colorless > 0) { --bill.colorless; }
            else if (bill.generic > static_cast<int>(bill.snow_pips)) { --bill.generic; }
        }
        return bill.ToString();
    };
    const bool composite = std::any_of(m.extra_bills.begin(), m.extra_bills.end(),
        [](const auto& bills) { return !bills.empty(); });
    if (tap_ahead || composite)
    {
        // Preserve the checker's existing per-action payment counts. Composite actions append their own
        // ordered bills; all their mana is assigned at this position, before any new mana-producing effect.
        std::vector<int> entry_step;
        const auto ordinary = ScriptFromSteps(q, cert, &entry_step);
        std::size_t next_ordinary = 0;
        for (std::size_t p = 0; p < n; ++p)
        {
            const Step& st = q.steps[static_cast<std::size_t>(ord[p])];
            const StepPayment& sp = cert.per_step[p];
            const bool ahead = st.kind == StepKind::Cast && st.def != nullptr
                && (st.def->params.etb_untap_lands > 0 || st.def->params.untap_x_mana_sources);
            const bool untap_target = st.action.kind == Action::Kind::ActivateUntap
                && std::any_of(sp.taps.begin(), sp.taps.end(), [&](const Tap& t)
                { return t.tap.num == st.pins.victim_id; });
            manaoracle::PayOption o;
            for (const Tap& t : sp.taps)
            {
                if (ahead || (untap_target && t.tap.num == st.pins.victim_id))
                { o.taps.push_back(t.tap); o.creature_route.push_back(t.creature_route ? 1 : 0); }
            }
            if (ahead || untap_target)
            {
                o.what = "tap-ahead";
                cert.script.push_back(o);
            }
            while (next_ordinary < ordinary.size() && entry_step[next_ordinary] == ord[p])
            {
                manaoracle::PayOption pay = ordinary[next_ordinary++];
                if (ahead) { pay.taps.clear(); pay.creature_route.clear(); }
                else if (untap_target)
                {
                    std::vector<TurnSolver::PreTap> taps;
                    std::vector<char> routes;
                    for (std::size_t t = 0; t < pay.taps.size(); ++t)
                    {
                        if (pay.taps[t].num == st.pins.victim_id) { continue; }
                        taps.push_back(pay.taps[t]);
                        routes.push_back(t < pay.creature_route.size() ? pay.creature_route[t] : 0);
                    }
                    pay.taps = std::move(taps); pay.creature_route = std::move(routes);
                }
                pay.what = payment_label(p);
                cert.script.push_back(std::move(pay));
            }
            for (const ManaCost& bill : m.extra_bills[p])
            {
                manaoracle::PayOption pay;
                pay.stash = sp.stash; pay.stash_haste = sp.stash_haste; pay.what = bill.ToString();
                cert.script.push_back(std::move(pay));
            }
            if (ahead)
            {
                if (st.def->params.etb_untap_lands > 0)
                {
                    manaoracle::PayOption untap;
                    untap.what = "untap-lands";
                    untap.untap_count = st.def->params.etb_untap_lands;
                    for (const Group& g : gs)
                    {
                        if (!g.untap || g.pinned || g.untap_pos != static_cast<int>(p)) { continue; }
                        const Source& source = m.srcs[static_cast<std::size_t>(g.src)];
                        TurnSolver::PreTap target;
                        target.name = source.name; target.num = source.cert_num;
                        untap.taps.push_back(std::move(target));
                    }
                    cert.script.push_back(std::move(untap));
                }
            }
        }
    }
    else if (m.native_bills || std::find(haste_taken.begin(), haste_taken.end(), 1) != haste_taken.end())
    {
        // Preserve the checker's payment multiplicities, but carry the actual bill in native form so the final
        // plan helper cannot replace it with the original pins.cost label. Tap and stash attribution is unchanged.
        std::vector<int> entry_step;
        cert.script = ScriptFromSteps(q, cert, &entry_step);
        for (std::size_t i = 0; i < cert.script.size(); ++i)
        {
            const auto at = std::find(ord.begin(), ord.end(), entry_step[i]);
            cert.script[i].what = payment_label(static_cast<std::size_t>(at - ord.begin()));
        }
    }
    cert.floats_after.white = flt[0]; cert.floats_after.blue = flt[1]; cert.floats_after.black = flt[2];
    cert.floats_after.red = flt[3]; cert.floats_after.green = flt[4]; cert.floats_after.colorless = flt[5];
    cert.floats_after.wild = flt[7];
}

void BuildCertificate(const LineQuery& q, const LineModel& m, const std::vector<int>& ord, const std::vector<Group>& gs,
                      const std::vector<Demand>& dem, const Solved& sol, Verdict& v)
{
    if (m.event_steps.empty()) { BuildCertificateCore(q, m, ord, gs, dem, sol, v); return; }
    LineQuery events = q;
    events.steps = m.event_steps;
    std::vector<int> event_order(events.steps.size());
    std::iota(event_order.begin(), event_order.end(), 0);
    BuildCertificateCore(events, m, event_order, gs, dem, sol, v);
    Certificate expanded = std::move(v.cert);
    if (expanded.script.empty())
    {
        std::vector<int> entry_step;
        expanded.script = ScriptFromSteps(events, expanded, &entry_step);
        for (std::size_t i = 0; i < expanded.script.size(); ++i)
        { expanded.script[i].what = events.steps[static_cast<std::size_t>(entry_step[i])].pins.cost.ToString(); }
    }
    v.cert = Certificate{};
    v.cert.order = ord;
    v.cert.script = std::move(expanded.script);
    v.cert.floats_after = expanded.floats_after;
    v.cert.per_step.assign(ord.size(), StepPayment{});
    for (std::size_t i = 0; i < expanded.per_step.size(); ++i)
    {
        StepPayment& out = v.cert.per_step[static_cast<std::size_t>(m.event_outer_pos[i])];
        const StepPayment& in = expanded.per_step[i];
        out.taps.insert(out.taps.end(), in.taps.begin(), in.taps.end());
        out.stash = in.stash; out.stash_haste = in.stash_haste;
    }
}

// ---- DIAGNOSTIC TRACE (MTG_RESOURCE_TRACE=1, default off; MTG_RESOURCE_TRACE_TURN=<n> limits it to one turn) -----
// One block per solved query: the line, every source's lanes, the verdict and the certificate's taps. Reporting only.
bool TraceOn(const GameState& s)
{
    static const bool on = EnvOn("MTG_RESOURCE_TRACE");
    static const int turn = EnvInt("MTG_RESOURCE_TRACE_TURN", 0);
    return on && (turn == 0 || s.turn_number == turn);
}
std::string MaskText(Mask m)
{
    std::string o;
    for (int c = 0; c < 6; ++c) { if (m & Bit(c)) { o.push_back("WUBRGC"[c]); } }
    return o.empty() ? "-" : o;
}
std::string LanesText(const std::vector<Lane>& ls)
{
    std::string o;
    for (const Lane& l : ls)
    {
        o += " " + MaskText(l.mask) + "x" + std::to_string(l.cap);
        if (l.role != 0) { o += "r" + std::to_string(l.role); }
        if (l.alt != 0) { o += "a" + std::to_string(l.alt); }
        if (l.life != 0) { o += "L"; }
        if (l.creature_only) { o += "K"; }
        if (l.haste) { o += "H"; }
    }
    return o;
}
void TraceQuery(const LineQuery& q, const BoardModel& bm, const Verdict& v)
{
    std::string o = "[resource] T" + std::to_string(q.board->turn_number) + " site=" + q.site + " line=";
    for (const Step& st : q.steps)
    {
        o += (st.kind == StepKind::Land ? "land:" : "") + (st.def != nullptr ? st.def->card.m_name.str() : st.action.card_name.str());
        o += "{" + st.pins.cost.ToString() + "}";
        if (st.pins.aura_host != 0) { o += "@" + std::to_string(st.pins.aura_host); }
        o += "|";
    }
    o += " -> " + std::string(v.kind == Verdict::Payable ? "PAYABLE" : v.kind == Verdict::Unpayable ? "UNPAYABLE" : "OTHER")
       + " fail_step=" + std::to_string(v.fail_step) + " " + v.unmodeled_reason;
    if (v.kind == Verdict::Unpayable && q.plan != nullptr)
    {
        // Does the ENGINE's own apply realise it? (A refusal the engine's payment contradicts is a model defect.)
        GameState end;
        const CertCheck cc = CheckCertificate(q, Certificate{}, &end);
        o += std::string(" engine-apply=") + CertResultName(cc.result) + " " + cc.why;
        if (cc.result == CertCheck::Pass)
        {
            // Where each step's card ended up (a "pass" is only the drop sinks' silence: a cast resized by the apply,
            // e.g. a multikicker or X re-fill, resolves without a drop).
            const int ap = end.active_player_index;
            o += " end:hand=" + std::to_string(end.players[static_cast<std::size_t>(ap)].hand.size())
               + "/" + std::to_string(q.board->players[static_cast<std::size_t>(ap)].hand.size())
               + " float=" + std::to_string(end.floating_mana.Total());
            for (const Permanent& pm : end.battlefield)
            {
                if (pm.controller_index != ap || !pm.entered_this_turn) { continue; }
                o += " +" + pm.card.m_name.str() + (pm.tapped ? "[T]" : "");
                if (pm.counters.size() > 0) { o += "(" + pm.counters.KeyFragment() + ")"; }
            }
            // Which of the board's permanents the apply tapped (before: untapped).
            o += " tapped:";
            for (const Permanent& pm : end.battlefield)
            {
                if (pm.controller_index != ap || !pm.tapped) { continue; }
                bool was_untapped = false;
                for (const Permanent& b : q.board->battlefield) { if (b.card.m_number == pm.card.m_number && !b.tapped) { was_untapped = true; } }
                if (was_untapped) { o += " " + pm.card.m_name.str() + "#" + std::to_string(pm.card.m_number); }
            }
        }
    }
    if (v.kind == Verdict::Payable && q.plan != nullptr)
    {
        const CertCheck cc = CheckCertificate(q, v.cert);   // the solver's own certificate, replayed
        o += std::string(" cert=") + CertResultName(cc.result) + " entry=" + std::to_string(cc.fail_entry) + " " + cc.why;
    }
    {
        const ManaPool& f0 = q.board->floating_mana;
        o += " float0=w" + std::to_string(f0.white) + "u" + std::to_string(f0.blue) + "b" + std::to_string(f0.black)
           + "r" + std::to_string(f0.red) + "g" + std::to_string(f0.green) + "c" + std::to_string(f0.colorless)
           + "h" + std::to_string(q.board->floating_haste_c);
    }
    o += "\n";
    std::vector<int> anchor(q.steps.size());
    std::iota(anchor.begin(), anchor.end(), 0);
    const LineModel lm = BuildLine(q, bm, anchor);   // board + in-line sources
    for (const Source& src : lm.srcs)
    {
        o += "   src " + src.name + "#" + std::to_string(src.num) + " k" + std::to_string(static_cast<int>(src.kind))
           + " avail=" + std::to_string(src.avail) + (src.tapped_now ? " TAPPED" : "") + " lanes:" + LanesText(src.lanes);
        if (!src.fed_out.empty()) { o += " fed(" + MaskText(src.feed_mask) + "):" + LanesText(src.fed_out); }
        for (const ScaledProfile& profile : src.profiles)
        {
            o += " profile@" + std::to_string(profile.time) + "=";
            for (int colour = 0; colour < 5; ++colour)
            { o += (colour ? "," : "") + std::to_string(profile.yield[static_cast<std::size_t>(colour)]); }
        }
        o += "\n";
    }
    for (const std::string& w : lm.soft_unmodeled) { o += "   soft: " + w + "\n"; }
    for (const Demand& d : lm.demands) { o += "   bill t=" + std::to_string(d.time) + " " + MaskText(d.mask) + "x" + std::to_string(d.amount) + " pos=" + std::to_string(d.pos) + "\n"; }
    for (std::size_t p = 0; p < v.cert.per_step.size(); ++p)
    {
        o += "   step " + std::to_string(p) + " (" + std::to_string(v.cert.order[p]) + "):";
        for (const Tap& t : v.cert.per_step[p].taps)
        {
            o += " " + t.tap.name + "#" + std::to_string(t.tap.num) + ":";
            if (!t.tap.combo.empty()) { for (int c : t.tap.combo) { o.push_back("WUBRGC"[c]); } }
            else if (t.tap.color >= 0) { o.push_back("WUBRGC"[t.tap.color]); }
            for (int c : t.tap.aura_colors) { o += "+"; o.push_back("WUBRGC"[c]); }
            if (t.tap.feed_color >= 0) { o += "<"; o.push_back("WUBRGC"[t.tap.feed_color]); }
            if (!t.tap.feed_colors.empty())
            { o += "<"; for (int colour : t.tap.feed_colors) { o.push_back("WUBRGC"[colour]); } }
        }
        const ManaPool& sh = v.cert.per_step[p].stash;
        o += " stash=w" + std::to_string(sh.white) + "u" + std::to_string(sh.blue) + "b" + std::to_string(sh.black)
           + "r" + std::to_string(sh.red) + "g" + std::to_string(sh.green) + "c" + std::to_string(sh.colorless)
           + "h" + std::to_string(v.cert.per_step[p].stash_haste) + " pays=" + std::to_string(v.cert.per_step[p].payments) + "\n";
    }
    std::fputs(o.c_str(), stderr);
}

// ORDERS (USER 2026-12-10: "If there are ordering issues I think we can take those up explictly. I don't want to
// search every order."). A line is tried in the plan's own order, then in the engine rule's reorders (the order rule:
// every enabler first in plan order, then every enabler cheapest first, the plain steps after them in plan order) --
// never a permutation search. MTG_RESOURCE_ORDER_RULE (default ON; =0: the plan's order alone).
// MTG_RESOURCE_ORDER_SEARCH=1 is a DIAGNOSTIC (default OFF): after the rule orders fail, the old enabler-permutation
// search runs and a payable order it finds is printed as an ORDERING CASE ([resource-ordering-case], for the USER to
// take up explicitly); with it on the verdict is the search's, as before session 6.
bool OrderRuleOn() { static const bool v = EnvOn("MTG_RESOURCE_ORDER_RULE", true); return v; }
bool OrderSearchDiagOn() { static const bool v = EnvOn("MTG_RESOURCE_ORDER_SEARCH"); return v; }

// ---- the memo ----------------------------------------------------------------------------------------
struct MemoEntry { Verdict v; long long units = 0, life_bound = 0; };
thread_local std::map<std::string, std::array<long long, 5>> t_order_census;   // MTG_RESOURCE_ORDER_SEARCH (OrderCensus)
thread_local KeyMap<MemoEntry> t_memo;
thread_local std::string t_last_key;
thread_local int t_bill_proof_depth = 0;
// Physical work, including failed lower-bound witnesses; no reset inside a proof.
thread_local std::array<long long, 6> t_bill_work{}; // calls, relaxed calls, proofs, relaxed passes, proof ns, relaxed ns
thread_local std::array<long long, 4> t_scaled_work{}; // queries, accepted, extra complete proofs, proof elapsed ns
thread_local int t_scaled_proof_depth = 0;
thread_local bool t_scaled_model_refusal = false;   // the last top-level Solve was a scaled line's MODEL refusal
thread_local int t_life_proof_depth = 0;
// Physical work only: checks, repairs, additional flows, repairs proved, check ns, repair ns.
thread_local std::array<long long, 6> t_life_work{};
constexpr std::size_t kMemoMax = 200000;

// BYTE CAPS ON A'S CROSS-GAME CACHES (mem1044, 2026-12-13). The memo and augment's part / candidate caches were capped
// by ENTRY count only (200,000 memo entries, 400,000 boards, 400,000 candidates), which at the measured ~1.25 KB per memo
// entry, ~1.3 KB per board and ~0.8 KB per candidate let one worker thread hold ~1.1 GB, and jemalloc keeps a
// thread's high-water mark resident: 24 workers reached the 30 GB RSS cap in long pooled batches. Each cache now also
// clears when its estimated heap bytes pass its share of a per-thread budget. EXACT: every one of these caches is keyed
// by complete model keys (a hit returns what a recomputation returns, and a memo hit replays the stored units), and
// each was already cleared wholesale at its entry cap -- a byte cap only moves where that clear happens. Verified on
// identity runs (win turn, digest and units of every game unchanged). MTG_MANA_CACHE_MB=<n> (value-carrying, for
// measurement; unset / empty / 0 = the default) sets the per-thread budget in MB: half to the memo, a quarter each to
// augment's boards and candidates.
std::size_t CacheBudgetBytes()
{
    static const std::size_t v = []
    {
        const char* e = std::getenv("MTG_MANA_CACHE_MB");
        const long long mb = e != nullptr ? std::atoll(e) : 0;
        return static_cast<std::size_t>(mb > 0 ? mb : 128) << 20;
    }();
    return v;
}
std::size_t MemoBytesMax() { return CacheBudgetBytes() / 2; }
std::size_t AugPartBytesMax() { return CacheBudgetBytes() / 4; }
std::size_t AugCandBytesMax() { return CacheBudgetBytes() / 4; }
// Heap bytes of an object's owned buffers (estimates: capacity times element size, strings past the SSO buffer).
std::size_t HeapBytes(const std::string& s) { return s.capacity() > 15 ? s.capacity() + 1 : 0; }
template <class T> std::size_t VecBytes(const std::vector<T>& v) { return v.capacity() * sizeof(T); }
std::size_t HeapBytes(const TurnSolver::PreTap& t)
{ return HeapBytes(t.name) + VecBytes(t.aura_colors) + VecBytes(t.combo) + VecBytes(t.feed_colors); }
std::size_t HeapBytes(const Verdict& v)
{
    std::size_t n = VecBytes(v.cert.order) + VecBytes(v.cert.per_step) + VecBytes(v.cert.script) + HeapBytes(v.unmodeled_reason)
                  + VecBytes(v.stats.uses);
    for (const StepPayment& sp : v.cert.per_step) { n += VecBytes(sp.taps); for (const Tap& t : sp.taps) { n += HeapBytes(t.tap); } }
    for (const manaoracle::PayOption& o : v.cert.script)
    {
        n += VecBytes(o.taps) + VecBytes(o.creature_route) + HeapBytes(o.what);
        for (const TurnSolver::PreTap& t : o.taps) { n += HeapBytes(t); }
    }
    for (const ChoiceUse& u : v.stats.uses) { n += HeapBytes(u.kind); }
    return n;
}
// An unordered_map node: the value plus the next pointer and the cached hash; and the bucket slot it adds.
template <class K, class V> constexpr std::size_t kNodeBytes = sizeof(std::pair<const K, V>) + 3 * sizeof(void*);
thread_local std::size_t t_memo_bytes = 0;

// A conservative bound, not a price: count each scripted activation once,
// including a paid host whose Aura supplies the units. Suppressed abilities
// and prevented damage may make it too high; the engine check below decides.
// Cache this with the original witness, never the life-dependent repair.
long long CertificateLifeBound(const LineQuery& q, const Certificate& cert)
{
    if (cert.Empty()) { return 0; }
    long long bound = 0;
    for (const Step& step : q.steps) { bound += std::max(0, step.pins.phyrexian_life); }
    auto tap_fee = [&](const TurnSolver::PreTap& tap)
    {
        const auto* def = CardDatabase::Instance().Lookup(tap.name);
        if (def != nullptr) { bound += std::max(0, def->params.tap_self_damage); }
    };
    if (!cert.script.empty())
    { for (const auto& payment : cert.script) { for (const auto& tap : payment.taps) { tap_fee(tap); } } }
    else
    { for (const auto& payment : cert.per_step) { for (const Tap& tap : payment.taps) { tap_fee(tap.tap); } } }
    return bound;
}

Verdict RepairLifeWitness(const LineQuery& q, Verdict original, long long life_bound)
{
    if (original.kind != Verdict::Payable || !q.want_cert || original.cert.Empty()
        || q.plan == nullptr || q.has_continuation || !q.reserve.Empty() || t_life_proof_depth > 0
        || life_bound < q.board->players[static_cast<std::size_t>(q.controller)].life) { return original; }
    struct Guard { Guard() { ++t_life_proof_depth; } ~Guard() { --t_life_proof_depth; } } guard;
    const auto check_start = std::chrono::steady_clock::now();
    ++t_life_work[0];
    const CertCheck checked = CheckCertificate(q, original.cert);
    const auto check_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - check_start).count();
    t_life_work[4] += check_ns;
    original.stats.uses.push_back({ "life-check", 1, checked.ok() ? 1 : 0, check_ns });
    // An underfunded tap or lethal payment is a reason to refine the payment.
    // Script shape/order failures retain their existing diagnostics instead.
    if (checked.ok() || (checked.result != CertCheck::Died && checked.result != CertCheck::TapRefused))
    { return original; }
    bool approximate = false;
    const auto plan = PlanInOrder(q, original.cert.order, &approximate);
    if (approximate) { return original; }
    LineQuery fixed = LineQueryFromPlan(*q.board, plan, q.pre_combat);
    if (fixed.steps.size() != q.steps.size()) { return original; }
    for (std::size_t p = 0; p < fixed.steps.size(); ++p)
    {
        const int i = original.cert.order.empty() ? static_cast<int>(p) : original.cert.order[p];
        // Conditional-bill witnesses can carry an optimistic price in Pins
        // without rewriting the owned Action. Preserve that same fixed bill;
        // the complete proof still prices the actual cast on its actual board.
        fixed.steps[p].pins.cost = q.steps[static_cast<std::size_t>(i)].pins.cost;
    }
    fixed.order = OrderPolicy::Fixed;
    fixed.keep_untapped = q.keep_untapped;
    fixed.augment = q.augment;
    fixed.augment_ext = q.augment_ext;
    fixed.budget = q.budget;
    fixed.want_fail_step = false;
    fixed.has_continuation = q.has_continuation;
    const auto repair_start = std::chrono::steady_clock::now();
    ++t_life_work[1];
    Verdict repaired = ResourceLifeBudgetPrototype(fixed);
    t_life_work[2] += repaired.stats.units;
    if (repaired.kind == Verdict::Payable)
    {
        // Its per-step payments are in the realised order. Restore the original
        // query's step indices, then prove that mapping against the full plan.
        repaired.cert.order = original.cert.order;
        std::string why;
        if (CheckCompleteCertificate(q, repaired.cert, &why)) { ++t_life_work[3]; }
        else
        {
            repaired.kind = Verdict::Unmodeled;
            repaired.cert = Certificate{};
            repaired.unmodeled_reason = "life-budget order mapping: " + why;
        }
    }
    const auto repair_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - repair_start).count();
    t_life_work[5] += repair_ns;
    repaired.stats.uses.insert(repaired.stats.uses.begin(), original.stats.uses.begin(), original.stats.uses.end());
    repaired.stats.uses.push_back({ "life-repair", 1, repaired.kind == Verdict::Payable ? 1 : 0, repair_ns });
    repaired.stats.units += original.stats.units;
    repaired.stats.leaves += original.stats.leaves;
    repaired.stats.route = original.stats.route;
    repaired.stats.ext_ns = original.stats.ext_ns;
    // No repaired result enters the model memo: its strict/SAFE proof reads
    // the actual life total and complete board on every invocation, even hits.
    repaired.stats.memo_hit = false;
    return repaired;
}

class ResourceSolver final : public IPaySolver
{
public:
    const char* Name() const override { return "resource"; }

    static std::vector<int> IdealOrder(const LineQuery& q, const BoardModel& bm, int& conflicts, SearchStats* stats = nullptr);

    bool Relaxed(const LineQuery& q) override
    {
        if (ScaledLine(q)) { return true; } // prefix witness generation does not exhaust enter/death effects
        if (q.steps.empty()) { return true; }
        if (CoupledDamageCostLine(q)) { return true; }
        const BoardModel bm = BuildBoard(q);
        if (!bm.hard.empty()) { return true; }
        std::vector<int> ord(q.steps.size());
        std::iota(ord.begin(), ord.end(), 0);
        if (q.order == OrderPolicy::NearestPayable) { return true; }   // any order: not bounded here yet
        LineModel m = BuildLine(q, bm, ord);
        if (!m.hard_unmodeled.empty() || !m.soft_unmodeled.empty() || !m.refusal_unknown.empty()) { return true; }
        std::vector<int> val(m.choices.size(), kUndecided);
        return Feasible(m, val);
    }

    Verdict Solve(const LineQuery& q) override
    {
        if (!ScaledLine(q) || q.steps.empty()) { Verdict v = SolveBills(q); t_scaled_model_refusal = false; return v; }
        ++t_scaled_work[0];
        if (t_scaled_proof_depth > 0)
        {
            Verdict v; v.kind = Verdict::Unmodeled;
            v.unmodeled_reason = "nested scaled-source proof"; t_scaled_model_refusal = false; return v;
        }
        struct Guard { Guard() { ++t_scaled_proof_depth; } ~Guard() { --t_scaled_proof_depth; } } guard;
        LineQuery witness = q;
        witness.want_cert = true;
        // Complete replay reads beyond the model key. Neither the candidate nor
        // its proof may populate a model-only memo, including the fast probe.
        Verdict result = SolveBills(witness, false);
        // THE SCALED REFUSAL MEMO's store condition (ResourceScaledRefusalProbe): the resource MODEL refused this line
        // and nothing read the engine board on the way -- a coupled cost line's SolveBills runs an engine proof, and
        // RepairLifeWitness can turn a model Payable into a refusal after its engine check ("life-check"; it runs only
        // on a Payable). A Payable's scaled proof below never stores. No budget cut it short (Capped).
        const bool model_refused = result.kind != Verdict::Payable && result.kind != Verdict::Capped
                                && !CoupledDamageCostLine(q)
                                && std::none_of(result.stats.uses.begin(), result.stats.uses.end(),
                                                [](const ChoiceUse& u) { return u.kind == "life-check"; });
        if (result.kind == Verdict::Payable)
        {
            std::string why;
            bool complete = CoupledDamageCostLine(q); // SolveBills already proved that complete witness
            if (!complete)
            {
                ++t_scaled_work[2];
                const auto start = std::chrono::steady_clock::now();
                if (q.augment) { complete = CheckCompleteCertificate(witness, result.cert, &why); }
                else
                {
                    // Legal inspection may spend a held fresh source. Autonomous
                    // augmentation additionally promises the existing SAFE policy.
                    const CertCheck strict = CheckCertificate(witness, result.cert);
                    complete = strict.ok(); why = strict.why;
                }
                const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - start).count();
                t_scaled_work[3] += ns;
                result.stats.uses.push_back({ "scaled-proof", 1, complete ? 1 : 0, ns });
            }
            if (complete) { ++t_scaled_work[1]; t_scaled_model_refusal = false; return result; }
            result.cert = Certificate{};
            result.kind = Verdict::Unmodeled;
            result.unmodeled_reason = "scaled-source witness: " + why;
        }
        else if (result.kind == Verdict::Unpayable)
        {
            result.kind = Verdict::Unmodeled;
            result.unmodeled_reason = "scaled-source prefix witness unavailable (enter/death effects not exhausted)";
        }
        t_scaled_model_refusal = model_refused;
        return result;
    }

    Verdict SolveBills(const LineQuery& q, bool model_memo = true)
    {
        const bool conditional = CoupledDamageCostLine(q);
        if (!conditional) { return SolveModel(q, model_memo); }
        if (t_bill_proof_depth > 0)
        {
            Verdict v; v.kind = Verdict::Unmodeled;
            v.unmodeled_reason = "nested conditional bill proof"; return v;
        }
        ++t_bill_work[0];
        LineQuery lower = q;
        bool cheaper = false;
        for (Step& st : lower.steps)
        {
            if (const auto bill = OptimisticCastBill(st, *q.board))
            { cheaper |= bill->ToString() != st.pins.cost.ToString(); st.pins.cost = *bill; }
        }
        // A proof reads the full engine board, beyond the resource model's key.
        // Neither this result nor the nominal trial may populate its fast memo.
        LineQuery nominal = q;
        nominal.want_cert = lower.want_cert = true;
        nominal.want_fail_step = false;
        Verdict first = SolveModel(nominal, false);
        int proofs = 0;
        long long proof_ns = 0;
        std::string why;
        auto proven = [&](const LineQuery& query, Verdict& verdict)
        {
            const auto start = std::chrono::steady_clock::now();
            ++proofs; ++t_bill_work[2];
            ++t_bill_proof_depth;
            const bool ok = CheckCompleteCertificate(query, verdict.cert, &why);
            --t_bill_proof_depth;
            const long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
            proof_ns += ns; t_bill_work[4] += ns;
            return ok;
        };
        if (first.kind == Verdict::Payable && proven(nominal, first))
        { first.stats.uses.push_back({ "bill-proof", proofs, 0, proof_ns }); return first; }
        if (first.kind == Verdict::Capped) { return first; }
        if (!cheaper)
        {
            if (first.kind == Verdict::Payable)
            {
                first.kind = Verdict::Unmodeled;
                first.unmodeled_reason = "conditional bill witness: " + why;
                first.cert = Certificate{};
            }
            first.stats.uses.push_back({ "bill-proof", proofs, 0, proof_ns });
            return first;
        }
        // One additional invocation of the configured order/choice route with
        // fixed lower bills. No cost enumeration or retry after a failed witness.
        ++t_bill_work[1];
        const auto start = std::chrono::steady_clock::now();
        Verdict result = SolveModel(lower, false);
        const long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
        t_bill_work[5] += ns;
        if (result.kind == Verdict::Payable)
        {
            if (proven(lower, result)) { ++t_bill_work[3]; }
            else
            {
                result.kind = Verdict::Unmodeled;
                result.unmodeled_reason = "conditional bill witness: " + why;
                result.cert = Certificate{};
            }
        }
        result.stats.units += first.stats.units;
        result.stats.uses.push_back({ "bill-relaxation", 1, 1, ns });
        result.stats.uses.push_back({ "bill-proof", proofs, 0, proof_ns });
        return result;
    }

    Verdict SolveModel(const LineQuery& q, bool memo)
    {
        Verdict v;
        t_last_key.clear();
        if (q.steps.empty()) { v.kind = Verdict::Payable; return v; }   // DO NOTHING: the idle pass is always payable
        // The key first, without copying the board part (a memo hit -- most asks -- needs nothing else).
        std::vector<char> let;
        LineFacts(q, let);
        // One board-part lookup per query: nothing below calls BoardPart before the copy (StepKey reads only the
        // engine board), so the cached part is still this query's and a second fingerprint would be a repeat.
        const BoardModel& part = BoardPart(q);
        std::string key = part.key;
        // An unmemoized query (a scaled witness, a conditional bill's trials) never looks its key up, and its model reads
        // only the board half (IsEnabler's per-board cache); the line half is built for the memo and the diagnostic
        // MTG_AUGMENT_KEY_CHECK (which reads it back through ResourceLastModelKey) alone.
        static const bool s_key_check = EnvOn("MTG_AUGMENT_KEY_CHECK");
        if (memo || s_key_check)
        {
            AppendLineKey(q, let, key);
            if (q.augment) { KeyInt(key, -2); KeyInt(key, q.augment_ext ? 1 : 0); }
            // Gate queries omit the certificate to save work. A final-plan payment must not reuse their cached
            // Payable verdict without its taps, so keep certificate-bearing augment queries in a separate memo slot.
            if (q.augment && q.want_cert) { KeyInt(key, -3); }
            t_last_key = key;
        }
        auto it = memo ? t_memo.find(key) : t_memo.end();   // an unmemoized query never reads the entry
        if (memo && it != t_memo.end())
        {
            Verdict hit = it->second.v;
            hit.stats.memo_hit = true;
            hit.stats.ext_ns = 0;
            if (q.budget != nullptr && it->second.units > 0) { q.budget->Consume(it->second.units); }   // replay the charge
            return RepairLifeWitness(q, std::move(hit), it->second.life_bound);
        }
        BoardModel bm = part;
        bm.land_enters_tapped = std::move(let);
        bm.key = std::move(key);
        v = q.augment ? SolveAugmentUncached(q, bm) : SolveUncached(q, bm);
        // A BREAKPOINT CONTINUATION (casts drawn mid-line that the steps do not list): the listed steps are a part of
        // the line, so their refusal is the line's; their payment is not (the continuation's bills are unseen).
        if (q.has_continuation && v.kind == Verdict::Payable)
        {
            const int route = v.stats.route;
            v = Verdict{}; v.kind = Verdict::Unmodeled; v.unmodeled_reason = "breakpoint continuation (listed steps payable)";
            v.stats.route = route;
        }
        const long long life_bound = v.kind == Verdict::Payable ? CertificateLifeBound(q, v.cert) : 0;
        if (memo && v.kind != Verdict::Capped)
        {
            if (t_memo.size() >= kMemoMax || t_memo_bytes >= MemoBytesMax()) { t_memo.clear(); t_memo_bytes = 0; }
            const auto ins = t_memo.emplace(bm.key, MemoEntry{ v, v.stats.units, life_bound });
            if (ins.second)
            {
                t_memo_bytes += kNodeBytes<std::string, MemoEntry> + HeapBytes(ins.first->first)
                              + HeapBytes(ins.first->second.v);
            }
        }
        v = RepairLifeWitness(q, std::move(v), life_bound);
        if (TraceOn(*q.board)) { TraceQuery(q, bm, v); }
        return v;
    }

private:
    // One realised order, every choice at its FIRST domain value (the latest Aura window, the first filter mode, ...):
    // one flow, no branching. Payable carries the certificate.
    Verdict DirectLeaf(const LineQuery& q, const LineModel& m, const std::vector<int>& ord, bool* ok, SearchStats& ss)
    {
        Verdict v;
        std::vector<int> val(m.choices.size(), kUndecided);
        for (std::size_t c = 0; c < m.choices.size(); ++c) { if (!m.choices[c].domain.empty()) { val[c] = m.choices[c].domain.front(); } }
        std::vector<Group> gs; std::vector<Demand> extra;
        std::vector<Demand> dem;
        Solved sol;
        bool short_total = false;
        auto attempt = [&]()
        {
            GroupsFor(m, val, gs, extra);
            dem = m.demands; dem.insert(dem.end(), extra.begin(), extra.end());
            long long need = 0, cap = 0;
            for (const Demand& x : dem) { need += x.amount; }
            for (const Group& g : gs) { cap += g.cap; }
            short_total = need > cap;
            if (short_total) { return false; }
            sol = q.want_cert ? RunFlow(gs, dem, /*use_cost=*/true, /*want_use=*/true, m.energy)
                              : RunFlow(gs, dem, /*use_cost=*/false, /*want_use=*/false, m.energy);
            return sol.ok;
        };
        *ok = attempt();
        // Usually the outlet survives to the final bill: no extra flow. If that timing cannot pay,
        // try earlier retirement cuts, keeping every other choice fixed. This can launch a ritual or
        // convert the old bodies up front, but never spends bodies born after the outlet is gone.
        if (!*ok && !short_total)
        {
            for (std::size_t c = 0; c < m.choices.size(); ++c)
            {
                const Choice& ch = m.choices[c];
                if (ch.kind != ChoiceKind::OutletRetire) { continue; }
                const auto t0 = std::chrono::steady_clock::now();
                ++ss.retire_fires; ++t_retire_fires;
                for (std::size_t k = 1; k < ch.domain.size(); ++k)
                {
                    if (q.budget != nullptr && !q.budget->Unlimited() && q.budget->Exhausted())
                    { ss.capped = true; break; }
                    if (q.budget != nullptr) { q.budget->Consume(1); }
                    ++ss.nodes; ++ss.leaves; ++ss.retire_leaves; ++t_retire_tries;
                    val[c] = ch.domain[k];
                    if (attempt()) { *ok = true; break; }
                }
                const long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
                ss.retire_ns += ns; t_retire_ns += ns;
                break;
            }
        }
        if (!*ok) { v.kind = ss.capped ? Verdict::Capped : Verdict::Unpayable; return v; }
        v.kind = Verdict::Payable;
        if (q.want_cert) { BuildCertificate(q, m, ord, gs, dem, sol, v); }
        v.stats.choice_points = static_cast<int>(m.choices.size());
        return v;
    }

    // Try one realised order with the choice DFS. Returns Payable / Unpayable / Unmodeled / Capped.
    Verdict TryOrder(const LineQuery& q, const BoardModel& bm, const std::vector<int>& ord, SearchStats& ss, bool want_cert)
    {
        Verdict v;
        LineModel m = BuildLine(q, bm, ord);
        PreferFundingTapWindows(m, ord, ss);
        if (!m.hard_unmodeled.empty()) { v.kind = Verdict::Unmodeled; v.unmodeled_reason = m.hard_unmodeled; return v; }
        std::vector<int> val(m.choices.size(), kUndecided);
        const bool ok = Search(m, val, 0, q.budget, ss);
        if (ss.capped) { v.kind = Verdict::Capped; return v; }
        if (!ok)
        {
            if (!m.refusal_unknown.empty()) { v.kind = Verdict::Unmodeled; v.unmodeled_reason = m.refusal_unknown; return v; }
            if (!m.soft_unmodeled.empty()) { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "needs unmodelled supply: " + m.soft_unmodeled[0]; return v; }
            v.kind = Verdict::Unpayable;
            return v;
        }
        v.kind = Verdict::Payable;
        if (want_cert)
        {
            std::vector<Group> gs; std::vector<Demand> extra;
            GroupsFor(m, val, gs, extra);
            std::vector<Demand> dem = m.demands; dem.insert(dem.end(), extra.begin(), extra.end());
            const Solved sol = RunFlow(gs, dem, /*use_cost=*/true, /*want_use=*/true, m.energy);
            if (!sol.ok) { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "internal: feasible leaf failed its costed flow"; return v; }
            BuildCertificate(q, m, ord, gs, dem, sol, v);
        }
        v.stats.choice_points = static_cast<int>(m.choices.size());
        return v;
    }

    // The order-free bound: may ANY order pay? ONE relaxed flow (cycle-breaking form: no step funds its own bill).
    static bool OrderFreeFeasible(const LineQuery& q, const BoardModel& bm, const std::vector<int>& anchor)
    {
        LineModel m = BuildLine(q, bm, anchor, /*order_free=*/true);
        if (!m.hard_unmodeled.empty()) { return true; }
        std::vector<int> val(m.choices.size(), kUndecided);
        return Feasible(m, val);
    }

    static bool GrantHastesDork(const Step& grant, const Step& dork)
    {
        if (!HasteGrantsOn() || grant.kind != StepKind::Cast || dork.kind != StepKind::Cast
            || grant.def == nullptr || dork.def == nullptr || grant.action.kind != Action::Kind::CastFromHand
            || dork.action.kind != Action::Kind::CastFromHand || !dork.def->card.IsCreature()
            || (dork.def->tmpl != CardTemplate::ManaDork && !dork.def->params.mana_rock)) { return false; }
        const CardParams& g = grant.def->params;
        if (g.other_nontoken_enters_counter_haste > 0) { return true; }
        if (!g.grants_haste) { return false; }
        if (g.affects_all_creatures) { return true; }
        for (const std::string& sub : g.subtypes_affected)
        { for (const std::string& ds : dork.def->card.m_subtypes) { if (sub == ds) { return true; } } }
        return false;
    }

    static bool IsEnabler(const LineQuery& q, const BoardModel& bm, int step)
    {
        const Step& st = q.steps[static_cast<std::size_t>(step)];
        // A land Aura is an enabler even when its host is not on the board alone: the host may be the line's land.
        if (st.kind == StepKind::Land || (st.def != nullptr && st.def->params.is_land_aura)) { return true; }
        // The same board/step recurs in many subsets. Cache only its compiled
        // one-step effect; the haste relationships below still read this whole line.
        // Retain one board at a time, avoiding another large cross-board cache.
        static thread_local std::string board;
        static thread_local std::unordered_map<std::string, bool> effects;
        if (board.size() != bm.board_key_size || board.compare(0, board.size(), bm.key.data(), bm.board_key_size) != 0)
        { board.assign(bm.key.data(), bm.board_key_size); effects.clear(); }
        std::string key;
        StepKey(*q.board, st, bm.land_enters_tapped[static_cast<std::size_t>(step)], key);
        // BuildLine creates the scaled-prefix model if ANY declared step is scaled.
        KeyInt(key, ScaledLine(q));
        auto it = effects.find(key);
        const bool hit = it != effects.end();
        bool effect = hit ? it->second : false;
        static const bool check = EnvOn("MTG_RESOURCE_BOARD_CHECK");
        if (!hit || check)
        {
            const bool fresh = BuildLine(q, bm, std::vector<int>{ step }).enabler_effect[0];
            if (hit && fresh != effect)
            { std::fprintf(stderr, "[resource] ENABLER-CHECK MISMATCH T%d step=%d\n", q.board->turn_number, step); }
            effect = fresh;
            if (!hit)
            {
                if (effects.size() >= kMemoMax) { effects.clear(); }
                effects.emplace(std::move(key), effect);
            }
        }
        if (effect) { return true; }
        for (int i = 0; i < static_cast<int>(q.steps.size()); ++i)
        {
            if (i == step) { continue; }
            const Step& other = q.steps[static_cast<std::size_t>(i)];
            if (GrantHastesDork(st, other) || GrantHastesDork(other, st)) { return true; }
        }
        return false;
    }

    // The engine rule's reorders of the anchor (the order rule; see OrderRuleOn), excluding the anchor itself.
    static std::vector<std::vector<int>> RuleOrders(const LineQuery& q, const BoardModel& bm, const std::vector<int>& anchor,
                                                    std::vector<int>& ena, std::vector<int>& plain)
    {
        std::vector<std::vector<int>> out;
        const int n = static_cast<int>(anchor.size());
        for (int i = 0; i < n; ++i) { (IsEnabler(q, bm, i) ? ena : plain).push_back(i); }
        if (!OrderRuleOn() || ManaIdealOrderEnabled()) { return out; }
        std::vector<int> hoist = ena; hoist.insert(hoist.end(), plain.begin(), plain.end());
        std::vector<int> cheap = ena;
        auto mv = [&](int i) { return q.steps[static_cast<std::size_t>(i)].pins.cost.ManaValue(); };
        std::stable_sort(cheap.begin(), cheap.end(), [&](int a, int b) { return mv(a) < mv(b); });
        cheap.insert(cheap.end(), plain.begin(), plain.end());
        std::vector<int> haste = cheap;
        bool haste_pair = false;
        for (int grant : cheap)
        {
            auto at = std::find(haste.begin(), haste.end(), grant);
            if (at == haste.end()) { continue; }
            auto first_dork = at;
            for (auto it = haste.begin(); it != at; ++it)
            { if (GrantHastesDork(q.steps[static_cast<std::size_t>(grant)], q.steps[static_cast<std::size_t>(*it)]))
              { first_dork = it; break; } }
            if (first_dork != at)
            {
                const std::size_t slot = static_cast<std::size_t>(first_dork - haste.begin());
                haste.erase(at);
                haste.insert(haste.begin() + static_cast<std::ptrdiff_t>(slot), grant);
                haste_pair = true;
            }
        }
        const std::vector<const std::vector<int>*> candidates = haste_pair
            ? std::vector<const std::vector<int>*>{ &haste, &hoist, &cheap }
            : std::vector<const std::vector<int>*>{ &hoist, &cheap };
        for (const std::vector<int>* o : candidates)
        {
            if (*o == anchor) { continue; }
            if (std::find(out.begin(), out.end(), *o) != out.end()) { continue; }
            out.push_back(*o);
        }
        return out;
    }

    // DIAGNOSTIC ONLY (MTG_RESOURCE_ORDER_SEARCH): the pre-session-6 enabler-permutation search.
    Verdict OrderSearch(const LineQuery& q, const BoardModel& bm, const std::vector<int>& anchor, const std::vector<int>& ena,
                        const std::vector<int>& plain, SearchStats& ss, long long& leaves)
    {
        const int n = static_cast<int>(anchor.size());
        Verdict best; best.kind = Verdict::Unpayable;
        if (ena.size() > 7) { best.kind = Verdict::Unmodeled; best.unmodeled_reason = "order search over more than 7 enablers not built"; return best; }
        std::vector<std::vector<int>> perms;
        std::vector<int> p = ena;
        do { perms.push_back(p); } while (std::next_permutation(p.begin(), p.end()));
        auto inv = [](const std::vector<int>& x) { int k = 0; for (std::size_t i = 0; i < x.size(); ++i) for (std::size_t j = i + 1; j < x.size(); ++j) { if (x[i] > x[j]) { ++k; } } return k; };
        std::stable_sort(perms.begin(), perms.end(), [&](const auto& a, const auto& b) { return inv(a) < inv(b); });
        for (const std::vector<int>& e : perms)
        {
            std::vector<int> merged; std::size_t ei = 0;
            for (int i = 0; i < n; ++i)
            { const bool is_e = std::find(ena.begin(), ena.end(), i) != ena.end(); merged.push_back(is_e ? e[ei++] : i); }
            Verdict t; t.kind = Verdict::Unpayable;
            if (merged != anchor) { ++leaves; t = TryOrder(q, bm, merged, ss, true); }
            if (t.kind != Verdict::Unpayable) { return t; }
            std::vector<int> last = e; last.insert(last.end(), plain.begin(), plain.end());
            if (last == merged) { continue; }
            ++leaves;
            t = TryOrder(q, bm, last, ss, true);
            if (t.kind != Verdict::Unpayable) { return t; }
        }
        return best;
    }

    // A step as the ordering-case report names it: land:, the card, and for an Aura its host's name and state on the
    // board (T tapped / U untapped) or L (a land the line plays).
    static std::string StepDesc(const LineQuery& q, const Step& st)
    {
        std::string o = (st.kind == StepKind::Land ? "land:" : "") + (st.def != nullptr ? st.def->card.m_name.str() : st.action.card_name.str());
        if (st.pins.aura_host != 0)
        {
            std::string h = "@L";
            for (const Permanent& p : q.board->battlefield)
            { if (p.card.m_number == st.pins.aura_host) { h = "@" + p.card.m_name.str() + (p.tapped ? "(T)" : "(U)"); } }
            o += h;
        }
        return o;
    }
    static std::string OrderSignature(const LineQuery& q, const BoardModel& bm)
    {
        std::vector<std::string> e;
        for (int i = 0; i < static_cast<int>(q.steps.size()); ++i)
        { if (IsEnabler(q, bm, i)) { e.push_back(StepDesc(q, q.steps[static_cast<std::size_t>(i)])); } }
        if (e.size() < 2) { return {}; }
        std::sort(e.begin(), e.end());
        std::string sig;
        for (const std::string& x : e) { sig += x + "|"; }
        return sig;
    }

    static void PrintOrderingCase(const LineQuery& q, const BoardModel& bm, const Verdict& v, const std::vector<int>& tried)
    {
        // Diagnostic only, after the ideal failed and the order search found a proposed witness.
        // Verify that witness HERE so the low-volume cost-mode census retains replay proof without
        // millions of ordinary shadow records. Failed proofs are reported, never counted as recovery.
        const CertCheck proof = CheckCertificate(q, v.cert);
        std::string o = "[resource-ordering-case] T" + std::to_string(q.board->turn_number) + " site=" + q.site
                      + " seed=" + std::to_string(static_cast<unsigned long long>(q.board->game_seed))
                      + " gi=" + std::to_string(escstats::t_gi) + " job=" + (escstats::t_job != nullptr ? escstats::t_job : "-");
        o += " proof=" + std::string(CertResultName(proof.result)) + " sig=" + OrderSignature(q, bm);
        // Equal names/hosts can conceal a different hand copy or a pinned colour choice.
        // Keep the actual step identities so the report can distinguish those permutations
        // from a second solve of exactly the same order.
        o += " ideal-ids=";
        for (int i : tried) { o += std::to_string(i) + ","; }
        o += " paid-ids=";
        for (int i : v.cert.order) { o += std::to_string(i) + ","; }
        if (ManaIdealOrderEnabled())
        {
            o += " input=";
            for (const Step& st : q.steps) { o += StepDesc(q, st) + "|"; }
        }
        o += " plan=";
        // The fallback is relative to the order we actually tried, not the raw site's incoming vector.
        // Otherwise an ideal-refused line paid in raw order misleadingly prints an empty moved group.
        for (int i : tried) { o += StepDesc(q, q.steps[static_cast<std::size_t>(i)]) + "|"; }
        o += " pays-in=";
        for (int i : v.cert.order) { o += StepDesc(q, q.steps[static_cast<std::size_t>(i)]) + "|"; }
        std::fprintf(stderr, "%s\n", o.c_str());
    }
    // MTG_RESOURCE_ORDER_SEARCH's census: per ENABLER SIGNATURE (the sorted step descriptions of the line's enablers, 2
    // or more), how many solved lines hold it, and how each was answered -- the plan's order, the engine rule's
    // reorders, only another order (the order search: a fallback would fire), or no order. Printed per game
    // ([resource-order-stats], ResourceOrderStatsDump), so a proposed fallback's firing rate can be read per group.
    static void OrderCensus(const LineQuery& q, const BoardModel& bm, int outcome)
    {
        const std::string sig = OrderSignature(q, bm);
        if (sig.empty()) { return; }
        std::array<long long, 5>& c = t_order_census[sig];
        ++c[0]; ++c[static_cast<std::size_t>(1 + outcome)];
    }

    void FinishStats(Verdict& v, const SearchStats& ss)
    {
        if (ss.aura_fires > 0) { v.stats.uses.push_back(ChoiceUse{ "aura-window", static_cast<int>(ss.aura_fires), ss.aura_leaves, ss.aura_ns }); }
        if (ss.untap_fires > 0) { v.stats.uses.push_back(ChoiceUse{ "untap-select", static_cast<int>(ss.untap_fires), ss.untap_leaves, ss.untap_ns }); }
        if (ss.filter_fires > 0) { v.stats.uses.push_back(ChoiceUse{ "filter-mode", static_cast<int>(ss.filter_fires), ss.filter_leaves, ss.filter_ns }); }
        if (ss.colour_fires > 0) { v.stats.uses.push_back(ChoiceUse{ "colour-pick", static_cast<int>(ss.colour_fires), ss.colour_leaves, ss.colour_ns }); }
        if (ss.retire_fires > 0) { v.stats.uses.push_back(ChoiceUse{ "outlet-retire", static_cast<int>(ss.retire_fires), ss.retire_leaves, ss.retire_ns }); }
        if (ss.priority_probes > 0) { v.stats.uses.push_back(ChoiceUse{ "aura-priority", 1, ss.priority_probes + ss.priority_complete, ss.priority_ns }); }
        v.stats.leaves = ss.leaves;
        v.stats.units = ss.nodes;
    }

    void LocateFailStep(const LineQuery& q, const BoardModel& bm, const std::vector<int>& anchor, Verdict& v)
    {
        // The first step no payment reaches: the shortest infeasible prefix of the anchor, by bisection (a prefix's
        // feasibility is near-monotone in its length; the field is best-effort reporting).
        int lo = 1, hi = static_cast<int>(anchor.size());
        while (lo < hi)
        {
            const int mid = (lo + hi) / 2;
            std::vector<int> pre(anchor.begin(), anchor.begin() + mid);
            SearchStats s2;
            if (TryOrder(q, bm, pre, s2, false).kind == Verdict::Unpayable) { hi = mid; } else { lo = mid + 1; }
        }
        v.fail_step = hi - 1;
    }

    // MODE 1 (the gate / consider answer, and every shadow): the plan's order with the choice DFS, then -- for a site
    // that lets the engine reorder -- the order-free bound and the engine rule's reorders. No order search.
    static std::vector<int> AnchorOrder(const LineQuery& q, const BoardModel& bm, int& conflicts, SearchStats& ss)
    {
        if (ManaIdealOrderEnabled() && q.order == OrderPolicy::NearestPayable)
        { return IdealOrder(q, bm, conflicts, &ss); }
        std::vector<int> anchor(q.steps.size());
        std::iota(anchor.begin(), anchor.end(), 0);
        return anchor;
    }

    Verdict SolveUncached(const LineQuery& q, const BoardModel& bm)
    {
        SearchStats ss;
        const int n = static_cast<int>(q.steps.size());
        if (n > 250) { Verdict v; v.kind = Verdict::Unmodeled; v.unmodeled_reason = "line too long"; return v; }
        int conflicts = 0;
        const std::vector<int> anchor = AnchorOrder(q, bm, conflicts, ss);
        if (conflicts > 0)
        { Verdict v; v.kind = Verdict::Unmodeled; v.unmodeled_reason = "conflicting ideal ordering constraints"; return v; }
        Verdict v = TryOrder(q, bm, anchor, ss, true);
        v.stats.route = v.kind == Verdict::Payable ? 2 : 5;
        int census = v.kind == Verdict::Payable ? 0 : 3;   // 0 plan order, 1 rule reorder, 2 only another order, 3 none
        if (v.kind == Verdict::Unpayable && q.order == OrderPolicy::NearestPayable)
        {
            const auto t0 = std::chrono::steady_clock::now();
            const bool may_pay = OrderFreeFeasible(q, bm, anchor);
            const long long bound_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
            long long rule_leaves = 0, rule_ns = 0, search_leaves = 0, search_ns = 0;
            if (!may_pay) { v.stats.route = 1; }
            else
            {
                const auto t1 = std::chrono::steady_clock::now();
                std::vector<int> ena, plain;
                for (const std::vector<int>& o : RuleOrders(q, bm, anchor, ena, plain))
                {
                    ++rule_leaves;
                    const Verdict t = TryOrder(q, bm, o, ss, true);
                    if (t.kind != Verdict::Unpayable) { v = t; v.stats.route = t.kind == Verdict::Payable ? 3 : 5; if (t.kind == Verdict::Payable) { census = 1; } break; }
                }
                rule_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t1).count();
                if (v.kind == Verdict::Unpayable && OrderSearchDiagOn())
                {
                    const auto t2 = std::chrono::steady_clock::now();
                    const Verdict t = OrderSearch(q, bm, anchor, ena, plain, ss, search_leaves);
                    search_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t2).count();
                    if (t.kind == Verdict::Payable) { PrintOrderingCase(q, bm, t, anchor); census = 2; }
                    if (t.kind != Verdict::Unpayable) { v = t; v.stats.route = 6; }
                }
            }
            v.stats.uses.push_back(ChoiceUse{ "order-bound", 1, 1, bound_ns });
            if (rule_leaves > 0) { v.stats.uses.push_back(ChoiceUse{ "order-rule", 1, rule_leaves, rule_ns }); }
            if (search_leaves > 0) { v.stats.uses.push_back(ChoiceUse{ "order-search", 1, search_leaves, search_ns }); }
        }
        if (OrderSearchDiagOn()) { OrderCensus(q, bm, census); }
        if (v.kind == Verdict::Unpayable && q.want_fail_step) { LocateFailStep(q, bm, anchor, v); }
        FinishStats(v, ss);
        return v;
    }

    // AUGMENT (MTG_MANA_SOLVER_AUGMENT): today's checks refused the line. The order-free bound (one flow) first; then
    // the DIRECT route -- the plan's order, then the engine rule's reorders, each ONE flow with every choice at its
    // first value; then (q.augment_ext) the EXTENSION -- the choice DFS on the same orders. No order search.
    Verdict SolveAugmentUncached(const LineQuery& q, const BoardModel& bm)
    {
        SearchStats ss;
        Verdict v; v.kind = Verdict::Unpayable; v.stats.route = 5;
        const int n = static_cast<int>(q.steps.size());
        if (n > 250) { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "line too long"; return v; }
        int conflicts = 0;
        const std::vector<int> anchor = AnchorOrder(q, bm, conflicts, ss);
        if (conflicts > 0)
        { v.kind = Verdict::Unmodeled; v.unmodeled_reason = "conflicting ideal ordering constraints"; return v; }
        const bool reorder = q.order == OrderPolicy::NearestPayable;
        if (reorder ? !OrderFreeFeasible(q, bm, anchor) : false) { v.stats.route = 1; return v; }
        std::vector<std::vector<int>> orders{ anchor };
        bool rules_added = false;
        std::vector<int> ena, plain;
        std::string unmodeled;
        for (std::size_t oi = 0; oi < orders.size(); ++oi)
        {
            LineModel m = BuildLine(q, bm, orders[oi]);
            PreferFundingTapWindows(m, orders[oi], ss);
            if (!m.hard_unmodeled.empty()) { if (unmodeled.empty()) { unmodeled = m.hard_unmodeled; } }
            else
            {
                bool ok = false;
                Verdict t = DirectLeaf(q, m, orders[oi], &ok, ss);
                if (ok || ss.capped) { t.stats.route = oi == 0 ? 2 : 3; FinishStats(t, ss); return t; }
                if (unmodeled.empty() && !m.refusal_unknown.empty()) { unmodeled = m.refusal_unknown; }
            }
            if (oi == 0 && reorder && !rules_added)
            {
                rules_added = true;
                for (std::vector<int>& o : RuleOrders(q, bm, anchor, ena, plain)) { orders.push_back(std::move(o)); }
            }
        }
        if (q.augment_ext)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (const std::vector<int>& o : orders)
            {
                const Verdict t = TryOrder(q, bm, o, ss, q.want_cert);
                if (t.kind == Verdict::Payable) { v = t; v.stats.route = 4; break; }
                if (t.kind == Verdict::Capped) { v = t; break; }
            }
            v.stats.ext_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
        }
        if (v.kind == Verdict::Unpayable && !unmodeled.empty()) { const long long e = v.stats.ext_ns; v = Verdict{}; v.kind = Verdict::Unmodeled; v.unmodeled_reason = unmodeled; v.stats.route = 5; v.stats.ext_ns = e; }
        FinishStats(v, ss);
        return v;
    }
};

// USER's Aura rule: a stronger Aura can precede weaker Auras when the existing
// resource model funds its fixed accelerator prefix while preserving a later tap.
// That tap can be the host itself or an existing untapper which grows with the Aura.
// Prefix funding is checked with fixed assignments. At most one stronger-first candidate
// per query is then checked completely before selecting the ideal; no cast permutations.
void PreferAuraBeforePreservedTap(const LineQuery& q, const BoardModel& bm, std::vector<int>& order,
                               SearchStats* stats)
{
    if (order.size() > 250) { return; }
    auto ordinary = [&](int i)
    {
        const Step& st = q.steps[static_cast<std::size_t>(i)];
        return st.kind == StepKind::Cast && st.action.kind == Action::Kind::CastFromHand
            && !st.action.sacrifice_land && !st.action.alt_cost;
    };
    auto bonus = [&](int i)
    {
        const Step& st = q.steps[static_cast<std::size_t>(i)];
        return st.def != nullptr && st.def->params.is_land_aura ? st.def->params.land_aura_extra_mana : 0;
    };
    for (std::size_t start = 0; start < order.size();)
    {
        if (!ordinary(order[start])) { ++start; continue; }
        std::size_t end = start + 1;
        while (end < order.size() && ordinary(order[end])) { ++end; }
        std::vector<int> stronger;
        for (std::size_t k = start; k < end; ++k)
        {
            if (bonus(order[k]) <= 0) { continue; }
            if (std::any_of(order.begin() + static_cast<std::ptrdiff_t>(start),
                            order.begin() + static_cast<std::ptrdiff_t>(k), [&](int i)
                            { return bonus(i) > 0 && bonus(i) < bonus(order[k]); })) { stronger.push_back(order[k]); }
        }
        std::stable_sort(stronger.begin(), stronger.end(), [&](int a, int b) { return bonus(a) > bonus(b); });
        for (int strong : stronger)
        {
            const Step& aura = q.steps[static_cast<std::size_t>(strong)];
            const auto host = std::find_if(bm.srcs.begin(), bm.srcs.end(), [&](const Source& src)
            { return src.land && src.num == aura.pins.aura_host; });
            if (host == bm.srcs.end() || aura.def->params.land_aura_grants_shroud) { continue; }
            const auto at = std::find(order.begin() + static_cast<std::ptrdiff_t>(start),
                                      order.begin() + static_cast<std::ptrdiff_t>(end), strong);
            std::vector<int> accelerators;
            for (auto it = order.begin() + static_cast<std::ptrdiff_t>(start); it != at; ++it)
            {
                const Step& st = q.steps[static_cast<std::size_t>(*it)];
                if (st.def == nullptr) { continue; }
                const CardParams& p = st.def->params;
                if (p.mana_rock && !st.def->card.IsCreature() && !p.enters_tapped && !p.produces.empty()
                    && !p.is_filter && !p.ramp_filter && !p.any_color_filter && !p.creature_mana_only
                    && p.etb_untap_lands == 0 && ManaProducedPerTap(*st.def) > st.pins.cost.ManaValue())
                { accelerators.push_back(*it); }
            }
            std::vector<int> prefix(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(start));
            prefix.insert(prefix.end(), accelerators.begin(), accelerators.end()); prefix.push_back(strong);
            const auto t0 = std::chrono::steady_clock::now();
            ++t_priority_probes;
            LineQuery funding = q; funding.reserve.demands.clear();
            LineModel m = BuildLine(funding, bm, prefix);
            std::vector<SearchStats::FundingTap> receipts;
            int future_source = 0;
            bool pays = m.hard_unmodeled.empty() && m.soft_unmodeled.empty() && m.refusal_unknown.empty()
                        && m.untaps.empty() && m.retaps.empty();
            if (pays)
            {
                // Reuse UntapperGrowth's arrival receipt: it proves this source can retap
                // this Aura's host with the larger yield. Preserve the last such untapper,
                // or the host's own initial tap if there is no such return available.
                const int arrival = TAfter(static_cast<int>(prefix.size()) - 1);
                int preserved = -1;
                for (std::size_t i = 0; i < m.srcs.size(); ++i)
                {
                    const Source& src = m.srcs[i];
                    if (!src.tapped_now && !src.untap_sub.empty()
                        && std::any_of(src.auras.begin(), src.auras.end(), [&](const AuraArrival& a)
                                       { return a.time == arrival; })) { preserved = static_cast<int>(i); }
                }
                if (preserved < 0 && host->tapped_now) { pays = false; }
                future_source = preserved >= 0 ? m.srcs[static_cast<std::size_t>(preserved)].cert_num : host->cert_num;
                for (std::size_t i = 0; i < m.srcs.size(); ++i)
                {
                    Source& src = m.srcs[i];
                    if (preserved >= 0)
                    { if (static_cast<int>(i) == preserved) { src.tapped_now = true; } }
                    // Aggregated untap-target lanes cannot prove independence from a held host.
                    else if (src.num == aura.pins.aura_host || !src.untap_sub.empty()) { src.tapped_now = true; }
                }
                std::vector<int> val; val.reserve(m.choices.size());
                for (const Choice& ch : m.choices)
                {
                    if (ch.domain.empty()) { pays = false; break; }
                    int chosen = ch.domain.front();
                    if (ch.kind == ChoiceKind::AuraWindow)
                    {
                        // Only windows already live at the Aura's bill can fund this prefix.
                        // No later demand exists here, so its own bonus cannot fund its cost.
                        const Source& src = m.srcs[static_cast<std::size_t>(ch.src)];
                        chosen = 0;
                        for (int w : ch.domain)
                        { if (w == 0 || src.auras[static_cast<std::size_t>(w - 1)].time < arrival)
                          { chosen = w; break; } }
                    }
                    val.push_back(chosen);
                }
                if (pays)
                {
                    std::vector<Group> groups; std::vector<Demand> extra;
                    GroupsFor(m, val, groups, extra);
                    std::vector<Demand> bills = m.demands; bills.insert(bills.end(), extra.begin(), extra.end());
                    const Solved proof = RunFlow(groups, bills, false, true, m.energy);
                    pays = proof.ok;
                    if (pays)
                    {
                        for (std::size_t gi = 0; gi < groups.size(); ++gi)
                        {
                            const Source& src = m.srcs[static_cast<std::size_t>(groups[gi].src)];
                            if (src.cert_num <= 0) { continue; }
                            int first = static_cast<int>(prefix.size());
                            for (const auto& lane : proof.use[gi])
                            { for (const auto& use : lane) { if (use.second > 0 && bills[static_cast<std::size_t>(use.first)].pos >= 0)
                              { first = std::min(first, bills[static_cast<std::size_t>(use.first)].pos); } } }
                            if (first >= static_cast<int>(prefix.size())) { continue; }
                            int colour = -1;
                            for (std::size_t c = 0; c < m.choices.size(); ++c)
                            { if (m.choices[c].kind == ChoiceKind::ColourPick && m.choices[c].src == groups[gi].src
                                  && m.choices[c].event < 0) { colour = val[c]; break; } }
                            // ColourPickFor fixes a sole prefix colour directly in the lanes.
                            // Preserve that colour too when the full line has competing pips.
                            if (colour < 0 && src.one_colour && !groups[gi].lanes.empty()
                                && Popcount(groups[gi].lanes.front().mask) == 1)
                            { colour = LowestColour(groups[gi].lanes.front().mask); }
                            receipts.push_back({ src.cert_num, prefix[static_cast<std::size_t>(first)], colour });
                        }
                    }
                }
            }
            bool complete_checked = false;
            std::vector<int> candidate;
            SearchStats proposed;
            if (pays)
            {
                std::vector<int> section = accelerators; section.push_back(strong);
                for (std::size_t k = start; k < end; ++k)
                { if (order[k] != strong && std::find(accelerators.begin(), accelerators.end(), order[k]) == accelerators.end())
                  { section.push_back(order[k]); } }
                candidate = order;
                std::copy(section.begin(), section.end(), candidate.begin() + static_cast<std::ptrdiff_t>(start));
                if (stats != nullptr) { proposed.funding_taps = stats->funding_taps; }
                proposed.funding_taps.insert(proposed.funding_taps.end(), receipts.begin(), receipts.end());
                if (future_source > 0)
                {
                    const auto next = std::find_if(section.begin() + static_cast<std::ptrdiff_t>(accelerators.size() + 1),
                                                   section.end(), [&](int i) { return q.steps[static_cast<std::size_t>(i)].pins.cost.ManaValue() > 0; });
                    if (next != section.end()) { proposed.funding_taps.push_back({ future_source, *next }); }
                }
                // Prefix funding alone can lose a later colour (blue Sprawl followed by Ponder).
                // Keep the existing ideal unless this ONE stronger-first candidate pays the
                // complete line with the same default receipts the direct route will use.
                complete_checked = true; ++t_priority_complete;
                LineModel full = BuildLine(q, bm, candidate);
                pays = full.hard_unmodeled.empty();
                if (pays)
                {
                    PreferFundingTapWindows(full, candidate, proposed);
                    std::vector<int> val;
                    for (const Choice& ch : full.choices)
                    { if (ch.domain.empty()) { pays = false; break; } val.push_back(ch.domain.front()); }
                    if (pays) { pays = Feasible(full, val); }
                }
            }
            const long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
            t_priority_ns += ns;
            if (stats != nullptr)
            { ++stats->priority_probes; stats->priority_complete += complete_checked ? 1 : 0; stats->priority_ns += ns; }
            if (pays)
            {
                ++t_priority_hits;
                order = std::move(candidate);
                if (stats != nullptr) { stats->funding_taps = std::move(proposed.funding_taps); }
            }
            // One complete conditional order candidate, successful or not. Failed prefix checks
            // can consider another stronger Aura, but never start a full-line permutation loop.
            if (complete_checked) { return; }
        }
        start = end;
    }
}

std::vector<int> ResourceSolver::IdealOrder(const LineQuery& q, const BoardModel& bm, int& conflicts, SearchStats* stats)
{
    std::vector<int> order(q.steps.size());
    std::iota(order.begin(), order.end(), 0);
    std::vector<Action> acts;
    acts.reserve(q.steps.size());
    for (const Step& st : q.steps) { acts.push_back(st.action); }
    auto ordinary = [&](int i)
    {
        const Step& st = q.steps[static_cast<std::size_t>(i)];
        return st.kind == StepKind::Cast && st.action.kind == Action::Kind::CastFromHand
            && !st.action.sacrifice_land && !st.action.alt_cost;
    };
    for (std::size_t start = 0; start < order.size();)
    {
        if (!ordinary(order[start])) { ++start; continue; }
        std::size_t end = start + 1;
        while (end < order.size() && ordinary(order[end])) { ++end; }
        std::vector<char> enabler(q.steps.size(), 0);
        for (std::size_t i = start; i < end; ++i)
        { enabler[static_cast<std::size_t>(order[i])] = IsEnabler(q, bm, order[i]) ? 1 : 0; }
        std::stable_sort(order.begin() + static_cast<std::ptrdiff_t>(start),
                         order.begin() + static_cast<std::ptrdiff_t>(end), [&](int a, int b)
        {
            const bool ea = enabler[static_cast<std::size_t>(a)] != 0;
            const bool eb = enabler[static_cast<std::size_t>(b)] != 0;
            if (ea != eb) { return ea; }
            return ea && q.steps[static_cast<std::size_t>(a)].pins.cost.ManaValue()
                       < q.steps[static_cast<std::size_t>(b)].pins.cost.ManaValue();
        });
        const std::vector<int> cheap(order.begin() + static_cast<std::ptrdiff_t>(start),
                                     order.begin() + static_cast<std::ptrdiff_t>(end));
        for (int grant : cheap)
        {
            auto first = order.begin() + static_cast<std::ptrdiff_t>(start);
            auto at = std::find(first, order.begin() + static_cast<std::ptrdiff_t>(end), grant);
            const auto dork = std::find_if(first, at, [&](int i)
            { return GrantHastesDork(q.steps[static_cast<std::size_t>(grant)], q.steps[static_cast<std::size_t>(i)]); });
            if (dork != at) { std::rotate(dork, at, at + 1); }
        }
        start = end;
    }
    ApplyManaIdealCastArrangement(*q.board, acts, order, &conflicts);
    if (conflicts == 0) { PreferAuraBeforePreservedTap(q, bm, order, stats); }
    return order;
}

// Diagnostic alias: test the ideal on the SAME queries and boards as ordinary play. The global
// play lever stays off; only this solver call sets the arm. Its explicit certificate order replays
// without that arm. This avoids mistaking a different game's query population for an ordering fix.
class IdealResourceSolver final : public IPaySolver
{
    struct Scope
    {
        std::int8_t old = heurarm::t_arm[heurarm::MANA_IDEAL_ORDER];
        Scope() { heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = 1; }
        ~Scope() { heurarm::t_arm[heurarm::MANA_IDEAL_ORDER] = old; }
    };
    ResourceSolver solver;
public:
    const char* Name() const override { return "resource-ideal"; }
    bool Relaxed(const LineQuery& q) override { Scope arm; return solver.Relaxed(q); }
    Verdict Solve(const LineQuery& q) override { Scope arm; return solver.Solve(q); }
};
// ---- AUGMENT'S SCALAR PREFILTER (see ResourceSolver.h) ------------------------------------------------------------
// Per (board, cands): B = the board's supply units (every untapped board source's largest tap, floats included; a
// tapped land counts nothing -- only an untap re-taps it, priced per step below); per candidate j, from its ONE-STEP
// order-free model: bill_j (its bills' units) and y_j, an upper bound on the units it can add in ANY line:
//   new sources' taps + (Aura / growth bonuses) x K + untap events n x Lmax + pinned re-taps n x (target tap + A),
// where A = the line's bonus units together, Lmax = the largest land tap (+ A: every Aura on the re-tapped land), and
// K = 1 + the board's untap-target-land sources + the line's untap / re-tap count (each may re-tap a host). (Session 6
// took A and K over every CANDIDATE; session 7 takes the subset's own, the same argument and a tighter bound.)
// A line's demand only grows with its steps' bills and its reserve; a step whose one-step model holds a reducer or is
// unanswerable (hard) disables the prefilter for every subset holding it. Sound: the order-free flow's total cap is at
// most B + sum y_j, and Feasible refuses when the bills exceed the cap.
struct AugCand
{
    bool cost_proof = false;   // final verdict depends on a fresh whole-engine cost proof

    char state = 0;   // 0 = not built yet, 1 = built, 2 = unsafe (disables the prefilter for a subset holding it)
    bool walk_finite = false; // known modeled gain, even if ignored extras keep the subset prefilter conservative
    bool grant = false, hasteable_dork = false;
    long long bill = 0, news = 0, bonus = 0, untap_n = 0, retap_n = 0, retap_cap = 0;
    // Its bills' units by colour mask, for every mask narrower than "any mana" (a coloured pip, a hybrid, {C}): Hall's
    // condition per colour set (ResourceAugmentMayPay). nm = -1: more masks than the array holds (no colour check).
    unsigned char mk[8] = {};
    int mamt[8] = {};
    signed char nm = 0;
    // A {T} ability of a board source spends that source's tap (EffectOfActivation: until = -1): the board numbers of
    // the source it takes out (its number; 0 = none), its tap and its per-colour-set reach.
    int tap_num = 0;
    long long tap_cap = 0, tap_sup[64] = {};
    // The fast probe's per-step data: the step's key fragment (StepKey) and its section in LineQueryFromPlan's
    // searched-order walk (cat; -1 = not eligible: the probe stands aside for a subset holding it).
    // Cut 1(c) (cpu-cut 2026-12-17): a cache hit does not copy its fragment; frag_key points at the hit entry's own key
    // in its part's candidate table (the fragment is that key's bytes 8..), and the probe reads it from there (Frag).
    // The walk widening, which never reads a fragment, no longer copies one per candidate per enumeration. A candidate
    // table entry dies only when a table is cleared, and every clear first copies each live pointer's fragment into
    // its slot's frag (AugFragsMaterialize), so the pointer never outlives the bytes it names.
    std::string frag;
    const std::string* frag_key = nullptr;
    signed char cat = -1;
};
// The step's key fragment (see AugCand::frag_key): the same bytes either way.
void AugFragAppend(std::string& k, const AugCand& o)
{
    if (o.frag_key != nullptr) { k.append(*o.frag_key, sizeof(long long), std::string::npos); }
    else { k += o.frag; }
}
// A cached summary into a scope's slot (cpu1043): every field but the per-scope frag / cat (the caller sets both), and
// tap_sup only when tap_num != 0 -- its one reader (ResourceAugmentMayPay's sup_of) reads o.tap_sup only for a candidate
// whose tap_num matches a nonzero gone_num, so a zero-tap_num slot's tap_sup is never read. Saves the 512-byte copy on
// most hits (the walk widening copies a summary per candidate per enumeration).
void CopySummary(AugCand& o, const AugCand& c)
{
    o.cost_proof = c.cost_proof; o.state = c.state; o.walk_finite = c.walk_finite;
    o.grant = c.grant; o.hasteable_dork = c.hasteable_dork;
    o.bill = c.bill; o.news = c.news; o.bonus = c.bonus; o.untap_n = c.untap_n; o.retap_n = c.retap_n; o.retap_cap = c.retap_cap;
    std::copy(std::begin(c.mk), std::end(c.mk), std::begin(o.mk));
    std::copy(std::begin(c.mamt), std::end(c.mamt), std::begin(o.mamt));
    o.nm = c.nm;
    o.tap_num = c.tap_num; o.tap_cap = c.tap_cap;
    if (c.tap_num != 0) { std::copy(std::begin(c.tap_sup), std::end(c.tap_sup), std::begin(o.tap_sup)); }
}
// The board's numbers, a function of the board part alone (cached across scopes by the part's key).
struct AugBoard
{
    bool unsafe = false;
    long long B = 0, lmax = 0, untappers = 0;
    // Per colour set S (6-bit mask over W U B R G C): an upper bound on the board's units that can serve demands
    // inside S -- per source, its lanes that meet S, capped at the source's whole tap.
    long long Sup[64] = {};
};
struct AugPartCache;
struct AugPre
{
    std::uint64_t tag = 0;
    AugBoard b;
    long long land_bonus = 0, lmax = 0;
    bool pre = true, cost_context = false, scaled = false;
    bool lazy_reset = false;
    LineQuery q0;          // the empty line on this board (its keeps / controller: the board part's identity)
    std::string part;      // the board part's key
    std::vector<AugCand> c;
    AugPartCache* pc = nullptr;   // the cross-scope cache entry of `part` (valid while pc_gen == t_aug_gen)
    std::uint64_t pc_gen = 0;
};
thread_local AugPre t_augpre;
thread_local long long t_aug_asks = 0, t_aug_refused = 0, t_aug_rebuilds = 0, t_aug_cand_builds = 0;
thread_local std::string t_aug_last;   // MTG_AUGMENT_PREFILTER_CHECK: the last refusal's numbers
thread_local std::string t_aug_fast_key;   // the last fast probe's key (MTG_AUGMENT_KEY_CHECK)
// Cross-scope caches, keyed by exact model keys (the board part's key; + a step's fragment): the same board and step
// recur across many enumerations, and these are what the solver's own memo keys on, so a hit is exact.
// Two levels: per board part, its numbers and its candidates keyed by (cost context, step fragment). Equivalent to one
// map keyed by part + cost context + fragment, without building and hashing the long part key once per candidate.
struct AugPartCache
{
    bool has_board = false;
    AugBoard b;
    KeyMap<AugCand> cands;
};
thread_local KeyMap<AugPartCache> t_aug_parts;
thread_local std::size_t t_aug_board_n = 0, t_aug_cand_n = 0;
thread_local std::size_t t_aug_part_bytes = 0, t_aug_cand_bytes = 0;   // estimated heap bytes (the byte caps above)
thread_local std::uint64_t t_aug_gen = 1;   // bumped when t_aug_parts is cleared (AugPre::pc goes stale)
constexpr std::size_t kAugCacheMax = 400000;
void AugFragsMaterialize();   // below t_augpre_landed: every scope slot's frag_key copied into its frag, then dropped
void AugPartsClear() { AugFragsMaterialize(); t_aug_parts.clear(); t_aug_board_n = 0; t_aug_cand_n = 0; t_aug_part_bytes = 0; t_aug_cand_bytes = 0; ++t_aug_gen; }
AugPartCache& AugPartFor(AugPre& P)
{
    if (P.pc == nullptr || P.pc_gen != t_aug_gen)
    {
        const auto ins = t_aug_parts.try_emplace(P.part);
        if (ins.second) { t_aug_part_bytes += kNodeBytes<std::string, AugPartCache> + HeapBytes(ins.first->first); }
        P.pc = &ins.first->second; P.pc_gen = t_aug_gen;
    }
    return *P.pc;
}

// LineQueryFromPlan's section for an action under a searched order (the plan's vector order within a section):
// 0 land plays, 1 sac-for-mana / suspend, 2 the cast section (hand casts but sac-land ones, Vial puts), 3 sac-land
// casts, 4 graveyard casts, 5 Land's Edge discards, 6 trailing activations, 7 the rest.
signed char SearchedSection(const Action& a)
{
    using K = Action::Kind;
    if (a.kind == K::PlayLand) { return 0; }
    if (a.kind == K::SacForMana || a.kind == K::Suspend) { return 1; }
    if ((a.kind == K::CastFromHand && !a.sacrifice_land) || a.kind == K::ActivateVial) { return 2; }
    if (a.kind == K::CastFromHand) { return 3; }
    if (a.kind == K::CastFromGraveyard) { return 4; }
    if (a.kind == K::DiscardToLandsEdge) { return 5; }
    if (TurnSolver::IsTrailingActivation(a.kind)) { return 6; }
    return 7;
}

// Per (board, cands): the board's numbers (one board model, or the cross-scope cache). The candidates' data are built
// LAZILY, the first time a subset holding the candidate is asked (session 7: building every candidate's model up
// front was ~5% of a Sea game's CPU, most of it for candidates no refused subset ever held).
void AugBuild(const GameState& st, const std::vector<Action>& acts, bool plan_land, bool pre, AugPre& P)
{
    ++t_aug_rebuilds;
    // Gods1060480 rebuilds this board context about2.9M times but builds only
    // about1.1k candidate summaries. A state0 summary has no readable payload:
    // defer its large arrays/string reset until AugBuildCand actually runs.
    static const bool s_lazy_reset = EnvOn("MTG_AUGMENT_LAZY_CAND_RESET");   // experiment, DEFAULT OFF
    P.lazy_reset = heurarm::Flag(heurarm::AUGMENT_LAZY_CAND_RESET, s_lazy_reset);
    if (P.lazy_reset)
    {
        P.c.resize(acts.size());
        for (AugCand& candidate : P.c) { candidate.state = 0; }
    }
    else { P.c.assign(acts.size(), AugCand{}); }
    P.land_bonus = 0; P.pre = pre;
    P.scaled = ScaledBoard(st);
    for (const Action& action : acts)
    {
        const auto* def = action.def != nullptr ? action.def : CardDatabase::Instance().LookupInterned(action.card_name);
        if (def != nullptr && IsScaledManaLand(*def)) { P.scaled = true; break; }
    }
    if (plan_land)
    {
        for (const Card& card : st.players[static_cast<std::size_t>(st.active_player_index)].hand)
        {
            const auto* def = CardDatabase::Instance().LookupCached(card);
            if (def != nullptr && def->card.IsLand() && IsScaledManaLand(*def)) { P.scaled = true; break; }
        }
    }
    P.cost_context = std::any_of(acts.begin(), acts.end(), [](const Action& a)
    {
        if (a.kind != Action::Kind::CastFromHand) { return false; }
        const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
        return NoncombatCostDef(d);
    });
    // The empty line's query, set in place (cpu1043): every reader of P.q0 -- BoardPart (BoardFingerprint and
    // BuildBoardPart read board, controller and keep_untapped) and AugBuildCand (keep_untapped, controller) -- sees
    // exactly what LineQueryFromPlan(st, <empty searched plan>, pre) gave it: this board, the active player as
    // controller, no keeps (BuildLineQuery never sets keeps). The plan copy and the rest it built had no reader here.
    P.q0.board = &st;
    P.q0.controller = st.active_player_index;
    P.q0.pre_combat = pre;
    P.q0.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
    P.q0.keep_untapped.clear();
    const BoardModel& bm = BoardPart(P.q0);
    P.part = bm.key;
    P.pc = nullptr;
    // Cut 1(a): the part's entry as remembered on the board-part cache entry (BoardModel::aug_pc), else one lookup by
    // the part key, remembered there. Either way it is exactly the entry t_aug_parts.find(P.part) returns: the pointer
    // is set only from that lookup (or the emplace below) and dropped by any clear (the generation).
    AugPartCache* known = bm.aug_gen == t_aug_gen ? bm.aug_pc : nullptr;
    if (known == nullptr)
    {
        auto it = t_aug_parts.find(P.part);
        if (it != t_aug_parts.end()) { known = &it->second; bm.aug_pc = known; bm.aug_gen = t_aug_gen; }
    }
    if (known != nullptr && known->has_board) { P.b = known->b; P.pc = known; P.pc_gen = t_aug_gen; }
    else
    {
        AugBoard& b = P.b;
        b = AugBoard{};
        b.unsafe = !bm.hard.empty();
        for (const Source& src : bm.srcs)
        {
            const long long c = std::max(CapOf(src.lanes), CapOf(src.fed_out));
            if (src.land) { b.lmax = std::max(b.lmax, c); }
            if (!src.untap_sub.empty()) { ++b.untappers; }
            if (!src.tapped_now)
            {
                b.B += c;
                for (unsigned S = 1; S < 64; ++S)
                {
                    long long u = 0;
                    for (const Lane& l : src.lanes) { if (l.mask & S) { u += l.cap; } }
                    for (const Lane& l : src.fed_out) { if (l.mask & S) { u += l.cap; } }
                    b.Sup[S] += std::min(u, c);
                }
            }
        }
        if (t_aug_board_n >= kAugCacheMax || t_aug_part_bytes >= AugPartBytesMax()) { AugPartsClear(); }
        AugPartCache& pc = AugPartFor(P);
        pc.b = b; pc.has_board = true; ++t_aug_board_n;
        bm.aug_pc = &pc; bm.aug_gen = t_aug_gen;
    }
    P.lmax = P.b.lmax;
    if (plan_land)
    {
        long long best = 0;
        // The DEFINITION's types: a hand Card does not carry its own (session 6 read c.IsLand() on the hand card,
        // which is always false, so the land drop was never priced -- MTG_AUGMENT_PREFILTER_CHECK found the refusals).
        for (const Card& c : st.players[static_cast<std::size_t>(st.active_player_index)].hand)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || !d->card.IsLand()) { continue; }
            best = std::max<long long>(best, std::max(2, ManaProducedPerTap(*d) + 1));
        }
        P.land_bonus = best;
        P.lmax = std::max(P.lmax, best);
    }
}

// One candidate's data: its step's key fragment and section, then (cross-scope cache, else its one-step order-free
// model) its bill units and the supply terms of its yield bound (ResourceSolver.h).
void AugBuildCand(const GameState& st, const std::vector<Action>& acts, std::size_t j, AugPre& P)
{
    AugCand& o = P.c[j];
    // The one-step query's keeps / controller against the empty line's: BuildLineQuery sets no keeps, and both take the
    // active player as controller.
    const bool same_part = P.q0.keep_untapped.empty() && P.q0.controller == st.active_player_index;
    // A cache hit needs only the key fragment of the one step LineQueryFromPlan builds for {acts[j]} (SingleActionStep:
    // that query always holds exactly this one step and no continuation), so the query itself is built on a miss only.
    // cpu1043: the cache key (cost context + fragment) is written in one reused per-thread buffer, and the fragment is its
    // tail (bytes 8..) -- the same bytes as before. Only a same-part candidate has a reader of its fragment (the cache
    // key, the fast probe's o.frag); any other one never stores or reads it, so it is not built. A miss copies the buffer
    // into its own exact-size key at once: nothing below reads the buffer again (a nested build may reuse it).
    std::string ck;
    if (same_part)
    {
        thread_local std::string t_ck;
        t_ck.clear();
        KeyInt(t_ck, P.cost_context ? 1 : 0);
        {
            const Step s1 = SingleActionStep(st, acts[j]);
            StepKey(st, s1, StepEntersTapped(st, s1), t_ck);
        }
        AugPartCache& pc = AugPartFor(P);
        auto it = pc.cands.find(t_ck);
        if (it != pc.cands.end())
        {
            CopySummary(o, it->second);
            o.frag_key = &it->first;   // cut 1(c): the hit entry's key holds the fragment (no copy)
            o.cat = SearchedSection(acts[j]);
            return;
        }
        ck = t_ck;
    }
    if (P.lazy_reset)
    {
        const AugCand empty;
        o = empty;   // copy reset, matching assign's string-capacity reuse
    }
    o.frag_key = nullptr;   // (the reset above already did; the non-lazy slot is fresh) -- a miss owns its frag
    o.state = 2;
    TurnSolver::Plan p1; p1.land_decided = true; p1.searched_order = true; p1.actions.push_back(acts[j]);
    const LineQuery q1 = LineQueryFromPlan(st, p1, P.pre);
    if (q1.steps.size() != 1 || q1.has_continuation) { return; }
    std::vector<char> let;
    LineFacts(q1, let);
    ++t_aug_cand_builds;
    {
        const CardDefinition* d = acts[j].def ? acts[j].def : CardDatabase::Instance().LookupInterned(acts[j].card_name);
        if (d != nullptr)
        {
            o.grant = d->params.grants_haste || d->params.other_nontoken_enters_counter_haste > 0;
            o.hasteable_dork = d->card.IsCreature() && (d->tmpl == CardTemplate::ManaDork || d->params.mana_rock);
        }
    }
    auto finish = [&]()
    {
        if (same_part)
        {
            if (t_aug_cand_n >= kAugCacheMax || t_aug_cand_bytes >= AugCandBytesMax())
            {
                AugFragsMaterialize();
                for (auto& e : t_aug_parts) { e.second.cands.clear(); }
                t_aug_cand_n = 0; t_aug_cand_bytes = 0;
            }
            AugCand stored = o; std::string().swap(stored.frag); stored.cat = -1;   // swap: the copy's buffer goes too
            stored.frag_key = nullptr;
            o.frag.assign(ck, sizeof(long long), std::string::npos);
            const auto ins = AugPartFor(P).cands.emplace(std::move(ck), stored);
            if (ins.second)
            { ++t_aug_cand_n; t_aug_cand_bytes += kNodeBytes<std::string, AugCand> + HeapBytes(ins.first->first); }
            o.cat = SearchedSection(acts[j]);
        }
    };
    // The board part: the empty line's unless the one-step query keeps other sources up.
    BoardModel b1 = same_part ? BoardPart(P.q0) : BuildBoard(q1);
    if (!b1.hard.empty()) { finish(); return; }
    b1.land_enters_tapped = let;
    const std::vector<int> ord{ 0 };
    LineQuery bounded = q1;
    if (P.cost_context)
    { if (const auto bill = OptimisticCastBill(bounded.steps[0], st)) { bounded.steps[0].pins.cost = *bill; } }
    o.cost_proof = NoncombatCostDef(bounded.steps[0].def);
    const LineModel m = BuildLine(bounded, b1, ord, /*order_free=*/true);
    const Step& st1 = q1.steps[0];
    if (!m.hard_unmodeled.empty() || m.soft_unmodeled.size() != m.omitted_supply_notes
        || (st1.def != nullptr && (!st1.def->params.reduces_spell_color.empty() || !st1.def->params.reduces_spell_subtype.empty()
                                  || st1.def->params.reduces_graveyard_cast_generic > 0)))
    { finish(); return; }
    for (const Demand& d : m.demands)
    {
        if (d.pos != 0) { continue; }
        o.bill += d.amount;
        const unsigned dm = d.mask & kAllMana;
        if (dm == kAllMana || dm == 0 || o.nm < 0) { continue; }
        int f = -1;
        for (int i = 0; i < o.nm; ++i) { if (o.mk[i] == dm) { f = i; } }
        if (f >= 0) { o.mamt[f] += d.amount; }
        else if (o.nm < 8) { o.mk[o.nm] = static_cast<unsigned char>(dm); o.mamt[o.nm] = d.amount; ++o.nm; }
        else { o.nm = -1; }
    }
    for (const Source& src : m.srcs)
    {
        if (src.made_pos == 0) { o.news += std::max(CapOf(src.lanes), CapOf(src.fed_out)); }
        // A floored life-scaled dork can grow one unit more after an earlier gain.
        // Land arrivals are fixed bonuses and need no such slack; counting it per
        // land needlessly widens both the subset bound and the enumerator's walk.
        for (const AuraArrival& a : src.auras)
        { if (a.made_pos == 0) { o.bonus += CapOf(a.bonus) + (src.land ? 0 : 1); } }
    }
    for (std::size_t i = 0; i < b1.srcs.size() && i < m.srcs.size(); ++i)
    {
        const Source& src = m.srcs[i];
        if (src.until != -1 || src.tapped_now || src.num <= 0) { continue; }
        const long long c = std::max(CapOf(src.lanes), CapOf(src.fed_out));
        o.tap_num = src.num; o.tap_cap = c;
        for (unsigned S = 1; S < 64; ++S)
        {
            long long u = 0;
            for (const Lane& l : src.lanes) { if (l.mask & S) { u += l.cap; } }
            for (const Lane& l : src.fed_out) { if (l.mask & S) { u += l.cap; } }
            o.tap_sup[S] = std::min(u, c);
        }
        break;
    }
    for (const UntapEvent& e : m.untaps) { if (e.made_pos == 0) { o.untap_n += e.n; } }
    for (const Retap& r : m.retaps)
    {
        if (r.made_pos != 0) { continue; }
        o.retap_n += r.n;
        const Source& t = m.srcs[static_cast<std::size_t>(r.src)];
        long long c = std::max(CapOf(t.lanes), CapOf(t.fed_out));
        for (const AuraArrival& a : t.auras) { c += CapOf(a.bonus); }
        o.retap_cap = std::max(o.retap_cap, c);
    }
    // R15: a board-hasted SCALED dork's in-line yield also counts the creatures cast before it, which a one-step model
    // cannot see: unsafe. (A dork hasted by an in-line grant is handled per subset, ResourceAugmentMayPay.)
    if (!(HasteGrantsOn() && o.hasteable_dork && st1.def != nullptr && IsScaledManaDork(*st1.def) && o.news > 0))
    {
        o.walk_finite = true;
        if (m.soft_unmodeled.empty()) { o.state = 1; }
    }
    finish();
}

long long AugYieldBound(const AugCand& o, long long K, long long A, long long lmax)
{
    return o.news + o.bonus * K + o.untap_n * (lmax + A) + o.retap_n * (o.retap_cap + A);
}

}  // namespace

Verdict ResourceLifeBudgetPrototype(const LineQuery& q)
{
    // Fixed order and choices; live use is guarded by an actual failed
    // certificate. No memo: complete proofs read beyond the resource key.
    Verdict out;
    out.kind = Verdict::Unmodeled;
    if (q.board == nullptr || q.plan == nullptr || q.order != OrderPolicy::Fixed || !q.reserve.Empty())
    { out.unmodeled_reason = "life-budget prototype needs a fixed complete plan without reserve"; return out; }
    if (q.steps.empty()) { out.kind = Verdict::Payable; return out; }
    const auto start = std::chrono::steady_clock::now();
    std::vector<int> order(q.steps.size());
    std::iota(order.begin(), order.end(), 0);
    const LineModel model = BuildLine(q, BuildBoard(q), order);
    if (!model.hard_unmodeled.empty()) { out.unmodeled_reason = model.hard_unmodeled; return out; }
    if (!model.event_steps.empty())
    { out.unmodeled_reason = "life-budget prototype needs unexpanded declared steps"; return out; }
    std::vector<int> values(model.choices.size(), kUndecided);
    for (std::size_t i = 0; i < values.size(); ++i)
    { if (!model.choices[i].domain.empty()) { values[i] = model.choices[i].domain.front(); } }
    std::vector<Group> base;
    std::vector<Demand> bills = model.demands, extra;
    GroupsFor(model, values, base, extra);
    bills.insert(bills.end(), extra.begin(), extra.end());

    const int count = static_cast<int>(q.steps.size());
    std::vector<int> gains(q.steps.size()), phi(q.steps.size());
    LineModel life_prefix;
    for (int p = 0; p < count; ++p)
    {
        const Step& step = q.steps[static_cast<std::size_t>(p)];
        phi[static_cast<std::size_t>(p)] = step.pins.phyrexian_life;
        if (step.kind == StepKind::Cast && step.def != nullptr)
        {
            const int before = life_prefix.life_line;
            // Reuse the existing guaranteed-gain compiler. Uncredited upgrades
            // and other life effects prevent a complete negative conclusion.
            EffectOfScalerGrowth(*q.board, step, p, life_prefix);
            gains[static_cast<std::size_t>(p)] = life_prefix.life_line - before;
        }
    }
    struct Fee { int amount = 0; bool every_mode = false; };
    std::vector<Fee> fees(base.size());
    for (std::size_t i = 0; i < base.size(); ++i)
    {
        const Source& source = model.srcs[static_cast<std::size_t>(base[i].src)];
        // Read the compiled effective ability, not the printed definition.
        // Aura bonuses do not provide a painless way to activate their host.
        int amount = 0;
        for (const Lane& lane : source.lanes) { if (lane.role == 0) { amount = std::max(amount, lane.life); } }
        if (amount > 0)
        {
            const bool free_base = std::any_of(source.lanes.begin(), source.lanes.end(), [](const Lane& lane)
            { return lane.role == 0 && lane.life == 0 && lane.cap > 0; });
            fees[i] = { amount, !free_base };
        }
        // Each group is one physical tap between returns. It may bank mana
        // for a later bill, but cannot move the activation past the next return.
        for (const Group& next : base)
        {
            if (next.src == base[i].src && next.untap && next.untap_pos >= 0 && next.avail > base[i].avail)
            { base[i].tap_deadline = std::min(base[i].tap_deadline, TPay(next.untap_pos)); }
        }
    }
    std::vector<Group> best_groups;
    Solved best;
    long long best_cost = std::numeric_limits<long long>::max();
    int best_fees = 0;
    long long nodes = 0;
    int branches = 0;
    bool capped = false;
    std::unordered_set<std::string> seen;
    std::function<void(std::vector<Group>, std::vector<char>)> visit;
    visit = [&](std::vector<Group> restrictions, std::vector<char> painless)
    {
        if (capped) { return; }
        std::string key;
        for (std::size_t i = 0; i < restrictions.size(); ++i)
        { KeyInt(key, restrictions[i].avail); KeyInt(key, painless[i]); }
        if (!seen.insert(key).second) { return; }
        if (q.budget != nullptr && !q.budget->Unlimited() && q.budget->Exhausted())
        { capped = true; return; }
        if (q.budget != nullptr) { q.budget->Consume(1); }
        ++nodes;
        std::vector<Group> groups = restrictions;
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            Group& group = groups[i];
            if (group.avail > group.tap_deadline) { group.cap = 0; }
            if (painless[i])
            {
                if (fees[i].every_mode) { group.cap = 0; }
                else
                {
                    for (Lane& lane : group.lanes) { if (lane.life > 0) { lane.cap = 0; } }
                    group.cap = std::min(group.cap, CapOf(group.lanes));
                }
            }
        }
        // Keep the existing payment preferences. Their per-unit pain price is
        // an objective only; feasibility below charges the physical tap once.
        Solved flow = RunFlow(groups, bills, true, true, model.energy);
        if (!flow.ok || flow.cost >= best_cost) { return; }
        std::vector<int> at(groups.size(), count), charged(groups.size());
        int total_fee = 0;
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            bool active = false, hurt = false;
            for (std::size_t l = 0; l < groups[i].lanes.size(); ++l)
            {
                for (const auto& [j, units] : flow.use[i][l])
                {
                    if (units <= 0) { continue; }
                    active = true;
                    at[i] = std::min(at[i], bills[static_cast<std::size_t>(j)].pos);
                    if (fees[i].every_mode || groups[i].lanes[l].life > 0)
                    { hurt = true; }
                }
            }
            if (!active) { continue; }
            if (groups[i].fed_pos >= 0) { at[i] = std::min(at[i], groups[i].fed_pos); }
            if (groups[i].tap_deadline != std::numeric_limits<int>::max())
            { at[i] = std::min(at[i], PosOfTime(groups[i].tap_deadline)); }
            if (hurt) { charged[i] = fees[i].amount; total_fee += charged[i]; }
        }
        long long life = q.board->players[static_cast<std::size_t>(q.controller)].life;
        int cut = -1;
        for (int p = 0; p < count; ++p)
        {
            for (std::size_t i = 0; i < at.size(); ++i) { if (at[i] == p) { life -= charged[i]; } }
            life -= phi[static_cast<std::size_t>(p)];
            if (life <= 0) { cut = p; break; }
            life += gains[static_cast<std::size_t>(p)];
        }
        if (cut < 0)
        {
            best_cost = flow.cost; best_fees = total_fee; best = flow; best_groups = groups;
            return; // the ordinary minimum-cost witness already fits this prefix budget
        }
        int gain_time = std::numeric_limits<int>::max();
        if (cut >= 0)
        {
            for (int p = cut; p < count; ++p)
            { if (gains[static_cast<std::size_t>(p)] > 0) { gain_time = TAfter(p); break; } }
        }
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            if (charged[i] <= 0 || (cut >= 0 && at[i] > cut)) { continue; }
            // Any feasible repair of this prefix must postpone or avoid at
            // least one charged activation. Between gains life cannot grow.
            if (!painless[i])
            { ++branches; auto free = painless; free[i] = 1; visit(restrictions, std::move(free)); }
            if (cut >= 0 && gain_time != std::numeric_limits<int>::max() && gain_time > groups[i].avail)
            {
                ++branches;
                auto later = restrictions; later[i].avail = gain_time;
                visit(std::move(later), painless);
            }
        }
    };
    const auto flow_start = std::chrono::steady_clock::now();
    visit(base, std::vector<char>(base.size(), 0));
    out.stats.units = nodes;
    out.stats.leaves = nodes;
    out.stats.choice_points = branches > 0 ? 1 : 0;
    out.stats.uses.push_back({ "life-prefix-refinement", branches, nodes,
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - flow_start).count() });
    if (capped) { out.kind = Verdict::Capped; return out; }
    if (!best.ok)
    { out.unmodeled_reason = "life-budget prototype exhausted fixed choices (life effects incomplete)"; return out; }
    // Do not manufacture unused paid taps merely to precede a later untap.
    // The later tap can be the only actual tap; the complete engine proof
    // below still validates its physical untap targets and source identity.
    std::vector<Group> used_groups;
    Solved used = best; used.use.clear();
    for (std::size_t i = 0; i < best_groups.size(); ++i)
    {
        bool any = false;
        for (const auto& lane : best.use[i]) { for (const auto& item : lane) { any |= item.second > 0; } }
        if (fees[i].amount > 0 && !any) { continue; }
        used_groups.push_back(best_groups[i]); used.use.push_back(best.use[i]);
    }
    out.kind = Verdict::Payable;
    BuildCertificate(q, model, order, used_groups, bills, used, out);
    out.obj.life = best_fees + std::accumulate(phi.begin(), phi.end(), 0);
    std::string why;
    const auto proof_start = std::chrono::steady_clock::now();
    if (!CheckCompleteCertificate(q, out.cert, &why))
    { out.kind = Verdict::Unmodeled; out.cert = Certificate{}; out.unmodeled_reason = "life-budget witness: " + why; }
    out.stats.uses.push_back({ "life-proof", 1, 1,
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - proof_start).count() });
    out.stats.ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
    return out;
}

bool ResourceSubsetNeedsBillProof(const std::vector<Action>& acts, const std::vector<int>& sel)
{
    for (int i : sel)
    {
        const Action& a = acts[static_cast<std::size_t>(i)];
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
        if (NoncombatCostDef(d)) { return true; }
    }
    return false;
}

int ResourceAugmentWalkExtra(const GameState& st, const std::vector<Action>& acts, bool pre_combat, std::uint64_t tag,
                            int credited_mana_bound)
{
    if (tag == 0 || tag != t_augpre.tag || t_augpre.c.size() != acts.size())
    { AugBuild(st, acts, false, pre_combat, t_augpre); t_augpre.tag = tag; }
    AugPre& P = t_augpre;
    if (P.b.unsafe || P.scaled) { return std::numeric_limits<int>::max(); }
    long long K = 1 + P.b.untappers, A = 0;
    bool grant = false, dork = false;
    for (std::size_t j = 0; j < acts.size(); ++j)
    {
        if (P.c[j].state == 0) { AugBuildCand(st, acts, j, P); }
        const AugCand& o = P.c[j];
        if (!o.walk_finite) { return std::numeric_limits<int>::max(); }
        K += o.untap_n + o.retap_n; A += o.bonus;
        grant = grant || o.grant; dork = dork || o.hasteable_dork;
    }
    if (grant && dork && HasteGrantsOn()) { return std::numeric_limits<int>::max(); }
    long long extra = 0;
    for (std::size_t j = 0; j < acts.size(); ++j)
    {
        const AugCand& o = P.c[j];
        extra += AugYieldBound(o, K, A, P.lmax);
        // The odometer charges its candidate cost, while the model may already price a cheaper face.
        extra += std::max(0LL, static_cast<long long>(acts[j].cost.ManaValue()) - o.bill);
        if (extra >= std::numeric_limits<int>::max()) { return std::numeric_limits<int>::max(); }
    }
    // The same summaries bound A's absolute supply by B + extra. The old
    // odometer bound already contains the board and some of these gains; retain
    // that entire bound and add only what A can exceed it by. Land-projected
    // haste queries already disable the scalar bound at the caller.
    if (credited_mana_bound >= 0) { extra = std::max(0LL, P.b.B + extra - credited_mana_bound); }
    return static_cast<int>(std::min<long long>(extra, std::numeric_limits<int>::max()));
}

// The bound, per subset: B + land bonus + sum over the subset's steps of
//   news_j + bonus_j x K + untap_n_j x (Lmax + A) + retap_n_j x (retap_cap_j + A),
// with K = 1 + the board's untap-target-land sources + the SUBSET's untap / re-tap count and A = the SUBSET's bonus
// units (each is the line's own count; session 6 used every candidate's, a looser bound for the same argument).
bool ResourceAugmentMayPay(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool plan_land,
                           bool pre_combat, std::uint64_t tag)
{
    ++t_aug_asks;
    if (tag != t_augpre.tag || t_augpre.c.size() != acts.size()) { AugBuild(st, acts, plan_land, pre_combat, t_augpre); t_augpre.tag = tag; }
    AugPre& P = t_augpre;
    if (P.b.unsafe) { return true; } // No bound verdict; the fast probe retains the known non-answer.
    // A scaled board has no bound verdict either, and no reader of this scope's summaries (the walk widening, the fast
    // probe) looks at a candidate on a scaled board: do not build them.
    if (P.scaled) { return true; }
    for (int j : sel)
    {
        const std::size_t u = static_cast<std::size_t>(j);
        if (u >= P.c.size()) { return true; }
        if (P.c[u].state == 0) { AugBuildCand(st, acts, u, P); }
    }
    long long need = 0, K = 1 + P.b.untappers, A = 0;
    bool grant = false, dork = false;
    for (int j : sel)
    {
        const AugCand& o = P.c[static_cast<std::size_t>(j)];
        if (o.state != 1) { return true; }
        need += o.bill; K += o.untap_n + o.retap_n; A += o.bonus;
        grant = grant || o.grant; dork = dork || o.hasteable_dork;
    }
    if (grant && dork && HasteGrantsOn()) { return true; }   // R15: an in-line grant hastes an in-line dork
    // A board source a {T} ability in the line spends supplies nothing (each such source once).
    long long gone = 0;
    int gone_num[8]; int ngone = 0;
    long long ys = 0;
    long long yj[64];
    const std::size_t ns = sel.size();
    for (std::size_t i = 0; i < ns; ++i)
    {
        const AugCand& o = P.c[static_cast<std::size_t>(sel[i])];
        const long long y = AugYieldBound(o, K, A, P.lmax);
        if (i < 64) { yj[i] = y; }
        ys += y;
        if (o.tap_num != 0)
        {
            bool seen = false;
            for (int g = 0; g < ngone; ++g) { if (gone_num[g] == o.tap_num) { seen = true; } }
            if (!seen && ngone < 8) { gone_num[ngone++] = o.tap_num; gone += o.tap_cap; }
        }
    }
    long long have = P.b.B - gone + P.land_bonus + ys;
    // THE CYCLE RULE, per step (session 7): the order-free bound never lets a step's own supply pay its own bills
    // (Group::no_pos), so step j's bills alone must fit the supply WITHOUT j's: B + land + ys - y_j.
    bool self_short = false;
    for (std::size_t i = 0; i < ns && i < 64 && !self_short; ++i)
    {
        const AugCand& o = P.c[static_cast<std::size_t>(sel[i])];
        if (o.bill > have - yj[i]) { self_short = true; }
    }
    // HALL PER COLOUR SET (session 7): the order-free flow saturates every demand only if, for each colour set S, the
    // units of the demands whose mask lies inside S do not exceed what can reach them -- the board's lanes that meet S
    // (Sup[S], each source capped at its tap) plus everything the line and the land drop add (any colour: ys, land).
    // S = every colour is the total check above; singletons catch a missing colour, pairs a hybrid pip and a coloured
    // pip competing for one dual land.
    bool colour_short = false;
    static const bool s_colour = EnvOn("MTG_AUGMENT_PREFILTER_COLOUR", true);
    if (s_colour && !self_short)
    {
        // The distinct narrow masks of the line's bills, then every union of them: Hall's condition need only be checked
        // on those sets (a set S's demand is the bills inside S; the binding S are unions of bill masks).
        unsigned char lm[16]; int la[16]; int nl = 0;
        bool ok = true;
        for (int j : sel)
        {
            const AugCand& o = P.c[static_cast<std::size_t>(j)];
            if (o.nm < 0) { ok = false; break; }
            for (int i = 0; i < o.nm; ++i)
            {
                int f = -1;
                for (int t = 0; t < nl; ++t) { if (lm[t] == o.mk[i]) { f = t; } }
                if (f >= 0) { la[f] += o.mamt[i]; }
                else if (nl < 16) { lm[nl] = o.mk[i]; la[nl] = o.mamt[i]; ++nl; }
                else { ok = false; }
            }
        }
        if (ok && nl > 0)
        {
            auto sup_of = [&](unsigned S) -> long long
            {
                long long v = P.b.Sup[S];
                for (int g = 0; g < ngone; ++g)
                {
                    for (int j : sel)
                    {
                        const AugCand& o = P.c[static_cast<std::size_t>(j)];
                        if (o.tap_num == gone_num[g]) { v -= o.tap_sup[S]; break; }
                    }
                }
                return v;
            };
            const long long extra = P.land_bonus + ys;
            std::uint64_t seen = 0;
            const int nu = nl > 6 ? 6 : nl;   // unions over the first six masks (sound: fewer sets checked)
            for (unsigned sub = 1; sub < (1u << nu) && !colour_short; ++sub)
            {
                unsigned S = 0;
                for (int t = 0; t < nu; ++t) { if (sub & (1u << t)) { S |= lm[t]; } }
                if (S == 0 || S >= kAllMana || (seen >> S & 1u)) { continue; }
                seen |= 1ULL << S;
                long long dem = 0;
                for (int t = 0; t < nl; ++t) { if ((lm[t] & ~S) == 0) { dem += la[t]; } }
                if (dem > sup_of(S) + extra) { colour_short = true; }
            }
            // ...and per step that brings supply, its own bills without it (the cycle rule).
            for (std::size_t i = 0; i < ns && i < 64 && !colour_short; ++i)
            {
                if (yj[i] <= 0) { continue; }
                const AugCand& o = P.c[static_cast<std::size_t>(sel[i])];
                const int n2 = o.nm > 6 ? 6 : o.nm;
                for (unsigned sub = 1; sub < (1u << n2) && !colour_short; ++sub)
                {
                    unsigned S = 0;
                    for (int t = 0; t < n2; ++t) { if (sub & (1u << t)) { S |= o.mk[t]; } }
                    if (S == 0 || S >= kAllMana) { continue; }
                    long long dem = 0;
                    for (int t = 0; t < o.nm; ++t) { if ((o.mk[t] & ~S) == 0) { dem += o.mamt[t]; } }
                    if (dem > sup_of(S) + extra - yj[i]) { colour_short = true; }
                }
            }
        }
    }
    colour_short = colour_short || self_short;
    if (need > have || colour_short)
    {
        ++t_aug_refused;
        static const bool s_dbg = EnvOn("MTG_AUGMENT_PREFILTER_CHECK");
        if (s_dbg)
        {
            t_aug_last = std::string("pl=") + (plan_land ? "1" : "0") + " need=" + std::to_string(need) + " have=" + std::to_string(have)
                       + " B=" + std::to_string(P.b.B) + " land=" + std::to_string(P.land_bonus) + " colour_short=" + (colour_short ? "1" : "0");
            for (int j : sel)
            {
                const AugCand& o = P.c[static_cast<std::size_t>(j)];
                t_aug_last += " | " + acts[static_cast<std::size_t>(j)].card_name.str() + " bill=" + std::to_string(o.bill) + " news=" + std::to_string(o.news)
                            + " bonus=" + std::to_string(o.bonus) + " untap=" + std::to_string(o.untap_n) + " retap=" + std::to_string(o.retap_n)
                            + "x" + std::to_string(o.retap_cap) + " st=" + std::to_string(o.state) + " kind=" + std::to_string(static_cast<int>(acts[static_cast<std::size_t>(j)].kind))
                            + " vic=" + std::to_string(acts[static_cast<std::size_t>(j)].sac_victim_id);
            }
        }
        return false;
    }
    // MTG_AUGMENT_BOUND_TRACE (diagnostic): the prefilter's numbers for a subset it passed (Play.cpp prints them when
    // the order-free bound then refuses it -- what the scalar bound misses).
    static const bool s_bt = EnvOn("MTG_AUGMENT_BOUND_TRACE");
    if (s_bt)
    {
        t_aug_last = "need=" + std::to_string(need) + " have=" + std::to_string(have) + " B=" + std::to_string(P.b.B)
                   + " land=" + std::to_string(P.land_bonus) + " ys=" + std::to_string(ys);
        for (int j : sel)
        {
            const AugCand& o = P.c[static_cast<std::size_t>(j)];
            t_aug_last += " | " + acts[static_cast<std::size_t>(j)].card_name.str() + " bill=" + std::to_string(o.bill) + " news=" + std::to_string(o.news)
                        + " bonus=" + std::to_string(o.bonus) + " untap=" + std::to_string(o.untap_n) + " retap=" + std::to_string(o.retap_n);
        }
    }
    return true;
}
const std::string& ResourceAugmentLastRefusal() { return t_aug_last; }

// AUGMENT'S FAST MEMO PROBE (session 7): the solver memo's key for "this subset, in the plan's order, on `st`"
// assembled from the scope's cached pieces -- the board part's key, LineKeyHead, each step's fragment in
// LineQueryFromPlan's section order, LineKeyTail (no reserve), the augment suffix -- without building the query.
// 1 / 0 / -1 = the memo's verdict (Payable / Unpayable / other); -2 = not answered here (a miss, a candidate the probe
// cannot place, or the consider board's land drop, which depends on the subset). Call after ResourceAugmentMayPay.
// MTG_AUGMENT_KEY_CHECK=1 (diagnostic) compares the key with the one Solve builds (ResourceLastModelKey).
static int AugProbeWith(AugPre& P, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool ext);
int ResourceAugmentMemoProbe(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool plan_land,
                             std::uint64_t tag, bool ext)
{
    t_aug_fast_key.clear();
    AugPre& P = t_augpre;
    if (plan_land || tag != P.tag || P.c.size() != acts.size()) { return -2; }
    return AugProbeWith(P, st, acts, sel, ext);
}
static int AugProbeWith(AugPre& P, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel, bool ext)
{
    std::string& k = t_aug_fast_key;
    // BuildLine cannot answer any nonempty line when its board model is hard
    // unsupported. Reuse that fact without constructing candidates or a line key.
    // This is still a non-answer, not an infeasibility proof; the idle line pays.
    if (P.b.unsafe && !sel.empty()) { k.clear(); return -1; }
    if (P.scaled) { k.clear(); return -2; }
    k = P.part;
    LineQuery head;
    head.order = OrderPolicy::NearestPayable;
    head.has_continuation = false;
    LineKeyHead(head, &st, k);
    for (signed char cat = 0; cat <= 7; ++cat)
    {
        for (int j : sel)
        {
            const std::size_t u = static_cast<std::size_t>(j);
            if (u >= P.c.size()) { k.clear(); return -2; }
            if (P.c[u].state == 0) { AugBuildCand(st, acts, u, P); }
            const AugCand& o = P.c[u];
            if (o.cat < 0 || o.cost_proof) { k.clear(); return -2; }
            if (o.cat == cat) { AugFragAppend(k, o); }
        }
    }
    KeyInt(k, -2); KeyInt(k, ext ? 1 : 0);
    auto it = t_memo.find(k);
    if (it == t_memo.end()) { return -2; }
    const Verdict& v = it->second.v;
    return v.kind == Verdict::Payable ? 1 : v.kind == Verdict::Unpayable ? 0 : -1;
}
const std::string& ResourceAugmentFastKey() { return t_aug_fast_key; }

// AUGMENT'S CONSIDER BOARD (session 8; ResourceSolver.h): one AugPre per landed board, keyed by the caller's tag.
thread_local std::unordered_map<std::uint64_t, AugPre> t_augpre_landed;
namespace   // the same unnamed namespace as its declaration above (t_augpre_landed lives outside it)
{
void AugFragsMaterialize()
{
    auto one = [](AugPre& P)
    {
        for (AugCand& o : P.c)
        { if (o.frag_key != nullptr) { o.frag.assign(*o.frag_key, sizeof(long long), std::string::npos); o.frag_key = nullptr; } }
    };
    one(t_augpre);
    for (auto& e : t_augpre_landed) { one(e.second); }
}
}  // namespace
int ResourceAugmentMemoProbeOn(const GameState& board, const std::vector<Action>& acts, const std::vector<int>& sel,
                               std::uint64_t tag, bool pre_combat, bool ext)
{
    t_aug_fast_key.clear();
    auto it = t_augpre_landed.find(tag);
    if (it == t_augpre_landed.end()) { it = t_augpre_landed.emplace(tag, AugPre{}).first; it->second.tag = ~tag; }
    AugPre& P = it->second;
    if (P.tag != tag || P.c.size() != acts.size() || P.pre != pre_combat)
    { AugBuild(board, acts, /*plan_land=*/false, pre_combat, P); P.tag = tag; }
    return AugProbeWith(P, board, acts, sel, ext);
}
void ResourceAugmentLandedClear() { t_augpre_landed.clear(); ResourceScaledRefusalLandedClear(); }

// AUGMENT'S SCALED REFUSAL MEMO (ResourceSolver.h). A scaled line is never answered by the model memo or the fast probe:
// its prefix counters (AdvanceScaledPrefix) re-count the board's permanents after each declared arrival / sacrifice,
// reads that lie outside the model key. Yet the same refused line recurs constantly on one board (Goblins: most of a
// game's scaled gate asks repeat), and each costs a full query build and model solve.
// WHY THE KEY COVERS EVERYTHING A REFUSAL DEPENDS ON. A stored refusal is a MODEL refusal (Solve's
// t_scaled_model_refusal: no engine proof, no life repair, no coupled bill, no budget), so it is a function of the query
// the model reads, and the query is LineQueryFromPlan(board, the subset, pre) -- no land, no continuation, no reserve,
// no keeps, the active player as controller, searched order. Its parts:
//  * the BOARD id: BoardFingerprint (exactly what the board-part cache keys the model's sources on, including every
//    scaled land's live profile) + per permanent what the prefix counters read beyond it (ScaledManaCreatureCount /
//    DevotionAllColors / CountOtherControlledWithSubtype: number, controller, creature / land / animation bits, the
//    subtypes, the mana cost) -- c4's key, computed ONCE per (scope, board) and interned to a number;
//  * the STEPS: each candidate's StepKey fragment on that board (what the model memo keys a step on; it carries every
//    step field AdvanceScaledPrefix reads: kind, card, alt cost, Remand, hand number, the SacForMana source), interned,
//    in LineQueryFromPlan's section order -- the fast probe's assembly (MTG_AUGMENT_KEY_CHECK validates it);
//  * pre-combat and the extension flag. Per-job flags (heurarm) are fixed within a game: the memo is cleared per game.
// It stands aside where the model reads more: an armed entrant credit (PendingScaledEntrants), a land step (an entering
// scaled land's type is the provider's choice), a coupled cost step (an engine proof). Only refusals are stored, and a
// hit answers exactly what the solve would (-1, AskImpl's "no verdict"); a payable line always takes the full route.
// MTG_AUGMENT_REFUSAL_MEMO_CHECK=1 (Play.cpp, diagnostic): every hit is recomputed and compared.
namespace
{
constexpr std::uint32_t kSrNone = 0, kSrBad = 0xFFFFFFFFu;
struct SrScope
{
    const GameState* board = nullptr;
    const Action* acts = nullptr;
    std::size_t n = 0;
    std::uint32_t board_id = kSrNone;
    std::vector<std::uint32_t> id;   // per candidate: kSrNone = not built, kSrBad = ineligible, else its fragment's id
    std::vector<signed char> cat;
};
thread_local std::unordered_map<std::uint64_t, SrScope> t_sr_gate, t_sr_landed;
thread_local std::unordered_map<std::string, std::uint32_t> t_sr_boards, t_sr_frags;
thread_local std::unordered_set<std::string> t_sr_refused;
thread_local std::array<long long, 4> t_sr_stats{};   // hits, stores, scope (re)builds, fragment builds
constexpr std::size_t kSrMax = 200000;
std::uint32_t SrIntern(std::unordered_map<std::string, std::uint32_t>& m, std::string&& k)
{
    auto it = m.find(k);
    if (it != m.end()) { return it->second; }
    const auto id = static_cast<std::uint32_t>(m.size() + 1);
    m.emplace(std::move(k), id);
    return id;
}
std::uint32_t SrBoardId(const GameState& b)
{
    LineQuery q0;
    q0.board = &b;
    q0.controller = b.active_player_index;
    std::string k = BoardFingerprint(q0);
    KeyInt(k, static_cast<long long>(b.battlefield.size()));
    for (const Permanent& pm : b.battlefield)
    {
        const Card& c = pm.card;
        KeyInt(k, c.m_number);
        KeyInt(k, pm.controller_index | (c.IsCreature() << 8) | (c.IsLand() << 9) | (pm.is_animated << 10)
                  | (pm.animated_printed_types << 11) | (static_cast<long long>(pm.islandize_target) << 16));
        KeyInt(k, static_cast<long long>(c.m_subtypes.size()));
        for (std::size_t i = 0; i < c.m_subtypes.size(); ++i) { KeyInt(k, c.m_subtypes.IdAt(i)); }
        const ManaCost& mc = c.m_mana_cost;
        KeyInt(k, mc.white | (mc.blue << 8) | (mc.black << 16) | (mc.red << 24) | (static_cast<long long>(mc.green) << 32)
                  | (static_cast<long long>(mc.hybrid_count) << 40));
        for (int i = 0; i < mc.hybrid_count; ++i) { KeyInt(k, mc.hybrid_pair[i]); }
    }
    return SrIntern(t_sr_boards, std::move(k));
}
}  // namespace

bool ResourceScaledRefusalProbe(const GameState& board, const std::vector<Action>& acts, const std::vector<int>& sel,
                                std::uint64_t tag, bool landed, bool pre_combat, bool ext, std::string& key)
{
    key.clear();
    if (sel.empty() || ScaledEntrantCreditArmed()) { return false; }
    // Only a scaled board's scope: every other board is the model memo's and the fast probe's.
    const AugPre* P = nullptr;
    if (!landed) { if (t_augpre.tag == tag && t_augpre.c.size() == acts.size()) { P = &t_augpre; } }
    else
    {
        auto pit = t_augpre_landed.find(tag);
        if (pit != t_augpre_landed.end() && pit->second.tag == tag && pit->second.c.size() == acts.size()) { P = &pit->second; }
    }
    if (P == nullptr || !P->scaled || P->pre != pre_combat) { return false; }
    if (t_sr_refused.size() >= kSrMax || t_sr_frags.size() >= kSrMax || t_sr_boards.size() >= kSrMax)
    { ResourceScaledRefusalClear(); }
    auto& scopes = landed ? t_sr_landed : t_sr_gate;
    if (scopes.size() >= 64) { scopes.clear(); }
    SrScope& S = scopes[tag];
    if (S.board != &board || S.acts != acts.data() || S.n != acts.size())
    {
        ++t_sr_stats[2];
        S.board = &board; S.acts = acts.data(); S.n = acts.size();
        S.board_id = SrBoardId(board);
        S.id.assign(acts.size(), kSrNone);
        S.cat.assign(acts.size(), 0);
    }
    for (int j : sel)
    {
        const std::size_t u = static_cast<std::size_t>(j);
        if (u >= S.n) { return false; }
        if (S.id[u] == kSrNone)
        {
            ++t_sr_stats[3];
            const Step s1 = SingleActionStep(board, acts[u]);
            if (s1.kind == StepKind::Land || NoncombatCostDef(s1.def)) { S.id[u] = kSrBad; }
            else
            {
                std::string frag;
                StepKey(board, s1, StepEntersTapped(board, s1), frag);
                S.id[u] = SrIntern(t_sr_frags, std::move(frag));
                S.cat[u] = SearchedSection(acts[u]);
            }
        }
        if (S.id[u] == kSrBad) { return false; }
    }
    key.reserve(8 + 4 * sel.size());
    auto put = [&key](std::uint32_t v) { key.append(reinterpret_cast<const char*>(&v), sizeof v); };
    put(S.board_id);
    put((pre_combat ? 1u : 0u) | (ext ? 2u : 0u));
    for (signed char cat = 0; cat <= 7; ++cat)
    {
        for (int j : sel) { if (S.cat[static_cast<std::size_t>(j)] == cat) { put(S.id[static_cast<std::size_t>(j)]); } }
    }
    if (t_sr_refused.find(key) == t_sr_refused.end()) { return false; }
    ++t_sr_stats[0];
    return true;
}
bool ResourceScaledLastModelRefusal() { return t_scaled_model_refusal; }
void ResourceScaledRefusalStore(std::string&& key)
{
    if (key.empty()) { return; }
    if (t_sr_refused.insert(std::move(key)).second) { ++t_sr_stats[1]; }
}
void ResourceScaledRefusalClear()
{
    t_sr_gate.clear(); t_sr_landed.clear(); t_sr_boards.clear(); t_sr_frags.clear(); t_sr_refused.clear();
}
void ResourceScaledRefusalLandedClear() { t_sr_landed.clear(); }
void ResourceScaledRefusalStats(std::array<long long, 4>& out) { out = t_sr_stats; }
void ResourceOrderStatsDump(const char* job, int gi)
{
    if (!OrderSearchDiagOn()) { return; }
    for (const auto& kv : t_order_census)
    {
        std::fprintf(stderr, "[resource-order-stats] job=%s gi=%d n=%lld plan=%lld rule=%lld other=%lld none=%lld sig=%s\n",
                     job != nullptr ? job : "-", gi, kv.second[0], kv.second[1], kv.second[2], kv.second[3], kv.second[4], kv.first.c_str());
    }
    t_order_census.clear();
}
void ResourceAugmentPrefilterStats(long long& asks, long long& refused, long long& rebuilds, long long& cand_builds)
{ asks = t_aug_asks; refused = t_aug_refused; rebuilds = t_aug_rebuilds; cand_builds = t_aug_cand_builds; }
void ResourceOutletRetireStats(long long& fires, long long& tries, long long& ns)
{ fires = t_retire_fires; tries = t_retire_tries; ns = t_retire_ns; }

void ResourceConditionalBillStats(std::array<long long, 6>& out) { out = t_bill_work; }
void ResourceLifeBudgetStats(std::array<long long, 6>& out) { out = t_life_work; }
void ResourceScaledStats(std::array<long long, 4>& out) { out = t_scaled_work; }

void ResourceAuraPriorityStats(long long& probes, long long& hits, long long& ns, long long& complete)
{ probes = t_priority_probes; hits = t_priority_hits; ns = t_priority_ns; complete = t_priority_complete; }

std::unique_ptr<IPaySolver> MakeResourceSolver() { return std::make_unique<ResourceSolver>(); }
std::unique_ptr<IPaySolver> MakeIdealResourceSolver() { return std::make_unique<IdealResourceSolver>(); }
std::vector<int> ResourceIdealOrder(const LineQuery& q, int* conflicts)
{
    int found = 0;
    std::vector<int> order = ResourceSolver::IdealOrder(q, BuildBoard(q), found);
    if (conflicts != nullptr) { *conflicts = found; }
    return order;
}
const std::string& ResourceLastModelKey() { return t_last_key; }
std::size_t ResourceMemoSize() { return t_memo.size(); }
void ResourceMemoClear() { t_memo.clear(); t_memo_bytes = 0; }

// MTG_MANA_MEM_STATS (diagnostic, default off; read by BatchRunner): this thread's cross-game caches by entry count, and
// a release of each (the container is swapped with an empty one, so its bucket array goes too) so the worker can measure
// the bytes each one held. ResourceCacheRelease is called only after the worker's last game.
int ResourceCacheKinds() { return 8; }
const char* ResourceCacheName(int k)
{
    static const char* const names[] = { "memo", "board_parts", "aug_parts", "aug_cands", "augpre_landed", "sr", "prefix_pool",
                                         "augpre" };
    return k >= 0 && k < 8 ? names[k] : "?";
}
std::size_t ResourceCacheEntries(int k)
{
    switch (k)
    {
    case 0: return t_memo.size();
    case 1: return t_board_parts.size();
    case 2: return t_aug_parts.size();
    case 3: { std::size_t n = 0; for (const auto& e : t_aug_parts) { n += e.second.cands.size(); } return n; }
    case 4: return t_augpre_landed.size();
    case 5: return t_sr_refused.size() + t_sr_frags.size() + t_sr_boards.size() + t_sr_gate.size() + t_sr_landed.size();
    case 6: return t_prefix_pool.size();
    case 7: return t_augpre.c.size();
    default: return 0;
    }
}
std::size_t ResourceCacheEstBytes(int k)
{
    return k == 0 ? t_memo_bytes : k == 2 ? t_aug_part_bytes : k == 3 ? t_aug_cand_bytes : 0;
}
void ResourceCacheRelease(int k)
{
    switch (k)
    {
    case 0: KeyMap<MemoEntry>().swap(t_memo); t_memo_bytes = 0; std::string().swap(t_last_key); break;
    case 1: KeyMap<BoardModel>().swap(t_board_parts); t_board_cur = nullptr;
            std::string().swap(t_board_fp); break;
    case 2: AugFragsMaterialize(); KeyMap<AugPartCache>().swap(t_aug_parts); t_aug_board_n = 0; t_aug_cand_n = 0;
            t_aug_part_bytes = 0; t_aug_cand_bytes = 0; ++t_aug_gen; break;
    case 3: AugFragsMaterialize(); for (auto& e : t_aug_parts) { KeyMap<AugCand>().swap(e.second.cands); }
            t_aug_cand_n = 0; t_aug_cand_bytes = 0; break;
    case 4: std::unordered_map<std::uint64_t, AugPre>().swap(t_augpre_landed); break;
    case 5: ResourceScaledRefusalClear();
            std::unordered_map<std::uint64_t, SrScope>().swap(t_sr_gate);
            std::unordered_map<std::uint64_t, SrScope>().swap(t_sr_landed);
            std::unordered_map<std::string, std::uint32_t>().swap(t_sr_boards);
            std::unordered_map<std::string, std::uint32_t>().swap(t_sr_frags);
            std::unordered_set<std::string>().swap(t_sr_refused); break;
    case 6: std::vector<std::unique_ptr<GameState>>().swap(t_prefix_pool); break;
    case 7: t_augpre = AugPre{}; break;
    default: break;
    }
}

}  // namespace manasolve
