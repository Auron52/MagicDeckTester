// W3-LDF: LAND COUNTERFACTUALS for the development forecast (DuelChannel.h ForecastRemovalAlt, the "LD-F" item of the
// control-decks W3 table). The hook side (which forecast a lookahead line reads) and the state edit the counterfactual
// is played from; MakeForecast (DuelRunner.cpp) builds the lazy maker. Reached only by the duel's race lookahead and
// the unit tests: goldfish and control games never call in here.
#include "DuelChannel.h"
#include "DuelSpeed.h"   // duel-speed: MTG_FCAST_AFFORD, MTG_DUEL_BLOCK_PRICE, [duel-dcost]
#include "DuelCfPrefetch.h"   // duel-cfcost: the counterfactual prefetch
#include "DuelParWorlds.h"   // duel-cfcost: parworlds::Hooks (the prefetch workers drain their scratch pools)
#include "../ai/HeuristicArm.h"
#include "../ai/SearchBudget.h"
#include "../ai/TurnSolver.h"
#include "../ai/DecisionWorkMeter.h"   // duel-speed: budgetbind::t_reads (the admission reads the budget)
#include "../core/EnvFlags.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <thread>
#include <utility>
#ifdef __linux__
#include <sched.h>
#endif
#include <climits>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace duel
{
namespace
{
int FindOnBf(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}
bool InCards(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; });
}
}  // namespace

bool HandCfOn() { static const bool v = EnvOn("MTG_DUEL_HAND_CF", true); return v; }   // DEFAULT ON; =0 disables

// S9FIX CYCGAP (Gap B; DuelChannel.h "THE ADDITION COUNTERFACTUAL"). A model completeness fix of the land / mana-creature
// counterfactuals' shape: DEFAULT ON; =0 restores the read before it (a line's added permanents are on no forecast board).
// Per job (heurarm DUEL_FC_ADD_CF), read on the SEARCHING side's thread (the lookahead hook's), so a duel side's job flags
// arm it for that side's own lookahead. Cost: one lazy forecast game per distinct addition set a lookahead line reaches,
// per forecast (as a land set); a duel whose lines add no eligible permanent plays none.
bool FcAddCfOn()
{
    static const bool env = EnvOn("MTG_DUEL_FC_ADD_CF", true);   // DEFAULT ON; =0 disables
    return heurarm::Flag(heurarm::DUEL_FC_ADD_CF, env);
}

// S9SLOW-CYC ZONE FOLD (logs/duel/s9slow-cyc.md item 1; ForecastRemovalAlt::zone_blind). A SOUND IDENTITY FOLD, so
// DEFAULT ON; =0 keys graveyard and exile apart again (the identity check's control arm).
// WHAT IT REMOVES: the land / removal counterfactual game is keyed by WHERE each removed card went, and a lookahead line
// that destroyed or sacrificed a land (Ulamog, the Infinite Gyre's cast trigger, Emrakul's annihilator) and one that
// exiled it (Ulamog, the Ceaseless Hunger's cast trigger) read two keys, (num, 0) and (num, 2), and played the same
// forecast game twice. S9__Cyclone__EE__01 round 2, Cyclone's turn: 6 of 29 forecast games of Enchanted Evening were
// such twins (identical turns, casts, boards, hands, life and units; 96 s of the half-turn's 516 s).
// WHY IT IS AN IDENTITY: the two start states differ only in whether one card of the forecast side's (player 0) sits in
// its graveyard or in exile. With deck_gy_readers == 0 nothing of the side's deck reads its graveyard (the stamp's own
// SOUNDNESS-CRITICAL contract, GameState.h GyReader), so BuildSimKey keys nothing of player 0's graveyard, and no key
// holds a plain exiled card: the engine's TT and dominance keys already merge the two states, i.e. the engine already
// treats them as one position. The other side is passive in the forecast and its list reads none of this side's
// graveyard (no kZoneGraveyard stamp, the only route by which it would see one). ForecastAlt plays every removal to the
// graveyard already (FillForecast), so the folded game is the convention the alternatives use. The game played is the
// graveyard one (dest 0 / 4); a removal to the hand or the library keeps its own key.
bool CfZoneFoldOn() { static const bool v = EnvOn("MTG_DUEL_CF_ZONE_FOLD", true); return heurarm::Flag(heurarm::DUEL_CF_ZONE_FOLD, v); }   // per job (int13h)   // DEFAULT ON; =0 disables
bool ForecastZoneBlind(const GameState& st0)
{
    if (st0.deck_gy_readers != 0 || (st0.duel_send_zones & kZoneGraveyard) != 0) { return false; }
    // Fail closed on every other deck trait that moves or casts cards OUT of a graveyard, whether or not it carries a
    // GyReader bit today: the graveyard-shuffle trigger (Emrakul, Ulamog the Infinite Gyre: a graveyard land goes back
    // into the library, an exiled one does not -- no GyReader bit covers it), dredge, a self-cast from the graveyard,
    // madness, the reanimation triggers and graveyard land play. Each is a deck constant (StampDeckTraits); the
    // unstamped defaults of the ones that default true also decline the fold.
    return !st0.deck_has_gy_shuffle && !st0.deck_has_dredge && !st0.deck_has_self_gy_cast && !st0.deck_has_madness
        && !st0.deck_has_upkeep_reanimate && !st0.deck_has_endstep_reanimate && !st0.deck_has_attack_reanimate
        && !st0.deck_has_gy_land_play;
}
void FoldRemovalZones(std::vector<ForecastRemoval>& removed)
{
    for (ForecastRemoval& r : removed)
    {
        if (r.dest == 2) { r.dest = 0; r.pos = 0; }        // exiled from the board -> to the graveyard
        else if (r.dest == 5) { r.dest = 4; r.pos = 0; }   // a hidden card exiled -> discarded
    }
}

// IDEA-REUSE COPY FOLD (DuelChannel.h CfCopyFoldOn: the waste, the fold, why it is default OFF). Not per job: like the zone
// fold's premise, the forecast's reader decides on the process environment.
bool CfCopyFoldOn() { static const bool v = EnvOn("MTG_DUEL_CF_COPY_FOLD") || EnvOn("MTG_DUEL_CF_COPY_FOLD_VERIFY"); return v; }   // DEFAULT OFF
bool CfCopyFoldVerifyOn() { static const bool v = EnvOn("MTG_DUEL_CF_COPY_FOLD_VERIFY"); return v; }   // DIAGNOSTIC, DEFAULT OFF
namespace
{
struct CopyFoldTotals
{
    std::atomic<long long> reads{ 0 };       // reads whose set was renamed
    std::atomic<long long> renamed{ 0 };     // renamed entries made (= set games the fold did not play, lever on)
    std::atomic<long long> verified{ 0 };    // verify mode: renamed entries compared with the line's own game
    std::atomic<long long> same{ 0 };        // ... whose renamed output AND units equal it
    std::atomic<long long> same_out{ 0 };    // ... whose renamed output equals it (units may differ)
    ~CopyFoldTotals()
    {
        if (reads.load() == 0) { return; }
        std::fprintf(stderr, "[cf-copyfold] reads=%lld renamed=%lld verified=%lld same=%lld same_out=%lld verify=%d\n",
                     reads.load(), renamed.load(), verified.load(), same.load(), same_out.load(), CfCopyFoldVerifyOn() ? 1 : 0);
    }
};
CopyFoldTotals g_copyfold;
}  // namespace
std::vector<int> CfCopyPool(const GameState& s, const Permanent& p)
{
    std::vector<int> pool;
    if (p.is_token || !p.copy_printed_name.empty() || IsProjection(p.card.m_number)) { return pool; }
    const InternedName& name = p.card.m_name;
    auto take = [&](const Card& c)
    {
        if (c.m_number > 0 && !IsProjection(c.m_number) && c.m_name == name) { pool.push_back(c.m_number); }
    };
    for (const Permanent& q : s.battlefield)
    {
        if (q.is_token || !q.copy_printed_name.empty()) { continue; }
        take(q.card);
    }
    const Player& me = s.players[0];
    for (const Card& c : me.hand) { take(c); }
    for (const Card& c : me.graveyard) { take(c); }
    for (std::size_t i = 0; i < me.library.size(); ++i) { take(me.library.RawAt(i)); }
    for (const Card& c : s.exile) { take(c); }
    std::sort(pool.begin(), pool.end());
    pool.erase(std::unique(pool.begin(), pool.end()), pool.end());
    return pool;
}
CfRename CfCopyCanonicalize(std::vector<ForecastRemoval>& added, std::vector<PubPerm>& added_proj,
                            const std::vector<std::vector<int>>& pools, const std::vector<int>& ours_present)
{
    CfRename ren;
    const std::size_t n = added.size();
    if (n == 0 || added_proj.size() != n || pools.size() != n) { return ren; }
    std::vector<char> done(n, 0);
    for (std::size_t i0 = 0; i0 < n; ++i0)
    {
        if (done[i0] != 0) { continue; }
        // The group: every addition sharing added[i0]'s pool (a pool is one card name's copies, so equal pools = one name).
        std::vector<std::size_t> grp;
        for (std::size_t i = i0; i < n; ++i)
        {
            if (done[i] == 0 && pools[i] == pools[i0]) { grp.push_back(i); done[i] = 1; }
        }
        const std::vector<int>& pool = pools[i0];
        if (pool.empty()) { continue; }   // not poolable (a copy, a token): left as it is
        // Every member must be a copy of the pool that the forecast state does not hold already; otherwise leave the group.
        bool ok = true;
        for (const std::size_t i : grp)
        {
            const int raw = added[i].num - kProjBase;
            if (added[i].dest != 8 || raw <= 0 || !std::binary_search(pool.begin(), pool.end(), raw)
                || std::binary_search(ours_present.begin(), ours_present.end(), raw)
                || added_proj[i].perm.card.m_number != added[i].num)
            { ok = false; break; }
        }
        if (!ok) { continue; }
        // Canonical order: entry round, projection key (pos holds both: at << 24 | FcAddKey), then the number.
        std::sort(grp.begin(), grp.end(), [&](std::size_t a, std::size_t b)
                  { return added[a].pos != added[b].pos ? added[a].pos < added[b].pos : added[a].num < added[b].num; });
        std::size_t j = 0;
        for (const int c : pool)
        {
            if (j == grp.size()) { break; }
            if (std::binary_search(ours_present.begin(), ours_present.end(), c)) { continue; }
            const std::size_t i = grp[j++];
            const int raw = added[i].num - kProjBase;
            if (c == raw) { continue; }
            added[i].num = kProjBase + c;
            added_proj[i].perm.card.m_number = kProjBase + c;
            ren.emplace_back(c, raw);
        }
    }
    std::sort(ren.begin(), ren.end());
    return ren;
}
void CfRemapTurns(std::vector<ForecastTurn>& turns, const CfRename& ren)
{
    if (ren.empty()) { return; }
    auto map = [&ren](int& x)
    {
        if (x == 0) { return; }
        const auto it = std::lower_bound(ren.begin(), ren.end(), std::make_pair(x, INT_MIN));
        if (it != ren.end() && it->first == x) { x = it->second; }
    };
    auto view = [&](PublicView& v)
    {
        for (PubPerm& pp : v.perms)
        {
            map(pp.perm.aura_attached_to);
            map(pp.perm.equipped_to);
            map(pp.perm.islandize_target);
        }
    };
    std::function<void(ForecastTurn&)> turn = [&](ForecastTurn& ft)
    {
        view(ft.combat);
        view(ft.end);
        for (ForecastEvent& e : ft.events) { for (ForecastHit& h : e.hits) { map(h.number); } }
        for (ForecastHit& h : ft.hits_other) { map(h.number); }
        for (ForecastTurn& x : ft.extra) { turn(x); }
    };
    for (ForecastTurn& ft : turns) { turn(ft); }
}

// addcf-bound (DuelChannel.h "THE BLIND FOLD"; logs/duel/addcf-bound.md). A SOUND identity fold of the addition
// counterfactual: DEFAULT ON; =0 replays every eligible addition (the identity check's control arm, and a bisect handle).
// Per job (heurarm DUEL_FC_ADD_BLIND), read on the SEARCHING side's thread, as FcAddCfOn.
bool FcAddBlindOn()
{
    static const bool env = EnvOn("MTG_DUEL_FC_ADD_BLIND", true);   // DEFAULT ON; =0 disables
    return heurarm::Flag(heurarm::DUEL_FC_ADD_BLIND, env);
}

// addcf-bound: THE ADDITION CHARGE (DuelChannel.h ChargeForecastCf's `add`). A RE-PRICE, DEFAULT OFF until its A/B and the
// USER's call: a read whose set holds an addition is charged as FCOST R1 charges it, with R1 itself off. Inert at an
// unlimited budget (ChargeForecastCfTo returns at a null decision budget before anything is touched). Per job (heurarm
// DUEL_FC_ADD_CF_CHARGE), read on the thread of the decision that reads the forecast.
bool FcAddCfChargeOn()
{
    static const bool env = EnvOn("MTG_DUEL_FC_ADD_CF_CHARGE");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return heurarm::Flag(heurarm::DUEL_FC_ADD_CF_CHARGE, env);
}

// int13i-split: THE AFFORDABILITY ADMISSION (DuelChannel.h FcAddAffordOn). A RE-PRICE, DEFAULT OFF until its A/B and the
// USER's call; per job (heurarm DUEL_FC_ADD_CF_AFFORD), read on the thread of the decision that reads the forecast.
bool FcAddAffordOn()
{
    static const bool env = EnvOn("MTG_DUEL_FC_ADD_CF_AFFORD");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return heurarm::Flag(heurarm::DUEL_FC_ADD_CF_AFFORD, env);
}

bool FcAddAffordAdmits(const SearchBudget* budget, bool paid, long long price)
{
    if (budget == nullptr || budget->Unlimited()) { return true; }   // unlimited (or no decision frame): inert
    if (paid || price <= 0) { return true; }   // already paid this decision (a re-read is free) / no estimate
    return budget->Limit() - budget->Used() >= price;
}

// s12fix-cf item 1: THE ADDITION PREFIX RESUME (DuelChannel.h FcAddResumeOn). A SOUND identity given MTG_DUEL_CTR_RESUME's
// per-turn cache scope, so DEFAULT ON; =0 plays every addition set game from its start (the identity check's control arm).
// It is live only while MTG_DUEL_CTR_RESUME is on (DuelRunner.cpp's maker tests both): without the scope a resumed round
// would start from cold caches where the from-start game had warm ones, which is not an identity. Read on the maker's
// thread (a forecast maker reads the process environment, as MTG_DUEL_FC_ADD_TRUNC: the lever is an identity, never a
// play setting).
bool FcAddResumeOn() { static const bool v = EnvOn("MTG_DUEL_FC_ADD_RESUME", true); return v; }
bool FcCarryLearnedOn() { static const bool v = EnvOn("MTG_DUEL_FC_CARRY_LEARNED", true); return v; }   // s12fix-budget #28
bool FcFullResumeOn() { static const bool v = EnvOn("MTG_DUEL_FC_FULL_RESUME", true); return v; }   // s12fix-fullresume (DEFAULT ON)
// s12fix-fitr #29 (DuelChannel.h FcRCarryOn): the FIT walk picks its depth from R, and the skipped calibration no longer spends
// the decision's budget. int13k-h: DEFAULT ON (USER 2027-01-02 "If these give us the same decisions with less time then sure."; int13k-e verify
// r3-C build/scratch/int13ke/VALIDATION.md: every step of the repro identical, same digest, -12.5% cpu). =0 restores the
// per-game calibration.
bool FcRCarryOn() { static const bool v = EnvOn("MTG_DUEL_FC_R_CARRY", true); return v; }
bool FcRCarryVerifyOn() { static const bool v = EnvOn("MTG_DUEL_FC_R_CARRY_VERIFY"); return v; }
FcFitR FcFitRHarvest(const std::optional<Forecast>& fc, const FcFitR& prev)
{
    if (!fc || !fc->Played()) { return prev; }
    const FcFitR& r = fc->Content().fit_r;
    return r.Valid() ? r : prev;
}
std::vector<std::array<int, 3>> FcSetKey(const std::vector<ForecastRemoval>& removed)
{
    std::vector<std::array<int, 3>> key;
    key.reserve(removed.size());
    for (const ForecastRemoval& r : removed) { key.push_back({ r.num, static_cast<int>(r.dest), r.pos }); }
    return key;
}
int FcAddMaxAt(const std::vector<ForecastRemoval>& removed)
{
    int m = 0;
    for (const ForecastRemoval& r : removed) { if (r.dest == 8) { m = std::max(m, r.at); } }
    return m;
}
bool FcAddIsParent(const std::vector<ForecastRemoval>& child, const std::vector<ForecastRemoval>& parent, int at)
{
    std::size_t j = 0;
    for (const ForecastRemoval& x : child)
    {
        if (x.dest == 8 && x.at == at) { continue; }
        if (j >= parent.size()) { return false; }
        const ForecastRemoval& y = parent[j++];
        if (x.num != y.num || x.dest != y.dest || x.pos != y.pos || x.at != y.at) { return false; }
        if (static_cast<bool>(x.add) != static_cast<bool>(y.add)) { return false; }
        if (x.add)
        {
            Permanent p = *x.add;
            Permanent q = *y.add;
            p.card.m_def = nullptr;   // the card's definition-lookup memo is not part of the projection (cfpf::SameRemoved)
            q.card.m_def = nullptr;
            if (!(p == q)) { return false; }
        }
    }
    return j == parent.size();
}
std::vector<std::array<int, 3>> FcAddParentKey(const std::vector<ForecastRemoval>& removed, int at)
{
    std::vector<std::array<int, 3>> key;
    key.reserve(removed.size());
    for (const ForecastRemoval& r : removed)
    {
        if (r.dest == 8 && r.at == at) { continue; }
        key.push_back({ r.num, static_cast<int>(r.dest), r.pos });
    }
    return key;
}

// s12fix-cf item 2: THE PERMISSIVE ADDITION ALLOWANCE (DuelChannel.h CfAllowOn). A LOSSY re-price, DEFAULT OFF until its
// A/B and the USER's call (USER 2026-12-31: "If we do set a budget it should be relatively permissive to ensure we only
// sacrifice on quality in cases that are really difficult. (and maybe flag those as potential cases to prune)"). Env only:
// read on the searching side's thread.
bool CfAllowOn() { static const bool v = EnvOn("MTG_DUEL_CF_ALLOW"); return v; }   // DEFAULT OFF (lossy: A/B + the USER's call)
namespace
{
long long CfAllowMult()
{
    static const long long v = std::max(1, EnvInt("MTG_DUEL_CF_ALLOW_MULT", 64));   // value-carrying; >= 1
    return v;
}
// One search's reads (the decision epoch, as FCOST R1's once-per-decision charge keys it): the addition sets it has read,
// the units they cost, and its cuts.
struct CfAllowState
{
    std::uint64_t epoch = ~0ULL;
    std::set<std::pair<const void*, std::vector<std::array<int, 3>>>> seen;
    long long spent = 0;
    long long cuts = 0;
};
thread_local CfAllowState t_cf_allow;
std::atomic<long long> g_cf_allow_cuts{ 0 }, g_cf_allow_searches{ 0 };   // LOG ONLY: every cut, every search that cut
struct CfAllowTotals
{
    ~CfAllowTotals()
    {
        const long long c = g_cf_allow_cuts.load();
        if (c > 0) { std::fprintf(stderr, "[cf-allow] total cuts=%lld searches=%lld\n", c, g_cf_allow_searches.load()); }
    }
};
CfAllowTotals g_cf_allow_totals;
}  // namespace
bool CfAllowAdmits(const SearchBudget* budget, long long spent, long long mult)
{
    if (budget == nullptr || budget->Unlimited()) { return true; }   // unlimited (or no decision frame): inert
    return spent < SearchBudget::SatMulD(static_cast<double>(std::max(1LL, mult)), budget->Limit());
}

// MANA-CREATURE COUNTERFACTUALS (DuelChannel.h Forecast::start_mana). A model completeness fix of the same shape as the
// land counterfactual (W3-LDF): the forecast side's development is replayed without the mana sources the line took from
// it. DEFAULT ON; =0 restores the read before it (a line that killed a mana creature read ForecastAlt / the forecast):
// MakeForecast then records no start_mana, so nothing below differs. Cost: one lazy forecast game per distinct removed
// set a lookahead line reaches (as for lands); a duel whose lookahead never kills a mana creature plays none.
bool FcManaCfOn() { static const bool v = EnvOn("MTG_DUEL_FC_MANA_CF", true); return heurarm::Flag(heurarm::DUEL_FC_MANA_CF, v); }   // per job (int13h)

// FCOST R1 (DuelChannel.h ChargeForecastCf). DEFAULT OFF: a play change (a binding budget stops a line's later waves
// once it has paid for the counterfactual games it read); adoption is the USER's after a held-out A/B. Per job (heurarm
// FCAST_CF_CHARGE): read on the thread of the decision that reads the forecast, so a duel side's job flags arm it for
// that side's own searches.
bool FcastCfChargeOn()
{
    static const bool env = EnvOn("MTG_FCAST_CF_CHARGE");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return heurarm::Flag(heurarm::FCAST_CF_CHARGE, env);
}

// FCOST S1 / S2 / S3 (logs/duel/forecast-cost.md section 5): the sound folds of the counterfactual selection -- no
// selection beyond the forecast horizon, the least-burning scan stops at the first burn 0, and the [duel-dev] log no
// longer forces a lazy alternative. Each is an identity for every result the search reads (see the sites), so DEFAULT
// ON; =0 restores the full scans (the V2 identity check's control arm, and a bisect handle). Per job for S1 / S2 (heurarm
// FCAST_SOUND_FOLDS, read on the deciding side's thread); the S3 log site reads it on the duel driver's thread.
bool FcastSoundFoldsOn()
{
    static const bool env = EnvOn("MTG_FCAST_SOUND_FOLDS", true);   // DEFAULT ON; =0 disables
    return heurarm::Flag(heurarm::FCAST_SOUND_FOLDS, env);
}

// THE CHARGE (R1). INERT AT AN UNLIMITED BUDGET, by construction: `budget` is TurnSolver::DecisionBudget(), which is null
// when the decision's budget is unlimited (--budget-ms 0) or no decision frame is open, and the first test returns
// before anything is touched -- no unit consumed, no cache note, no memo entry. So at an unlimited budget every line
// reads exactly the counterfactuals it read with the lever off, and nothing the search can find changes: the lever
// only re-prices work at a finite budget (CLAUDE.md "A BUDGET MAY RE-PRICE WORK, IT MAY NOT MAKE A LINE UNFINDABLE").
// ONCE PER DECISION AND GAME (P1's rule): the game is computed once per forecast, so a second read in the same decision
// costs nothing real; the first read pays whether it played the game or found it memoised, so the charge is a function
// of the decision's own reads (never of which thread or decision happened to play it first). MTG_CACHE_HIT_CHARGE: what
// a read pays depends on this per-decision set, so a cacheable computation that reaches it is not stored
// (NoteChargingSubsearch, as P1 and the equip route's walk). Attributed to the census's react_replay bucket (P1's): both
// are forecast games a lookahead line opened.
namespace
{
// The games this thread's current decision has paid for (ChargeForecastCfTo; read by the AFFORD admission).
struct CfPaid
{
    std::uint64_t epoch = ~0ULL;
    std::set<const void*> seen;
};
thread_local CfPaid t_cf_paid;
bool CfPaidThisDecision(std::uint64_t epoch, const void* id)
{
    return id != nullptr && t_cf_paid.epoch == epoch && t_cf_paid.seen.count(id) != 0;
}
}  // namespace

long long ChargeForecastCfTo(SearchBudget* budget, std::uint64_t epoch, const void* id, long long units)
{
    if (budget == nullptr) { return 0; }   // unlimited (or no decision frame): inert
    if (id == nullptr || units <= 0) { return 0; }
    TurnSolver::NoteChargingSubsearch();
    CfPaid& paid = t_cf_paid;
    if (paid.epoch != epoch) { paid.seen.clear(); paid.epoch = epoch; }
    if (!paid.seen.insert(id).second) { return 0; }
    TurnSolver::ChargeReactReplayUnits(budget, units);
    return units;
}

long long ChargeForecastCf(const void* id, long long units, bool add)
{
    if (FcastAffordOn()) { return 0; }   // duel-speed: the afford lever pays on play instead (FcastAffordCharge)
    // addcf-bound: the addition charge; int13i-split: an addition read the AFFORD admission let through pays too
    if (!FcastCfChargeOn() && !(add && (FcAddCfChargeOn() || FcAddAffordOn()))) { return 0; }
    return ChargeForecastCfTo(TurnSolver::DecisionBudget(), TurnSolver::DecisionEpoch(), id, FcastPriceUnits(units));
}

// S9SLOW-CYC ITEM 2: THE FORECAST GAME'S PRICE (logs/duel/s9slow-cyc.md). A RE-PRICE, DEFAULT OFF until its A/B and the
// USER's call. Per job (heurarm FCAST_CPU_PRICE), read on the thread of the decision being charged.
// WHY: P1 (DuelHold.cpp ChargeCtrReplay) and R1 (above) charge a forecast game a decision reads at the game's own units,
// and a forecast game's unit is far dearer than the deciding search's: S9__Cyclone__EE__01 (Unpredictable Cyclone's
// forecasts of Enchanted Evening) ran its forecast games at ~340-490 us per game unit (round 2's replay: 8 main games
// 135 s / 399k units, 15 counter replays 286 s / 587k, 6 land counterfactuals 96 s / 258k) against ~25 us per unit for
// Cyclone's own searches (the game's fresh decisions: 5,242 s over 211M units, an upper bound that includes the charged
// units themselves). So a charged replay costs the budget about a sixteenth of what it costs the CPU, and the hold-now
// reaction fan, which stops only on a hard ceiling, ran ~55% of the game's CPU in counterfactual games. With the lever
// the charge is the game units x MTG_FCAST_CPU_PRICE_MULT (default 16, the measured ratio; >= 1).
// INERT AT AN UNLIMITED BUDGET: both charges return before reading the units when TurnSolver::DecisionBudget() is null,
// so every line reads every game it reads with the lever off; deterministic (a constant times the game's units).
bool FcastCpuPriceOn()
{
    static const bool env = EnvOn("MTG_FCAST_CPU_PRICE");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return heurarm::Flag(heurarm::FCAST_CPU_PRICE, env);
}
long long FcastPriceUnits(long long units)
{
    if (units <= 0 || !FcastCpuPriceOn()) { return units; }
    static const long long mult = std::max(1, EnvInt("MTG_FCAST_CPU_PRICE_MULT", 16));   // value-carrying (the multiplier)
    return units * mult;
}

// duel-speed: THE AFFORDABILITY ADMISSION OF EVERY LAZY COUNTERFACTUAL GAME (DuelSpeed.h FcastAffordOn). A RE-PRICE,
// DEFAULT OFF until its A/B and the USER's call; env only for now (DuelSpeed.h).
bool FcastAffordOn()
{
    static const bool env = EnvOn("MTG_FCAST_AFFORD");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}
// duel-speed: THE DECISION'S FORECAST POOL (MTG_FCAST_POOL, DEFAULT OFF; armed by AIEngine::TakeTurn through FcastPoolSwap).
// MTG_FCAST_AFFORD alone bounds each SEARCH: a search admits a game while its own remaining budget covers the estimate. But
// one NC-K decision runs ~K + cells + re-scores + round searches, each on a fresh copy of the decision budget, so each
// admitted about one game and the decision's total was unbounded (panel D__EE__Stompy__01__bundle T3: 99 addition games,
// 100 s of forecast CPU, 10.4M units paid against a 90,000-unit budget). With the pool armed, a real duel decision also
// holds ONE allowance for the counterfactual games all of its searches play -- MTG_FCAST_POOL_MULT (default: the side's K)
// x its decision budget, in priced units -- and a game is admitted only when the pool still covers its estimate; the game
// played is debited from it. Unarmed (-1: no real duel decision on this thread, or an unlimited budget): no pool. A
// RE-PRICE: inert at an unlimited budget (never armed there), and a larger budget admits proportionally more games.
namespace { thread_local long long t_fc_pool = -1; }
long long FcastPoolSwap(long long units)
{
    const long long prev = t_fc_pool;
    t_fc_pool = units;
    return prev;
}
bool FcastPoolOn()
{
    static const bool env = EnvOn("MTG_FCAST_POOL");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}
int FcastPoolMult()
{
    static const int v = EnvInt("MTG_FCAST_POOL_MULT", 0);   // value-carrying; 0 = the side's K
    return v;
}
bool FcastAffordAdmits(const SearchBudget* budget, bool played, long long est_units)
{
    if (budget == nullptr || budget->Unlimited()) { return true; }   // unlimited (or no decision frame): inert
    // The answer depends on budget state (and on which games this game's earlier decisions played): a cacheable
    // computation that reaches it is not stored (MTG_CACHE_HIT_CHARGE), and the read is a budget read.
    TurnSolver::NoteChargingSubsearch();
    ++budgetbind::t_reads;
    if (played || est_units <= 0) { return true; }   // a played game reads free; no estimate (hand-built forecast): admit
    const long long price = FcastPriceUnits(est_units);
    const bool ok = budget->Limit() - budget->Used() >= price && (t_fc_pool < 0 || t_fc_pool >= price);
    if (!ok) { ++duelcost::t_afford_refused; }
    return ok;
}
long long FcastAffordCharge(SearchBudget* budget, long long units)
{
    if (budget == nullptr || budget->Unlimited() || units <= 0) { return 0; }   // unlimited: inert
    TurnSolver::NoteChargingSubsearch();
    const long long priced = FcastPriceUnits(units);
    TurnSolver::ChargeReactReplayUnits(budget, priced);
    duelcost::t_afford_paid_units += priced;
    if (t_fc_pool >= 0) { t_fc_pool = std::max(0LL, t_fc_pool - priced); }   // MTG_FCAST_POOL: the decision's allowance
    return priced;
}
void FcastPoolDebit(long long units)
{
    if (t_fc_pool < 0 || units <= 0) { return; }   // unarmed (off, unlimited, no real decision): nothing
    t_fc_pool = std::max(0LL, t_fc_pool - FcastPriceUnits(units));
}
// duel-speed P1 (DuelSpeed.h DuelBlockPriceOn). DEFAULT OFF; env only for now.
bool DuelBlockPriceOn()
{
    static const bool env = EnvOn("MTG_DUEL_BLOCK_PRICE");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}

// duel-cfcost (MTG_DUEL_CF_TRACE, LOG ONLY): a FULL signature of a forecast game's output -- every field the lookahead
// reads (burn, attackers, both boards with every projected field FcAddKey hashes, the events with their hits, the other
// hits, the extra turns) -- and the card numbers of ours it names as hit, for offline counting of identical games.
std::uint64_t CfOutputSig(const std::vector<ForecastTurn>& turns)
{
    std::uint64_t sig = 1469598103934665603ULL;
    auto mixs = [&sig](long long v) { sig ^= static_cast<std::uint64_t>(v); sig *= 1099511628211ULL; };
    auto mix_view = [&](const PublicView& v)
    {
        mixs(v.life); mixs(v.poison); mixs(static_cast<long long>(v.perms.size()));
        for (const PubPerm& pp : v.perms) { mixs(pp.perm.card.m_number); mixs(FcAddKey(pp.perm)); }
    };
    auto mix_hit = [&](const ForecastHit& h)
    { mixs(static_cast<long long>(h.kind)); mixs(h.number); mixs(h.amount); mixs(h.link); mixs(h.after_combat ? 1 : 0); };
    std::function<void(const ForecastTurn&)> mix_turn = [&](const ForecastTurn& ft)
    {
        mixs(ft.had_combat ? 1 : 0); mixs(ft.burn); mixs(ft.burn_other); mixs(ft.opp_alt_loss ? 1 : 0);
        mix_view(ft.combat); mix_view(ft.end);
        for (const int n : ft.attackers) { mixs(n); }
        mixs(static_cast<long long>(ft.events.size()));
        for (const ForecastEvent& e : ft.events)
        {
            mixs(e.seq); mixs(e.after_combat ? 1 : 0); mixs(e.card.m_number); mixs(static_cast<long long>(e.card.m_name_hash));
            mixs(e.mv); mixs(e.x_value); mixs(e.counterable ? 1 : 0); mixs(e.burn); mixs(e.countered);
            for (const int n : e.produced) { mixs(n); }
            for (const ForecastHit& h : e.hits) { mix_hit(h); }
        }
        for (const ForecastHit& h : ft.hits_other) { mix_hit(h); }
        mixs(static_cast<long long>(ft.extra.size()));
        for (const ForecastTurn& x : ft.extra) { mix_turn(x); }
    };
    for (const ForecastTurn& ft : turns) { mix_turn(ft); }
    return sig;
}
std::string CfTouched(const std::vector<ForecastTurn>& turns)
{
    std::set<int> touched;
    std::function<void(const ForecastTurn&)> touch = [&](const ForecastTurn& ft)
    {
        for (const ForecastEvent& e : ft.events) { for (const ForecastHit& h : e.hits) { touched.insert(h.number); } }
        for (const ForecastHit& h : ft.hits_other) { touched.insert(h.number); }
        for (const ForecastTurn& x : ft.extra) { touch(x); }
    };
    for (const ForecastTurn& ft : turns) { touch(ft); }
    std::string out;
    for (const int n : touched) { out += std::to_string(n) + ","; }
    return out;
}

// duel-cfcost: THE COUNTERFACTUAL PREFETCH (DuelCfPrefetch.h; logs/duel/duel-cfcost.md). The pool, its registry, and the
// two hooks RemovalCounterfactual calls: DryRead (a twin's read: post, never wait) and Claim (the canonical build's
// source: a prefetched game with an EQUAL `removed`, else the maker as before).
namespace cfpf
{
bool On()
{
    static const bool v = EnvOn("MTG_DUEL_CF_PREFETCH", true);   // DEFAULT ON (identity; only where it can run); =0 off
    return v;
}
int Passes()
{
    static const int v = std::max(1, EnvInt("MTG_DUEL_CF_PREFETCH_PASSES", 2));   // value-carrying
    return v;
}
namespace
{
int CpuCount()
{
#ifdef __linux__
    cpu_set_t cs;
    CPU_ZERO(&cs);
    if (sched_getaffinity(0, sizeof(cs), &cs) == 0) { return std::max(1, CPU_COUNT(&cs)); }
#endif
    return std::max(1u, std::thread::hardware_concurrency());
}
int WorkerCount()
{
    static const int v = EnvInt("MTG_DUEL_CF_PREFETCH_THREADS", 0);   // value-carrying; 0 = the CPUs this process may use
    return v > 0 ? v : CpuCount();
}
using Key = std::vector<std::array<int, 3>>;
struct Job
{
    std::shared_ptr<const ForecastRemovalAlt> ra;   // keeps the forecast's maker (and its address) alive
    Key key;
    std::vector<ForecastRemoval> removed;   // with each addition's projection (the maker's input)
    // 0 queued, 1 playing (a worker), 2 played, 3 taken back by a reader (it plays the game itself), 4 failed, 5 dropped
    int state = 0;
    bool used = false;   // a canonical build took this game's result
    std::vector<ForecastTurn> turns;
    long long units = 0;
};
// The registry of every live pool's games (a forecast's maker + key -> its game) and every job's state, under one mutex.
std::mutex g_mu;
std::condition_variable g_cv;
std::map<std::pair<const ForecastRemovalAlt*, Key>, std::shared_ptr<Job>> g_jobs;
std::atomic<int> g_live{ 0 };   // live pools (0: Claim returns at once, no lock)
thread_local Pool* t_dry = nullptr;
thread_local long long t_dry_posted = 0;
// Process totals (LOG ONLY), printed once at exit.
struct Totals
{
    std::atomic<long long> pools{ 0 }, posted{ 0 }, played{ 0 }, used_done{ 0 }, used_wait{ 0 }, taken{ 0 }, unequal{ 0 },
        dropped{ 0 }, wasted{ 0 }, failed{ 0 }, cpu_us{ 0 }, wait_us{ 0 }, misses{ 0 };
    ~Totals()
    {
        if (pools.load() == 0) { return; }
        std::fprintf(stderr, "[cf-prefetch] pools=%lld posted=%lld played=%lld used_played=%lld used_waited=%lld taken_back=%lld "
                     "unequal=%lld dropped=%lld wasted=%lld failed=%lld canonical_misses=%lld worker_cpu_s=%.1f reader_wait_s=%.1f\n",
                     pools.load(), posted.load(), played.load(), used_done.load(), used_wait.load(), taken.load(), unequal.load(),
                     dropped.load(), wasted.load(), failed.load(), misses.load(), cpu_us.load() / 1e6, wait_us.load() / 1e6);
    }
};
Totals& Tot() { static Totals t; return t; }
// Equal as the maker reads them: every entry's num / dest / pos / at, and each addition's projection as a whole Permanent
// (its defaulted operator==; the card's mutable definition cache, a lookup memo, is not part of the projection).
bool SameRemoved(const std::vector<ForecastRemoval>& a, const std::vector<ForecastRemoval>& b)
{
    if (a.size() != b.size()) { return false; }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        const ForecastRemoval& x = a[i];
        const ForecastRemoval& y = b[i];
        if (x.num != y.num || x.dest != y.dest || x.pos != y.pos || x.at != y.at) { return false; }
        if (static_cast<bool>(x.add) != static_cast<bool>(y.add)) { return false; }
        if (x.add)
        {
            Permanent p = *x.add;
            Permanent q = *y.add;
            p.card.m_def = nullptr;
            q.card.m_def = nullptr;
            if (!(p == q)) { return false; }
        }
    }
    return true;
}
}  // namespace

class Pool
{
public:
    Pool(const parworlds::Hooks* h) : m_hooks(h), m_max(WorkerCount())
    {
        g_live.fetch_add(1, std::memory_order_acq_rel);
        Tot().pools.fetch_add(1, std::memory_order_relaxed);
        m_t0 = std::chrono::steady_clock::now();
    }
    ~Pool()
    {
        std::vector<std::thread> ws;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            m_quit = true;
            for (const std::shared_ptr<Job>& j : m_queue) { if (j->state == 0) { j->state = 5; ++m_dropped; } }
            m_queue.clear();
            ws.swap(m_workers);
        }
        g_cv.notify_all();
        for (std::thread& t : ws) { t.join(); }
        long long wasted = 0;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            for (const std::shared_ptr<Job>& j : m_mine)
            {
                if (j->state == 2 && !j->used) { ++wasted; }
                g_jobs.erase({ j->ra.get(), j->key });
            }
            m_mine.clear();
        }
        g_live.fetch_sub(1, std::memory_order_acq_rel);
        Totals& t = Tot();
        t.posted += m_posted; t.played += m_played; t.dropped += m_dropped; t.wasted += wasted; t.failed += m_failed;
        t.cpu_us += m_cpu_us;
        if (duelcost::TraceOn())
        {
            const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_t0).count();
            std::fprintf(stderr, "[cf-prefetch-vote] posted=%lld played=%lld dropped=%lld wasted=%lld failed=%lld workers=%d "
                         "worker_cpu_s=%.1f span_s=%.1f\n", m_posted, m_played, m_dropped, wasted, m_failed, m_nworkers,
                         m_cpu_us / 1e6, ms / 1e3);
        }
    }
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;

    // Under g_mu: register and queue a game (the caller checked it is not registered).
    void PostLocked(std::shared_ptr<Job> j)
    {
        g_jobs[{ j->ra.get(), j->key }] = j;
        m_mine.push_back(j);
        m_queue.push_back(std::move(j));
        ++m_posted;
        if (m_nworkers < m_max && static_cast<int>(m_queue.size()) > m_idle)   // more queued than idle workers
        {
            ++m_nworkers;
            m_workers.emplace_back([this] { Loop(); });
        }
    }

private:
    void Loop()
    {
        for (;;)
        {
            std::shared_ptr<Job> j;
            {
                std::unique_lock<std::mutex> lk(g_mu);
                ++m_idle;
                g_cv.wait(lk, [&] { return m_quit || !m_queue.empty(); });
                --m_idle;
                if (m_quit) { break; }
                j = std::move(m_queue.front());
                m_queue.pop_front();
                if (j->state != 0) { continue; }   // taken back by a reader
                j->state = 1;
            }
            const long long c0 = duelcost::t_acc.cpu_us[duelcost::kAdd].load() + duelcost::t_acc.cpu_us[duelcost::kSet].load();
            std::vector<ForecastTurn> out;
            long long units = 0;
            bool ok = true;
            try
            {
                if (j->ra->make_u) { out = j->ra->make_u(j->removed, &units); }
                else { out = j->ra->make(j->removed); }
            }
            catch (...) { ok = false; }   // a reader then plays it itself (and meets the same failure there)
            const long long c1 = duelcost::t_acc.cpu_us[duelcost::kAdd].load() + duelcost::t_acc.cpu_us[duelcost::kSet].load();
            {
                std::lock_guard<std::mutex> lk(g_mu);
                if (ok) { j->turns = std::move(out); j->units = units; j->state = 2; ++m_played; }
                else { j->state = 4; ++m_failed; }
                m_cpu_us += c1 - c0;
            }
            g_cv.notify_all();
        }
        if (m_hooks != nullptr && m_hooks->finish != nullptr) { m_hooks->finish(); }   // drain this thread's scratch pool
    }

    const parworlds::Hooks* m_hooks;
    const int m_max;
    std::chrono::steady_clock::time_point m_t0;
    // Under g_mu:
    std::deque<std::shared_ptr<Job>> m_queue;
    std::vector<std::shared_ptr<Job>> m_mine;
    std::vector<std::thread> m_workers;
    int m_nworkers = 0, m_idle = 0;
    bool m_quit = false;
    long long m_posted = 0, m_played = 0, m_dropped = 0, m_failed = 0, m_cpu_us = 0;
};

std::shared_ptr<Pool> NewPool(const parworlds::Hooks* hooks) { return std::make_shared<Pool>(hooks); }

DryScope::DryScope(Pool* pool) : m_prev(t_dry), m_posted0(t_dry_posted) { t_dry = pool; }
DryScope::~DryScope() { t_dry = m_prev; }
long long DryScope::Posted() const { return t_dry_posted - m_posted0; }

namespace
{
// A dry twin's read of set `key`: the prefetched game when it is played; else post it (unless the real search already
// opened its canonical entry, or it is posted) and read nothing (the caller then reads as if the line removed nothing).
const std::vector<ForecastTurn>* DryRead(const Forecast& fc, const Key& key, std::vector<ForecastRemoval>&& removed,
                                         bool canonical)
{
    std::lock_guard<std::mutex> lk(g_mu);
    const auto it = g_jobs.find({ fc.removal.get(), key });
    if (it != g_jobs.end()) { return it->second->state == 2 ? &it->second->turns : nullptr; }
    if (canonical) { return nullptr; }
    auto j = std::make_shared<Job>();
    j->ra = fc.removal;
    j->key = key;
    j->removed = std::move(removed);
    t_dry->PostLocked(std::move(j));
    ++t_dry_posted;
    g_cv.notify_all();
    return nullptr;
}
// The canonical build's source (inside its std::call_once): true and the game's turns / units when a prefetched game of
// this forecast has this key and an EQUAL `removed` (played, or playing: then wait for it); false otherwise -- also for a
// queued game, which the reader takes back and plays itself.
bool Claim(const ForecastRemovalAlt* ra, const Key& key, const std::vector<ForecastRemoval>& removed,
           std::vector<ForecastTurn>* turns, long long* units)
{
    if (g_live.load(std::memory_order_acquire) == 0) { return false; }
    std::unique_lock<std::mutex> lk(g_mu);
    const auto it = g_jobs.find({ ra, key });
    if (it == g_jobs.end()) { Tot().misses.fetch_add(1, std::memory_order_relaxed); return false; }
    std::shared_ptr<Job> j = it->second;
    if (!SameRemoved(j->removed, removed)) { Tot().unequal.fetch_add(1, std::memory_order_relaxed); return false; }
    if (j->state == 0) { j->state = 3; Tot().taken.fetch_add(1, std::memory_order_relaxed); return false; }
    bool waited = false;
    if (j->state == 1)
    {
        waited = true;
        const auto w0 = std::chrono::steady_clock::now();
        g_cv.wait(lk, [&] { return j->state != 1; });
        Tot().wait_us.fetch_add(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - w0).count(),
                                std::memory_order_relaxed);
    }
    if (j->state != 2) { return false; }   // failed / dropped / taken: play it here
    *turns = j->turns;   // a copy: a twin may still be reading the prefetched game's turns
    *units = j->units;
    j->used = true;
    (waited ? Tot().used_wait : Tot().used_done).fetch_add(1, std::memory_order_relaxed);
    return true;
}
bool DryOn() { return t_dry != nullptr; }
}  // namespace
}  // namespace cfpf

const std::vector<ForecastTurn>* RemovalCounterfactual(const GameState& s, const Forecast& fc,
                                                       std::vector<int>* removed_nums, CfRead* read)
{
    if (!fc.removal || (!fc.removal->make && !fc.removal->make_u)) { return nullptr; }
    bool land_gone = false;
    for (const int n : fc.start_lands) { if (FindOnBf(s, n) < 0) { land_gone = true; break; } }
    // A starting mana creature gone from the line counts as a land gone (Forecast::start_mana; empty when the flag is off).
    for (const int n : fc.start_mana) { if (!land_gone && FindOnBf(s, n) < 0) { land_gone = true; } }
    // DUEL HIDDEN HAND H3 (FC-DISCARD; MTG_DUEL_HAND_CF, DEFAULT ON): the line's opponent hand against the hand this
    // forecast dealt (det_hand; the receiver's hand was aligned to it, AlignOpponentHandToForecast). A hidden card that
    // left for its graveyard / our exile was discarded / exiled by the line; a card in the hand the forecast did not deal
    // is a revealed real card (the executor's real-hand scope); a dealt card neither in the hand nor gone public went back
    // to the hidden pool (a re-deal). Any of them: the forecast is replayed with the hand edited (common random numbers).
    // A starting-board permanent the line bounced into the hand is a board removal (dest 1), never a hand entry.
    std::vector<ForecastRemoval> hand;
    if (fc.det_hand_on && HandCfOn() && (s.duel_send_zones & kZoneRecvHand) != 0)
    {
        const Player& opp = s.players[1];
        auto hidden = [&](int num) { return std::binary_search(fc.det_hidden.begin(), fc.det_hidden.end(), num); };
        auto dealt = [&](int num)
        {
            return std::any_of(fc.det_hand.begin(), fc.det_hand.end(),
                               [&](const Card& c) { return kProjBase + c.m_number == num; });
        };
        auto start = [&](int num) { return std::find(fc.start.begin(), fc.start.end(), num) != fc.start.end(); };
        for (const Card& c : opp.graveyard)
        { if (hidden(c.m_number)) { hand.push_back(ForecastRemoval{ c.m_number, 4, 0 }); } }
        for (const Card& c : s.exile)
        { if (hidden(c.m_number)) { hand.push_back(ForecastRemoval{ c.m_number, 5, 0 }); } }
        for (const Card& c : opp.hand)
        { if (!dealt(c.m_number) && !start(c.m_number)) { hand.push_back(ForecastRemoval{ c.m_number, 6, 0 }); } }
        for (const Card& d : fc.det_hand)
        {
            const int num = kProjBase + d.m_number;
            if (InCards(opp.hand, num) || InCards(opp.graveyard, num) || InCards(s.exile, num)) { continue; }
            hand.push_back(ForecastRemoval{ num, 7, 0 });
        }
    }
    // S9FIX CYCGAP (Gap B): our eligible permanents the line added since the forecast, each projected as Snapshot would
    // send it, keyed by the projection's hash and the round it entered (DuelChannel.h ForecastRemoval dest 8).
    std::vector<ForecastRemoval> added;
    std::vector<PubPerm> added_proj;
    bool add_dropped = false;   // addcf-bound: an addition the blind fold dropped (below)
    if (fc.start_ours_on && FcAddCfOn())
    {
        const int k = s.turn_number - fc.base_turn + 1;   // the forecast round this crossing reads (the hook's k)
        // addcf-bound (MTG_DUEL_FC_ADD_BLIND; DuelChannel.h "THE BLIND FOLD"): with the forecast side blind
        // (ForecastRemovalAlt::add_blind, fixed at the forecast), an addition FcAddInert proves invisible there is left
        // out of the set. Not when any eligible addition of the line keeps a definition there (an Opalescence: it would
        // animate the rest) -- then every addition stays.
        const bool blind = fc.removal->add_blind && FcAddBlindOn();
        bool keep_all = !blind;
        std::vector<char> inert;
        for (const Permanent& p : s.battlefield)
        {
            // S10FIX MERFOLK item 2: also a creature whose subtype the forecast side counts on both sides (Priest of
            // Titania's Elves: a Phantasmal Image copying an Elf).
            if (!FcAddEligible(p) && !(FcAddCountedOn() && FcAddCounted(p, fc.removal->add_counted))) { continue; }
            const int num = kProjBase + p.card.m_number;
            if (std::binary_search(fc.start_ours.begin(), fc.start_ours.end(), num)) { continue; }
            // Entered in the turn just played (our untap clears the mark): it enters before round k; otherwise earlier --
            // round 1 (exact for k <= 2; see the header's stated approximation).
            const int at = (p.entered_this_turn && k >= 1) ? k : 1;
            added_proj.push_back(SnapshotPerm(s, p, 0));
            ForecastRemoval r;
            r.num = num;
            r.dest = 8;
            r.at = at;
            r.pos = (std::min(at, 127) << 24) | FcAddKey(added_proj.back().perm);
            added.push_back(r);
            if (blind)
            {
                const Permanent& q = added_proj.back().perm;
                if (!q.def_absent) { keep_all = true; }
                inert.push_back(FcAddInert(p, q) ? 1 : 0);
            }
        }
        if (!keep_all)
        {
            std::size_t w = 0;
            for (std::size_t i = 0; i < added.size(); ++i)
            {
                if (inert[i] != 0) { add_dropped = true; continue; }
                added[w] = added[i];
                added_proj[w] = added_proj[i];
                ++w;
            }
            if (w < added.size())
            {
                fc.removal->add_folded.fetch_add(static_cast<long long>(added.size() - w), std::memory_order_relaxed);
            }
            added.resize(w);
            added_proj.resize(w);
        }
    }
    if (!land_gone && hand.empty() && added.empty())
    {
        // Exactly the pre-LDF read (ForecastAlt / forecast) -- also when the blind fold dropped every addition and the line
        // removed none of the forecast side's noncreature starting permanents: the set game would then be the main
        // forecast itself (the maker plays it from the same frozen state, engine copy, seed and sample, and an addition
        // nothing there can see changes no decision), so the line reads F.turns, and keeps its H5 counter replay.
        bool alt_gone = false;
        if (add_dropped)
        {
            for (const ForecastAlt& fa : fc.alt) { if (FindOnBf(s, fa.num) < 0) { alt_gone = true; break; } }
        }
        // With one of them gone, the line with the addition read the REMOVAL SET game (every removal together), not
        // ForecastAlt's least-burning single: keep reading that set's game, now without the invisible addition.
        if (!alt_gone) { return nullptr; }
    }
    // The eligible starting permanents the line removed: its lands, and every permanent ForecastAlt covers (its `alt`
    // numbers are exactly that set: noncreature nonland, creatures when the forecast burns, never tokens). Where each
    // went is read from the line's state as Diff reads it (the projected hand = a bounce, our exile, the projected
    // library and its position; otherwise the graveyard).
    std::vector<ForecastRemoval> removed;
    auto consider = [&](int num)
    {
        if (FindOnBf(s, num) >= 0) { return; }
        for (const ForecastRemoval& r : removed) { if (r.num == num) { return; } }
        ForecastRemoval r;
        r.num = num;
        const Player& opp = s.players[1];
        if (InCards(opp.hand, num)) { r.dest = 1; }
        else if (InCards(s.exile, num)) { r.dest = 2; }
        else
        {
            for (std::size_t i = 0; i < opp.library.size(); ++i)
            {
                if (opp.library.RawAt(i).m_number != num) { continue; }
                r.dest = 3;
                r.pos = static_cast<int>(i);
                break;
            }
        }
        removed.push_back(r);
    };
    for (const int n : fc.start_lands) { consider(n); }
    for (const int n : fc.start_mana) { consider(n); }
    for (const ForecastAlt& fa : fc.alt) { consider(fa.num); }
    removed.insert(removed.end(), hand.begin(), hand.end());
    // IDEA-REUSE COPY FOLD (DuelChannel.h CfCopyFoldOn; DEFAULT OFF): renumber the additions to their canonical copies
    // before the set is keyed, so sets equal up to a renaming of interchangeable copies share one key and one game. The
    // read below renames the game's output back (CfRemapTurns). `copy_real` keeps the line's own additions (the verify
    // mode plays them).
    CfRename copy_ren;
    std::vector<ForecastRemoval> copy_real;
    std::vector<PubPerm> copy_real_proj;
    if (!added.empty() && CfCopyFoldOn() && fc.removal->ours_present_set)
    {
        std::vector<std::vector<int>> pools(added.size());
        for (std::size_t i = 0; i < added.size(); ++i)
        {
            const int bi = FindOnBf(s, added[i].num - kProjBase);
            if (bi >= 0) { pools[i] = CfCopyPool(s, s.battlefield[static_cast<std::size_t>(bi)]); }
        }
        copy_real = added;
        copy_real_proj = added_proj;
        copy_ren = CfCopyCanonicalize(added, added_proj, pools, fc.removal->ours_present);
    }
    removed.insert(removed.end(), added.begin(), added.end());   // S9FIX CYCGAP: the additions ride in the same set
    // S9SLOW-CYC ZONE FOLD: before the key is built, so both reads share one entry and play one game.
    if (fc.removal->zone_blind && CfZoneFoldOn()) { FoldRemovalZones(removed); }
    std::sort(removed.begin(), removed.end(), [](const ForecastRemoval& a, const ForecastRemoval& b)
              { return a.num != b.num ? a.num < b.num : a.dest < b.dest; });
    std::vector<std::array<int, 3>> key;
    key.reserve(removed.size());
    for (const ForecastRemoval& r : removed) { key.push_back({ r.num, static_cast<int>(r.dest), r.pos }); }
    if (removed_nums != nullptr)
    {
        removed_nums->clear();
        for (const ForecastRemoval& r : removed) { if (r.dest != 8) { removed_nums->push_back(r.num); } }
    }
    const ForecastRemovalAlt& ra = *fc.removal;
    // int13i-split (MTG_DUEL_FC_ADD_CF_AFFORD; DuelChannel.h FcAddAffordOn): an addition set is read only when the reading
    // decision can pay for its game. Refused: the additions leave the set, and the line reads exactly what it reads with
    // MTG_DUEL_FC_ADD_CF=0 -- the removal / hand set's game, or (nothing else in the set) the forecast / ForecastAlt.
    if (!added.empty() && FcAddAffordOn())
    {
        const SearchBudget* budget = TurnSolver::DecisionBudget();
        if (budget != nullptr && !budget->Unlimited())
        {
            const void* id = nullptr;
            {
                std::lock_guard<std::mutex> lock(ra.mu);
                const auto it = ra.cache.find(key);
                if (it != ra.cache.end()) { id = it->second.get(); }
            }
            const bool paid = CfPaidThisDecision(TurnSolver::DecisionEpoch(), id);
            const long long price = ra.base_units > 0 ? FcastPriceUnits(ra.base_units) : 0;
            if (!FcAddAffordAdmits(budget, paid, price))
            {
                ra.add_refused.fetch_add(1, std::memory_order_relaxed);
                if (!land_gone && hand.empty()) { return nullptr; }   // the read with the flag off: no set at all
                removed.erase(std::remove_if(removed.begin(), removed.end(),
                                             [](const ForecastRemoval& r) { return r.dest == 8; }),
                              removed.end());
                added.clear();
                added_proj.clear();
                key.clear();
                for (const ForecastRemoval& r : removed) { key.push_back({ r.num, static_cast<int>(r.dest), r.pos }); }
            }
        }
    }
    // duel-speed (MTG_FCAST_AFFORD; DuelSpeed.h): a set game not yet played is read only when the reading decision can
    // pay for it. Refused: an addition set first drops its additions (the read with MTG_DUEL_FC_ADD_CF=0), which is then
    // admitted the same way; otherwise the line reads no set game (ForecastAlt / the forecast, as for a line that removed
    // nothing). Inert at an unlimited budget (DecisionBudget() null).
    SearchBudget* const afford_budget = FcastAffordOn() ? TurnSolver::DecisionBudget() : nullptr;
    if (afford_budget != nullptr && !afford_budget->Unlimited())
    {
        auto played_of = [&ra](const std::vector<std::array<int, 3>>& k)
        {
            std::lock_guard<std::mutex> lock(ra.mu);
            const auto it = ra.cache.find(k);
            // Played = its once ran (a played game has its units / turns; the reads are sequential with the build).
            return it != ra.cache.end() && (it->second->units > 0 || !it->second->turns.empty());
        };
        if (!FcastAffordAdmits(afford_budget, played_of(key), ra.base_units))
        {
            if (added.empty() || (!land_gone && hand.empty())) { return nullptr; }
            ra.add_refused.fetch_add(1, std::memory_order_relaxed);
            removed.erase(std::remove_if(removed.begin(), removed.end(),
                                         [](const ForecastRemoval& r) { return r.dest == 8; }),
                          removed.end());
            added.clear();
            added_proj.clear();
            key.clear();
            for (const ForecastRemoval& r : removed) { key.push_back({ r.num, static_cast<int>(r.dest), r.pos }); }
            if (!FcastAffordAdmits(afford_budget, played_of(key), ra.base_units)) { return nullptr; }
        }
    }
    // s12fix-cf item 2 (MTG_DUEL_CF_ALLOW, DEFAULT OFF; DuelChannel.h CfAllowOn): this search's addition-set allowance. A set
    // the search already read is free; a new one is admitted while the units it has read are under the allowance, and
    // otherwise read without its additions, as the two admissions above refuse -- flagged. Not in a prefetch twin's read
    // (its reads are discarded; the real search's own reads decide).
    bool cf_allow_charge = false;
    if (!added.empty() && CfAllowOn() && !cfpf::DryOn())
    {
        const SearchBudget* budget = TurnSolver::DecisionBudget();
        if (budget != nullptr && !budget->Unlimited())
        {
            CfAllowState& a = t_cf_allow;
            const std::uint64_t epoch = TurnSolver::DecisionEpoch();
            if (a.epoch != epoch) { a.seen.clear(); a.spent = 0; a.cuts = 0; a.epoch = epoch; }
            TurnSolver::NoteChargingSubsearch();   // the answer depends on this search's reads (MTG_CACHE_HIT_CHARGE)
            ++budgetbind::t_reads;
            const std::pair<const void*, std::vector<std::array<int, 3>>> id(static_cast<const void*>(&ra), key);
            if (a.seen.count(id) != 0) {}
            else if (CfAllowAdmits(budget, a.spent, CfAllowMult()))
            {
                a.seen.insert(id);
                cf_allow_charge = true;
            }
            else
            {
                ++a.cuts;
                g_cf_allow_cuts.fetch_add(1, std::memory_order_relaxed);
                if (a.cuts == 1) { g_cf_allow_searches.fetch_add(1, std::memory_order_relaxed); }
                if ((a.cuts & (a.cuts - 1)) == 0)   // the 1st, 2nd, 4th, 8th ... cut of this search: a bounded log
                {
                    std::string k;
                    for (const ForecastRemoval& r : removed)
                    {
                        k += std::to_string(OwnerNumber(r.num)) + ":" + std::to_string(static_cast<int>(r.dest)) + ":"
                           + std::to_string(r.pos) + ",";
                    }
                    std::fprintf(stderr, "[cf-allow] cut job=%s line_turn=%d cuts=%lld spent=%lld allow=%lld budget=%lld "
                                 "base_units=%lld set=%s\n", heurarm::t_job_name ? heurarm::t_job_name : "-", s.turn_number,
                                 a.cuts, a.spent, SearchBudget::SatMulD(static_cast<double>(CfAllowMult()), budget->Limit()),
                                 budget->Limit(), ra.base_units, k.c_str());
                }
                if (!land_gone && hand.empty()) { return nullptr; }   // the read with MTG_DUEL_FC_ADD_CF=0: no set at all
                removed.erase(std::remove_if(removed.begin(), removed.end(),
                                             [](const ForecastRemoval& r) { return r.dest == 8; }),
                              removed.end());
                added.clear();
                added_proj.clear();
                key = FcSetKey(removed);
            }
        }
    }
    // S9FIX CYCGAP: the maker's copy carries each addition's projection (the key holds only its hash).
    auto fill_adds = [&]()
    {
        if (added.empty()) { return; }
        for (ForecastRemoval& r : removed)
        {
            if (r.dest != 8) { continue; }
            for (std::size_t i = 0; i < added.size(); ++i)
            {
                if (added[i].num == r.num && added[i].pos == r.pos)
                { r.add = std::make_shared<const Permanent>(added_proj[i].perm); break; }
            }
        }
    };
    if (added.empty()) { copy_ren.clear(); }   // IDEA-REUSE COPY FOLD: an admission above dropped the additions
    // duel-cfcost (DuelCfPrefetch.h): a DRY TWIN's read. It never opens a canonical entry (it only looks one up) and never
    // waits: the prefetched game when played, else nothing (the line reads as if it had removed nothing).
    if (cfpf::DryOn())
    {
        bool canonical = false;
        {
            std::lock_guard<std::mutex> lock(ra.mu);
            canonical = ra.cache.find(key) != ra.cache.end();
        }
        fill_adds();
        const std::vector<ForecastTurn>* got = cfpf::DryRead(fc, key, std::move(removed), canonical);
        // IDEA-REUSE COPY FOLD: the twin posts the canonical set (so the real read's Claim matches it) but reads nothing of
        // a renamed one (its output names the canonical copies): a twin's reads are discarded; only its postings matter.
        if (!copy_ren.empty()) { got = nullptr; }
        if (read != nullptr) { read->id = got; read->units = 0; read->add = !added.empty(); }
        return got;
    }
    bool played_here = false;   // duel-speed: this read played the game (MTG_FCAST_AFFORD pays on play)
    std::shared_ptr<ForecastRemovalAlt::Entry> entry;
    {
        std::lock_guard<std::mutex> lock(ra.mu);
        std::shared_ptr<ForecastRemovalAlt::Entry>& slot = ra.cache[key];
        if (!slot) { slot = std::make_shared<ForecastRemovalAlt::Entry>(); }
        entry = slot;
    }
    // A pure function of the forecast's frozen inputs and `removed` (MakeForecast's maker plays it on a fresh scratch
    // thread prepared as the forecast's own), so when -- and on which thread -- it is first read cannot change what it
    // returns. Built once, outside the map lock (a build plays a forecast game).
    std::call_once(entry->once, [&]
    {
        fill_adds();
        // duel-cfcost (DuelCfPrefetch.h): the same game, prefetched by a worker from an EQUAL `removed` (the maker is a pure
        // function of it), when there is one; otherwise the maker, as before.
        const bool pf = cfpf::Claim(&ra, key, removed, &entry->turns, &entry->units);
        if (pf) {}
        else if (ra.make_u) { entry->turns = ra.make_u(removed, &entry->units); }   // FCOST R1: metered
        else { entry->turns = ra.make(removed); }
        ra.made.fetch_add(1, std::memory_order_relaxed);
        played_here = true;   // duel-speed: MTG_FCAST_AFFORD pays on play
        // s9slow-cyc item 3: MTG_DUEL_CF_TRACE (DEFAULT OFF; LOG ONLY, changes no game): one line per land / removal
        // counterfactual game PLAYED -- its removed set as num:dest:pos (OWNER numbers), the forecast turn the line was
        // in, and the game's units -- so a slow game's counterfactual count can be attributed to the removal patterns
        // that open them (which Eldrazi trigger, which annihilator sacrifice set). Printed after the game, inside the
        // once-guard, so each distinct set prints once.
        static const bool s_cf_trace = EnvOn("MTG_DUEL_CF_TRACE");
        if (s_cf_trace)
        {
            std::string k;
            for (const ForecastRemoval& r : removed)
            {
                k += std::to_string(OwnerNumber(r.num)) + ":" + std::to_string(static_cast<int>(r.dest)) + ":"
                   + std::to_string(r.pos) + ",";
            }
            // duel-cfcost (log only): each addition's projection (name#owner@round, tapped, fade, charge, def kept), the
            // forecast object, the main forecast's own units, whether the game came from the prefetch, and a FULL signature
            // of the game's output (every field the lookahead reads: hits, events, boards with every projected field,
            // burn, attackers, extra turns), so games of one forecast whose output is identical can be counted offline.
            std::string a;
            for (const ForecastRemoval& r : removed)
            {
                if (r.dest != 8 || !r.add) { continue; }
                const Permanent& q = *r.add;
                a += q.card.m_name.str() + "#" + std::to_string(OwnerNumber(r.num)) + "@" + std::to_string(r.at)
                   + (q.tapped ? "T" : "") + "f" + std::to_string(q.fade_counters) + "c"
                   + std::to_string(q.charge_counters) + (q.def_absent ? "" : "D") + "|";
            }
            std::replace(a.begin(), a.end(), ' ', '_');
            const std::uint64_t sig = CfOutputSig(entry->turns);
            const std::string tch = CfTouched(entry->turns);
            std::fprintf(stderr, "[duel-cf] made set=%s line_turn=%d units=%lld fc=%p base_units=%lld pf=%d dry=0 adds=%s sig=%016llx touched=%s\n",
                         k.c_str(), s.turn_number, entry->units, static_cast<const void*>(&ra), ra.base_units,
                         pf ? 1 : 0, a.c_str(), static_cast<unsigned long long>(sig), tch.c_str());
        }
    });
    if (played_here && afford_budget != nullptr) { FcastAffordCharge(afford_budget, entry->units); }   // pay on play
    if (cf_allow_charge) { t_cf_allow.spent += entry->units; }   // s12fix-cf item 2: the set's own units, on its first read
    // IDEA-REUSE COPY FOLD: a renamed set reads the canonical game's output with our numbers renamed back, made once per
    // (game, renaming) and kept with the entry. Its CfRead id is that renamed copy, so a charge (R1, ADD_CF_CHARGE) pays
    // once per decision and line set, as with the lever off. VERIFY: the line's own set game is played (the maker, a pure
    // function of `removed`) and KEPT -- the run is the lever-off run -- and the renamed canonical output is compared.
    if (!copy_ren.empty())
    {
        g_copyfold.reads.fetch_add(1, std::memory_order_relaxed);
        std::shared_ptr<const std::vector<ForecastTurn>> got;
        long long got_units = entry->units;
        {
            std::lock_guard<std::mutex> lock(entry->rmu);
            ForecastRemovalAlt::Entry::Renamed& rslot = entry->renamed[copy_ren];
            std::shared_ptr<const std::vector<ForecastTurn>>& slot = rslot.turns;
            if (!slot)
            {
                auto mapped = std::make_shared<std::vector<ForecastTurn>>(entry->turns);
                CfRemapTurns(*mapped, copy_ren);
                if (CfCopyFoldVerifyOn() && (ra.make_u || ra.make))
                {
                    // The line's own set: `removed` with each renamed addition given back its number and projection.
                    fill_adds();   // every addition's projection (this read may not have built the canonical game)
                    std::vector<ForecastRemoval> own = removed;
                    for (ForecastRemoval& r : own)
                    {
                        if (r.dest != 8) { continue; }
                        for (std::size_t i = 0; i < added.size() && i < copy_real.size(); ++i)
                        {
                            if (added[i].num != r.num || added[i].pos != r.pos) { continue; }
                            r.num = copy_real[i].num;
                            r.add = std::make_shared<const Permanent>(copy_real_proj[i].perm);
                            break;
                        }
                    }
                    std::sort(own.begin(), own.end(), [](const ForecastRemoval& a, const ForecastRemoval& b)
                              { return a.num != b.num ? a.num < b.num : a.dest < b.dest; });
                    long long own_units = 0;
                    auto own_turns = std::make_shared<std::vector<ForecastTurn>>(
                        ra.make_u ? ra.make_u(own, &own_units) : ra.make(own));
                    const bool same_out = CfOutputSig(*own_turns) == CfOutputSig(*mapped);
                    const bool same = same_out && own_units == entry->units;
                    g_copyfold.verified.fetch_add(1, std::memory_order_relaxed);
                    if (same) { g_copyfold.same.fetch_add(1, std::memory_order_relaxed); }
                    if (same_out) { g_copyfold.same_out.fetch_add(1, std::memory_order_relaxed); }
                    std::string rs;
                    for (const auto& [c, l] : copy_ren) { rs += std::to_string(c) + ">" + std::to_string(l) + ","; }
                    std::fprintf(stderr, "[cf-copyfold] verify same=%d same_out=%d units=%lld/%lld ren=%s line_turn=%d fc=%p\n",
                                 same ? 1 : 0, same_out ? 1 : 0, entry->units, own_units, rs.c_str(), s.turn_number,
                                 static_cast<const void*>(&ra));
                    slot = own_turns;   // the lever-off read
                    rslot.units = own_units;
                }
                else
                {
                    slot = mapped;
                    rslot.units = entry->units;
                    g_copyfold.renamed.fetch_add(1, std::memory_order_relaxed);
                }
            }
            got = slot;
            got_units = rslot.units;
        }
        if (read != nullptr)
        {
            read->id = got.get();
            read->units = got_units;
            read->add = true;
        }
        return got.get();   // kept by the entry (never erased while the forecast lives)
    }
    if (read != nullptr)
    {
        read->id = entry.get();   // the set's one game (entries are never erased while the forecast lives)
        read->units = entry->units;
        read->add = !added.empty();   // addcf-bound: MTG_DUEL_FC_ADD_CF_CHARGE's charge
    }
    return &entry->turns;   // the entry lives in the cache as long as the forecast does
}

void ApplyForecastRemovals(GameState& st, const std::vector<ForecastRemoval>& removed)
{
    // Every other removal first, then the library ones top-down in increasing position, so each lands where the line's
    // library had it.
    std::vector<ForecastRemoval> order = removed;
    auto rank = [](const ForecastRemoval& r) { return r.dest == 3 ? r.pos : -1; };
    std::stable_sort(order.begin(), order.end(), [&](const ForecastRemoval& a, const ForecastRemoval& b)
                     { return rank(a) < rank(b); });
    for (const ForecastRemoval& r : order)
    {
        if (r.dest >= 4) { continue; }   // a hand entry (H3): ApplyForecastHandEdits, after the determinisation; an
                                         // addition (dest 8): InsertForecastAdditions, at its round
        const int own = OwnerNumber(r.num);
        std::size_t i = 0;
        for (; i < st.battlefield.size(); ++i)
        {
            const Permanent& p = st.battlefield[i];
            if (p.controller_index == 0 && p.card.m_number == own) { break; }
        }
        if (i == st.battlefield.size()) { continue; }   // not on its board (a race of numbering: nothing to remove)
        const bool token = st.battlefield[i].is_token;
        Card gone = st.battlefield[i].card;
        st.battlefield.erase(st.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        if (token) { continue; }   // CR 111.7 / 704.5d: a token that left the battlefield ceases to exist
        Player& me = st.players[0];
        switch (r.dest)
        {
            case 1:
                // Bounced: back in its owner's hand, and PUBLIC there (everyone saw it return), so a non-clairvoyant
                // determinisation of that hand keeps it (t_nc_known).
                gone.m_public_known = true;
                me.hand.push_back(std::move(gone));
                break;
            case 2:
                st.exile.push_back(std::move(gone));
                break;
            case 3:
            {
                const std::size_t at = std::min<std::size_t>(static_cast<std::size_t>(std::max(0, r.pos)), me.library.size());
                me.library.insert(me.library.begin() + static_cast<std::ptrdiff_t>(at), std::move(gone));
                break;
            }
            default:
                me.graveyard.push_back(std::move(gone));
                break;
        }
    }
}
void ApplyForecastHandEdits(GameState& st, const std::vector<ForecastRemoval>& removed)
{
    Player& me = st.players[0];
    // The card the entry names: by number, else (the line's card is a sample's copy) a card of the same name.
    auto find = [](std::vector<Card>& z, int own, const std::string& name) -> int
    {
        for (std::size_t i = 0; i < z.size(); ++i) { if (z[i].m_number == own) { return static_cast<int>(i); } }
        if (!name.empty())
        { for (std::size_t i = 0; i < z.size(); ++i) { if (z[i].m_name.str() == name) { return static_cast<int>(i); } } }
        return -1;
    };
    auto lib_find = [&](int own, const std::string& name) -> int
    {
        for (std::size_t i = 0; i < me.library.size(); ++i) { if (me.library.RawAt(i).m_number == own) { return static_cast<int>(i); } }
        if (!name.empty())
        {
            for (std::size_t i = 0; i < me.library.size(); ++i)
            { if (me.library.RawAt(i).m_name.str() == name) { return static_cast<int>(i); } }
        }
        return -1;
    };
    // The names are not on the entries (the key is numbers only); a number the forecast state does not hold is skipped.
    // Order: back to the library first (7), then out of the hidden zones (4, 5), then into the hand (6), so a pulled
    // card can never be the one just put back and the hand size is the line's.
    for (const int pass : { 7, 4, 6 })
    {
        for (const ForecastRemoval& r : removed)
        {
            const int d = r.dest == 5 ? 4 : r.dest;
            if (d != pass) { continue; }
            const int own = OwnerNumber(r.num);
            if (r.dest == 7)
            {
                const int i = find(me.hand, own, std::string());
                if (i < 0) { continue; }
                me.library.push_back(me.hand[static_cast<std::size_t>(i)]);
                me.hand.erase(me.hand.begin() + i);
            }
            else if (r.dest == 4 || r.dest == 5)
            {
                Card gone;
                const int i = find(me.hand, own, std::string());
                if (i >= 0) { gone = me.hand[static_cast<std::size_t>(i)]; me.hand.erase(me.hand.begin() + i); }
                else
                {
                    const int li = lib_find(own, std::string());
                    if (li < 0) { continue; }
                    auto it = me.library.begin() + li;
                    gone = *it;
                    me.library.erase(it);
                }
                gone.m_public_known = true;
                if (r.dest == 4) { me.graveyard.push_back(std::move(gone)); } else { st.exile.push_back(std::move(gone)); }
            }
            else   // 6: a card the line's hand holds that this deal left in the library
            {
                if (find(me.hand, own, std::string()) >= 0) { continue; }
                const int li = lib_find(own, std::string());
                if (li < 0) { continue; }
                auto it = me.library.begin() + li;
                Card c = *it;
                me.library.erase(it);
                c.m_public_known = true;   // seen in the reveal
                me.hand.push_back(std::move(c));
            }
        }
    }
}
}  // namespace duel

// duel-speed: the per-decision cost line's switch (DuelSpeed.h duelcost; LOG ONLY).
bool duelcost::TraceOn()
{
    static const bool v = EnvOn("MTG_DUEL_DCOST");   // DEFAULT OFF (log only)
    return v;
}

bool duelcost::PrTraceOn()
{
    static const bool v = EnvOn("MTG_DUEL_PRTRACE");   // DIAGNOSTIC, DEFAULT OFF (log only)
    return v;
}

// duel-speed: THE NC-K VOTE'S POOL's switches (DuelSpeed.h duelspeed::VotePool). Env only for now.
bool duelspeed::VotePoolOn()
{
    static const bool env = EnvOn("MTG_NCK_VOTE_POOL");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}
bool duelspeed::VotePoolFixedOn()
{
    // DEFAULT OFF (with MTG_NCK_VOTE_POOL): FIXED per-phase allotments instead of the sequential fair share -- the mode the
    // parallel-worlds route needs (DuelSpeed.h VotePool::Phase).
    static const bool env = EnvOn("MTG_NCK_VOTE_POOL_FIXED");
    return env;
}
bool duelspeed::VotePoolW0On()
{
    // DEFAULT OFF (with MTG_NCK_VOTE_POOL): world 0's search draws from the vote's pool (DuelSpeed.h).
    static const bool env = EnvOn("MTG_NCK_VOTE_POOL_W0");
    return env;
}
int duelspeed::VotePoolW0Shares()
{
    // value-carrying (duel-speed7): world 0's weight in the first phase, in per-search shares (default 1 = as before)
    static const int v = std::max(1, EnvInt("MTG_NCK_VOTE_POOL_W0_SHARES", 1));
    return v;
}
bool duelspeed::OutcomePoolOn()
{
    static const bool env = EnvOn("MTG_DUEL_OUTCOME_POOL");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}
int duelspeed::OutcomePoolMult()
{
    static const int v = EnvInt("MTG_DUEL_OUTCOME_POOL_MULT", 0);   // value-carrying: decision budgets (0 = 4 x K)
    return v;
}
bool duelspeed::WinPoolOn()
{
    static const bool env = EnvOn("MTG_DUEL_WINDOW_POOL");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}
int duelspeed::WinPoolMult()
{
    static const int v = EnvInt("MTG_DUEL_WINDOW_POOL_MULT", 32);   // value-carrying: window budgets (a vote pool's 4 x K, K = 8)
    return v;
}
bool duelspeed::CombatPricedOn()
{
    static const bool env = EnvOn("MTG_DUEL_COMBAT_PRICED");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    return env;
}
long long duelspeed::CombatPriceNs(int kind)
{
    // value-carrying (ns per event). Defaults: the 2026-12-31 refit (build/scratch/duel-speed4 fit2.py / joint.py: NNLS of
    // the deciding thread's CPU minus its goldfish priced work on [duel-dcost]'s cw_* counts, 81 decisions of EE / Cyclone /
    // Stompy / Merfolk / MBurn over panels E1+E2+R, E's CPU divided by its fitted box-load factor 1.40 so the prices are in
    // the goldfish currency's terms: la 245k, staged 3.1k, decl 9.8k; R^2 0.94, own/pred 1.06). Refit after any change to
    // the block search's per-event cost (the static-stat memo of wip/duel-memo makes each event cheaper).
    static const long long v[duelcost::kCwKinds] = {
        EnvInt("MTG_DUEL_COMBAT_PRICE_LA_NS", 245000),
        EnvInt("MTG_DUEL_COMBAT_PRICE_STAGED_NS", 3100),
        EnvInt("MTG_DUEL_COMBAT_PRICE_DECL_NS", 9800),
    };
    return (kind >= 0 && kind < duelcost::kCwKinds) ? std::max(0LL, v[kind]) : 0;
}
int duelspeed::VotePoolMult()
{
    static const int v = EnvInt("MTG_NCK_VOTE_POOL_MULT", 0);   // value-carrying: decision budgets; 0 = 4 x K
    return v;
}
int duelspeed::VotePoolFloorPct()
{
    static const int v = EnvInt("MTG_NCK_VOTE_POOL_FLOOR_PCT", 25);   // value-carrying: % of one decision budget
    return v;
}
long long duelspeed::VotePoolRefNs()
{
    static const long long v = EnvInt("MTG_DECISION_PRICED_REF_NS", 25000);   // the priced ceiling's own reference
    return v;
}
