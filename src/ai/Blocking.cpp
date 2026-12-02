// Blocking for control-mode replays -- see Blocking.h and docs/design/control-scoring-mode.md 5.6 / 5.6.1.
#include "Blocking.h"
#include "../cards/CardDatabase.h"
#include "../core/SpellEffects.h"   // LethalToughness, CombatPowerOf, keyword helpers, SbaKillDeadCreatures, dmgrx
#include <algorithm>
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

// Unblockable outright, whatever the blocker (landwalk, protection from everything).
bool Unblockable(const GameState& s, const Permanent& attacker)
{
    const int defender = 1 - attacker.controller_index;
    if (attacker.card.HasKeyword(Keyword::Islandwalk) && DefenderHasLandType(s, defender, "Island", true))
    { return true; }
    if (attacker.card.HasKeyword(Keyword::Swampwalk) && DefenderHasLandType(s, defender, "Swamp", false))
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

bool HasFlying(const Permanent& p, const GameState& s) { (void)s; return p.card.HasKeyword(Keyword::Flying); }
bool HasReach(const Permanent& p, const GameState& s) { (void)s; return p.card.HasKeyword(Keyword::Reach); }
bool HasMenace(const Permanent& p, const GameState& s) { (void)s; return p.card.HasKeyword(Keyword::Menace); }
bool HasTrample(const Permanent& p, const GameState& s) { (void)s; return p.card.HasKeyword(Keyword::Trample); }

bool IsPotentialBlocker(const Permanent& p, int defender)
{
    return p.controller_index == defender && IsCreatureNow(p) && !p.tapped;
}

bool CanBlock(const GameState& s, const Permanent& blocker, const Permanent& attacker)
{
    if (!IsPotentialBlocker(blocker, 1 - attacker.controller_index)) { return false; }
    if (Unblockable(s, attacker)) { return false; }
    if (HasFlying(attacker, s) && !HasFlying(blocker, s) && !HasReach(blocker, s)) { return false; }
    return true;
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
    const Policy policy = static_cast<Policy>(s.ctrl_block - 1);
    switch (policy)
    {
    case Policy::None: break;
    case Policy::Rule: break;   // step 3 (design 5.6.1): the non-clairvoyant rule
    }
    return plan;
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
