// Blocking for control-mode replays -- see Blocking.h and docs/design/control-scoring-mode.md 5.6 / 5.6.1.
#include "Blocking.h"
#include "../core/EnvFlags.h"
#include "../cards/CardDatabase.h"
#include "../core/ControlInject.h"  // the block:R:i pin and the [ctrl-inject] block line (real game only)
#include "../core/SpellEffects.h"   // LethalToughness, CombatPowerOf, keyword helpers, SbaKillDeadCreatures, dmgrx
#include "ManaPayment.h"            // AvailableManaPool, TapForCostShared (a regeneration shield's cost)
#include "DuelDefenderModel.h"      // dueldef::ProjectionBaseDef (a projected fade-exile source's printed card)
#include "HeuristicArm.h"           // EE fix F4: heurarm::EE_ANSWER_LOOP; CTRL_TRADE_CASCADE (the A/B arm)
#include "../core/LifeFloor.h"      // set8 floor: the clock projection meets the defender's damage life floor
#include "BlockingMemo.h"           // duel speed 2026-12-31: the per-board combat-fact memo (FactMemoScope)
#include <algorithm>
#include <atomic>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

namespace ctrlblock
{
// s11fix-sb item B (S11__MBurn__Cyclone__00 seq 51; MTG_DUEL_RULE_BLOCK_REACH, DEFAULT ON, =0 the old rule). THE NOTIONAL
// DEFENDER OF A DUEL SIDE'S OWN SEARCH COUNTS THE ATTACKER'S POST-COMBAT BURN. In its own lookahead a duel side's attack
// is blocked by RulePlan (DefenderPolicy Rule), whose chump step 4 (and SurviveReassign) blocked only while the ON-BOARD
// damage was lethal. Burn at r4: Searing Blaze 3 on the 4/4 Curator, then attack with a prowess 3/4 Swiftspear into
// Cyclone at 4 with Chain Lightning still in hand. The rule left the damaged Curator home (3 < 4: no chump; the trade
// fails the value test), every world read "Blaze, attack, main-2 Chain" as a T4 win, and the real defender (SearchBlocks,
// whose leaf prices the attacker's burn: MTG_DUEL_LEAF_BURN) blocked. The model now subtracts the attacker's castable
// face burn after combat (AttackerBurnReach) from the defender's life in those two lethal tests, so it chumps when the
// swing PLUS that burn is lethal, as the real defender does. A model of the OPPONENT's block (never our own choice);
// read only in a duel side's searched states (duel_hex_search), only for an active-player attacker (whose hand is the
// searcher's own), and only by the in-search defender (DeclareBlocks' non-real branch). The real block (SearchBlocks /
// the block hook) and every goldfish game are unchanged.
thread_local int t_rule_reach = 0;
struct RuleReachScope
{
    int saved;
    explicit RuleReachScope(int r) : saved(t_rule_reach) { t_rule_reach = r; }
    ~RuleReachScope() { t_rule_reach = saved; }
};
bool RuleBlockReachOn()
{
    static const bool on = EnvOn("MTG_DUEL_RULE_BLOCK_REACH", true);   // DEFAULT ON; =0 off
    return on;
}
int AttackerBurnReach(const GameState& s, const std::vector<int>& atk_idx)
{
    if (!RuleBlockReachOn() || !s.duel_hex_search || atk_idx.empty()) { return 0; }
    const int att = s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    if (att != s.active_player_index || att < 0 || static_cast<std::size_t>(att) >= s.players.size()) { return 0; }
    int mana = 0, mountains = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != att || !p.card.IsLand()) { continue; }
        if (!p.tapped) { ++mana; }
        if (CardHasSubtype(p.card, "Mountain")) { ++mountains; }
    }
    // (cost, damage): the attacker's instants and sorceries that can hit the defender's face, cast after combat.
    std::vector<std::pair<int, int>> spells;
    bool blast_used = false;
    for (const Card& c : s.players[static_cast<std::size_t>(att)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || !(d->card.IsInstant() || d->card.IsSorcery())) { continue; }
        const CardParams& pp = d->params;
        if (pp.damage <= 0 || !(pp.targeting == Targeting::Any || pp.targeting == Targeting::Player)) { continue; }
        int cost = d->card.m_mana_cost.ManaValue();
        if (pp.spectacle_cost && s.opponent_lost_life_this_turn) { cost = std::min(cost, pp.spectacle_cost->ManaValue()); }
        if (pp.sacrifice_mountains_alternative && mountains >= 2 && !blast_used) { cost = 0; blast_used = true; }
        spells.emplace_back(cost, pp.damage);
    }
    std::stable_sort(spells.begin(), spells.end());
    int reach = 0;
    for (const auto& sp : spells)
    {
        if (sp.first > mana) { break; }
        mana -= sp.first;
        reach += sp.second;
    }
    return reach;
}
}   // namespace ctrlblock

namespace ctrlblock
{
// ---- the per-board combat-fact memo (BlockingMemo.h: what, why, and the invalidation rule) ----------------------
namespace
{
enum FactBit : std::uint16_t
{
    kFactPow = 1 << 0, kFactTough = 1 << 1, kFactDs = 1 << 2, kFactFs = 1 << 3, kFactDt = 1 << 4, kFactLl = 1 << 5,
    kFactEv = 1 << 6, kFactSurv = 1 << 7, kFactKills = 1 << 8, kFactValue = 1 << 9, kFactUnblk = 1 << 10,
    kFactCantBlk = 1 << 11,
};
// One creature's memoised facts: `have` = the facts computed so far, `flags` = the boolean facts' values (same bits).
struct Facts
{
    std::uint16_t have = 0;
    std::uint16_t flags = 0;
    int pow = 0, tough = 0, value = 0, ev = 0;
};
// One open scope: the bound state, its battlefield's data pointer and size when bound (the backstop), the facts by
// battlefield index.
struct FactFrame
{
    const GameState* s = nullptr;
    const Permanent* base = nullptr;
    std::size_t n = 0;
    std::vector<Facts> f;
};
constexpr int kFactFrames = 8;   // nesting depth; a deeper scope simply does not memoise
thread_local FactFrame t_ff[kFactFrames];
thread_local int t_ff_depth = 0;
thread_local int t_ff_mode = -1;   // SetFactMemoForTest
thread_local FactMemoCounts t_ff_counts;
// Process totals for the exit line (log only): each thread adds its counts when its outermost scope closes.
std::atomic<long long> g_ff_hits{0}, g_ff_stores{0}, g_ff_scopes{0};
thread_local FactMemoCounts t_ff_flushed;
struct FactMemoDumper
{
    ~FactMemoDumper()
    {
        if (g_ff_scopes.load() == 0) { return; }
        std::fprintf(stderr, "[ctrl-fact-memo] hits=%lld stores=%lld scopes=%lld\n", g_ff_hits.load(),
                     g_ff_stores.load(), g_ff_scopes.load());
    }
} g_ff_dumper;

bool FactMemoOn()
{
    static const bool env = EnvOn("MTG_CTRL_FACT_MEMO", true);   // DEFAULT ON; =0 -> every fact computed per query
    return t_ff_mode < 0 ? env : t_ff_mode != 0;
}
bool FactMemoVerify()
{
    static const bool v = EnvOn("MTG_CTRL_FACT_MEMO_VERIFY");   // diagnostic, DEFAULT OFF: recompute every hit
    return v;
}

// `p`'s slot in the innermost scope, or null: no scope, another state, the battlefield reshaped (cannot happen while the
// scope is open; a backstop), or `p` not an element of the bound battlefield (a copy, another state's permanent).
Facts* FactSlot(const GameState& s, const Permanent& p)
{
    if (t_ff_depth == 0) { return nullptr; }
    FactFrame& fr = t_ff[t_ff_depth - 1];
    if (fr.s != &s) { return nullptr; }
    const Permanent* b = s.battlefield.data();
    if (b != fr.base || s.battlefield.size() != fr.n) { return nullptr; }
    const std::uintptr_t pa = reinterpret_cast<std::uintptr_t>(&p);
    const std::uintptr_t ba = reinterpret_cast<std::uintptr_t>(b);
    if (pa < ba || pa >= ba + fr.n * sizeof(Permanent)) { return nullptr; }
    return &fr.f[(pa - ba) / sizeof(Permanent)];
}

[[noreturn]] void FactMemoMismatch(const char* what, const Permanent& p, long long memo, long long fresh)
{
    std::fprintf(stderr, "[ctrl-fact-memo] VERIFY MISMATCH %s of %s (#%d): memo %lld, recomputed %lld\n", what,
                 p.card.m_name.str().c_str(), p.card.m_number, memo, fresh);
    std::abort();
}

template <class Fn>
int MemoInt(const GameState& s, const Permanent& p, std::uint16_t bit, int Facts::*field, const char* what, Fn&& fn)
{
    Facts* f = FactSlot(s, p);
    if (f == nullptr) { return fn(); }
    if ((f->have & bit) != 0)
    {
        ++t_ff_counts.hits;
        if (FactMemoVerify())
        {
            const int fresh = fn();
            if (fresh != (*f).*field) { FactMemoMismatch(what, p, (*f).*field, fresh); }
        }
        return (*f).*field;
    }
    const int v = fn();
    f = FactSlot(s, p);   // (fn opened and closed no scope of its own on this frame, but re-find rather than assume)
    if (f != nullptr) { (*f).*field = v; f->have |= bit; ++t_ff_counts.stores; }
    return v;
}

template <class Fn>
bool MemoBool(const GameState& s, const Permanent& p, std::uint16_t bit, const char* what, Fn&& fn)
{
    Facts* f = FactSlot(s, p);
    if (f == nullptr) { return fn(); }
    if ((f->have & bit) != 0)
    {
        ++t_ff_counts.hits;
        const bool memo = (f->flags & bit) != 0;
        if (FactMemoVerify())
        {
            const bool fresh = fn();
            if (fresh != memo) { FactMemoMismatch(what, p, memo ? 1 : 0, fresh ? 1 : 0); }
        }
        return memo;
    }
    const bool v = fn();
    f = FactSlot(s, p);
    if (f != nullptr)
    {
        f->have |= bit;
        if (v) { f->flags |= bit; } else { f->flags &= static_cast<std::uint16_t>(~bit); }
        ++t_ff_counts.stores;
    }
    return v;
}

// The memoised forms of the static facts (core/SpellEffects.h). Used only by the read-only combat queries below
// (CanBlock, NeedToKill, ValueOf, UnblockedDamage, KillsByDamage, OneOnOne, FactOf, SameCombatFacts); the code that
// changes a board (SaveFromCombatDeath, ProjectCombat, ApplyCombatCreatureDamage, ...) keeps the direct calls.
int MemoPower(const Permanent& p, const GameState& s)
{ return MemoInt(s, p, kFactPow, &Facts::pow, "CombatPowerOf", [&] { return CombatPowerOf(p, s); }); }
int MemoTough(const Permanent& p, const GameState& s)
{ return MemoInt(s, p, kFactTough, &Facts::tough, "LethalToughness", [&] { return LethalToughness(p, s); }); }
bool MemoDS(const Permanent& p, const GameState& s)
{ return MemoBool(s, p, kFactDs, "CreatureHasDoubleStrike", [&] { return CreatureHasDoubleStrike(p, s); }); }
bool MemoFS(const Permanent& p, const GameState& s)
{ return MemoBool(s, p, kFactFs, "CreatureHasFirstStrike", [&] { return CreatureHasFirstStrike(p, s); }); }
bool MemoDT(const Permanent& p, const GameState& s)
{ return MemoBool(s, p, kFactDt, "CreatureHasDeathtouch", [&] { return CreatureHasDeathtouch(p, s); }); }
bool MemoLL(const Permanent& p, const GameState& s)
{ return MemoBool(s, p, kFactLl, "CreatureHasLifelink", [&] { return CreatureHasLifelink(p, s); }); }
}  // namespace

FactMemoScope::FactMemoScope(const GameState& s)
{
    if (!FactMemoOn()) { return; }
    if (t_ff_depth > 0)
    {
        const FactFrame& top = t_ff[t_ff_depth - 1];
        if (top.s == &s && top.base == s.battlefield.data() && top.n == s.battlefield.size()) { return; }   // reuse
    }
    if (t_ff_depth >= kFactFrames) { return; }
    FactFrame& fr = t_ff[t_ff_depth];
    fr.s = &s;
    fr.base = s.battlefield.data();
    fr.n = s.battlefield.size();
    fr.f.assign(fr.n, Facts{});
    ++t_ff_depth;
    ++t_ff_counts.scopes;
    pushed_ = true;
}

FactMemoScope::~FactMemoScope()
{
    if (!pushed_) { return; }
    --t_ff_depth;
    t_ff[t_ff_depth].s = nullptr;
    t_ff[t_ff_depth].base = nullptr;
    t_ff[t_ff_depth].n = 0;
    if (t_ff_depth == 0)
    {
        g_ff_hits.fetch_add(t_ff_counts.hits - t_ff_flushed.hits, std::memory_order_relaxed);
        g_ff_stores.fetch_add(t_ff_counts.stores - t_ff_flushed.stores, std::memory_order_relaxed);
        g_ff_scopes.fetch_add(t_ff_counts.scopes - t_ff_flushed.scopes, std::memory_order_relaxed);
        t_ff_flushed = t_ff_counts;
    }
}

void SetFactMemoForTest(int mode) { t_ff_mode = mode; }

FactMemoCounts FactMemoCountsNow() { return t_ff_counts; }

namespace
{
thread_local const Plan* t_forced = nullptr;

bool IsCreatureNow(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }

// The defender controls a land with this land subtype (Islandwalk also counts a land made an Island).
bool DefenderHasLandType(const GameState& s, int defender, const char* type, bool islandize)
{
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != defender || !q.card.IsLand()) { continue; }
        for (const std::string& st : q.card.m_subtypes) { if (st == type) { return true; } }
        if (islandize && LandTypeChangedToIsland(s, q)) { return true; }
    }
    return false;
}

bool HasType(const Permanent& p, const std::vector<std::string>& types)
{
    if (types.empty() || p.AnimatedAllTypes()) { return true; }
    for (const std::string& want : types)
    {
        for (const std::string& cs : p.card.m_subtypes) { if (cs == want) { return true; } }
    }
    return false;
}

// Does the static lord `a` (lord_grants_evasion) reach creature `p`? Its controller's creatures only; the "other"
// clause by per-instance card number (the CreatureHasLifelink lord rule).
bool LordReaches(const Permanent& a, const CardDefinition& d, const Permanent& p)
{
    if (d.params.lord_grants_evasion == 0 || a.controller_index != p.controller_index) { return false; }
    if (d.params.lord_evasion_excludes_self && a.card.m_number == p.card.m_number) { return false; }
    return HasType(p, d.params.lord_evasion_types);
}

// Unblockable outright, whatever the blocker: "can't be blocked", protection from creatures (every blocker is a
// creature, CR 702.16b), landwalk vs a defender's land of that type (CR 702.14c), protection from everything.
bool UnblockableEv(const GameState& s, const Permanent& attacker, std::uint16_t ev)
{
    if ((ev & (CardParams::kEvUnblockable | CardParams::kEvProtCreatures)) != 0) { return true; }
    const int defender = 1 - attacker.controller_index;
    if (((ev & CardParams::kEvIslandwalk) != 0 || attacker.card.HasKeyword(Keyword::Islandwalk))
        && DefenderHasLandType(s, defender, "Island", true)) { return true; }
    if (attacker.card.HasKeyword(Keyword::Swampwalk) && DefenderHasLandType(s, defender, "Swamp", false))
    { return true; }
    if ((ev & CardParams::kEvMountainwalk) != 0 && DefenderHasLandType(s, defender, "Mountain", false))
    { return true; }
    if (!attacker.def_absent)
    {
        if (const CardDefinition* d = CardDatabase::Instance().LookupCached(attacker.card))
        {
            if (d->params.protection_from_everything) { return true; }   // Progenitus (CR 702.16b/f)
        }
    }
    return false;
}
bool Unblockable(const GameState& s, const Permanent& attacker)
{
    return MemoBool(s, attacker, kFactUnblk, "Unblockable",
                    [&] { return UnblockableEv(s, attacker, EvasionOf(s, attacker)); });
}

// Serpent of Yawning Depths: "can't be blocked except by Krakens, Leviathans, Octopuses, and Serpents" -- the
// blocker must carry one of EACH such granting lord's types (CR 509.1b: every restriction holds).
bool PassesLordTypeRestriction(const GameState& s, const Permanent& blocker, const Permanent& attacker)
{
    for (const Permanent& a : s.battlefield)
    {
        if (a.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(a.card);
        if (d == nullptr || (d->params.lord_grants_evasion & CardParams::kEvOnlyLordSubtypes) == 0
            || !LordReaches(a, *d, attacker)) { continue; }
        if (d->params.lord_evasion_types.empty() || !HasType(blocker, d->params.lord_evasion_types)) { return false; }
    }
    return true;
}

int FindByNumber(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
    return -1;
}
}  // namespace

bool Plan::Any() const
{
    for (const std::vector<int>& b : by_atk) { if (!b.empty()) { return true; } }
    return false;
}

int Split::Total() const
{
    int t = to_player;
    for (const auto& [num, amt] : to_blockers) { (void)num; t += amt; }
    return t;
}

static std::uint16_t EvasionOfRaw(const GameState& s, const Permanent& p)
{
    std::uint16_t ev = p.temp_evasion;   // until-end-of-turn grants (GrantTempEvasion, ctrl_block only)
    if (p.card.HasKeyword(Keyword::Flying))  { ev |= CardParams::kEvFlying; }
    if (p.card.HasKeyword(Keyword::Menace))  { ev |= CardParams::kEvMenace; }
    if (p.card.HasKeyword(Keyword::Trample)) { ev |= CardParams::kEvTrample; }
    // The creature's own static evasion.
    if (!p.def_absent)
    {
        if (const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card))
        {
            if (d->params.self_evasion != 0)
            {
                int plus = 0;
                for (const Counter& c : p.counters) { if (c.type == Counter::Type::PlusOnePlusOne) { plus += c.count; } }
                if (plus >= d->params.self_evasion_min_plus_counters) { ev |= d->params.self_evasion; }
            }
            if (d->params.life_threshold_pump_evasion != 0 && d->params.life_threshold_pump_life > 0
                && s.players[p.controller_index].life >= d->params.life_threshold_pump_life)
            { ev |= d->params.life_threshold_pump_evasion; }   // Serra Ascendant (the P/T half's own threshold)
        }
    }
    // JUMP (Cid, Freeflier Pilot): "During your turn, Cid has flying."
    if (p.card.HasKeyword(Keyword::Jump) && p.controller_index == s.active_player_index) { ev |= CardParams::kEvFlying; }
    bool loses_flying = false;
    // Grants from other permanents: Auras and Equipment attached to it, static lords.
    for (const Permanent& a : s.battlefield)
    {
        if (a.def_absent || a.controller_index != p.controller_index) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(a.card);
        if (d == nullptr) { continue; }
        if (a.aura_attached_to == p.card.m_number && d->params.is_aura)
        {
            ev |= d->params.aura_grants_evasion;
            // Steel of the Godhead: "as long as enchanted creature is blue, ... can't be blocked".
            for (const CardParams::AuraColorBonus& cb : d->params.aura_color_bonuses)
            { if (cb.unblockable && p.card.HasColor(cb.color)) { ev |= CardParams::kEvUnblockable; } }
        }
        if (a.equipped_to == p.card.m_number && d->params.is_equipment)
        {
            ev |= d->params.equip_grants_evasion;
            if (d->params.equip_removes_flying) { loses_flying = true; }   // Colossus Hammer
        }
        if (LordReaches(a, *d, p)) { ev |= d->params.lord_grants_evasion; }
    }
    // Jetmir's six-creature tier ("... have trample as long as you control six or more creatures").
    if ((ev & CardParams::kEvTrample) == 0 && CountAnthemGrantsKeyword(s, p.controller_index, "Trample", nullptr))
    { ev |= CardParams::kEvTrample; }
    // "Equipped creature ... loses flying" (Colossus Hammer), applied after every grant (a disclosed simplification of
    // the layer-6 timestamp order: no card in the pool grants flying after the Hammer attaches in a way that matters).
    if (loses_flying) { ev &= static_cast<std::uint16_t>(~CardParams::kEvFlying); }
    return ev;
}

std::uint16_t EvasionOf(const GameState& s, const Permanent& p)
{
    return static_cast<std::uint16_t>(
        MemoInt(s, p, kFactEv, &Facts::ev, "EvasionOf", [&] { return static_cast<int>(EvasionOfRaw(s, p)); }));
}

bool HasFlying(const Permanent& p, const GameState& s) { return (EvasionOf(s, p) & CardParams::kEvFlying) != 0; }
bool HasReach(const Permanent& p, const GameState& s) { (void)s; return p.card.HasKeyword(Keyword::Reach); }
bool HasMenace(const Permanent& p, const GameState& s) { return (EvasionOf(s, p) & CardParams::kEvMenace) != 0; }
bool HasTrample(const Permanent& p, const GameState& s) { return (EvasionOf(s, p) & CardParams::kEvTrample) != 0; }

bool IsGoldfishSpawn(const Permanent& p)
{
    if (p.card.m_number < GameState::kFirstOppSpawnNumber) { return false; }
    const std::string& n = p.card.m_name.str();
    static const std::string kTail = " Creature";
    if (n.size() <= kTail.size() || n.compare(n.size() - kTail.size(), kTail.size(), kTail) != 0 || n[0] < '0'
        || n[0] > '9') { return false; }
    return p.def_absent || CardDatabase::Instance().LookupCached(p.card) == nullptr;
}

bool IsPotentialBlocker(const Permanent& p, int defender)
{
    return p.controller_index == defender && IsCreatureNow(p) && !p.tapped && !IsGoldfishSpawn(p);
}

bool BlockerPossibleThisTurn(const GameState& s)
{
    if (s.deck_may_gift_creature) { return true; }
    const int defender = 1 - s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != defender || IsGoldfishSpawn(p)) { continue; }
        if (IsCreatureNow(p) || !p.card.IsLand()) { return true; }
    }
    for (const Card& c : s.exile)
    {
        if (CardIsLinkedExile(c)) { return true; }
        if (CardIsExileUntilLeaves(c) && ExileUntilLeavesOwner(c) == defender) { return true; }
    }
    return false;
}

// "CAN'T BLOCK" (duel-deck-onboarding.md X4, WP22): a blocking RESTRICTION on the blocker itself (CR 509.1b) --
// its own "This creature can't block" (Gravecrawler, Bloodghast, Carrion Feeder, Gnarled Scarhide's creature face),
// or an Aura attached to it that grants it (Gnarled Scarhide bestowed: "Enchanted creature gets +2/+1 and can't
// block"). The Aura is read like HasLure's aura_grants_lure: any Aura attached to this creature, whoever controls it.
static bool CantBlockRaw(const GameState& s, const Permanent& p)
{
    auto def_of = [](const Permanent& q) -> const CardDefinition*
    { return q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card); };
    if (const CardDefinition* d = def_of(p); d != nullptr && d->params.cant_block) { return true; }
    for (const Permanent& a : s.battlefield)
    {
        if (a.aura_attached_to == 0 || a.aura_attached_to != p.card.m_number || a.card.m_number == p.card.m_number)
        { continue; }
        const CardDefinition* d = def_of(a);
        if (d != nullptr && d->params.is_aura && d->params.aura_grants_cant_block) { return true; }
    }
    return false;
}

bool CantBlock(const GameState& s, const Permanent& p)
{ return MemoBool(s, p, kFactCantBlk, "CantBlock", [&] { return CantBlockRaw(s, p); }); }

bool CanBlock(const GameState& s, const Permanent& blocker, const Permanent& attacker)
{
    if (!IsPotentialBlocker(blocker, 1 - attacker.controller_index)) { return false; }
    if (CantBlock(s, blocker)) { return false; }   // "This creature can't block" / an Aura's grant (CR 509.1b)
    // PROTECTION (CR 702.16e): a creature with protection from a quality can't be blocked by creatures with that quality
    // (Tourach, Dread Cantor's protection from white; Auriok Champion, Goblin Piledriver; protection from everything:
    // by any creature, CR 702.16j). An animated enchantment's colour is its card's (Parallax Wave: white); a colourless
    // blocker is never stopped by a colour protection.
    if (ProtectedFromSource(attacker, blocker.card.m_color_mask, /*is_spell=*/false)) { return false; }
    const std::uint16_t ev = EvasionOf(s, attacker);
    if (Unblockable(s, attacker)) { return false; }   // == UnblockableEv(s, attacker, ev): the same ev, memoised
    if ((ev & CardParams::kEvFlying) != 0 && !HasFlying(blocker, s) && !HasReach(blocker, s)) { return false; }
    // FEAR (Dimir House Guard, Shriekmaw; CR 702.36b): "can't be blocked except by artifact creatures and/or black
    // creatures" (the keyword audit, 2026-12-04: it was an inert tag; a colourless control-harness body cannot block it).
    if (attacker.card.HasKeyword(Keyword::Fear) && !blocker.card.HasType(CardType::Artifact)
        && !blocker.card.HasColor(Color::Black)) { return false; }
    // "can't be blocked by creatures with power 2 or less" (Questing Beast, Brushfire Elemental).
    if ((ev & CardParams::kEvNoBlockPowerLE2) != 0 && MemoPower(blocker, s) <= 2) { return false; }
    // "Creatures with power less than this creature's power can't block it" (Den Protector).
    if ((ev & CardParams::kEvNoBlockLesserPower) != 0 && MemoPower(blocker, s) < MemoPower(attacker, s))
    { return false; }
    if ((ev & CardParams::kEvOnlyLordSubtypes) != 0 && !PassesLordTypeRestriction(s, blocker, attacker)) { return false; }
    return true;
}

bool MaxOneBlocker(const GameState& s, const Permanent& attacker)
{
    return (EvasionOf(s, attacker) & CardParams::kEvMaxOneBlocker) != 0;
}

bool LegalDeclaration(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan)
{
    if (plan.by_atk.size() != atk_idx.size()) { return false; }
    std::vector<int> used;
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const std::vector<int>& bl = plan.by_atk[k];
        if (bl.empty()) { continue; }
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        if (HasMenace(a, s) && bl.size() < 2) { return false; }   // CR 702.111b
        if (MaxOneBlocker(s, a) && bl.size() > 1) { return false; }   // Alpha Authority (a restriction, CR 509.1b)
        for (int num : bl)
        {
            if (std::find(used.begin(), used.end(), num) != used.end()) { return false; }   // CR 509.1a
            used.push_back(num);
            const int bi = FindByNumber(s, num);
            if (bi < 0 || !CanBlock(s, s.battlefield[static_cast<std::size_t>(bi)], a)) { return false; }
        }
    }
    return RequirementsObeyed(s, atk_idx, plan);   // CR 509.1c (Taunting Elf, Indrik Umbra; Sisters of Stone Death)
}

void ForcePlanForTest(const Plan* p) { t_forced = p; }
namespace
{
thread_local bool t_forced_declared = false;
}  // namespace
void ForceDeclaredPlan(const Plan* p)
{
    t_forced = p;
    t_forced_declared = p != nullptr;
}
bool ForcedPlanDeclared() { return t_forced != nullptr && t_forced_declared; }

namespace
{
thread_local const GameState* t_duel_real = nullptr;
thread_local DuelBlockHook    t_duel_hook = nullptr;
thread_local void*            t_duel_ctx  = nullptr;
}  // namespace

void SetDuelBlockHook(const GameState* real, DuelBlockHook hook, void* ctx)
{
    t_duel_real = real;
    t_duel_hook = hook;
    t_duel_ctx  = ctx;
}

DuelForceScope::DuelForceScope(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n)
{
    if (t_duel_real != &s || t_duel_hook == nullptr || atk_idx.empty() || g_tap_speculating) { return; }
    plan = t_duel_hook(s, atk_idx, exalted_bonus, declared_n, t_duel_ctx);
    on   = true;
    prev = t_forced;
    t_forced = &plan;
}

DuelForceScope::~DuelForceScope()
{
    if (on) { t_forced = prev; }
}

namespace
{
// The pump census (design 5.6.1 default (2), USER-accepted order): did the instant-speed pumps between the declare-
// attackers triggers and this declaration change the attackers (`pumped`), and would the rule have declared
// differently on the unpumped board (`differs`, compared as blocker>attacker card-number pairs)? -1 when there is no
// snapshot (the real game only) or an attacker is missing from it (a token put onto the battlefield attacking).
void PumpCensus(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan, int& pumped, int& differs)
{
    pumped = -1;
    differs = -1;
    GameState pre;
    if (!ctrlinject::TakePrePump(s, pre) || DefenderPolicy(s) != Policy::Rule) { return; }
    std::vector<int> pre_idx;
    int changed = 0;
    for (int i : atk_idx)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(i)];
        const int pi = FindByNumber(pre, a.card.m_number);
        if (pi < 0) { return; }
        pre_idx.push_back(pi);
        const Permanent& b = pre.battlefield[static_cast<std::size_t>(pi)];
        if (CombatPowerOf(a, s) != CombatPowerOf(b, pre) || LethalToughness(a, s) != LethalToughness(b, pre)
            || EvasionOf(s, a) != EvasionOf(pre, b) || CreatureHasFirstStrike(a, s) != CreatureHasFirstStrike(b, pre)
            || CreatureHasDoubleStrike(a, s) != CreatureHasDoubleStrike(b, pre)
            || CreatureHasDeathtouch(a, s) != CreatureHasDeathtouch(b, pre))
        { changed = 1; }
    }
    pumped = changed;
    differs = 0;
    if (!changed) { return; }
    const Plan pp = RulePlan(pre, pre_idx);
    auto pairs = [](const Plan& p, const std::vector<int>& anum) {
        std::vector<std::pair<int, int>> v;
        for (std::size_t k = 0; k < p.by_atk.size(); ++k) { for (int b : p.by_atk[k]) { v.push_back({ b, anum[k] }); } }
        std::sort(v.begin(), v.end());
        return v;
    };
    std::vector<int> anum;
    for (int i : atk_idx) { anum.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    differs = pairs(pp, anum) != pairs(plan, anum) ? 1 : 0;
}
}  // namespace

namespace
{
// Attackers blocked by two or more creatures (the block line's `multi`: a gang or a menace chump pair).
int MultiBlocked(const Plan& p)
{
    int n = 0;
    for (const std::vector<int>& b : p.by_atk) { if (b.size() >= 2) { ++n; } }
    return n;
}
}  // namespace

Plan DeclareBlocks(const GameState& s, const std::vector<int>& atk_idx)
{
    Plan plan;
    plan.by_atk.resize(atk_idx.size());
    if (t_forced != nullptr)
    {
        if (!t_forced_declared && !LegalDeclaration(s, atk_idx, *t_forced))
        {
            std::fprintf(stderr, "ctrlblock: forced block plan is illegal for this combat\n");
            std::abort();
        }
        return *t_forced;
    }
    if (!BlockingOn(s)) { return plan; }
    // The installed real game: a clairvoyant pin, and the log line the driver reads. The candidate list (the count
    // the sweep pins) is built ONLY for a pinned round or a sweep job: the rule's declaration never needs it, and on a
    // wide board (gifted tokens, our bodies) the enumeration is the expensive part of a combat.
    if (ctrlinject::IsRealGame(s))
    {
        const int pin = ctrlinject::BlockPin(s);
        if (DefenderPolicy(s) == Policy::Rule) { plan = RulePlan(s, atk_idx); }
        if (pin < 0 && !ctrlinject::BlockEnumerate())
        {
            int pumped = -1, pump_differs = -1;
            PumpCensus(s, atk_idx, plan, pumped, pump_differs);
            ctrlinject::LogBlocks(s, -1, -1, -1, pin, DescribePlan(s, atk_idx, plan), -1, pumped, pump_differs,
                                  MultiBlocked(plan));
            return plan;
        }
        int total = 0;
        bool capped = false;
        int pumped = -1, pump_differs = -1;
        PumpCensus(s, atk_idx, plan, pumped, pump_differs);
        const std::vector<Plan> cands = EnumerateDeclarations(s, atk_idx, kEnumerateCap, &total, &capped);
        int chosen = -1;
        if (pin >= 0 && pin < static_cast<int>(cands.size())) { plan = cands[static_cast<std::size_t>(pin)]; chosen = pin; }
        else { chosen = MatchDeclaration(s, atk_idx, cands, plan); }
        ctrlinject::LogBlocks(s, static_cast<int>(cands.size()), total, chosen, pin, DescribePlan(s, atk_idx, plan),
                              capped ? 1 : 0, pumped, pump_differs, MultiBlocked(plan));
        return plan;
    }
    if (DefenderPolicy(s) == Policy::Rule)
    {
        // s11fix-sb item B: the notional defender of a duel side's own search counts the attacker's post-combat burn.
        const RuleReachScope reach(AttackerBurnReach(s, atk_idx));
        plan = RulePlan(s, atk_idx);
    }
    return plan;
}

// ---- step 3: the defender's rule and the enumeration ----------------------------------------------------------
namespace
{
int NeedToKill(const GameState& s, const Permanent& victim, bool source_deathtouch)
{
    if (SurvivesCombatDeath(s, victim)) { return INT_MAX; }   // indestructible, Iroas, umbra armor, regeneration
    if (source_deathtouch) { return 1; }
    return std::max(1, MemoTough(victim, s) - victim.damage);
}

// The rule's trade value (USER 2026-12-02: "we should count first strike, deathtouch etc."): power (doubled for double
// strike) + remaining toughness, +1 each for first strike, deathtouch, flying, trample, lifelink and menace, +2 for
// indestructible. A cheap keyword adjustment of the old power + toughness.
int ValueOfRaw(const GameState& s, const Permanent& p)
{
    const bool ds = MemoDS(p, s);
    int v = std::max(0, MemoPower(p, s)) * (ds ? 2 : 1) + std::max(0, MemoTough(p, s) - p.damage);
    const std::uint16_t ev = EvasionOf(s, p);
    if (!ds && MemoFS(p, s)) { ++v; }
    if (MemoDT(p, s)) { ++v; }
    if ((ev & CardParams::kEvFlying) != 0) { ++v; }
    if ((ev & CardParams::kEvTrample) != 0) { ++v; }
    if ((ev & CardParams::kEvMenace) != 0) { ++v; }
    if (MemoLL(p, s)) { ++v; }
    if (p.HasKeyword(Keyword::Indestructible)) { v += 2; }
    return v;
}

int ValueOf(const GameState& s, const Permanent& p)
{ return MemoInt(s, p, kFactValue, &Facts::value, "ValueOf", [&] { return ValueOfRaw(s, p); }); }

struct BlkInfo { int num; int value; };
}  // namespace

int UnblockedDamage(const GameState& s, const Permanent& attacker)
{
    // W1-2 Master of Cruelties (CardParams::unblocked_attack_sets_life N): unblocked, it takes the defender's life down
    // to N and assigns no combat damage -- what reaches the defender is that life, so the block AI chump-blocks it when
    // it can (MC3). Read off the card (a duel projection carries no deck stamp); only blocking games reach here.
    if (const CardDefinition* ad = CardDatabase::Instance().LookupCached(attacker.card);
        ad != nullptr && !attacker.def_absent && ad->params.unblocked_attack_sets_life > 0)
    {
        const int def_life = s.players[static_cast<std::size_t>(1 - attacker.controller_index)].life;
        return std::max(0, def_life - ad->params.unblocked_attack_sets_life);
    }
    if (MazeShielded(s, attacker)) { return 0; }   // W3-OFF: Maze of Ith -- it deals no combat damage
    return std::max(0, MemoPower(attacker, s)) * (MemoDS(attacker, s) ? 2 : 1);
}

bool IsReflector(const GameState& s, const Permanent& attacker)
{
    if (!s.reflect_armed || attacker.def_absent) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(attacker.card);
    return d != nullptr && d->params.reflect_dealt_damage != decltype(d->params.reflect_dealt_damage)::None;
}

int RampageOf(const Permanent& attacker) { return attacker.HasKeyword(Keyword::Rampage) ? 1 : 0; }

// ---- combat text (the keyword audit, 2026-12-04; Blocking.h) ----------------------------------------------------
namespace
{
const CardDefinition* DefOf(const Permanent& p)
{
    return p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
}
}  // namespace

static bool KillsByDamageRaw(const GameState& s, const Permanent& p)
{
    if (MemoDT(p, s)) { return true; }
    const CardDefinition* d = DefOf(p);
    if (d == nullptr) { return false; }
    if (d->params.combat_damage_destroys_creature) { return true; }   // Stinkweed Imp
    if (d->params.deathtouch_min_other_snow > 0)                      // Ice-Fang Coatl
    {
        int snow = 0;
        for (const Permanent& q : s.battlefield)
        {
            if (q.controller_index == p.controller_index && q.card.m_number != p.card.m_number
                && q.card.HasSupertype(Supertype::Snow)) { ++snow; }
        }
        if (snow >= d->params.deathtouch_min_other_snow) { return true; }
    }
    return false;
}

bool KillsByDamage(const GameState& s, const Permanent& p)
{ return MemoBool(s, p, kFactKills, "KillsByDamage", [&] { return KillsByDamageRaw(s, p); }); }

bool IsIndestructible(const GameState& s, const Permanent& p)
{
    return PermanentIndestructible(s, p);   // THE live test every destroy and lethal-damage death reads (SpellEffects.h)
}

bool CombatDamageToItPrevented(const GameState& s, const Permanent& p)
{
    if (MazeShielded(s, p)) { return true; }   // W3-OFF: Maze of Ith (any controller: it names the creature)
    if (p.controller_index != s.active_player_index) { return false; }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != p.controller_index) { continue; }
        const CardDefinition* d = DefOf(q);
        if (d != nullptr && d->params.iroas_combat_guard) { return true; }   // static, also while Iroas is not a creature
    }
    return false;
}

Regeneration RegenerationFor(const GameState& s, const Permanent& p)
{
    Regeneration r;
    if (p.controller_index != s.active_player_index) { return r; }   // the attacker's mana (AvailableManaPool)
    if (p.cant_regen_this_turn) { return r; }   // P9: Jaya's "can't be regenerated this turn" (CR 701.15c)
    if (const CardDefinition* d = DefOf(p); d != nullptr && d->params.regenerate_self_cost.has_value())
    {
        int plus = 0;
        for (const Counter& c : p.counters) { if (c.type == Counter::Type::PlusOnePlusOne) { plus += c.count; } }
        if (!d->params.regenerate_remove_counter || plus > 0)
        {
            r.found = true;
            r.source = p.card.m_number;
            r.cost = *d->params.regenerate_self_cost;
            r.remove_counter = d->params.regenerate_remove_counter;
            return r;
        }
    }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != p.controller_index) { continue; }
        const CardDefinition* d = DefOf(q);
        if (d == nullptr || !d->params.regenerate_other_cost.has_value()) { continue; }
        if (d->params.regenerate_other_excludes_self && q.card.m_number == p.card.m_number) { continue; }
        if (!d->params.regenerate_other_subtype.empty() && !HasType(p, { d->params.regenerate_other_subtype })) { continue; }
        r.found = true;
        r.source = q.card.m_number;
        r.cost = *d->params.regenerate_other_cost;
        return r;
    }
    return r;
}

std::vector<Regeneration> RegenerationAbilities(const GameState& s, const Permanent& p)
{
    std::vector<Regeneration> out;
    auto add = [&out](const Regeneration& r)
    {
        for (const Regeneration& o : out)
        { if (o.cost == r.cost && o.remove_counter == r.remove_counter) { return; } }   // interchangeable sources
        out.push_back(r);
    };
    if (!p.card.IsCreature() && !p.is_animated) { return out; }
    // P9: a creature that "can't be regenerated this turn" (Jaya Ballard) has no usable regeneration: none is offered.
    if (p.cant_regen_this_turn) { return out; }
    if (const CardDefinition* d = DefOf(p); d != nullptr && d->params.regenerate_self_cost.has_value())
    {
        int plus = 0;
        for (const Counter& c : p.counters) { if (c.type == Counter::Type::PlusOnePlusOne) { plus += c.count; } }
        if (!d->params.regenerate_remove_counter || plus > 0)
        {
            Regeneration r;
            r.found = true;
            r.source = p.card.m_number;
            r.cost = *d->params.regenerate_self_cost;
            r.remove_counter = d->params.regenerate_remove_counter;
            add(r);
        }
    }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != p.controller_index) { continue; }
        const CardDefinition* d = DefOf(q);
        if (d == nullptr || !d->params.regenerate_other_cost.has_value()) { continue; }
        if (d->params.regenerate_other_excludes_self && q.card.m_number == p.card.m_number) { continue; }
        if (!d->params.regenerate_other_subtype.empty() && !HasType(p, { d->params.regenerate_other_subtype })) { continue; }
        Regeneration r;
        r.found = true;
        r.source = q.card.m_number;
        r.cost = *d->params.regenerate_other_cost;
        add(r);
    }
    return out;
}

int UmbraArmorOn(const GameState& s, const Permanent& p)
{
    for (const Permanent& a : s.battlefield)
    {
        if (a.aura_attached_to == 0 || a.aura_attached_to != p.card.m_number || a.card.m_number == p.card.m_number)
        { continue; }
        if (a.card.HasKeyword(Keyword::UmbraArmor)) { return a.card.m_number; }
        const CardDefinition* d = DefOf(a);
        if (d != nullptr && d->card.HasKeyword(Keyword::UmbraArmor)) { return a.card.m_number; }
    }
    return 0;
}

static bool SurvivesCombatDeathRaw(const GameState& s, const Permanent& p)
{
    if (IsIndestructible(s, p) || CombatDamageToItPrevented(s, p) || UmbraArmorOn(s, p) != 0) { return true; }
    if (RegenShieldUp(p)) { return true; }   // P9: a regeneration shield already up (one combat death)
    const Regeneration r = RegenerationFor(s, p);
    return r.found && AvailableManaPool(s).CanPay(r.cost);
}

bool SurvivesCombatDeath(const GameState& s, const Permanent& p)
{
    return MemoBool(s, p, kFactSurv, "SurvivesCombatDeath", [&] { return SurvivesCombatDeathRaw(s, p); });
}

bool HasLure(const GameState& s, const Permanent& p)
{
    if (const CardDefinition* d = DefOf(p); d != nullptr && d->params.lure) { return true; }
    for (const Permanent& a : s.battlefield)
    {
        if (a.aura_attached_to == 0 || a.aura_attached_to != p.card.m_number || a.card.m_number == p.card.m_number)
        { continue; }
        const CardDefinition* d = DefOf(a);
        if (d != nullptr && d->params.is_aura && d->params.aura_grants_lure) { return true; }
    }
    return false;
}

// Gorgons (Sisters of Stone Death): the attacker index k (atk_idx order) that blocker `b`'s TARGETED requirement names
// ("<b> blocks Sisters this turn if able", Permanent::must_block_source), or -1 when it has none or that creature is not
// attacking (the requirement is then void, CR 509.1c).
int ForcedAttackerOf(const GameState& s, const std::vector<int>& atk_idx, const Permanent& b)
{
    if (b.must_block_source == 0) { return -1; }
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        if (s.battlefield[static_cast<std::size_t>(atk_idx[k])].card.m_number == b.must_block_source)
        { return static_cast<int>(k); }
    }
    return -1;
}

bool AnyForcedBlocker(const GameState& s, const std::vector<int>& atk_idx)
{
    if (atk_idx.empty()) { return false; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    for (const Permanent& b : s.battlefield)
    {
        if (b.must_block_source != 0 && IsPotentialBlocker(b, defender) && ForcedAttackerOf(s, atk_idx, b) >= 0)
        { return true; }
    }
    return false;
}

// CR 509.1c: the declaration must obey as many REQUIREMENTS as possible without breaking a restriction. Two kinds:
// LURE ("All creatures able to block this creature do so": one requirement per lure attacker on every creature able to
// block it) and Sisters of Stone Death's TARGETED requirement (Permanent::must_block_source: "blocks <Sisters> this turn
// if able"). A creature blocks only one attacker, so a creature with several requirements obeys AT MOST ONE, and it
// obeys the maximum when it blocks ANY attacker it is required (and able) to block: per creature, "it blocks one of its
// required attackers, or none of them can be obeyed". The per-creature exemptions are the restriction cases: a "can't
// be blocked by more than one creature" attacker that is already blocked (only one creature can obey there), and a
// menace attacker fewer than two creatures can block (alone it cannot block it, CR 702.111b). EXACT for the boards the
// pools reach (one forced creature per Sisters activation, few lure attackers); a board where obeying one creature's
// requirement costs another creature its requirement (two forced creatures, one "max one blocker" Sisters) accepts
// either -- the max-one exemption above is the matching. With neither kind present: true (every other deck unchanged).
bool RequirementsObeyed(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan)
{
    if (atk_idx.empty()) { return true; }
    std::vector<std::size_t> lure;
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    { if (HasLure(s, s.battlefield[static_cast<std::size_t>(atk_idx[k])])) { lure.push_back(k); } }
    const bool forced = AnyForcedBlocker(s, atk_idx);
    if (lure.empty() && !forced) { return true; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    auto blocks = [&](std::size_t k, int num) {
        for (int b : plan.by_atk[k]) { if (b == num) { return true; } }
        return false;
    };
    auto blocks_lure = [&](int num) {
        for (std::size_t k : lure) { if (blocks(k, num)) { return true; } }
        return false;
    };
    // May `b` obey a requirement to block attacker k at all (the restriction exemptions above)?
    auto obeyable = [&](const Permanent& b, std::size_t k) {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        if (!CanBlock(s, b, a)) { return false; }
        if (MaxOneBlocker(s, a) && !plan.by_atk[k].empty()) { return false; }   // only one may block it: obeyed
        if (HasMenace(a, s))
        {
            int able = 0;
            for (const Permanent& c : s.battlefield) { if (IsPotentialBlocker(c, defender) && CanBlock(s, c, a)) { ++able; } }
            if (able < 2) { return false; }   // alone it cannot block it (CR 702.111b): no requirement
        }
        return true;
    };
    for (const Permanent& b : s.battlefield)
    {
        if (!IsPotentialBlocker(b, defender) || blocks_lure(b.card.m_number)) { continue; }
        const int fk = forced ? ForcedAttackerOf(s, atk_idx, b) : -1;
        if (fk >= 0 && blocks(static_cast<std::size_t>(fk), b.card.m_number)) { continue; }   // its forced block obeyed
        for (std::size_t k : lure) { if (obeyable(b, k)) { return false; } }
        if (fk >= 0 && obeyable(b, static_cast<std::size_t>(fk))) { return false; }
    }
    return true;
}

bool LureObeyed(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan)
{
    return RequirementsObeyed(s, atk_idx, plan);
}

void SaveFromCombatDeath(GameState& s)
{
    std::vector<int> umbra_go;
    std::vector<int> nums;
    for (const Permanent& q : s.battlefield)
    {
        if (!q.card.IsCreature()) { continue; }
        const int t = LethalToughness(q, s);
        // Indestructible (printed or a lord's grant) needs no replacement: the SBA's own live test keeps it, and kills it
        // at a later pass of the same SBA if its Exemplar dies there (CR 704.3).
        if (t <= 0 || q.damage <= 0 || q.damage < t || IsIndestructible(s, q)) { continue; }
        // P9: a regeneration shield already up saves it: the SBA below (SbaKillDeadCreatures) uses that shield, so no
        // second regeneration is bought and no umbra armor is spent.
        if (RegenShieldUp(q)) { continue; }
        nums.push_back(q.card.m_number);
    }
    for (int num : nums)
    {
        int i = FindByNumber(s, num);
        if (i < 0) { continue; }
        const Regeneration r = RegenerationFor(s, s.battlefield[static_cast<std::size_t>(i)]);
        if (r.found)
        {
            ManaPool avail = AvailableManaPool(s);
            if (avail.CanPay(r.cost) && TapForCostShared(s, r.cost, false, &avail, false))
            {
                i = FindByNumber(s, num);
                if (i < 0) { continue; }
                Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
                q.damage = 0;   // CR 701.15a: remove all damage, tap it
                q.tapped = true;
                RegenNoteLeftCombat(num);   // E16: and remove it from combat (701.15b; a two-step combat reads it)
                if (r.remove_counter)
                {
                    for (Counter& c : q.counters)
                    { if (c.type == Counter::Type::PlusOnePlusOne && c.count > 0) { --c.count; break; } }
                    q.counters.erase(std::remove_if(q.counters.begin(), q.counters.end(),
                                                    [](const Counter& c) { return c.count <= 0; }), q.counters.end());
                }
                if (g_play_event_sink && !g_tap_speculating)
                { EmitPlayEvent(s.turn_number, "ability", q.card.m_name.str() + " regenerates"); }
                continue;
            }
        }
        const int umbra = UmbraArmorOn(s, s.battlefield[static_cast<std::size_t>(i)]);
        if (umbra != 0)
        {
            s.battlefield[static_cast<std::size_t>(i)].damage = 0;   // CR 702.89a
            umbra_go.push_back(umbra);
        }
    }
    if (!umbra_go.empty())
    {
        std::vector<DestroyedTogether> gone;
        std::vector<Permanent> unearth_left;
        DestroyRemoveTogether(s, umbra_go, "Umbra armor", gone, unearth_left);
        DestroyFireTogether(s, s.active_player_index, gone, unearth_left);
    }
}

Duel OneOnOne(const GameState& s, const Permanent& blocker, const Permanent& attacker)
{
    Duel out;
    const int ap = MazeShielded(s, attacker) ? 0 : std::max(0, MemoPower(attacker, s));   // W3-OFF: Maze
    const int bp = MazeShielded(s, blocker) ? 0 : std::max(0, MemoPower(blocker, s));
    const bool a_ds = MemoDS(attacker, s), b_ds = MemoDS(blocker, s);
    const bool a_fs = a_ds || MemoFS(attacker, s), b_fs = b_ds || MemoFS(blocker, s);
    const bool trample = HasTrample(attacker, s);
    const int b_need = NeedToKill(s, blocker, KillsByDamage(s, attacker));
    const int a_need = NeedToKill(s, attacker, KillsByDamage(s, blocker));
    // PROTECTION (CR 702.16e; ApplyCombatCreatureDamage's rule): damage from a source of a protected colour is prevented.
    // The attacker still ASSIGNS lethal to a protected blocker before trampling over (CR 702.19b ignores prevention), so
    // only the death and the damage dealt change.
    const bool b_prot = ProtectedFromSource(blocker, attacker.card.m_color_mask, /*is_spell=*/false);
    const bool a_prot = ProtectedFromSource(attacker, blocker.card.m_color_mask, /*is_spell=*/false);
    int on_b = 0, on_a = 0, total = 0;
    for (int step = 0; step < 2; ++step)
    {
        const bool first = step == 0;
        const bool a_in = !out.a_dies && (first ? a_fs : (!a_fs || a_ds));
        const bool b_in = !out.b_dies && (first ? b_fs : (!b_fs || b_ds));
        int to_b = 0, to_p = 0, to_a = 0;
        if (a_in && ap > 0)
        {
            total += ap;
            if (out.b_dies) { to_p = trample ? ap : 0; }
            else if (trample)
            {
                const int left = b_need == INT_MAX ? ap : std::max(0, b_need - on_b);
                to_b = std::min(ap, left);
                to_p = ap - to_b;
            }
            else { to_b = ap; }
        }
        if (b_in && !a_prot) { to_a = bp; }
        on_b += to_b;
        on_a += to_a;
        out.to_player += to_p;
        out.b_dealt += to_a;
        if (!b_prot && b_need != INT_MAX && on_b >= b_need) { out.b_dies = true; }
        if (a_need != INT_MAX && on_a >= a_need) { out.a_dies = true; }
    }
    (void)total;
    out.stopped = std::max(0, UnblockedDamage(s, attacker) - out.to_player);
    return out;
}

// ---- gang blocks (design 5.6.1, "Gang blocks") ---------------------------------------------------------------------
namespace
{
// One creature's combat facts for the gang resolver. `tough` = lethal toughness less the damage already marked.
struct CFact
{
    int num = 0;
    int pw = 0;
    int tough = 0;
    int value = 0;
    bool indestr = false, fs = false, ds = false, dt = false, ll = false;
    bool operator==(const CFact& o) const
    {
        return pw == o.pw && tough == o.tough && value == o.value && indestr == o.indestr && fs == o.fs && ds == o.ds
            && dt == o.dt && ll == o.ll;
    }
};

// `against` = the creature this one fights (a blocker's attacker): protection from its colours prevents its damage
// (CR 702.16e), which the resolver models as a creature that survives combat death (the attacker still assigns lethal
// to it, CR 702.19b, exactly as for an indestructible blocker).
CFact FactOf(const GameState& s, const Permanent& p, const Permanent* against = nullptr)
{
    CFact f;
    f.num = p.card.m_number;
    f.pw = MazeShielded(s, p) ? 0 : std::max(0, MemoPower(p, s));   // W3-OFF: Maze of Ith
    f.tough = MemoTough(p, s) - p.damage;
    f.value = ValueOf(s, p);
    f.indestr = SurvivesCombatDeath(s, p);   // indestructible, Iroas, umbra armor, an affordable regeneration
    if (against != nullptr && ProtectedFromSource(p, against->card.m_color_mask, /*is_spell=*/false)) { f.indestr = true; }
    f.ds = MemoDS(p, s);
    f.fs = f.ds || MemoFS(p, s);
    f.dt = KillsByDamage(s, p);
    f.ll = MemoLL(p, s);
    return f;
}

// The resolver on facts (ResolveBlock's documentation). Mirrors Combat.cpp: the attacker's division is
// AssignAttackerDamage's (the same lethal measure: deathtouch 1, else toughness less the damage marked, indestructible
// not considered -- CR 702.19b; a stable sort on it in declaration order), the blockers' step membership is
// FinishBlockStep's. `rampage` = the attacker's rampage N: +N/+N per blocker beyond the first (CR 702.23), applied as
// the combat core applies it when blockers are declared.
GangOutcome ResolveFacts(const CFact& a0, bool trample, const std::vector<const CFact*>& bl, int rampage)
{
    GangOutcome out;
    const std::size_t n = bl.size();
    CFact a = a0;
    if (rampage > 0 && n >= 2)
    {
        const int grow = rampage * static_cast<int>(n - 1);
        a.pw += grow;
        a.tough += grow;
    }
    out.b_dies.assign(n, 0);
    std::vector<int> on_b(n, 0);
    int on_a = 0;
    bool dt_hit = false;
    bool two = a.fs;
    for (const CFact* b : bl) { if (b->fs) { two = true; } }
    std::vector<int> give(n, 0);
    std::vector<std::size_t> ord;
    for (int step = two ? 0 : 1; step < 2 && !out.a_dies; ++step)
    {
        const bool first = step == 0;
        const bool a_in = !two || (first ? a.fs : (!a.fs || a.ds));
        std::fill(give.begin(), give.end(), 0);
        int to_p = 0;
        if (a_in && a.pw > 0)
        {
            ord.clear();
            for (std::size_t j = 0; j < n; ++j) { if (!out.b_dies[j]) { ord.push_back(j); } }
            if (ord.empty()) { to_p = trample ? a.pw : 0; }   // CR 509.1h / 702.19e
            else
            {
                auto need = [&](std::size_t j) { return a.dt ? 1 : std::max(0, bl[j]->tough - on_b[j]); };
                std::stable_sort(ord.begin(), ord.end(), [&](std::size_t x, std::size_t y) { return need(x) < need(y); });
                int left = a.pw;
                int first_short = -1;
                for (std::size_t p = 0; p < ord.size(); ++p)
                {
                    const int nd = need(ord[p]);
                    const int g = std::min(left, nd);
                    give[ord[p]] += g;
                    if (g < nd && first_short < 0) { first_short = static_cast<int>(p); }
                    left -= g;
                }
                if (left > 0)
                {
                    if (trample) { to_p = left; }
                    else { give[ord[static_cast<std::size_t>(first_short >= 0 ? first_short : static_cast<int>(ord.size()) - 1)]] += left; }
                }
            }
        }
        int to_a = 0;
        for (std::size_t j = 0; j < n; ++j)
        {
            if (out.b_dies[j]) { continue; }
            const CFact& b = *bl[j];
            const bool b_in = !two || (first ? b.fs : (!b.fs || b.ds));
            if (!b_in || b.pw <= 0) { continue; }
            to_a += b.pw;
            if (b.dt) { dt_hit = true; }
            if (b.ll) { out.lifelink += b.pw; }
        }
        for (std::size_t j = 0; j < n; ++j)
        {
            if (give[j] <= 0) { continue; }
            on_b[j] += give[j];
            if (!bl[j]->indestr && (a.dt || on_b[j] >= std::max(1, bl[j]->tough))) { out.b_dies[j] = 1; }
        }
        on_a += to_a;
        out.dealt_to_a += to_a;
        out.to_player += to_p;
        if (!a.indestr && to_a > 0 && (dt_hit || on_a >= std::max(1, a.tough))) { out.a_dies = true; }
    }
    return out;
}
}  // namespace

GangOutcome ResolveBlock(const GameState& s, const Permanent& attacker, const std::vector<int>& blockers)
{
    const CFact a = FactOf(s, attacker);
    std::vector<CFact> facts;
    facts.reserve(blockers.size());
    for (int num : blockers)
    {
        const int bi = FindByNumber(s, num);
        if (bi >= 0) { facts.push_back(FactOf(s, s.battlefield[static_cast<std::size_t>(bi)], &attacker)); }
    }
    std::vector<const CFact*> bl;
    for (const CFact& f : facts) { bl.push_back(&f); }
    return ResolveFacts(a, HasTrample(attacker, s), bl, RampageOf(attacker));
}

Gang BestGang(const GameState& s, const Permanent& attacker, const std::vector<int>& cands, bool gated)
{
    Gang best;
    if (cands.size() < 2 || SurvivesCombatDeath(s, attacker) || MaxOneBlocker(s, attacker)) { return best; }
    const CFact a = FactOf(s, attacker);
    const bool trample = HasTrample(attacker, s);
    const bool reflector = gated && IsReflector(s, attacker);
    const int unblocked = UnblockedDamage(s, attacker);
    const int rampage = RampageOf(attacker);
    // Classes of blockers with identical combat facts, in first-appearance (value) order; members in cands order.
    std::vector<CFact> rep;
    std::vector<std::vector<int>> members;
    std::vector<int> pot;   // each candidate's most damage to the attacker
    bool any_dt = false;
    for (int num : cands)
    {
        const int bi = FindByNumber(s, num);
        if (bi < 0) { continue; }
        const CFact f = FactOf(s, s.battlefield[static_cast<std::size_t>(bi)], &attacker);
        pot.push_back(f.pw * (f.ds ? 2 : 1));
        if (f.dt && f.pw > 0) { any_dt = true; }
        std::size_t c = 0;
        while (c < rep.size() && !(rep[c] == f)) { ++c; }
        if (c == rep.size()) { rep.push_back(f); members.emplace_back(); }
        members[c].push_back(num);
    }
    std::sort(pot.begin(), pot.end(), std::greater<>());
    const std::size_t nc = rep.size();
    const int kmax = std::min(kGangMaxBlockers, static_cast<int>(pot.size()));
    const int a_need = std::max(1, a.tough);
    int nodes = 0;
    bool stop = false;
    std::vector<int> cnt(nc, 0);
    std::vector<const CFact*> bl;
    std::vector<int> nums;
    for (int k = 2; k <= kmax && !stop; ++k)
    {
        // The blockers' most damage is an upper bound (the attacker's first strike only lowers it).
        int top = 0;
        for (int i = 0; i < k; ++i) { top += pot[static_cast<std::size_t>(i)]; }
        if (!any_dt && top < a_need + rampage * (k - 1)) { continue; }
        // Multisets of size k over the classes, the cheaper classes taking as many as they can first.
        std::function<void(std::size_t, int)> rec = [&](std::size_t c, int left) {
            if (stop) { return; }
            if (left == 0)
            {
                if (++nodes > kGangNodeLimit) { stop = true; return; }
                bl.clear();
                nums.clear();
                int total = 0;
                for (std::size_t x = 0; x < nc; ++x)
                {
                    for (int m = 0; m < cnt[x]; ++m)
                    {
                        bl.push_back(&rep[x]);
                        nums.push_back(members[x][static_cast<std::size_t>(m)]);
                        total += rep[x].value;
                    }
                }
                const GangOutcome o = ResolveFacts(a, trample, bl, rampage);
                if (!o.a_dies) { return; }
                int lost = 0;
                for (std::size_t j = 0; j < bl.size(); ++j) { if (o.b_dies[j]) { lost += bl[j]->value; } }
                if (gated)
                {
                    if (lost > a.value) { return; }
                    if (reflector && o.dealt_to_a > std::max(0, unblocked - o.to_player)) { return; }
                }
                if (!best.found || lost < best.lost || (lost == best.lost && total < best.total))
                {
                    best.found = true;
                    best.nums = nums;
                    best.lost = lost;
                    best.total = total;
                    best.to_player = o.to_player;
                    if (!gated) { stop = true; }
                }
                return;
            }
            if (c == nc) { return; }
            const int most = std::min(left, static_cast<int>(members[c].size()));
            for (int x = most; x >= 0 && !stop; --x)
            {
                cnt[c] = x;
                rec(c + 1, left - x);
            }
            cnt[c] = 0;
        };
        rec(0, k);
        if (best.found) { break; }
    }
    return best;
}

// The rule. Every board fact it reads (CanBlock, OneOnOne, NeedToKill, a blocker's battlefield position) is a pure
// function of the const state, so each is computed at most once per (blocker, attacker) pair and memoised: the
// declaration is exactly the one the unmemoised passes produce, at O(attackers x blockers) board reads per combat
// (the search's lookahead runs this at every projected combat).
Plan RulePlan(const GameState& s, const std::vector<int>& atk_idx)
{
    const FactMemoScope fact_memo(s);   // BlockingMemo.h: `s` is read-only here
    Plan plan;
    plan.by_atk.resize(atk_idx.size());
    if (atk_idx.empty()) { return plan; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    struct Blk { int num; int value; int bi; };
    std::vector<Blk> blk;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (IsPotentialBlocker(p, defender)) { blk.push_back({ p.card.m_number, ValueOf(s, p), i }); }
    }
    if (blk.empty()) { return plan; }
    std::stable_sort(blk.begin(), blk.end(), [](const Blk& x, const Blk& y) { return x.value < y.value; });
    const std::size_t na = atk_idx.size();
    const std::size_t nb = blk.size();
    std::vector<int> aval(na), dmg(na);
    std::vector<char> menace(na), blockable(na), trample(na), deathtouch(na), reflector(na);
    for (std::size_t k = 0; k < na; ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        aval[k] = ValueOf(s, a);
        dmg[k] = UnblockedDamage(s, a);
        menace[k] = HasMenace(a, s) ? 1 : 0;
        blockable[k] = (Unblockable(s, a) || (menace[k] && MaxOneBlocker(s, a))) ? 0 : 1;
        trample[k] = HasTrample(a, s) ? 1 : 0;
        deathtouch[k] = KillsByDamage(s, a) ? 1 : 0;
        reflector[k] = IsReflector(s, a) ? 1 : 0;
    }
    std::vector<std::size_t> by_value(na);
    for (std::size_t k = 0; k < na; ++k) { by_value[k] = k; }
    std::stable_sort(by_value.begin(), by_value.end(), [&](std::size_t x, std::size_t y) { return aval[x] > aval[y]; });
    std::vector<char> used(nb, 0);
    std::vector<std::vector<std::size_t>> by_atk_j(na);   // plan.by_atk as blk indices
    auto bperm = [&](std::size_t j) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(blk[j].bi)]; };
    auto aperm = [&](std::size_t k) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(atk_idx[k])]; };
    auto open = [&](std::size_t k) { return blockable[k] && plan.by_atk[k].empty(); };
    std::vector<signed char> can_memo(nb * na, -1);
    auto can = [&](std::size_t j, std::size_t k) {
        signed char& m = can_memo[j * na + k];
        if (m < 0) { m = CanBlock(s, bperm(j), aperm(k)) ? 1 : 0; }
        return m != 0;
    };
    std::vector<Duel> duel_memo(nb * na);
    std::vector<char> duel_have(nb * na, 0);
    auto duel = [&](std::size_t j, std::size_t k) -> const Duel& {
        const std::size_t x = j * na + k;
        if (!duel_have[x]) { duel_memo[x] = OneOnOne(s, bperm(j), aperm(k)); duel_have[x] = 1; }
        return duel_memo[x];
    };
    auto need = [&](std::size_t j, std::size_t k) { return NeedToKill(s, bperm(j), deathtouch[k] != 0); };
    auto assign = [&](std::size_t k, std::size_t j) {
        plan.by_atk[k].push_back(blk[j].num);
        by_atk_j[k].push_back(j);
        used[j] = 1;
    };
    // 0. LURE (CR 509.1c; Taunting Elf, Indrik Umbra): every blocker able to block a lure attacker blocks one -- the most
    // valuable one it can -- unless no legal declaration can obey it (LureObeyed): a menace lure attacker fewer than two
    // can block, a "can't be blocked by more than one" lure attacker already blocked.
    {
        std::vector<char> lure(na, 0);
        bool any_lure = false;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (!blockable[k] || !HasLure(s, aperm(k))) { continue; }
            if (menace[k])
            {
                int able = 0;
                for (std::size_t j = 0; j < nb; ++j) { if (can(j, k)) { ++able; } }
                if (able < 2) { continue; }
            }
            lure[k] = 1;
            any_lure = true;
        }
        if (any_lure)
        {
            for (std::size_t j = 0; j < nb; ++j)
            {
                for (std::size_t k : by_value)
                {
                    if (!lure[k] || !can(j, k) || (MaxOneBlocker(s, aperm(k)) && !plan.by_atk[k].empty())) { continue; }
                    assign(k, j);
                    break;
                }
            }
        }
    }
    // 0b. Gorgons (Sisters of Stone Death): a TARGETED requirement ("<it> blocks Sisters this turn if able",
    // Permanent::must_block_source) -- each creature carrying one that is still unused (a lure block above already obeys
    // one requirement) blocks its Sisters when it can (RequirementsObeyed's exemptions: a full max-one Sisters; a menace
    // Sisters is joined by a second blocker -- another forced creature first, else the first other unused creature able
    // to block it -- or, with no second, left alone). No forced creature: nothing runs (every other deck unchanged).
    if (AnyForcedBlocker(s, atk_idx))
    {
        for (std::size_t j = 0; j < nb; ++j)
        {
            if (used[j]) { continue; }
            const int fk = ForcedAttackerOf(s, atk_idx, bperm(j));
            if (fk < 0) { continue; }
            const std::size_t k = static_cast<std::size_t>(fk);
            if (!blockable[k] || !can(j, k) || (MaxOneBlocker(s, aperm(k)) && !plan.by_atk[k].empty())) { continue; }
            if (menace[k] && plan.by_atk[k].empty())
            {
                std::size_t mate = nb;
                for (std::size_t m = 0; m < nb && mate == nb; ++m)   // another forced creature first
                { if (m != j && !used[m] && can(m, k) && ForcedAttackerOf(s, atk_idx, bperm(m)) == fk) { mate = m; } }
                for (std::size_t m = 0; m < nb && mate == nb; ++m)
                { if (m != j && !used[m] && can(m, k)) { mate = m; } }
                if (mate == nb) { continue; }   // alone it cannot block a menace Sisters (CR 702.111b): no requirement
                assign(k, j);
                assign(k, mate);
                continue;
            }
            assign(k, j);
        }
    }
    // 1. free kills; 2. even-or-better trades.
    for (int pass = 0; pass < 2; ++pass)
    {
        for (std::size_t k : by_value)
        {
            if (!open(k) || menace[k]) { continue; }
            for (std::size_t j = 0; j < nb; ++j)
            {
                if (used[j] || !can(j, k)) { continue; }
                const Duel& d = duel(j, k);
                if (!d.a_dies) { continue; }
                if (pass == 0 && d.b_dies) { continue; }
                if (pass == 1 && (!d.b_dies || blk[j].value > aval[k])) { continue; }
                if (reflector[k] && d.b_dealt > d.stopped) { continue; }
                assign(k, j);
                break;
            }
        }
    }
    // 2b. gang blocks: the smallest set of 2..kGangMaxBlockers remaining blockers that kills an attacker still open,
    // losing no more value than it is worth (BestGang), the most valuable attacker first.
    {
        std::vector<int> cands;
        for (std::size_t k : by_value)
        {
            if (!open(k)) { continue; }
            cands.clear();
            std::vector<std::size_t> cj;
            for (std::size_t j = 0; j < nb; ++j)
            {
                if (!used[j] && can(j, k)) { cands.push_back(blk[j].num); cj.push_back(j); }
            }
            if (cands.size() < 2) { continue; }
            const Gang g = BestGang(s, aperm(k), cands);
            if (!g.found) { continue; }
            for (int num : g.nums)
            {
                for (std::size_t x = 0; x < cands.size(); ++x) { if (cands[x] == num) { assign(k, cj[x]); break; } }
            }
        }
    }
    // 3. walls soak where they stop the most.
    for (std::size_t j = 0; j < nb; ++j)
    {
        if (used[j]) { continue; }
        int best = -1, best_stop = 0;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (!open(k) || menace[k] || !can(j, k)) { continue; }
            const Duel& d = duel(j, k);
            if (d.b_dies) { continue; }
            const int net = d.stopped - (reflector[k] ? d.b_dealt : 0);
            if (net > best_stop) { best_stop = net; best = static_cast<int>(k); }
        }
        if (best >= 0) { assign(static_cast<std::size_t>(best), j); }
    }
    // 4. chump only while the damage still coming is lethal (with the attacker's post-combat burn: t_rule_reach).
    const int life = s.players[defender].life - t_rule_reach;
    auto incoming = [&]() {
        int t = 0;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (by_atk_j[k].empty()) { t += dmg[k]; continue; }
            if (by_atk_j[k].size() == 1) { t += duel(by_atk_j[k][0], k).to_player; }
            else if (trample[k])
            {
                int nd = 0;
                for (std::size_t j : by_atk_j[k]) { nd += need(j, k); }
                const int grow = RampageOf(aperm(k)) * static_cast<int>(by_atk_j[k].size() - 1);   // CR 702.23
                t += std::max(0, dmg[k] + grow - nd);
            }
        }
        return t;
    };
    while (incoming() >= life)
    {
        int best_k = -1, best_stop = 0;
        std::vector<std::size_t> best_js;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (!open(k)) { continue; }
            std::vector<std::size_t> js;
            for (std::size_t j = 0; j < nb; ++j)
            { if (!used[j] && can(j, k)) { js.push_back(j); } }
            if (js.empty() || (menace[k] && js.size() < 2)) { continue; }
            int stop = 0;
            std::vector<std::size_t> pick;
            if (!menace[k])
            {
                // the cheapest blocker that stops the most of this attacker
                for (std::size_t j : js)
                {
                    const int st = duel(j, k).stopped;
                    if (st > stop) { stop = st; pick = { j }; }
                }
            }
            else
            {
                pick = { js[0], js[1] };   // the two cheapest
                int nd = 0;
                for (std::size_t j : pick) { nd += need(j, k); }
                stop = trample[k] ? std::min(dmg[k], nd) : dmg[k];
            }
            if (stop > best_stop) { best_stop = stop; best_k = static_cast<int>(k); best_js = pick; }
        }
        if (best_k < 0) { break; }
        for (std::size_t j : best_js) { assign(static_cast<std::size_t>(best_k), j); }
    }
    SurviveReassign(s, atk_idx, plan);   // 5. (Blocking.h)
    return plan;
}

namespace
{
// The damage attacker k sends to the player under `pl` -- RulePlan step 4's `incoming` term, read off card numbers.
int ToPlayer(const GameState& s, const std::vector<int>& atk_idx, const Plan& pl, std::size_t k)
{
    const std::vector<int>& bl = pl.by_atk[k];
    const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
    if (bl.empty()) { return UnblockedDamage(s, a); }
    if (bl.size() == 1)
    {
        const int bi = FindByNumber(s, bl[0]);
        return bi < 0 ? 0 : OneOnOne(s, s.battlefield[static_cast<std::size_t>(bi)], a).to_player;
    }
    if (!HasTrample(a, s)) { return 0; }
    int nd = 0;
    for (int num : bl)
    {
        const int bi = FindByNumber(s, num);
        if (bi >= 0) { nd += NeedToKill(s, s.battlefield[static_cast<std::size_t>(bi)], KillsByDamage(s, a)); }
    }
    const int grow = RampageOf(a) * static_cast<int>(bl.size() - 1);   // CR 702.23
    return std::max(0, UnblockedDamage(s, a) + grow - nd);
}
}  // namespace

int IncomingDamage(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan)
{
    int t = 0;
    for (std::size_t k = 0; k < atk_idx.size() && k < plan.by_atk.size(); ++k) { t += ToPlayer(s, atk_idx, plan, k); }
    return t;
}

void SurviveReassign(const GameState& s, const std::vector<int>& atk_idx, Plan& plan)
{
    const FactMemoScope fact_memo(s);   // BlockingMemo.h: `s` is read-only here
    const std::size_t na = atk_idx.size();
    if (na < 2 || plan.by_atk.size() != na) { return; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    const int life = s.players[static_cast<std::size_t>(defender)].life - t_rule_reach;   // s11fix-sb item B
    auto aperm = [&](std::size_t k) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(atk_idx[k])]; };
    auto incoming = [&](const Plan& pl) { return IncomingDamage(s, atk_idx, pl); };
    int cur = incoming(plan);
    if (cur < life) { return; }
    std::vector<int> blockers;   // the defender's potential blockers, battlefield order
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (IsPotentialBlocker(s.battlefield[static_cast<std::size_t>(i)], defender)) { blockers.push_back(i); } }
    if (blockers.empty()) { return; }
    std::vector<char> lure(na, 0), menace(na, 0), blockable(na, 0);
    for (std::size_t k = 0; k < na; ++k)
    {
        const Permanent& a = aperm(k);
        lure[k] = HasLure(s, a) ? 1 : 0;
        menace[k] = HasMenace(a, s) ? 1 : 0;
        blockable[k] = Unblockable(s, a) ? 0 : 1;
    }
    Plan work = plan;
    // Each applied move lowers `cur` by at least 1, so this terminates within `cur` passes.
    while (cur >= life)
    {
        int best = cur;
        int best_num = -1;
        std::size_t best_from = na, best_to = na;
        for (int bi : blockers)
        {
            const Permanent& b = s.battlefield[static_cast<std::size_t>(bi)];
            const int num = b.card.m_number;
            std::size_t from = na;   // the attacker it blocks now (na = unused)
            for (std::size_t k = 0; k < na && from == na; ++k)
            { if (std::find(work.by_atk[k].begin(), work.by_atk[k].end(), num) != work.by_atk[k].end()) { from = k; } }
            if (from != na && (lure[from] || (menace[from] && work.by_atk[from].size() <= 2))) { continue; }
            // Gorgons: a creature forced to block its Sisters (must_block_source) stays there (CR 509.1c).
            if (from != na && b.must_block_source != 0 && b.must_block_source == aperm(from).card.m_number) { continue; }
            for (std::size_t k = 0; k < na; ++k)
            {
                if (k == from || !work.by_atk[k].empty() || !blockable[k] || menace[k] || !CanBlock(s, b, aperm(k))) { continue; }
                Plan trial = work;
                if (from != na)
                {
                    std::vector<int>& v = trial.by_atk[from];
                    v.erase(std::find(v.begin(), v.end(), num));
                }
                trial.by_atk[k].push_back(num);
                const int t = incoming(trial);
                if (t < best) { best = t; best_num = num; best_from = from; best_to = k; }
            }
        }
        if (best_num < 0) { return; }   // no move lowers the damage: the defender is dead whatever it does; keep `plan`
        if (best_from != na)
        {
            std::vector<int>& v = work.by_atk[best_from];
            v.erase(std::find(v.begin(), v.end(), best_num));
        }
        work.by_atk[best_to].push_back(best_num);
        cur = best;
    }
    plan = std::move(work);
}

namespace
{
// Anything attached to it (an Aura, an Equipment): such a creature is never folded with another (the attachment may
// carry a trigger or a rider the combat facts below do not show).
bool HasAttachment(const GameState& s, const Permanent& p)
{
    for (const Permanent& q : s.battlefield)
    {
        if ((q.aura_attached_to != 0 && q.aura_attached_to == p.card.m_number)
            || (q.equipped_to != 0 && q.equipped_to == p.card.m_number)) { return true; }
    }
    return false;
}

// Interchangeable in a combat: every fact the declaration, the damage division and the combat's consequences read.
bool SameCombatFacts(const GameState& s, const Permanent& a, const Permanent& b)
{
    return a.controller_index == b.controller_index && a.card.m_name == b.card.m_name
        && a.card.m_power == b.card.m_power && a.card.m_toughness == b.card.m_toughness && a.damage == b.damage
        && a.card.m_keyword_mask == b.card.m_keyword_mask && a.is_token == b.is_token && a.is_animated == b.is_animated
        && a.counters == b.counters && a.temp_evasion == b.temp_evasion
        && MemoPower(a, s) == MemoPower(b, s) && MemoTough(a, s) == MemoTough(b, s)
        && EvasionOf(s, a) == EvasionOf(s, b) && HasReach(a, s) == HasReach(b, s)
        && MemoFS(a, s) == MemoFS(b, s)
        && MemoDS(a, s) == MemoDS(b, s)
        && MemoDT(a, s) == MemoDT(b, s)
        && MemoLL(a, s) == MemoLL(b, s)
        && a.HasKeyword(Keyword::Indestructible) == b.HasKeyword(Keyword::Indestructible)
        && IsReflector(s, a) == IsReflector(s, b)
        && !HasAttachment(s, a) && !HasAttachment(s, b);
}

// The folds of one combat (EnumerateDeclarations / MatchDeclaration).
struct Folds
{
    struct Blk { int num; std::vector<int> opts; };   // opts: the attackers k it can block (atk_idx order)
    std::vector<Blk> bl;                             // blockers that can block something, battlefield order
    std::vector<int> bclass;                         // [blocker] -> its class
    std::vector<std::vector<std::size_t>> classes;   // [class] -> members (bl indices, battlefield order)
    std::vector<int> aclass;                         // [attacker k] -> its class (the first member's k)
    std::vector<char> menace, maxone;                // [attacker k]
};

Folds BuildFolds(const GameState& s, const std::vector<int>& atk_idx)
{
    Folds f;
    const std::size_t na = atk_idx.size();
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    std::vector<int> bi_of;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (!IsPotentialBlocker(p, defender)) { continue; }
        Folds::Blk b{ p.card.m_number, {} };
        for (std::size_t k = 0; k < na; ++k)
        { if (CanBlock(s, p, s.battlefield[static_cast<std::size_t>(atk_idx[k])])) { b.opts.push_back(static_cast<int>(k)); } }
        if (b.opts.empty()) { continue; }   // blocks nothing
        f.bl.push_back(std::move(b));
        bi_of.push_back(i);
    }
    f.bclass.assign(f.bl.size(), -1);
    for (std::size_t j = 0; j < f.bl.size(); ++j)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(bi_of[j])];
        for (std::size_t c = 0; c < f.classes.size(); ++c)
        {
            const std::size_t r = f.classes[c][0];
            if (f.bl[r].opts == f.bl[j].opts && SameCombatFacts(s, s.battlefield[static_cast<std::size_t>(bi_of[r])], p)
                // Gorgons: a creature forced to block a Sisters (must_block_source) is never interchangeable with one
                // that is not (or is forced onto another attacker): the requirement filter reads WHICH member blocks.
                && s.battlefield[static_cast<std::size_t>(bi_of[r])].must_block_source == p.must_block_source)
            { f.bclass[j] = static_cast<int>(c); break; }
        }
        if (f.bclass[j] < 0) { f.bclass[j] = static_cast<int>(f.classes.size()); f.classes.push_back({}); }
        f.classes[static_cast<std::size_t>(f.bclass[j])].push_back(j);
    }
    f.menace.assign(na, 0);
    f.maxone.assign(na, 0);
    f.aclass.assign(na, -1);
    std::vector<std::vector<char>> canby(na, std::vector<char>(f.bl.size(), 0));
    for (std::size_t j = 0; j < f.bl.size(); ++j) { for (int k : f.bl[j].opts) { canby[static_cast<std::size_t>(k)][j] = 1; } }
    // Gorgons: an attacker some potential blocker is FORCED to block (must_block_source names it) is its own attacker
    // class -- swapping its blockers with an identical attacker's would break the requirement. Empty elsewhere.
    std::vector<char> named(na, 0);
    for (const Permanent& b : s.battlefield)
    {
        const int fk = b.must_block_source != 0 ? ForcedAttackerOf(s, atk_idx, b) : -1;
        if (fk >= 0) { named[static_cast<std::size_t>(fk)] = 1; }
    }
    for (std::size_t k = 0; k < na; ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        f.menace[k] = HasMenace(a, s) ? 1 : 0;
        f.maxone[k] = MaxOneBlocker(s, a) ? 1 : 0;
        for (std::size_t r = 0; r < k && f.aclass[k] < 0; ++r)
        {
            if (f.aclass[r] != static_cast<int>(r)) { continue; }   // compare with class representatives only
            if (canby[r] == canby[k] && f.menace[r] == f.menace[k] && f.maxone[r] == f.maxone[k] && !named[r] && !named[k]
                && SameCombatFacts(s, s.battlefield[static_cast<std::size_t>(atk_idx[r])], a))
            { f.aclass[k] = static_cast<int>(r); }
        }
        if (f.aclass[k] < 0) { f.aclass[k] = static_cast<int>(k); }
    }
    return f;
}

// The fold-invariant key of a declaration: per attacker, its count of blockers from each class; the members of an
// attacker class are then sorted, so a declaration that only swaps interchangeable attackers' blockers has the same
// key. Empty when the plan names a blocker outside the folds (it cannot be one of the candidates).
std::vector<int> PlanKey(const Folds& f, const Plan& plan)
{
    const std::size_t na = plan.by_atk.size(), nc = f.classes.size();
    std::vector<std::vector<int>> per(na, std::vector<int>(nc, 0));
    for (std::size_t k = 0; k < na; ++k)
    {
        for (int num : plan.by_atk[k])
        {
            std::size_t j = 0;
            while (j < f.bl.size() && f.bl[j].num != num) { ++j; }
            if (j == f.bl.size()) { return {}; }
            ++per[k][static_cast<std::size_t>(f.bclass[j])];
        }
    }
    std::vector<int> key;
    for (std::size_t r = 0; r < na; ++r)
    {
        if (f.aclass[r] != static_cast<int>(r)) { continue; }
        std::vector<std::vector<int>> grp;
        for (std::size_t k = r; k < na; ++k) { if (f.aclass[k] == static_cast<int>(r)) { grp.push_back(per[k]); } }
        std::sort(grp.begin(), grp.end(), std::greater<>());
        key.push_back(-1 - static_cast<int>(r));
        for (const std::vector<int>& v : grp) { key.insert(key.end(), v.begin(), v.end()); }
    }
    return key;
}
}  // namespace

// duel-prunes item 2 (declared in duel/DuelChannel.cpp for now): the attacker fold of BuildFolds, for the duel's Wave search
// (duel::SearchWaveBlocks folds exile subsets that only swap interchangeable attackers). [k] = the atk_idx index of the
// first attacker interchangeable with attacker k (SameCombatFacts, the same possible blockers, menace, max-one-blocker, not
// named by a forced blocker); [k] == k for a class's first member.
std::vector<int> AttackerClasses(const GameState& s, const std::vector<int>& atk_idx)
{
    if (atk_idx.empty()) { return {}; }
    return BuildFolds(s, atk_idx).aclass;
}

std::vector<Plan> EnumerateDeclarations(const GameState& s, const std::vector<int>& atk_idx, int cap, int* total,
                                        bool* capped)
{
    const FactMemoScope fact_memo(s);   // BlockingMemo.h: `s` is read-only here
    std::vector<Plan> out;
    if (total != nullptr) { *total = 0; }
    if (capped != nullptr) { *capped = false; }
    Plan none;
    none.by_atk.resize(atk_idx.size());
    if (atk_idx.empty() || cap <= 0)
    {
        if (total != nullptr) { *total = 1; }
        if (cap > 0) { out.push_back(none); }
        return out;
    }
    const Folds f = BuildFolds(s, atk_idx);
    const std::size_t na = atk_idx.size(), nc = f.classes.size();
    // Recursion over the blocker classes: class c's members are split into counts per option (none, then each
    // attacker it can block); its members are handed out in battlefield order (the first ones to "none"). Pruned
    // by (i) the target number of blocking creatures T (the outer loop, ascending, so the stored list is the
    // fewest-blocker declarations), (ii) "can't be blocked by more than one creature", and (iii) the attacker fold:
    // within an attacker class, the members' per-class count vectors must be non-increasing (lexicographic, class
    // order) -- a prefix that has already broken that order can never become canonical.
    std::vector<std::size_t> rem(nc + 1, 0);   // blocker members in classes >= c
    for (std::size_t c = nc; c-- > 0;) { rem[c] = rem[c + 1] + f.classes[c].size(); }
    std::vector<std::pair<std::size_t, std::size_t>> pairs;   // adjacent members of an attacker class (k1 < k2)
    for (std::size_t k2 = 0; k2 < na; ++k2)
    {
        for (std::size_t k1 = k2; k1-- > 0;)
        { if (f.aclass[k1] == f.aclass[k2]) { pairs.push_back({ k1, k2 }); break; } }
    }
    std::vector<int> pair_of(na, -1);   // [k2] -> its pair index
    for (std::size_t i = 0; i < pairs.size(); ++i) { pair_of[pairs[i].second] = static_cast<int>(i); }
    std::vector<std::vector<int>> cnt(na, std::vector<int>(nc, 0));   // [k][c]
    std::vector<int> nblk(na, 0);
    std::vector<std::vector<int>> dist(nc);   // [c]: counts per option (index 0 = none)
    long long counted = 0, nodes = 0;
    bool stop = false;
    std::size_t target = 0;
    bool any_lure = false;   // a lure attacker: a declaration must also obey its requirement (LureObeyed)
    for (int i : atk_idx) { if (HasLure(s, s.battlefield[static_cast<std::size_t>(i)])) { any_lure = true; } }
    // Gorgons (Sisters of Stone Death): a targeted requirement (must_block_source) filters exactly like a lure.
    if (!any_lure && AnyForcedBlocker(s, atk_idx)) { any_lure = true; }
    auto emit = [&]() {
        for (std::size_t k = 0; k < na; ++k) { if (f.menace[k] && nblk[k] == 1) { return; } }   // CR 702.111b
        if (any_lure || static_cast<int>(out.size()) < cap)
        {
            Plan p;
            p.by_atk.resize(na);
            for (std::size_t c = 0; c < nc; ++c)
            {
                const std::vector<std::size_t>& mem = f.classes[c];
                const std::vector<int>& opts = f.bl[mem[0]].opts;
                std::size_t m = static_cast<std::size_t>(dist[c][0]);   // the first ones block nothing
                for (std::size_t o = 0; o < opts.size(); ++o)
                {
                    for (int x = 0; x < dist[c][o + 1]; ++x, ++m)
                    { p.by_atk[static_cast<std::size_t>(opts[o])].push_back(f.bl[mem[m]].num); }
                }
            }
            if (any_lure && !RequirementsObeyed(s, atk_idx, p)) { return; }   // CR 509.1c (lure + Sisters)
            ++counted;
            if (static_cast<int>(out.size()) < cap) { out.push_back(std::move(p)); }
        }
        else { ++counted; }
        if (counted >= kEnumerateCountLimit) { stop = true; }
    };
    // pair_state[i]: 0 = the pair's vectors equal so far, 1 = already strictly ordered (k1 > k2).
    std::function<void(std::size_t, std::size_t, std::vector<char>&)> rec_class;
    std::function<void(std::size_t, std::size_t, std::size_t, int, std::size_t, std::vector<char>&)> rec_opt;
    rec_class = [&](std::size_t c, std::size_t assigned, std::vector<char>& pair_state) {
        if (stop) { return; }
        if (++nodes > kEnumerateNodeLimit) { stop = true; return; }
        if (c == nc) { if (assigned == target) { emit(); } return; }
        if (assigned > target || assigned + rem[c] < target) { return; }
        const std::size_t n = f.classes[c].size();
        dist[c].assign(f.bl[f.classes[c][0]].opts.size() + 1, 0);
        rec_opt(c, 0, n, static_cast<int>(n), assigned, pair_state);
    };
    // Option o of class c (o = 0..opts.size()-1 the attackers; "none" takes whatever is left).
    rec_opt = [&](std::size_t c, std::size_t o, std::size_t n, int left, std::size_t assigned,
                  std::vector<char>& pair_state) {
        if (stop) { return; }
        if (++nodes > kEnumerateNodeLimit) { stop = true; return; }
        const std::vector<int>& opts = f.bl[f.classes[c][0]].opts;
        if (o == opts.size())
        {
            dist[c][0] = left;
            const std::size_t now = assigned + (n - static_cast<std::size_t>(left));
            if (now > target || now + rem[c + 1] < target) { return; }
            // attacker fold: compare this class's counts for every still-equal adjacent pair
            std::vector<char> next = pair_state;
            for (std::size_t i = 0; i < pairs.size(); ++i)
            {
                if (next[i] != 0) { continue; }
                const int x1 = cnt[pairs[i].first][c], x2 = cnt[pairs[i].second][c];
                if (x1 < x2) { return; }
                if (x1 > x2) { next[i] = 1; }
            }
            rec_class(c + 1, now, next);
            return;
        }
        const std::size_t k = static_cast<std::size_t>(opts[o]);
        int max_here = f.maxone[k] ? std::min(left, 1 - nblk[k]) : left;
        // never past the target number of blocking creatures
        max_here = std::min(max_here, static_cast<int>(target) - static_cast<int>(assigned + (n - static_cast<std::size_t>(left))));
        // attacker fold, inside the class: a member still equal to its predecessor in the class takes no more of
        // this blocker class than the predecessor did (the predecessor's count is set: opts ascend in atk order)
        const int pi = pair_of[k];
        if (pi >= 0 && pair_state[static_cast<std::size_t>(pi)] == 0)
        { max_here = std::min(max_here, cnt[pairs[static_cast<std::size_t>(pi)].first][c]); }
        for (int x = 0; x <= max_here && !stop; ++x)
        {
            dist[c][o + 1] = x;
            cnt[k][c] += x;
            nblk[k] += x;
            rec_opt(c, o + 1, n, left - x, assigned, pair_state);
            cnt[k][c] -= x;
            nblk[k] -= x;
        }
        dist[c][o + 1] = 0;
    };
    std::vector<char> ps0(pairs.size(), 0);
    for (target = 0; target <= rem[0] && !stop; ++target) { rec_class(0, 0, ps0); }
    if (total != nullptr) { *total = static_cast<int>(counted); }
    if (capped != nullptr) { *capped = stop; }
    return out;
}

int MatchDeclaration(const GameState& s, const std::vector<int>& atk_idx, const std::vector<Plan>& cands,
                     const Plan& plan)
{
    const FactMemoScope fact_memo(s);   // BlockingMemo.h: `s` is read-only here
    if (atk_idx.empty()) { return cands.empty() ? -1 : 0; }
    const Folds f = BuildFolds(s, atk_idx);
    const std::vector<int> want = PlanKey(f, plan);
    if (want.empty() && plan.Any()) { return -1; }
    for (std::size_t i = 0; i < cands.size(); ++i) { if (PlanKey(f, cands[i]) == want) { return static_cast<int>(i); } }
    return -1;
}

std::vector<std::string> DescribePlan(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan)
{
    std::vector<std::string> out;
    for (std::size_t k = 0; k < plan.by_atk.size() && k < atk_idx.size(); ++k)
    {
        for (int num : plan.by_atk[k])
        {
            const int bi = FindByNumber(s, num);
            out.push_back((bi >= 0 ? s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str() : std::string("?")) + ">"
                          + s.battlefield[static_cast<std::size_t>(atk_idx[k])].card.m_name.str());
        }
    }
    return out;
}

// ---- step 4: the attacker's hold-back rule (Q10 (b)) -----------------------------------------------------------
bool HoldBackAttackerOld(const GameState& s, const Permanent& attacker)
{
    if (!BlockingOn(s) || AttackAll(s) || DefenderPolicy(s) == Policy::None) { return false; }
    const int me = attacker.controller_index;
    const int defender = 1 - me;
    auto killers_of = [&](const Permanent& a, std::vector<int>* out) {
        // A single killer cannot block a menace attacker (CR 702.111b): the keyword audit's legality fix.
        if (Unblockable(s, a) || HasMenace(a, s)) { return false; }
        bool any = false;
        for (const Permanent& b : s.battlefield)
        {
            if (!IsPotentialBlocker(b, defender) || !CanBlock(s, b, a)) { continue; }
            const Duel d = OneOnOne(s, b, a);
            if (d.a_dies && !d.b_dies && d.to_player == 0)
            {
                any = true;
                if (out != nullptr && std::find(out->begin(), out->end(), b.card.m_number) == out->end())
                { out->push_back(b.card.m_number); }
            }
        }
        return any;
    };
    if (!killers_of(attacker, nullptr)) { return false; }
    // How wide is the attack? Every eligible attacker of ours, threatened or not.
    std::vector<int> killers;
    std::vector<int> threatened_dmg;
    int free_dmg = 0;
    for (const Permanent& a : s.battlefield)
    {
        if (a.controller_index != me || !CanAttackFull(a, s.battlefield, me)) { continue; }
        if (killers_of(a, &killers)) { threatened_dmg.push_back(UnblockedDamage(s, a)); }
        else { free_dmg += UnblockedDamage(s, a); }
    }
    const int nthreat = static_cast<int>(threatened_dmg.size());
    const int nkill = static_cast<int>(killers.size());
    if (nkill > 0 && nthreat >= 2 * nkill) { return false; }
    // Lethal through: the defender's killers take the biggest threatened attackers.
    std::sort(threatened_dmg.begin(), threatened_dmg.end());
    int through = free_dmg;
    for (int i = 0; i < nthreat - nkill; ++i) { through += threatened_dmg[static_cast<std::size_t>(i)]; }
    if (nthreat > nkill && through >= s.players[defender].life) { return false; }
    return true;
}

// ---- step 4 revised: the hold-back CLOCK (design 5.6.1; USER 2026-12-02) ----------------------------------------
namespace
{
thread_local int t_hold_suppress = 0;

// The UPPER BOUND of the threat test (HoldBackAttacker's pre-pump shortcut): could any declaration the defender is
// able to make kill `a` at all -- a legal blocker that kills it one-on-one and survives, a lure attacker's forced
// gang, or ANY set of 2..kGangMaxBlockers legal blockers that kills it (BestGang ungated: no value gate). Every
// attacker RuleKills counts satisfies one of these on the same board, and the attack-trigger self-pumps only make an
// attacker harder to kill, so "false" here proves "never threatened" (see HoldBackAttacker).
bool MayDieToABlock(const GameState& s, const Permanent& a)
{
    const FactMemoScope fact_memo(s);   // BlockingMemo.h: `s` is read-only here
    if (Unblockable(s, a)) { return false; }
    const int defender = 1 - a.controller_index;
    const bool menace = HasMenace(a, s);
    if (HasLure(s, a) && !MaxOneBlocker(s, a))
    {
        std::vector<int> all;
        for (const Permanent& b : s.battlefield)
        { if (IsPotentialBlocker(b, defender) && CanBlock(s, b, a)) { all.push_back(b.card.m_number); } }
        if (all.empty() || (menace && all.size() < 2)) { return false; }
        return ResolveBlock(s, a, all).a_dies;
    }
    // Gorgons (Sisters of Stone Death): the creatures FORCED to block `a` (must_block_source) are in the rule's
    // declaration whatever the exchange (RulePlan step 0b), a one-on-one trade included. Empty elsewhere.
    if (a.card.m_number != 0)
    {
        std::vector<int> forced;
        for (const Permanent& b : s.battlefield)
        {
            if (b.must_block_source == a.card.m_number && IsPotentialBlocker(b, defender) && CanBlock(s, b, a))
            { forced.push_back(b.card.m_number); }
        }
        if (!forced.empty() && !(menace && forced.size() < 2))
        {
            if (MaxOneBlocker(s, a)) { forced.resize(1); }
            if (ResolveBlock(s, a, forced).a_dies) { return true; }
        }
    }
    std::vector<int> legal;
    for (const Permanent& b : s.battlefield)
    {
        if (!IsPotentialBlocker(b, defender) || !CanBlock(s, b, a)) { continue; }
        legal.push_back(b.card.m_number);
        if (menace) { continue; }   // a single blocker is illegal (CR 702.111b)
        const Duel d = OneOnOne(s, b, a);
        if (d.a_dies && !d.b_dies) { return true; }
    }
    if (legal.size() < 2) { return false; }
    return BestGang(s, a, legal, /*gated=*/false).found;
}

int ManaCostValue(const ManaCost& c)
{
    return c.generic + c.white + c.blue + c.black + c.red + c.green + c.colorless;
}

// Between projected combats: damage and every until-end-of-turn effect wear off, everything untaps (the defender's
// untap step and ours), and this turn's creatures are no longer summoning sick.
void ProjectNextTurn(GameState& g)
{
    for (Permanent& p : g.battlefield)
    {
        p.tapped                   = false;
        p.damage                   = 0;
        p.temp_power_bonus         = 0;
        p.temp_tough_bonus         = 0;
        p.temp_base_set            = false;
        p.SetRegenShields(0);                  // P9: shields end at cleanup (lockstep w/ CleanupStep)
        p.maze_shield_eot          = false;   // W3-OFF: Maze of Ith's "this turn" prevention
        p.must_block_source        = 0;       // Gorgons: Sisters' "this turn" blocking requirement
        p.cant_regen_this_turn = false;        // P9: Jaya's "this turn" ends with them
        p.temp_lifelink            = false;
        p.temp_double_strike       = false;
        p.temp_evasion             = 0;
        p.temp_indestructible      = false;
        p.temp_hexproof = false;   // P3 (lockstep with temp_indestructible)
        p.SetTempHexproofFromMask(0);   // P24 Veil of Summer (lockstep with temp_hexproof)
        p.temp_deathtouch = false;   // Gorgons: Reaper of the Wilds' until-EOT deathtouch (lockstep with temp_hexproof)
        p.entered_this_turn        = false;
        p.gained_control_this_turn = false;
    }
}

// The attacker's on-board evasion it can activate and afford next turn (its lands pay; one activation per {T} source;
// a creature source taps, so it leaves the attack): unblockable / trample to its best blockable attacker, a team
// pump's keywords and power to the team. Returns the attackers that still attack.
std::vector<int> ApplyNextTurnEvasion(GameState& g, int me, const std::vector<int>& atk_nums)
{
    int mana = 0;
    for (const Permanent& q : g.battlefield) { if (q.controller_index == me && q.card.IsLand()) { ++mana; } }
    std::vector<int> atk = atk_nums;
    const int defender = 1 - me;
    auto blockable_by_someone = [&](const Permanent& a) {
        for (const Permanent& b : g.battlefield)
        { if (IsPotentialBlocker(b, defender) && CanBlock(g, b, a)) { return true; } }
        return false;
    };
    for (std::size_t si = 0; si < g.battlefield.size(); ++si)
    {
        const Permanent& src = g.battlefield[si];
        if (src.controller_index != me || src.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(src.card);
        if (d == nullptr) { continue; }
        const CardParams& pp = d->params;
        std::uint8_t bits = 0;
        int cost = -1;
        bool taps = false;
        if (pp.tap_target_pump_cost.has_value()
            && (pp.tap_target_pump_grants_unblockable || pp.tap_target_pump_grants_trample))
        {
            bits = pp.tap_target_pump_grants_unblockable ? static_cast<std::uint8_t>(CardParams::kEvUnblockable)
                                                         : static_cast<std::uint8_t>(CardParams::kEvTrample);
            cost = ManaCostValue(*pp.tap_target_pump_cost);
            taps = true;
        }
        if (taps)
        {
            const int avail = mana - (src.card.IsLand() ? 1 : 0);
            if (cost > avail) { continue; }
            const int src_num = src.card.m_number;
            atk.erase(std::remove(atk.begin(), atk.end(), src_num), atk.end());
            int best = -1, best_dmg = 0;
            for (std::size_t i = 0; i < g.battlefield.size(); ++i)
            {
                const Permanent& a = g.battlefield[i];
                if (std::find(atk.begin(), atk.end(), a.card.m_number) == atk.end()) { continue; }
                if ((EvasionOf(g, a) & bits) != 0 || !blockable_by_someone(a)) { continue; }
                const int dmg = UnblockedDamage(g, a);
                if (dmg > best_dmg) { best_dmg = dmg; best = static_cast<int>(i); }
            }
            if (best < 0) { continue; }
            g.battlefield[static_cast<std::size_t>(best)].temp_evasion |= bits;
            mana -= cost + (src.card.IsLand() ? 1 : 0);
            continue;
        }
        if (pp.team_pump_cost.has_value() && pp.team_pump_grants_evasion != 0)
        {
            const int c = ManaCostValue(*pp.team_pump_cost);
            if (c > mana) { continue; }
            mana -= c;
            for (Permanent& a : g.battlefield)
            {
                if (std::find(atk.begin(), atk.end(), a.card.m_number) == atk.end()) { continue; }
                if (!pp.team_pump_subtypes.empty() && !HasType(a, pp.team_pump_subtypes)) { continue; }
                a.temp_evasion |= static_cast<std::uint8_t>(pp.team_pump_grants_evasion & 0xFF);
                a.temp_power_bonus += pp.team_pump_power;
            }
        }
    }
    return atk;
}

std::vector<int> IndicesOf(const GameState& g, const std::vector<int>& nums)
{
    std::vector<int> idx;
    for (int i = 0; i < static_cast<int>(g.battlefield.size()); ++i)
    {
        const Permanent& p = g.battlefield[static_cast<std::size_t>(i)];
        if (std::find(nums.begin(), nums.end(), p.card.m_number) != nums.end() && IsCreatureNow(p)) { idx.push_back(i); }
    }
    return idx;
}

// One projected combat on `g` (the attackers' self-pumps already applied): the defender's rule, single blocks by
// OneOnOne, multiple blocks by AssignAttackerDamage; deaths removed. Returns the damage through; `life` drops by it and
// rises by the defender's lifelink; `lost` = attackers that died.
int ProjectCombat(GameState& g, const std::vector<int>& atk_idx, int& lost)
{
    lost = 0;
    const int defender = atk_idx.empty() ? 0 : 1 - g.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    int& life = g.players[static_cast<std::size_t>(defender)].life;
    if (atk_idx.empty()) { return 0; }
    const Plan plan = RulePlan(g, atk_idx);
    int through = 0;
    std::vector<int> dead;
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const Permanent& a = g.battlefield[static_cast<std::size_t>(atk_idx[k])];
        const std::vector<int>& bl = plan.by_atk[k];
        if (bl.empty()) { through += UnblockedDamage(g, a); continue; }
        if (bl.size() == 1)
        {
            const int bi = FindByNumber(g, bl[0]);
            if (bi < 0) { continue; }
            const Permanent& b = g.battlefield[static_cast<std::size_t>(bi)];
            const Duel d = OneOnOne(g, b, a);
            through += d.to_player;
            if (d.a_dies) { dead.push_back(a.card.m_number); ++lost; }
            if (d.b_dies) { dead.push_back(b.card.m_number); }
            if (CreatureHasLifelink(b, g)) { life += d.b_dealt; }
            continue;
        }
        // Several blockers (a gang, or a menace chump pair): the combat core's own ordering (ResolveBlock).
        const GangOutcome o = ResolveBlock(g, a, bl);
        through += o.to_player;
        life += o.lifelink;
        for (std::size_t j = 0; j < bl.size() && j < o.b_dies.size(); ++j) { if (o.b_dies[j]) { dead.push_back(bl[j]); } }
        if (o.a_dies) { dead.push_back(a.card.m_number); ++lost; }
    }
    // set8 floor (core/LifeFloor.h): the defender's damage life floor (Elderscale Wurm) holds its life at the floor, read
    // before the deaths below (a floor creature that dies blocking still replaced this combat's damage: simultaneous).
    life = lifefloor::LifeAfterDamage(g, defender, life, through);
    if (!dead.empty())
    {
        g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(), [&](const Permanent& p) {
            return std::find(dead.begin(), dead.end(), p.card.m_number) != dead.end();
        }), g.battlefield.end());
    }
    return through;
}

// The declare-attackers triggers that change the combat, as the executor and the rollout apply them (the same shared
// helpers, in their order): quest / hone counters, attack-trigger damage, tokens put onto the battlefield attacking
// (appended to `atk_idx`; `eoc` collects the ones exiled at end of combat), the double-team counters, the self-pumps
// (Goblin Piledriver, Muxus), battle cry, and the lifegain / threshold team pumps. Draws, land searches and puts from
// hand are left out (their payload is not a combat fact).
void ApplyAttackTriggers(GameState& g, int me, std::vector<int>& atk_idx, std::vector<int>* eoc)
{
    if (atk_idx.empty()) { return; }
    const int declared_n = static_cast<int>(atk_idx.size());
    ApplyAttackQuestCounters(g, me, atk_idx);
    ApplyAttackHoneCounters(g, me, atk_idx);
    ApplyAttackTriggerDamage(g, me, atk_idx);
    const int tok_start = FireAttackCreateTokens(g, me, &atk_idx, declared_n, eoc);
    for (int i = tok_start; i < static_cast<int>(g.battlefield.size()); ++i) { atk_idx.push_back(i); }
    ApplyAttackDoubleTeamCounters(g, me, atk_idx, declared_n);
    ApplyAttackSelfPumps(g, me, atk_idx, declared_n);
    ApplyBattleCry(g, me, atk_idx, declared_n);
    ApplyAttackLifegainTeamPump(g, me, atk_idx, declared_n);
    ApplyAttackThresholdTeamPump(g, me, atk_idx, declared_n);
}

std::vector<int> NumbersOf(const GameState& g, const std::vector<int>& idx)
{
    std::vector<int> n;
    for (int i : idx) { n.push_back(g.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    return n;
}

// `triggered`: the first combat's declare-attackers triggers are already on `g` (TeamHeld applied them to judge the
// threat); `eoc0` = the tokens of those triggers that leave at end of combat.
ClockProjection ProjectFrom(GameState& g, int me, std::vector<int> atk_nums, bool triggered,
                            std::vector<int> eoc0 = {}, int horizon = kClockHorizon)
{
    ClockProjection out;
    const int defender = 1 - me;
    // This turn's summoning-sick creatures join from the next combat on.
    std::vector<int> later;
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index == me && IsCreatureNow(p) && p.entered_this_turn && !p.is_token
            && std::find(atk_nums.begin(), atk_nums.end(), p.card.m_number) == atk_nums.end()
            && !p.card.HasKeyword(Keyword::Defender) && CombatPowerOf(p, g) > 0)
        { later.push_back(p.card.m_number); }
    }
    for (int t = 0; t < horizon; ++t)
    {
        if (t > 0)
        {
            ProjectNextTurn(g);
            if (t == 1) { atk_nums.insert(atk_nums.end(), later.begin(), later.end()); }
            atk_nums = ApplyNextTurnEvasion(g, me, atk_nums);
        }
        std::vector<int> idx = IndicesOf(g, atk_nums);
        std::vector<int> eoc;
        if (t > 0 || !triggered)
        {
            ApplyAttackTriggers(g, me, idx, &eoc);
            atk_nums = NumbersOf(g, idx);
        }
        else { eoc = eoc0; }
        int lost = 0;
        const int sent = static_cast<int>(idx.size());
        const int life0 = g.players[static_cast<std::size_t>(defender)].life;
        const int thr = ProjectCombat(g, idx, lost);
        const int life = g.players[static_cast<std::size_t>(defender)].life;
        (void)life0;
        out.through.push_back(thr);
        out.life.push_back(life);
        out.sent.push_back(sent);
        out.lost.push_back(lost);
        if (life <= 0) { out.kill = t; break; }
        if (lost * 3 > sent) { out.light = false; }
        if (sent == 0 || (thr == 0 && t > 0)) { break; }   // the attack has stalled
        if (!eoc.empty())
        {
            g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(), [&](const Permanent& p) {
                return std::find(eoc.begin(), eoc.end(), p.card.m_number) != eoc.end();
            }), g.battlefield.end());
        }
        std::vector<int> alive;
        for (int num : atk_nums) { if (FindByNumber(g, num) >= 0) { alive.push_back(num); } }
        atk_nums.swap(alive);
    }
    return out;
}

// The board facts the team decision reads, as an exact cache key (no hashing, so no collision): the battlefield's
// combat facts, both life totals, the turn, the policy byte, and the attacker's hand (the provider's mana holds read
// it). The decision is a function of these, so a hit is the same decision.
std::vector<long long> TeamKey(const GameState& s, int me)
{
    std::vector<long long> k;
    k.reserve(16 + s.battlefield.size() * 14);
    k.push_back(s.turn_number);
    k.push_back(me);
    k.push_back(s.active_player_index);
    k.push_back(s.ctrl_block);
    k.push_back(s.players[0].life);
    k.push_back(s.players[1].life);
    k.push_back(static_cast<long long>(s.battlefield.size()));
    for (const Permanent& p : s.battlefield)
    {
        k.push_back(p.card.m_number);
        k.push_back(static_cast<long long>(std::hash<std::string>{}(p.card.m_name.str())));
        k.push_back(p.controller_index);
        k.push_back((p.tapped ? 1 : 0) | (p.entered_this_turn ? 2 : 0) | (p.is_animated ? 4 : 0)
                    | (p.gained_control_this_turn ? 8 : 0) | (p.temp_double_strike ? 16 : 0)
                    | (p.temp_lifelink ? 32 : 0) | (p.temp_indestructible ? 64 : 0) | (p.temp_haste ? 128 : 0));
        k.push_back(p.damage);
        k.push_back(p.temp_power_bonus);
        k.push_back(p.temp_tough_bonus);
        k.push_back(p.temp_evasion);
        k.push_back(p.card.m_power.value_or(-99));
        k.push_back(p.card.m_toughness.value_or(-99));
        k.push_back(static_cast<long long>(p.card.m_keyword_mask));
        k.push_back(p.aura_attached_to);
        k.push_back(p.equipped_to);
        long long cs = 0;
        for (const Counter& c : p.counters) { cs = cs * 31 + static_cast<long long>(c.type) * 1000 + c.count; }
        k.push_back(cs);
        k.push_back(p.fade_counters);   // the attacker's own fade-exile answer (AttackerBlockAnswer) reads them
    }
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand) { k.push_back(c.m_number); }
    return k;
}

struct TeamCache
{
    bool valid = false;
    std::vector<long long> key;
    std::vector<int> held;
};
thread_local TeamCache t_team;
}  // namespace

HoldSuppress::HoldSuppress() { ++t_hold_suppress; }
HoldSuppress::~HoldSuppress() { --t_hold_suppress; }
bool HoldSuppressed() { return t_hold_suppress > 0; }

// ---- THE ATTACKER'S OWN ANSWER TO BLOCKS (see Blocking.h; USER 2026-12-24) ---------------------------------------------
namespace
{
thread_local int t_answer_model = 0;

// `p`'s definition: a projection's printed card (dueldef::ProjectionBaseDef), else its own.
const CardDefinition* SourceDef(const Permanent& p)
{
    if (p.card.m_number >= GameState::kDuelProjectionBase) { return dueldef::ProjectionBaseDef(p); }
    return CardDatabase::Instance().LookupCached(p.card);
}

bool IsOwnFadeSource(const Permanent& p, int me)
{
    if (p.controller_index != me || p.fade_counters < 1) { return false; }
    const CardDefinition* d = SourceDef(p);
    return d != nullptr && d->params.fade_exile_target_creature;
}

// Can `me`'s fade-exile source `src` target the blocker `b`? (CR 702.11b / 702.18a: FadeExileTargetLegal; CR 702.16b:
// protection from the source's colours, read where `b` has a definition.)
bool OwnSourceCanExile(const GameState& s, const Permanent& src, const Permanent& b, int me)
{
    return FadeExileTargetLegal(s, b, me) && !ProtectedFromSource(b, src.card.m_color_mask, /*is_spell=*/false);
}
}   // namespace

// EE fix F4 (D3; see Blocking.h "THE LOOP AS THE ATTACKER'S ANSWER").
bool AnswerLoopOn()
{
    static const bool env = EnvOn("MTG_EE_ANSWER_LOOP", true);   // DEFAULT ON (a model correction + a menu option)
    return heurarm::Flag(heurarm::EE_ANSWER_LOOP, env);
}

bool OwnWaveLoopLegal(const GameState& s, int me)
{
    if (!s.deck_has_wave_opal_sweep) { return false; }
    bool opal = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; break; }
    }
    if (!opal) { return false; }
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& w = s.battlefield[static_cast<std::size_t>(i)];
        if (w.controller_index != me || w.def_absent || w.fade_counters < 1) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(w.card);
        if (d == nullptr || !d->params.fade_exile_target_creature || ActivationBlockedPerm(s, w)) { continue; }
        std::vector<int> en;
        if (WaveSelfTargetEnablers(s, me, i, en) && w.fade_counters >= static_cast<int>(en.size()) + 1) { return true; }
    }
    return false;
}

bool LoopWouldBlinkUnblockedAttacker(const GameState& s, const std::vector<int>& atk_idx,
                                     const std::vector<std::vector<int>>& rows)
{
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        if (k < rows.size() && !rows[k].empty()) { continue; }
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        if (a.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(a.card);
        if (d != nullptr && (d->params.fade_exile_target_creature || d->params.grants_other_enchantments_shroud))
        { return true; }
    }
    return false;
}

AttackerAnswerModelScope::AttackerAnswerModelScope() { ++t_answer_model; }
AttackerAnswerModelScope::~AttackerAnswerModelScope() { --t_answer_model; }
bool AttackerAnswerModelled() { return t_answer_model > 0; }

std::vector<OwnExile> SistersBlockAnswer(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan)
{
    std::vector<OwnExile> out;
    if (atk_idx.empty() || !s.duel_hex_search || plan.by_atk.size() != atk_idx.size()) { return out; }
    const int me = s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    if (me != s.active_player_index) { return out; }   // the payer's mana is the active player's (AvailableManaPool)
    std::vector<std::size_t> sis;   // attacking Sisters (atk_idx order), most valuable first
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        const CardDefinition* d = DefOf(a);
        if (d != nullptr && d->params.exile_combat_partner_cost.has_value() && !plan.by_atk[k].empty()) { sis.push_back(k); }
    }
    if (sis.empty()) { return out; }
    std::stable_sort(sis.begin(), sis.end(), [&](std::size_t x, std::size_t y)
    {
        return ValueOf(s, s.battlefield[static_cast<std::size_t>(atk_idx[x])])
             > ValueOf(s, s.battlefield[static_cast<std::size_t>(atk_idx[y])]);
    });
    const ManaPool avail = AvailableManaPool(s);
    ManaCost acc;
    for (const std::size_t k : sis)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        const ManaCost one = EffectiveActivationCost(s, me, a.card, *DefOf(a)->params.exile_combat_partner_cost);
        std::vector<int> live;
        for (int num : plan.by_atk[k])
        {
            const int bi = FindByNumber(s, num);
            if (bi >= 0 && SistersExileTargetable(s, me, a.card.m_color_mask, s.battlefield[static_cast<std::size_t>(bi)]))
            { live.push_back(num); }
        }
        std::stable_sort(live.begin(), live.end(), [&](int x, int y)
        {
            return ValueOf(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, x))])
                 > ValueOf(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, y))]);
        });
        for (int num : live)
        {
            ManaCost next = acc;
            next.generic += one.generic; next.white += one.white; next.blue += one.blue; next.black += one.black;
            next.red += one.red; next.green += one.green; next.colorless += one.colorless;
            if (!avail.CanPay(next)) { break; }
            acc = next;
            out.push_back(OwnExile{ a.card.m_number, num });
        }
    }
    return out;
}

int OwnFadeExileCapacity(const GameState& s, int me)
{
    if (!s.duel_hex_search) { return 0; }
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (IsOwnFadeSource(p, me)) { n += p.fade_counters; } }
    return n;
}

BlockAnswer AttackerBlockAnswer(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan,
                                const std::vector<int>* only)
{
    BlockAnswer out;
    if (atk_idx.empty() || !s.duel_hex_search || plan.by_atk.size() != atk_idx.size()) { return out; }
    const int me = s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    // The sources and their counters (spent as the picks are made: the most-charged pays first).
    std::vector<std::pair<int, int>> src;   // (battlefield index, counters left)
    int cap = 0;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (!IsOwnFadeSource(p, me)) { continue; }
        src.emplace_back(i, p.fade_counters);
        cap += p.fade_counters;
    }
    if (cap <= 0) { return out; }
    // Attackers most valuable first (the rule's value), battlefield order on ties.
    std::vector<std::size_t> order(atk_idx.size());
    for (std::size_t k = 0; k < order.size(); ++k) { order[k] = k; }
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
    {
        return ValueOf(s, s.battlefield[static_cast<std::size_t>(atk_idx[a])])
             > ValueOf(s, s.battlefield[static_cast<std::size_t>(atk_idx[b])]);
    });
    std::vector<int> taken;   // blockers already exiled (a blocker blocks one attacker, but stay safe)
    for (const std::size_t k : order)
    {
        if (cap <= 0) { break; }
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        if (only != nullptr && std::find(only->begin(), only->end(), a.card.m_number) == only->end()) { continue; }
        std::vector<int> live;
        for (int num : plan.by_atk[k])
        {
            if (FindByNumber(s, num) >= 0 && std::find(taken.begin(), taken.end(), num) == taken.end())
            { live.push_back(num); }
        }
        if (live.empty() || !ResolveBlock(s, a, live).a_dies) { continue; }
        // The exilable blockers (any source can target them: the sources share the attacker's controller; colours
        // could differ, so "any source").
        std::vector<int> ex;
        for (int num : live)
        {
            const Permanent& b = s.battlefield[static_cast<std::size_t>(FindByNumber(s, num))];
            bool ok = false;
            for (const auto& [si, left] : src)
            { if (left > 0 && OwnSourceCanExile(s, s.battlefield[static_cast<std::size_t>(si)], b, me)) { ok = true; break; } }
            if (ok) { ex.push_back(num); }
        }
        if (ex.empty() || ex.size() > 12) { continue; }   // > 12 exilable blockers on one attacker: not tried (stated)
        // The fewest exiles that save it; ties: the most valuable exiled.
        unsigned best = 0;
        int best_n = INT_MAX, best_v = -1;
        for (unsigned m = 1; m < (1u << ex.size()); ++m)
        {
            int n = 0;
            for (unsigned b = m; b != 0; b &= b - 1) { ++n; }
            if (n > cap || n > best_n) { continue; }
            std::vector<int> rest;
            int v = 0;
            for (int num : live)
            {
                const auto it = std::find(ex.begin(), ex.end(), num);
                if (it != ex.end() && (m & (1u << static_cast<unsigned>(it - ex.begin()))) != 0)
                { v += ValueOf(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, num))]); continue; }
                rest.push_back(num);
            }
            if (!rest.empty() && ResolveBlock(s, a, rest).a_dies) { continue; }
            if (n < best_n || v > best_v) { best = m; best_n = n; best_v = v; }
        }
        if (best == 0) { continue; }
        for (std::size_t j = 0; j < ex.size(); ++j)
        {
            if ((best & (1u << j)) == 0) { continue; }
            const Permanent& b = s.battlefield[static_cast<std::size_t>(FindByNumber(s, ex[j]))];
            int pick = -1;
            for (std::size_t q = 0; q < src.size(); ++q)
            {
                if (src[q].second <= 0) { continue; }
                if (!OwnSourceCanExile(s, s.battlefield[static_cast<std::size_t>(src[q].first)], b, me)) { continue; }
                if (pick < 0 || src[q].second > src[static_cast<std::size_t>(pick)].second) { pick = static_cast<int>(q); }
            }
            if (pick < 0) { continue; }   // unreachable: ex holds only blockers some source with counters can target
            --src[static_cast<std::size_t>(pick)].second;
            --cap;
            out.exiles.push_back(OwnExile{ s.battlefield[static_cast<std::size_t>(src[static_cast<std::size_t>(pick)].first)]
                                               .card.m_number, ex[j] });
            taken.push_back(ex[j]);
        }
        out.saved.push_back(a.card.m_number);
    }
    return out;
}

// THE CREATURES AN ATTACKER TAKES WITH IT (set6 review C3, CEN__Merfolk__EE__00 seq 44): how many of its controller's
// OTHER creatures stop being creatures when it leaves the battlefield -- a type-static source (Opalescence animating our
// other enchantments, Enchanted Evening under an Opalescence) re-typed away on a board copy (RefreshTypeStatics). 0 for
// every attacker without such a static (no copy is made). The EE 4/4 Opalescence that "traded" with Silvergill Adept
// also turned the second Opalescence back into a plain enchantment, leaving EE with no creature at all: a two-for-one.
static int CreaturesLostWithIt(const GameState& s, int ai)
{
    const Permanent& a = s.battlefield[static_cast<std::size_t>(ai)];
    if (a.def_absent) { return 0; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(a.card);
    if (d == nullptr
        || (!d->params.static_animate_other_nonaura_enchantments_mv && !d->params.static_all_permanents_enchantments))
    { return 0; }
    const int me = a.controller_index;
    auto own_creatures = [&](const GameState& g, int skip) {
        int n = 0;
        for (int i = 0; i < static_cast<int>(g.battlefield.size()); ++i)
        {
            const Permanent& p = g.battlefield[static_cast<std::size_t>(i)];
            if (i != skip && p.controller_index == me && p.card.IsCreature() && LethalToughness(p, g) > 0) { ++n; }
        }
        return n;
    };
    const int before = own_creatures(s, ai);
    GameState g = s;
    g.battlefield.erase(g.battlefield.begin() + ai);
    RefreshTypeStatics(g);
    return std::max(0, before - own_creatures(g, -1));
}

static bool TradeCascadeOn()
{
    static const bool env = EnvOn("MTG_CTRL_TRADE_CASCADE", true);   // DEFAULT ON (set6 review C3); =0 -> Q3 as was
    return heurarm::Flag(heurarm::CTRL_TRADE_CASCADE, env);
}

std::vector<int> RuleKills(const GameState& s, const std::vector<int>& atk_idx)
{
    const FactMemoScope fact_memo(s);   // BlockingMemo.h: `s` is read-only here
    std::vector<int> out;
    if (atk_idx.empty()) { return out; }
    const Plan plan = RulePlan(s, atk_idx);
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const std::vector<int>& bl = plan.by_atk[k];
        if (bl.empty()) { continue; }
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        bool killed = false;
        if (bl.size() == 1 && !HasLure(s, a))
        {
            // One blocker: a threat only when it kills and survives. A single trade (both die) is not dying "for
            // nothing" -- the hold-back's rule since 5.6.1 step 4, kept by Q3.
            const int bi = FindByNumber(s, bl[0]);
            if (bi >= 0)
            {
                const Duel d = OneOnOne(s, s.battlefield[static_cast<std::size_t>(bi)], a);
                killed = d.a_dies && !d.b_dies;
                // ...unless the attacker's death costs us more creatures than the one blocker it takes (C3).
                if (d.a_dies && d.b_dies && TradeCascadeOn() && CreaturesLostWithIt(s, atk_idx[k]) > 0) { killed = true; }
            }
        }
        else { killed = ResolveBlock(s, a, bl).a_dies; }   // a gang the rule declares (its value gate decided), a lure
        if (killed) { out.push_back(a.card.m_number); }
    }
    // DUEL (USER 2026-12-24): a killed attacker whose blockers the attacker's own fade-exile sources can exile in the
    // declare-blockers step (AttackerBlockAnswer, sharing the counters among the killed attackers) is not threatened.
    // An untargetable blocker (hexproof, shroud) still counts. Inert outside a duel side's state.
    // Gorgons (Sisters of Stone Death): a killed attacking Sisters whose every blocker its own {B}{G} exile answer takes
    // (SistersBlockAnswer, the lookahead's fixed policy) is not threatened: it stays blocked and takes no damage.
    // Inert unless an attacking Sisters is blocked on a duel side's state.
    if (!out.empty() && s.duel_hex_search)
    {
        const std::vector<OwnExile> sx = SistersBlockAnswer(s, atk_idx, plan);
        for (std::size_t k = 0; k < atk_idx.size() && !sx.empty(); ++k)
        {
            const int an = s.battlefield[static_cast<std::size_t>(atk_idx[k])].card.m_number;
            if (std::find(out.begin(), out.end(), an) == out.end()) { continue; }
            bool all = true;
            for (int num : plan.by_atk[k])
            {
                if (FindByNumber(s, num) < 0) { continue; }
                bool hit = false;
                for (const OwnExile& e : sx) { if (e.source == an && e.target == num) { hit = true; break; } }
                if (!hit) { all = false; break; }
            }
            if (all) { out.erase(std::remove(out.begin(), out.end(), an), out.end()); }
        }
    }
    if (!out.empty() && OwnFadeExileCapacity(s, s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index) > 0)
    {
        const BlockAnswer ans = AttackerBlockAnswer(s, atk_idx, plan, &out);
        if (!ans.saved.empty())
        {
            out.erase(std::remove_if(out.begin(), out.end(), [&](int n)
                      { return std::find(ans.saved.begin(), ans.saved.end(), n) != ans.saved.end(); }), out.end());
        }
    }
    return out;
}

bool Threatened(const GameState& s, const Permanent& attacker)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        if (&s.battlefield[static_cast<std::size_t>(i)] != &attacker) { continue; }
        return !RuleKills(s, { i }).empty();
    }
    return false;
}

ClockProjection ProjectAttack(const GameState& s, int me, const std::vector<int>& attackers)
{
    GameState g = s;
    return ProjectFrom(g, me, attackers, /*triggered=*/false);
}

// TeamHeld's decision for a given candidate list (battlefield indices of `me`'s would-attack creatures; `forced` = the
// card numbers among them that always attack). Shared by TeamHeld (its candidates from the provider oracle, cached per
// board) and TeamHeldAmong (the duel lookahead's opponent attack, s8fix-leaf item 1). Moved here unchanged.
static std::vector<int> TeamHeldCore(const GameState& s, int me, const std::vector<int>& cand_idx,
                                     const std::vector<int>& forced)
{
    std::vector<int> held;
    {
        GameState g = s;
        // The declare-attackers triggers as if every candidate attacks (battle cry, Piledriver, tokens joining).
        std::vector<int> atk_idx = cand_idx;
        std::vector<int> eoc;
        ApplyAttackTriggers(g, me, atk_idx, &eoc);
        // THREATENED (Q3, USER defaults 2026-12-04): the candidates the defender's ONE RulePlan declaration against
        // this whole projected attack kills. A blocker is spent once, so a pool of k blockers no longer threatens
        // every attacker it could kill one at a time (the old per-attacker test: 35 of Stuffy's 73 threatened
        // attackers went unblocked when they came in).
        std::vector<int> threatened;
        {
            const std::vector<int> kills = RuleKills(g, atk_idx);
            for (int i : cand_idx)
            {
                const int num = g.battlefield[static_cast<std::size_t>(i)].card.m_number;
                if (std::find(forced.begin(), forced.end(), num) != forced.end()) { continue; }
                if (std::find(kills.begin(), kills.end(), num) != kills.end()) { threatened.push_back(num); }
            }
        }
        if (!threatened.empty())
        {
            GameState g0 = g;
            // MTG_CTRL_CLOCK_SWINGS: how many attacking turns the kill may take regardless of attrition (the horizon
            // grows to match). Default 3 (Q6 of the USER defaults 2026-12-04: the validation sweep's measured
            // recommendation; the USER's "more than 2 turns usually" read as a typical bound, which 3 swings still
            // bounds). Was 2 through v4.
            static const int s_swings = EnvInt("MTG_CTRL_CLOCK_SWINGS", 3);
            const ClockProjection pr = ProjectFrom(g, me, NumbersOf(g, atk_idx), /*triggered=*/true, eoc,
                                                   std::max(kClockHorizon, s_swings));
            const bool pays = pr.kill >= 0 && (pr.kill <= s_swings - 1 || pr.light);
            if (!pays)
            {
                held = threatened;
                // Holding some attackers removes their part of the attack triggers (Dire Fleet Captain's +1/+1 per
                // other attacking Pirate, battle cry): a candidate that was safe in the full attack may be threatened
                // in the smaller one, so it stays home too (to a fixpoint). Pirates gi 22: the Captain, 5/5 beside
                // two Pirates, swung alone as a 2/2 into a 5/5 and died.
                for (std::size_t round = 0; round < cand_idx.size(); ++round)
                {
                    std::vector<int> rest;
                    for (int i : cand_idx)
                    {
                        const int num = s.battlefield[static_cast<std::size_t>(i)].card.m_number;
                        if (std::find(held.begin(), held.end(), num) == held.end()) { rest.push_back(i); }
                    }
                    if (rest.empty()) { break; }
                    GameState g2 = s;
                    std::vector<int> ridx = rest;
                    ApplyAttackTriggers(g2, me, ridx, nullptr);
                    bool grew = false;
                    const std::vector<int> kills = RuleKills(g2, ridx);   // the rule's declaration vs the smaller attack
                    for (int i : rest)
                    {
                        const int num = g2.battlefield[static_cast<std::size_t>(i)].card.m_number;
                        if (std::find(forced.begin(), forced.end(), num) != forced.end()) { continue; }
                        if (std::find(kills.begin(), kills.end(), num) != kills.end()) { held.push_back(num); grew = true; }
                    }
                    if (!grew) { break; }
                }
            }
            // MTG_CTRL_HOLD_TRACE (diagnostic only, real game only): the decision and its projection.
            static const bool s_trace = EnvOn("MTG_CTRL_HOLD_TRACE");
            if (s_trace && ctrlinject::IsRealGame(s))
            {
                std::string line = "[ctrl-hold] T" + std::to_string(s.turn_number) + " life "
                    + std::to_string(s.players[static_cast<std::size_t>(1 - me)].life) + " cands";
                for (int i : cand_idx)
                {
                    const Permanent& p = g0.battlefield[static_cast<std::size_t>(i)];
                    line += " " + p.card.m_name.str() + "(" + std::to_string(CombatPowerOf(p, g0)) + "/"
                          + std::to_string(LethalToughness(p, g0)) + ")";
                }
                line += " | threatened " + std::to_string(threatened.size()) + " | proj";
                for (std::size_t t2 = 0; t2 < pr.through.size(); ++t2)
                {
                    line += " [" + std::to_string(pr.sent[t2]) + " sent, " + std::to_string(pr.lost[t2]) + " lost, "
                          + std::to_string(pr.through[t2]) + " thr, life " + std::to_string(pr.life[t2]) + "]";
                }
                line += " kill " + std::to_string(pr.kill) + (pr.light ? " light" : " heavy") + (pays ? " ATTACK" : " HOLD");
                std::fprintf(stderr, "%s\n", line.c_str());
            }
        }
    }
    return held;
}

std::vector<int> TeamHeld(const GameState& s, int me, const AttackOracle& oracle)
{
    std::vector<long long> key = TeamKey(s, me);
    if (t_team.valid && t_team.key == key) { return t_team.held; }
    // The candidates: what the provider would attack with were this rule absent; always-attackers are never held.
    std::vector<int> cand_nums, cand_idx, forced;
    {
        HoldSuppress hs;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
            if (p.controller_index != me || !CanAttackFull(p, s.battlefield, me)) { continue; }
            if (!oracle.would_attack || !oracle.would_attack(p)) { continue; }
            cand_nums.push_back(p.card.m_number);
            cand_idx.push_back(i);
            if (oracle.always_attacks && oracle.always_attacks(p)) { forced.push_back(p.card.m_number); }
        }
    }
    std::vector<int> held;
    if (!cand_idx.empty()) { held = TeamHeldCore(s, me, cand_idx, forced); }
    t_team.valid = true;
    t_team.key.swap(key);
    t_team.held = held;
    return held;
}

std::vector<int> TeamHeldAmong(const GameState& s, int me, const std::vector<int>& cand_idx,
                               const std::vector<int>& forced)
{
    if (cand_idx.empty() || !BlockingOn(s) || DefenderPolicy(s) == Policy::None) { return {}; }
    return TeamHeldCore(s, me, cand_idx, forced);
}

bool HoldBackAttacker(const GameState& s, const Permanent& attacker, const AttackOracle& oracle)
{
    if (!BlockingOn(s) || AttackAll(s) || DefenderPolicy(s) == Policy::None) { return false; }
    if (AttackOldRule(s)) { return HoldBackAttackerOld(s, attacker); }
    // Held only if threatened on the board as it is or with the attack's self-pumps; the cheap one-attacker test
    // first (a creature no blocker can kill is never held -- the common case, no projection).
    if (oracle.always_attacks && oracle.always_attacks(attacker)) { return false; }
    // The attack-trigger self-pumps only add power / toughness, so they can only make an attacker HARDER TO KILL: one
    // that no legal blocker, and no gang of up to kGangMaxBlockers, can kill on the board as it is is never held (the
    // common case, no projection). The gang half is asked UNGATED here: the value gate is not monotone in a pump (+1
    // power raises the attacker's value without killing one more blocker), so the gated answer could flip to
    // threatened after the pumps; "a gang can kill it at all" cannot.
    // set7 fix (burn group item 4; MTG_DUEL_VIAL_AMBUSH, DEFAULT OFF): the defender's untapped Aether Vial is a blocker
    // the board does not show yet (dueldef::AddVialAmbushBlockers). The threat test reads a copy of the board with one
    // phantom blocker per such Vial; `attacker` is found in it by card number.
    if (s.duel_hex_search && dueldef::VialAmbushOn())
    {
        GameState g = s;
        if (dueldef::AddVialAmbushBlockers(g, 1 - attacker.controller_index))
        {
            const Permanent* ga = nullptr;
            for (const Permanent& q : g.battlefield) { if (q.card.m_number == attacker.card.m_number) { ga = &q; break; } }
            if (ga == nullptr || !MayDieToABlock(g, *ga)) { return false; }
            const std::vector<int> held = TeamHeld(g, attacker.controller_index, oracle);
            return std::find(held.begin(), held.end(), attacker.card.m_number) != held.end();
        }
    }
    if (!MayDieToABlock(s, attacker)) { return false; }
    const std::vector<int> held = TeamHeld(s, attacker.controller_index, oracle);
    return std::find(held.begin(), held.end(), attacker.card.m_number) != held.end();
}

std::vector<int> RealGameAttackDeclaration(const GameState& s, const std::vector<int>& natural_idx,
                                           const std::vector<int>& declared_idx)
{
    if (!ctrlinject::IsRealGame(s)) { return declared_idx; }
    std::vector<int> cands;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        if (std::find(natural_idx.begin(), natural_idx.end(), i) != natural_idx.end()
            || std::find(declared_idx.begin(), declared_idx.end(), i) != declared_idx.end())
        { cands.push_back(i); }
    }
    long long rule_mask = 0, threat_mask = 0;
    std::vector<std::string> cdesc;
    const std::vector<int> kills = RuleKills(s, cands);   // the threat test (Q3): the rule's one declaration vs them all
    for (std::size_t c = 0; c < cands.size(); ++c)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(cands[c])];
        const bool declared = std::find(declared_idx.begin(), declared_idx.end(), cands[c]) != declared_idx.end();
        const bool thr = std::find(kills.begin(), kills.end(), p.card.m_number) != kills.end() || !declared;
        if (c < 62)
        {
            if (!declared) { rule_mask |= 1LL << c; }
            if (thr) { threat_mask |= 1LL << c; }
        }
        cdesc.push_back(std::to_string(p.card.m_number) + "|" + p.card.m_name.str() + "|" + (thr ? "1" : "0"));
    }
    const int pin = ctrlinject::AttackPin(s);
    std::vector<int> out = declared_idx;
    if (pin >= 0)
    {
        out.clear();
        for (std::size_t c = 0; c < cands.size(); ++c)
        { if (c >= 62 || (pin & (1LL << c)) == 0) { out.push_back(cands[c]); } }
    }
    std::vector<std::string> ddesc;
    for (int i : out) { ddesc.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_name.str()); }
    ctrlinject::LogAttack(s, cdesc, rule_mask, threat_mask, pin, ddesc);
    return out;
}

Split AssignAttackerDamage(const GameState& s, const Permanent& attacker, int power, bool blocked,
                           const std::vector<int>& blockers)
{
    Split out;
    if (power <= 0) { return out; }
    const bool trample = HasTrample(attacker, s);
    if (!blocked) { out.to_player = power; return out; }
    if (blockers.empty())
    {
        if (trample) { out.to_player = power; }   // CR 702.19e
        return out;                               // CR 509.1h: no damage
    }
    const bool deathtouch = KillsByDamage(s, attacker);   // deathtouch, Stinkweed Imp, Ice-Fang Coatl
    struct Need { int num; int need; std::size_t order; };
    std::vector<Need> needs;
    for (std::size_t j = 0; j < blockers.size(); ++j)
    {
        const int bi = FindByNumber(s, blockers[j]);
        if (bi < 0) { continue; }
        const Permanent& b = s.battlefield[static_cast<std::size_t>(bi)];
        const int lethal = deathtouch ? 1 : std::max(0, LethalToughness(b, s) - b.damage);
        needs.push_back({ blockers[j], lethal, j });
    }
    std::stable_sort(needs.begin(), needs.end(), [](const Need& x, const Need& y) { return x.need < y.need; });
    int left = power;
    int first_short = -1;   // the first blocker the lethal pass could not finish
    for (std::size_t j = 0; j < needs.size(); ++j)
    {
        const int give = std::min(left, needs[j].need);
        if (give > 0) { out.to_blockers.push_back({ needs[j].num, give }); }
        if (give < needs[j].need && first_short < 0) { first_short = static_cast<int>(j); }
        left -= give;
    }
    if (left > 0)
    {
        if (trample) { out.to_player = left; }
        else
        {
            const int target = needs[static_cast<std::size_t>(first_short >= 0 ? first_short
                                                                               : static_cast<int>(needs.size()) - 1)].num;
            bool merged = false;
            for (auto& [num, amt] : out.to_blockers) { if (num == target) { amt += left; merged = true; } }
            if (!merged) { out.to_blockers.push_back({ target, left }); }
        }
    }
    return out;
}

int ApplyCombatCreatureDamage(GameState& s, const std::vector<CreatureHit>& hits_in)
{
    if (hits_in.empty()) { return 0; }
    // PROTECTION (CR 702.16e): damage from a source with a quality the recipient has protection from is prevented (and so
    // never counts as deathtouch damage). Tourach, Dread Cantor blocking a white creature takes none of its damage. A
    // filtered copy only when some hit is prevented (every other combat reads `hits_in` itself).
    std::vector<CreatureHit> live;
    bool prevented = false;
    for (std::size_t k = 0; k < hits_in.size(); ++k)
    {
        const CreatureHit& h = hits_in[k];
        const int i = h.amount > 0 ? FindByNumber(s, h.to_number) : -1;
        const bool prot = i >= 0
            && ProtectedFromSource(s.battlefield[static_cast<std::size_t>(i)], h.source.m_color_mask, /*is_spell=*/false);
        if (prot && !prevented)
        {
            live.assign(hits_in.begin(), hits_in.begin() + static_cast<std::ptrdiff_t>(k));
            prevented = true;
        }
        if (!prot && prevented) { live.push_back(h); }
    }
    const std::vector<CreatureHit>& hits = prevented ? live : hits_in;
    int deaths = 0;
    // A creature a replacement may save (a regeneration shield, umbra armor) is held
    // indestructible while the damage lands: the reflector path's damage event runs its own state-based actions, and the
    // replacements are applied below, before this step's SBA (SaveFromCombatDeath). The keyword audit, 2026-12-04.
    std::vector<int> shielded;
    for (const CreatureHit& h : hits)
    {
        if (h.amount <= 0 || std::find(shielded.begin(), shielded.end(), h.to_number) != shielded.end()) { continue; }
        const int i = FindByNumber(s, h.to_number);
        if (i < 0) { continue; }
        Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
        if (IsIndestructible(s, q)) { continue; }   // the reflector's SBA reads the live test itself
        // P9: a regeneration shield already up (RegenShieldUp) is a replacement too; SbaKillDeadCreatures uses it.
        if (UmbraArmorOn(s, q) == 0 && !RegenerationFor(s, q).found && !RegenShieldUp(q)) { continue; }
        q.temp_indestructible = true;
        shielded.push_back(h.to_number);
    }
    if (s.reflect_armed)
    {
        // A reflector deck (Stuffy Doll, Boros Reckoner, Screaming Nemesis, Mogg Maniac, Spiteful Sliver): ONE damage
        // event through the shared pipeline, so "whenever this is dealt damage" triggers as the rules say.
        dmgrx::Batch b;
        for (const CreatureHit& h : hits)
        {
            if (h.amount <= 0) { continue; }
            b.src.push_back(dmgrx::SourceRef{ h.source, h.source_controller, true });
            b.hits.push_back(dmgrx::DmgAssign{ static_cast<int>(b.src.size()) - 1, dmgrx::Recipient{ false, h.to_number },
                                        h.amount, true, false });
        }
        if (!b.hits.empty()) { deaths += dmgrx::DealDamageBatch(s, b).deaths; }
    }
    else
    {
        for (const CreatureHit& h : hits)
        {
            if (h.amount <= 0) { continue; }
            const int i = FindByNumber(s, h.to_number);
            if (i >= 0) { s.battlefield[static_cast<std::size_t>(i)].damage += h.amount; }
        }
    }
    // Deathtouch (CR 702.2b / 704.5h): any damage from a deathtouch source destroys -- as lethal damage, so an
    // indestructible creature survives it, exactly like the SBA's destroy.
    for (const CreatureHit& h : hits)
    {
        if (!h.deathtouch || h.amount <= 0) { continue; }
        const int i = FindByNumber(s, h.to_number);
        if (i < 0) { continue; }
        Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
        q.damage = std::max(q.damage, std::max(1, LethalToughness(q, s)));
    }
    for (int num : shielded)
    {
        const int i = FindByNumber(s, num);
        if (i >= 0) { s.battlefield[static_cast<std::size_t>(i)].temp_indestructible = false; }
    }
    // The replacements that keep a creature alive (regeneration, umbra armor; SaveFromCombatDeath), then the SBA. An
    // indestructible creature (printed or a lord's grant) keeps its damage marked; the SBA's live test keeps it alive
    // and kills it at a later pass if its Exemplar dies in this one (CR 704.3).
    SaveFromCombatDeath(s);
    deaths += SbaKillDeadCreatures(s, "combat damage");
    return deaths;
}
}  // namespace ctrlblock
