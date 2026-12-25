#include "DuelCensus.h"
// The duel priority-point census (WP-S0): see DuelCensus.h. LOGGING ONLY -- every function here reads.
#include "../cards/CardDatabase.h"
#include "../core/DuelResponseHooks.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"
#include "../ai/ManaPayment.h"
#include "DuelChannel.h"

#include <algorithm>
#include <cstdio>

namespace duelcensus
{
namespace
{
using CT = CardDefinition::CensusTraits;

const CardDefinition* Def(const Card& c) { return CardDatabase::Instance().LookupCached(c); }

const Permanent* FindNum(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool Instant(const CardDefinition& d)
{ return d.card.IsInstant() || d.card.HasKeyword(Keyword::Flash) || d.census.Has(CT::Flash); }

// The hand of `holder` in `g` (player index), with `pool` its usable mana.
void HandChecks(const GameState& g, int holder, const ManaPool& pool, Pre& out)
{
    for (const Card& c : g.players[static_cast<std::size_t>(holder)].hand)
    {
        const CardDefinition* d = Def(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        if (Instant(*d) && (d->census.Has(CT::AltCost) || pool.CanPay(EffectiveSpellCostFor(*d, g, holder))))
        { out.spell = true; }   // WP-C1: the holder's reducers (Sapphire Medallion)
        if (d->census.Has(CT::HandAbility) && pool.CanPay(d->census.hand_cost)) { out.hand = true; }
    }
}

// A permanent's own ability (the {T} part checked by the caller) and its fetch crack.
void PermCheck(const GameState& g, const Permanent& host, const CardDefinition& d, bool tap_ok, int life,
               const ManaPool& pool, Pre& out)
{
    if (!d.params.fetch_land_types.empty())
    {
        if (tap_ok && life > 1) { out.fetch = true; }
        return;
    }
    if (!d.census.Has(CT::Ability)) { return; }
    if (d.census.ability_taps && !tap_ok) { return; }
    // A permanent paying {T} cannot also supply mana for its own ability's cost. The whole-board pool counts mana
    // rocks such as Mind Stone, making its {1}, {T}, sacrifice: draw appear payable when it is the only source.
    const ManaPool usable = d.census.ability_taps ? AvailableManaPool(g, &host) : pool;
    if (usable.CanPay(d.census.ability_cost)) { out.perm = true; }
}
}  // namespace

const char* KindName(int k)
{
    switch (k)
    {
        case KUpkeep: return "upkeep";
        case KDraw: return "draw";
        case KBeginCombat: return "begin_combat";
        case KAttackers: return "attackers";
        case KBlockers: return "blockers";
        case KDamage: return "damage";
        case KEndStep: return "end_step";
        case KCast: return "cast";
        case KEtbSpell: return "etb_spell";
        case KCastTrig: return "cast_trig";
        case KActivated: return "activated";
        case KLoyalty: return "loyalty";
        case KTrigEnters: return "t_enters";
        case KTrigEtbWatch: return "t_etb_watch";
        case KTrigLandfall: return "t_landfall";
        case KTrigDies: return "t_dies";
        case KTrigUpkeep: return "t_upkeep";
        case KTrigAttack: return "t_attack";
        case KTrigChapter: return "t_chapter";
        default: return "?";
    }
}

Pre PrecheckOther(const GameState& active, const GameState& own)
{
    Pre out;
    // The holder's usable sources: its untapped permanents whose projection is still on the active side's battlefield,
    // under its control and untapped (an earlier response or the active side tapped it). opresp::Unusable's rule.
    GameState g = own;
    for (Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0 || p.tapped) { continue; }
        const Permanent* q = FindNum(active, duel::kProjBase + p.card.m_number);
        if (q == nullptr || q->controller_index != 1 || q->tapped) { p.tapped = true; }
    }
    const ManaPool pool = AvailableManaPool(g);
    HandChecks(own, 0, pool, out);
    const int life = own.players[0].life;
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        const Permanent* q = FindNum(active, duel::kProjBase + p.card.m_number);
        if (q == nullptr || q->controller_index != 1) { continue; }   // gone this turn
        // {T}: untapped here, and not summoning sick in its own state (it entered on its controller's last turn).
        const bool tap_ok = !q->tapped && CanTapNow(p, g.battlefield);
        PermCheck(g, p, *d, tap_ok, life, pool, out);
    }
    return out;
}

Pre PrecheckActive(const GameState& active)
{
    Pre out;
    const int me = active.active_player_index;
    const ManaPool pool = AvailableManaPool(active);
    HandChecks(active, me, pool, out);
    const int life = active.players[static_cast<std::size_t>(me)].life;
    for (const Permanent& p : active.battlefield)
    {
        if (p.controller_index != me) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        PermCheck(active, p, *d, !p.tapped && CanTapNow(p, active.battlefield), life, pool, out);
    }
    return out;
}

std::string Tally::Format() const
{
    std::string s = "turns=" + std::to_string(turns) + " yturns=" + std::to_string(yturns) + " mixed=" + std::to_string(mixed);
    for (int i = 0; i < kKinds; ++i)
    {
        const Row& r = k[i];
        char buf[256];
        std::snprintf(buf, sizeof buf, " %s=%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld", KindName(i), r.open, r.foreign,
                      r.ypre, r.yfetch, r.xpre, r.yspell, r.yhand, r.yperm, r.named, r.menu);
        s += buf;
    }
    return s;
}

std::string Tally::FormatExchange() const
{
    std::string s = "exchanges=" + std::to_string(ex.n) + " leaves=" + std::to_string(ex.leaves) + " transposed="
                  + std::to_string(ex.transposed) + " max_level=" + std::to_string(ex.max_level) + " by_level=";
    for (int i = 0; i < 8; ++i) { s += (i == 0 ? "" : ",") + std::to_string(ex.by_level[i]); }
    return s;
}

void OnEvent(const GameState& s, Ev ev, const EvArgs& a)
{
    Ctx* c = t_ctx;
    if (c == nullptr || &s != c->real || c->tally == nullptr || c->own == nullptr) { return; }
    const int me = s.active_player_index;
    // The points this event opens: up to two kinds (a step / object point and its triggers), native and foreign.
    struct Add { int kind; long long native; long long foreign; };
    Add adds[3];
    int na = 0;
    auto push = [&](int kind, long long nat, long long fgn) { if (nat + fgn > 0) { adds[na++] = Add{ kind, nat, fgn }; } };
    auto count_mask = [&](std::uint32_t own_bits, std::uint32_t foreign_bits, int skip_number, long long& nat, long long& fgn)
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number == skip_number) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d == nullptr) { continue; }
            if (p.controller_index == me) { if (d->census.mask & own_bits) { ++nat; } }
            else if (d->census.mask & foreign_bits) { ++fgn; }
        }
    };
    const bool fgn_ctrl = a.ctrl != me;
    switch (ev)
    {
        case Ev::Upkeep:
        {
            push(KUpkeep, 1, 0);
            long long nat = 0, fgn = 0;
            count_mask(CT::UpkeepOwn | CT::UpkeepEach, CT::UpkeepEach, -1, nat, fgn);
            push(KTrigUpkeep, nat, fgn);
            break;
        }
        case Ev::Draw: push(KDraw, 1, 0); break;
        case Ev::BeginCombat: push(KBeginCombat, 1, 0); break;
        case Ev::Blockers: push(KBlockers, 1, 0); break;
        case Ev::Damage: push(KDamage, a.n, 0); break;
        case Ev::EndStep: push(KEndStep, 1, 0); break;
        case Ev::Attackers:
        {
            push(KAttackers, 1, 0);
            long long nat = 0, fgn = 0;
            if (a.idx != nullptr)
            {
                for (int i : *a.idx)
                {
                    if (i < 0 || i >= static_cast<int>(s.battlefield.size())) { continue; }
                    const CardDefinition* d = Def(s.battlefield[static_cast<std::size_t>(i)].card);
                    if (d != nullptr && d->census.Has(CT::AttackSelf)) { ++nat; }
                }
            }
            count_mask(CT::AttackWatch, 0, -1, nat, fgn);
            push(KTrigAttack, nat, fgn);
            break;
        }
        case Ev::Cast:
        {
            push(KCast, 1, 0);
            long long nat = 0, fgn = 0;
            const CardDefinition* d = a.card != nullptr ? Def(*a.card) : nullptr;
            if (d != nullptr && d->census.Has(CT::CastSelf)) { ++nat; }
            count_mask(CT::CastWatch, CT::CastWatchOpp, -1, nat, fgn);
            push(KCastTrig, nat, fgn);
            break;
        }
        case Ev::EtbSpell: push(KEtbSpell, 1, 0); break;
        case Ev::Enters:
        {
            const CardDefinition* d = a.card != nullptr ? Def(*a.card) : nullptr;
            if (d != nullptr && d->self_etb_trigger) { push(KTrigEnters, fgn_ctrl ? 0 : 1, fgn_ctrl ? 1 : 0); }
            if (a.card != nullptr && a.card->IsCreature())
            {
                long long nat = 0, fgn = 0;
                count_mask(CT::EtbWatch, CT::EtbWatch, a.card->m_number, nat, fgn);
                push(KTrigEtbWatch, nat, fgn);
            }
            break;
        }
        case Ev::Landfall: push(KTrigLandfall, fgn_ctrl ? 0 : a.n, fgn_ctrl ? a.n : 0); break;
        case Ev::Dies:
        {
            long long nat = 0, fgn = 0;
            const CardDefinition* d = a.card != nullptr ? Def(*a.card) : nullptr;
            if (d != nullptr && d->census.Has(CT::DiesSelf)) { ++(fgn_ctrl ? fgn : nat); }
            count_mask(CT::DiesWatch, CT::DiesWatch, a.card != nullptr ? a.card->m_number : -1, nat, fgn);
            push(KTrigDies, nat, fgn);
            break;
        }
        case Ev::Chapter: push(KTrigChapter, fgn_ctrl ? 0 : 1, fgn_ctrl ? 1 : 0); break;
        case Ev::Loyalty: push(KLoyalty, fgn_ctrl ? 0 : 1, fgn_ctrl ? 1 : 0); break;
        case Ev::Activated: push(KActivated, fgn_ctrl ? 0 : a.n, fgn_ctrl ? a.n : 0); break;
    }
    if (na == 0) { return; }
    const Pre y = PrecheckOther(s, *c->own);
    bool step = false;
    for (int i = 0; i < na; ++i) { step = step || IsStep(adds[i].kind); }
    const Pre x = step ? PrecheckActive(s) : Pre{};
    Tally& t = *c->tally;
    if (y.Any()) { t.any_pos = true; } else { t.any_neg = true; }
    for (int i = 0; i < na; ++i)
    {
        Row& r = t.k[adds[i].kind];
        const long long m = adds[i].native + adds[i].foreign;
        r.open += m;
        r.foreign += adds[i].foreign;
        if (y.Any()) { r.ypre += m; }
        else if (y.fetch) { r.yfetch += m; }
        if (IsStep(adds[i].kind) && x.Any()) { r.xpre += m; }
        if (y.spell) { r.yspell += m; }
        if (y.hand) { r.yhand += m; }
        if (y.perm) { r.yperm += m; }
    }
}

void OnWindow(int w, bool menu_nonempty)
{
    Ctx* c = t_ctx;
    if (c == nullptr || c->tally == nullptr) { return; }
    int k = -1;
    switch (static_cast<duelhook::Window>(w))
    {
        case duelhook::Window::BeginCombat: k = KBeginCombat; break;
        case duelhook::Window::AfterAttackers: k = KAttackers; break;
        case duelhook::Window::AfterBlockers: k = KBlockers; break;
        case duelhook::Window::EndStep: k = KEndStep; break;
        case duelhook::Window::AfterCast: k = KCast; break;
        case duelhook::Window::DrawStep: k = KDraw; break;
        case duelhook::Window::EtbTrigger: k = KEtbSpell; break;
        case duelhook::Window::ChainCopy: break;   // inside a resolution: not one of the census's priority points
    }
    if (k < 0) { return; }
    ++c->tally->k[k].named;
    if (menu_nonempty) { ++c->tally->k[k].menu; }
}

void OnExchange(int w, int max_level, long long leaves, long long transposed)
{
    (void)w;
    Ctx* c = t_ctx;
    if (c == nullptr || c->tally == nullptr) { return; }
    Tally::Exch& e = c->tally->ex;
    ++e.n;
    e.leaves += leaves;
    e.transposed += transposed;
    e.max_level = std::max(e.max_level, max_level);
    ++e.by_level[std::clamp(max_level, 0, 7)];
}
}  // namespace duelcensus
