// Blocking for control-mode replays -- see Blocking.h and docs/design/control-scoring-mode.md 5.6 / 5.6.1.
#include "Blocking.h"
#include "../cards/CardDatabase.h"
#include "../core/ControlInject.h"  // the block:R:i pin and the [ctrl-inject] block line (real game only)
#include "../core/SpellEffects.h"   // LethalToughness, CombatPowerOf, keyword helpers, SbaKillDeadCreatures, dmgrx
#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>

namespace ctrlblock
{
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
bool Unblockable(const GameState& s, const Permanent& attacker) { return UnblockableEv(s, attacker, EvasionOf(s, attacker)); }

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

std::uint16_t EvasionOf(const GameState& s, const Permanent& p)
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
        if (a.equipped_to == p.card.m_number && d->params.is_equipment) { ev |= d->params.equip_grants_evasion; }
        if (LordReaches(a, *d, p)) { ev |= d->params.lord_grants_evasion; }
    }
    // Jetmir's six-creature tier ("... have trample as long as you control six or more creatures").
    if ((ev & CardParams::kEvTrample) == 0 && CountAnthemGrantsKeyword(s, p.controller_index, "Trample", nullptr))
    { ev |= CardParams::kEvTrample; }
    return ev;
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

bool CanBlock(const GameState& s, const Permanent& blocker, const Permanent& attacker)
{
    if (!IsPotentialBlocker(blocker, 1 - attacker.controller_index)) { return false; }
    const std::uint16_t ev = EvasionOf(s, attacker);
    if (UnblockableEv(s, attacker, ev)) { return false; }
    if ((ev & CardParams::kEvFlying) != 0 && !HasFlying(blocker, s) && !HasReach(blocker, s)) { return false; }
    // "can't be blocked by creatures with power 2 or less" (Questing Beast, Brushfire Elemental).
    if ((ev & CardParams::kEvNoBlockPowerLE2) != 0 && CombatPowerOf(blocker, s) <= 2) { return false; }
    // "Creatures with power less than this creature's power can't block it" (Den Protector).
    if ((ev & CardParams::kEvNoBlockLesserPower) != 0 && CombatPowerOf(blocker, s) < CombatPowerOf(attacker, s))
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
    return true;
}

void ForcePlanForTest(const Plan* p) { t_forced = p; }

Plan DeclareBlocks(const GameState& s, const std::vector<int>& atk_idx)
{
    Plan plan;
    plan.by_atk.resize(atk_idx.size());
    if (t_forced != nullptr)
    {
        if (!LegalDeclaration(s, atk_idx, *t_forced))
        {
            std::fprintf(stderr, "ctrlblock: forced block plan is illegal for this combat\n");
            std::abort();
        }
        return *t_forced;
    }
    if (!BlockingOn(s)) { return plan; }
    // The installed real game: a clairvoyant pin, and the log line the driver reads (count = candidates to sweep).
    if (ctrlinject::IsRealGame(s))
    {
        int total = 0;
        const std::vector<Plan> cands = EnumerateDeclarations(s, atk_idx, kEnumerateCap, &total);
        const int pin = ctrlinject::BlockPin(s);
        int chosen = -1;
        if (pin >= 0 && pin < static_cast<int>(cands.size())) { plan = cands[static_cast<std::size_t>(pin)]; chosen = pin; }
        else if (DefenderPolicy(s) == Policy::Rule) { plan = RulePlan(s, atk_idx); }
        if (chosen < 0)
        {
            for (std::size_t i = 0; i < cands.size(); ++i)
            { if (cands[i].by_atk == plan.by_atk) { chosen = static_cast<int>(i); break; } }
        }
        ctrlinject::LogBlocks(s, static_cast<int>(cands.size()), total, chosen, pin, DescribePlan(s, atk_idx, plan));
        return plan;
    }
    if (DefenderPolicy(s) == Policy::Rule) { plan = RulePlan(s, atk_idx); }
    return plan;
}

// ---- step 3: the defender's rule and the enumeration ----------------------------------------------------------
namespace
{
int NeedToKill(const GameState& s, const Permanent& victim, bool source_deathtouch)
{
    if (victim.HasKeyword(Keyword::Indestructible)) { return INT_MAX; }
    if (source_deathtouch) { return 1; }
    return std::max(1, LethalToughness(victim, s) - victim.damage);
}

int ValueOf(const GameState& s, const Permanent& p)
{
    return std::max(0, CombatPowerOf(p, s)) + std::max(0, LethalToughness(p, s) - p.damage);
}

struct BlkInfo { int num; int value; };
}  // namespace

int UnblockedDamage(const GameState& s, const Permanent& attacker)
{
    return std::max(0, CombatPowerOf(attacker, s)) * (CreatureHasDoubleStrike(attacker, s) ? 2 : 1);
}

bool IsReflector(const GameState& s, const Permanent& attacker)
{
    if (!s.reflect_armed || attacker.def_absent) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(attacker.card);
    return d != nullptr && d->params.reflect_dealt_damage != decltype(d->params.reflect_dealt_damage)::None;
}

Duel OneOnOne(const GameState& s, const Permanent& blocker, const Permanent& attacker)
{
    Duel out;
    const int ap = std::max(0, CombatPowerOf(attacker, s));
    const int bp = std::max(0, CombatPowerOf(blocker, s));
    const bool a_ds = CreatureHasDoubleStrike(attacker, s), b_ds = CreatureHasDoubleStrike(blocker, s);
    const bool a_fs = a_ds || CreatureHasFirstStrike(attacker, s), b_fs = b_ds || CreatureHasFirstStrike(blocker, s);
    const bool trample = HasTrample(attacker, s);
    const int b_need = NeedToKill(s, blocker, CreatureHasDeathtouch(attacker, s));
    const int a_need = NeedToKill(s, attacker, CreatureHasDeathtouch(blocker, s));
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
        if (b_in) { to_a = bp; }
        on_b += to_b;
        on_a += to_a;
        out.to_player += to_p;
        out.b_dealt += to_a;
        if (b_need != INT_MAX && on_b >= b_need) { out.b_dies = true; }
        if (a_need != INT_MAX && on_a >= a_need) { out.a_dies = true; }
    }
    (void)total;
    out.stopped = std::max(0, UnblockedDamage(s, attacker) - out.to_player);
    return out;
}

Plan RulePlan(const GameState& s, const std::vector<int>& atk_idx)
{
    Plan plan;
    plan.by_atk.resize(atk_idx.size());
    if (atk_idx.empty()) { return plan; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    std::vector<BlkInfo> blk;
    for (const Permanent& p : s.battlefield)
    {
        if (IsPotentialBlocker(p, defender)) { blk.push_back({ p.card.m_number, ValueOf(s, p) }); }
    }
    if (blk.empty()) { return plan; }
    std::stable_sort(blk.begin(), blk.end(), [](const BlkInfo& x, const BlkInfo& y) { return x.value < y.value; });
    const std::size_t na = atk_idx.size();
    std::vector<int> aval(na), dmg(na);
    std::vector<char> menace(na), blockable(na);
    for (std::size_t k = 0; k < na; ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        aval[k] = ValueOf(s, a);
        dmg[k] = UnblockedDamage(s, a);
        menace[k] = HasMenace(a, s) ? 1 : 0;
        blockable[k] = (Unblockable(s, a) || (menace[k] && MaxOneBlocker(s, a))) ? 0 : 1;
    }
    std::vector<std::size_t> by_value(na);
    for (std::size_t k = 0; k < na; ++k) { by_value[k] = k; }
    std::stable_sort(by_value.begin(), by_value.end(), [&](std::size_t x, std::size_t y) { return aval[x] > aval[y]; });
    std::vector<char> used(blk.size(), 0);
    auto bperm = [&](std::size_t j) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(FindByNumber(s, blk[j].num))]; };
    auto aperm = [&](std::size_t k) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(atk_idx[k])]; };
    auto open = [&](std::size_t k) { return blockable[k] && plan.by_atk[k].empty(); };
    // 1. free kills; 2. even-or-better trades.
    for (int pass = 0; pass < 2; ++pass)
    {
        for (std::size_t k : by_value)
        {
            if (!open(k) || menace[k]) { continue; }
            for (std::size_t j = 0; j < blk.size(); ++j)
            {
                if (used[j] || !CanBlock(s, bperm(j), aperm(k))) { continue; }
                const Duel d = OneOnOne(s, bperm(j), aperm(k));
                if (!d.a_dies) { continue; }
                if (pass == 0 && d.b_dies) { continue; }
                if (pass == 1 && (!d.b_dies || blk[j].value > aval[k])) { continue; }
                if (IsReflector(s, aperm(k)) && d.b_dealt > d.stopped) { continue; }
                plan.by_atk[k].push_back(blk[j].num);
                used[j] = 1;
                break;
            }
        }
    }
    // 3. walls soak where they stop the most.
    for (std::size_t j = 0; j < blk.size(); ++j)
    {
        if (used[j]) { continue; }
        int best = -1, best_stop = 0;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (!open(k) || menace[k] || !CanBlock(s, bperm(j), aperm(k))) { continue; }
            const Duel d = OneOnOne(s, bperm(j), aperm(k));
            if (d.b_dies) { continue; }
            const int net = d.stopped - (IsReflector(s, aperm(k)) ? d.b_dealt : 0);
            if (net > best_stop) { best_stop = net; best = static_cast<int>(k); }
        }
        if (best >= 0) { plan.by_atk[static_cast<std::size_t>(best)].push_back(blk[j].num); used[j] = 1; }
    }
    // 4. chump only while the damage still coming is lethal.
    const int life = s.players[defender].life;
    auto incoming = [&]() {
        int t = 0;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (plan.by_atk[k].empty()) { t += dmg[k]; continue; }
            if (plan.by_atk[k].size() == 1)
            { t += OneOnOne(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, plan.by_atk[k][0]))], aperm(k)).to_player; }
            else if (HasTrample(aperm(k), s))
            {
                int need = 0;
                for (int num : plan.by_atk[k])
                { need += NeedToKill(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, num))], CreatureHasDeathtouch(aperm(k), s)); }
                t += std::max(0, dmg[k] - need);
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
            for (std::size_t j = 0; j < blk.size(); ++j)
            { if (!used[j] && CanBlock(s, bperm(j), aperm(k))) { js.push_back(j); } }
            if (js.empty() || (menace[k] && js.size() < 2)) { continue; }
            int stop = 0;
            std::vector<std::size_t> pick;
            if (!menace[k])
            {
                // the cheapest blocker that stops the most of this attacker
                for (std::size_t j : js)
                {
                    const int st = OneOnOne(s, bperm(j), aperm(k)).stopped;
                    if (st > stop) { stop = st; pick = { j }; }
                }
            }
            else
            {
                pick = { js[0], js[1] };   // the two cheapest
                int need = 0;
                for (std::size_t j : pick) { need += NeedToKill(s, bperm(j), CreatureHasDeathtouch(aperm(k), s)); }
                stop = HasTrample(aperm(k), s) ? std::min(dmg[k], need) : dmg[k];
            }
            if (stop > best_stop) { best_stop = stop; best_k = static_cast<int>(k); best_js = pick; }
        }
        if (best_k < 0) { break; }
        for (std::size_t j : best_js) { plan.by_atk[static_cast<std::size_t>(best_k)].push_back(blk[j].num); used[j] = 1; }
    }
    return plan;
}

std::vector<Plan> EnumerateDeclarations(const GameState& s, const std::vector<int>& atk_idx, int cap, int* total)
{
    std::vector<Plan> out;
    if (total != nullptr) { *total = 0; }
    Plan none;
    none.by_atk.resize(atk_idx.size());
    if (atk_idx.empty()) { if (total != nullptr) { *total = 1; } out.push_back(none); return out; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    struct B { int num; std::vector<int> opts; int group; };
    std::vector<B> bl;
    for (const Permanent& p : s.battlefield)
    {
        if (!IsPotentialBlocker(p, defender)) { continue; }
        B b{ p.card.m_number, { -1 }, -1 };
        for (std::size_t k = 0; k < atk_idx.size(); ++k)
        { if (CanBlock(s, p, s.battlefield[static_cast<std::size_t>(atk_idx[k])])) { b.opts.push_back(static_cast<int>(k)); } }
        if (b.opts.size() == 1) { continue; }   // blocks nothing
        // the symmetry group: an earlier identical blocker (same name, P/T, damage, keywords, same options)
        for (std::size_t q = bl.size(); q-- > 0;)   // the latest identical one: a chain keeps every pair ordered
        {
            const Permanent& o = s.battlefield[static_cast<std::size_t>(FindByNumber(s, bl[q].num))];
            if (o.card.m_name == p.card.m_name && o.card.m_power == p.card.m_power && o.card.m_toughness == p.card.m_toughness
                && o.damage == p.damage && o.card.m_keyword_mask == p.card.m_keyword_mask && bl[q].opts == b.opts
                && CombatPowerOf(o, s) == CombatPowerOf(p, s) && LethalToughness(o, s) == LethalToughness(p, s))
            { b.group = static_cast<int>(q); break; }
        }
        bl.push_back(std::move(b));
    }
    // Per-attacker declaration restrictions, once: every (blocker, attacker) pair in `opts` already passed CanBlock
    // and the odometer never uses a blocker twice, so a candidate is legal iff each attacker's blocker COUNT obeys
    // menace (none or two or more, CR 702.111b) and "can't be blocked by more than one creature" -- exactly
    // LegalDeclaration, without re-deriving the per-pair evasion for every candidate.
    std::vector<char> atk_menace(atk_idx.size()), atk_maxone(atk_idx.size());
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        atk_menace[k] = HasMenace(a, s) ? 1 : 0;
        atk_maxone[k] = MaxOneBlocker(s, a) ? 1 : 0;
    }
    auto count_legal = [&](const Plan& p) {
        for (std::size_t k = 0; k < p.by_atk.size(); ++k)
        {
            const std::size_t n = p.by_atk[k].size();
            if (n == 0) { continue; }
            if ((atk_menace[k] && n < 2) || (atk_maxone[k] && n > 1)) { return false; }
        }
        return true;
    };
    struct Cand { int nblk; Plan plan; };
    std::vector<Cand> all;
    std::vector<std::size_t> pos(bl.size(), 0);
    long long counted = 0;
    const long long kCountLimit = 1000000;
    const std::size_t kStoreLimit = 20000;
    for (;;)
    {
        bool canon = true;
        for (std::size_t j = 0; j < bl.size() && canon; ++j)
        { if (bl[j].group >= 0 && pos[j] < pos[static_cast<std::size_t>(bl[j].group)]) { canon = false; } }
        if (canon)
        {
            Plan p;
            p.by_atk.resize(atk_idx.size());
            int nb = 0;
            for (std::size_t j = 0; j < bl.size(); ++j)
            {
                const int k = bl[j].opts[pos[j]];
                if (k >= 0) { p.by_atk[static_cast<std::size_t>(k)].push_back(bl[j].num); ++nb; }
            }
            if (count_legal(p))
            {
                ++counted;
                if (all.size() < kStoreLimit) { all.push_back({ nb, std::move(p) }); }   // past it: counted only
            }
            if (counted >= kCountLimit) { break; }
        }
        std::size_t j = 0;
        while (j < bl.size() && ++pos[j] == bl[j].opts.size()) { pos[j] = 0; ++j; }
        if (j == bl.size()) { break; }
    }
    std::stable_sort(all.begin(), all.end(), [](const Cand& x, const Cand& y) { return x.nblk < y.nblk; });
    for (std::size_t i = 0; i < all.size() && static_cast<int>(out.size()) < cap; ++i) { out.push_back(std::move(all[i].plan)); }
    if (total != nullptr) { *total = static_cast<int>(counted); }
    return out;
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
bool HoldBackAttacker(const GameState& s, const Permanent& attacker)
{
    if (!BlockingOn(s) || AttackAll(s) || DefenderPolicy(s) == Policy::None) { return false; }
    const int me = attacker.controller_index;
    const int defender = 1 - me;
    auto killers_of = [&](const Permanent& a, std::vector<int>* out) {
        if (Unblockable(s, a)) { return false; }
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
    const bool deathtouch = CreatureHasDeathtouch(attacker, s);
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

int ApplyCombatCreatureDamage(GameState& s, const std::vector<CreatureHit>& hits)
{
    if (hits.empty()) { return 0; }
    int deaths = 0;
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
    deaths += SbaKillDeadCreatures(s, "combat damage");
    return deaths;
}
}  // namespace ctrlblock
