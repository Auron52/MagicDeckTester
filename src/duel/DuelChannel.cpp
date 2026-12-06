// The duel channel: projections, the diff, the owner-side appliers and the defender's searched blocks.
// See DuelChannel.h and docs/design/duel-s1-plan.md.
#include "DuelChannel.h"
#include "../ai/BoardIdentity.h"
#include "../ai/Combat.h"
#include "../core/ControlInject.h"
#include "../core/GameEngine.h"
#include "../core/GameLogger.h"
#include "../core/SpellEffects.h"
#include "../cards/CardDatabase.h"
#include <algorithm>
#include <climits>
#include <functional>
#include <cstdio>

namespace duel
{
namespace
{
bool CreatureNow(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }

int FindBf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool InZone(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [number](const Card& c) { return c.m_number == number; });
}

template <typename Z>
void EraseProjections(Z& z)
{
    z.erase(std::remove_if(z.begin(), z.end(), [](const Card& c) { return IsProjection(c.m_number); }), z.end());
}
}  // namespace

const char* MsgKindName(MsgKind k)
{
    switch (k)
    {
    case MsgKind::Life:    return "life";
    case MsgKind::Poison:  return "poison";
    case MsgKind::Destroy: return "destroy";
    case MsgKind::Exile:   return "exile";
    case MsgKind::Bounce:  return "bounce";
    case MsgKind::Tap:     return "tap";
    }
    return "?";
}

PublicView Snapshot(const GameState& s)
{
    PublicView v;
    const int me = s.active_player_index;
    v.life   = s.players[static_cast<std::size_t>(me)].life;
    v.poison = s.players[static_cast<std::size_t>(me)].poison_counters;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me) { continue; }
        PubPerm pp;
        Permanent& q = pp.perm;
        const bool creature = CreatureNow(p);
        if (p.card.IsLand() && !creature)
        {
            q.card = p.card;   // a real land, as the passive opponent's lands are
            q.card.m_number = kProjBase + p.card.m_number;
        }
        else
        {
            Card c;
            c.m_name = p.card.m_name.str() + " (opp)";
            c.RehashName();
            c.m_number         = kProjBase + p.card.m_number;
            c.m_type_mask      = p.card.m_type_mask;
            c.m_supertype_mask = p.card.m_supertype_mask;
            c.m_color_mask     = p.card.m_color_mask;
            c.m_mana_cost      = p.card.m_mana_cost;
            c.m_subtypes       = p.card.m_subtypes;
            if (creature)
            {
                c.AddType(CardType::Creature);
                c.m_power     = std::max(0, CombatPowerOf(p, s));
                c.m_toughness = std::max(1, LethalToughness(p, s));
                if (ctrlblock::HasFlying(p, s))          { c.AddKeyword(Keyword::Flying); }
                if (ctrlblock::HasReach(p, s))           { c.AddKeyword(Keyword::Reach); }
                if (ctrlblock::HasTrample(p, s))         { c.AddKeyword(Keyword::Trample); }
                if (ctrlblock::HasMenace(p, s))          { c.AddKeyword(Keyword::Menace); }
                if (CreatureHasDoubleStrike(p, s))       { c.AddKeyword(Keyword::DoubleStrike); }
                else if (CreatureHasFirstStrike(p, s))   { c.AddKeyword(Keyword::FirstStrike); }
                if (CreatureHasDeathtouch(p, s))         { c.AddKeyword(Keyword::Deathtouch); }
                if (CreatureHasLifelink(p, s))           { c.AddKeyword(Keyword::Lifelink); }
            }
            if (p.HasKeyword(Keyword::Indestructible)) { c.AddKeyword(Keyword::Indestructible); }
            if (p.HasKeyword(Keyword::Hexproof))       { c.AddKeyword(Keyword::Hexproof); }
            q.card = c;
            q.def_absent = true;   // no definition: no triggered, activated or static abilities here
        }
        // SHROUD (CR 702.18a) as the owner's state computes it -- Lightning Greaves on a creature, Sterling Grove's grant
        // on every other enchantment of its controller (under Enchanted Evening: every permanent, lands included), a
        // shroud Aura on a land -- is baked as HEXPROOF: the projection has no definition and no attachments here, so
        // PermanentHasShroud cannot see the grant, and to the other side (the only one that ever targets a projection;
        // its controller takes no action in this state) shroud and hexproof are the same restriction. The control
        // replay's precedent (ControlInject: GroveShroudHolds writes Grove's shroud as hexproof). Before this the
        // projection was targetable. (duel-fov-audit.md, defect C.)
        if (PermanentHasShroud(p, s)) { q.card.AddKeyword(Keyword::Hexproof); }
        q.controller_index  = 1;
        q.owner_index       = 1;
        q.tapped            = p.tapped;
        q.is_token          = p.is_token;
        q.entered_this_turn = false;
        v.perms.push_back(std::move(pp));
    }
    return v;
}

Given Project(GameState& s, const PublicView& v)
{
    // Out with the old view: every foreign permanent, and every projection card left behind in a zone by the turn
    // that just ended (its owner's state is authoritative for where it went).
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [](const Permanent& p) { return p.controller_index == 1; }),
                        s.battlefield.end());
    EraseProjections(s.players[1].graveyard);
    EraseProjections(s.players[1].hand);
    EraseProjections(s.exile);
    Given g;
    g.life   = v.life;
    g.poison = v.poison;
    s.players[1].life            = v.life;
    s.players[1].poison_counters = v.poison;
    for (const PubPerm& pp : v.perms)
    {
        s.battlefield.push_back(pp.perm);
        g.perms.emplace_back(pp.perm.card.m_number, pp.perm.tapped);
    }
    return g;
}

std::vector<Msg> Diff(const GameState& s, const Given& g, Channel ch, std::vector<std::string>* notes)
{
    std::vector<Msg> out;
    const Player& opp = s.players[1];
    if (opp.life != g.life) { out.push_back(Msg{ MsgKind::Life, 0, opp.life - g.life, "" }); }
    if (ch == Channel::Damage)
    {
        // Arm A (one-way): only damage crosses; a life GAIN the active side gave the other is not a damage.
        if (!out.empty() && out.back().amount > 0) { out.pop_back(); }
        return out;
    }
    if (opp.poison_counters > g.poison)
    { out.push_back(Msg{ MsgKind::Poison, 0, opp.poison_counters - g.poison, "" }); }
    for (const auto& [num, was_tapped] : g.perms)
    {
        const int bi = FindBf(s, num);
        const int own = OwnerNumber(num);
        if (bi >= 0)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
            if (p.controller_index != 1)
            {
                if (notes) { notes->push_back("unsupported: control change of " + p.card.m_name.str()); }
                continue;
            }
            if (p.tapped && !was_tapped) { out.push_back(Msg{ MsgKind::Tap, own, 0, p.card.m_name.str() }); }
            continue;
        }
        if (InZone(opp.hand, num))           { out.push_back(Msg{ MsgKind::Bounce, own, 0, "" }); }
        else if (InZone(s.exile, num))       { out.push_back(Msg{ MsgKind::Exile, own, 0, "" }); }
        else if (InZone(opp.graveyard, num)) { out.push_back(Msg{ MsgKind::Destroy, own, 0, "" }); }
        else
        {
            // A token ceases to exist; a card put into a library is not carried yet (exiled instead, noted).
            bool lib = false;
            for (std::size_t i = 0; i < opp.library.size(); ++i) { if (opp.library.RawAt(i).m_number == num) { lib = true; } }
            if (lib && notes) { notes->push_back("approximated: a card put into its owner's library is exiled"); }
            out.push_back(Msg{ lib ? MsgKind::Exile : MsgKind::Destroy, own, 0, "" });
        }
    }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == 1 && !IsProjection(p.card.m_number) && notes)
        { notes->push_back("unsupported: a permanent given to the other side (" + p.card.m_name.str() + ")"); }
    }
    return out;
}

bool Apply(GameState& s, const std::vector<Msg>& msgs, std::vector<std::string>* log)
{
    bool changed = false;
    Player& me = s.players[static_cast<std::size_t>(s.active_player_index)];
    for (const Msg& m : msgs)
    {
        int applied = 0;
        std::string name;
        switch (m.kind)
        {
        case MsgKind::Life:
            me.life += m.amount;
            applied = 1;
            break;
        case MsgKind::Poison:
            me.poison_counters += m.amount;
            applied = 1;
            break;
        case MsgKind::Destroy: case MsgKind::Exile: case MsgKind::Bounce: case MsgKind::Tap:
        {
            const int bi = FindBf(s, m.number);
            if (bi >= 0) { name = s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str(); }
            const ctrlinject::OwnerOp op = m.kind == MsgKind::Destroy ? ctrlinject::OwnerOp::Destroy
                                         : m.kind == MsgKind::Exile   ? ctrlinject::OwnerOp::Exile
                                         : m.kind == MsgKind::Bounce  ? ctrlinject::OwnerOp::Bounce
                                                                      : ctrlinject::OwnerOp::Tap;
            applied = ctrlinject::ApplyOwnerOp(s, op, { m.number });
            break;
        }
        }
        if (applied > 0) { changed = true; }
        if (log)
        {
            log->push_back(std::string(MsgKindName(m.kind)) + (m.number ? " #" + std::to_string(m.number) : "")
                           + (name.empty() ? "" : " " + name)
                           + (m.kind == MsgKind::Life || m.kind == MsgKind::Poison ? " " + std::to_string(m.amount) : "")
                           + (applied > 0 ? "" : " (no effect)"));
        }
    }
    return changed;
}

namespace
{
struct RaceAtk { int pow; bool fly; };
struct RaceBlk { int tough; bool reach; };

// Turns for `atks` to take `life` to 0 when the defender, every turn, puts one of `blks` in front of the biggest
// attacker it can legally block (a flier only by a flier / reach). A blocker that survives that attacker (toughness >
// power) stays for the next turn; one that does not is used up (a chump). Untapping is assumed on both sides. This is
// a LEAF estimate only: it prices a creature kept on the board as a future chump, which a plain power race does not.
int ChumpAwareTurns(long long life, std::vector<RaceAtk> atks, std::vector<RaceBlk> blks)
{
    constexpr int kInf = 1000;
    if (life <= 0) { return 0; }
    long long total = 0;
    for (const RaceAtk& a : atks) { total += a.pow; }
    if (total <= 0) { return kInf; }
    std::sort(atks.begin(), atks.end(), [](const RaceAtk& x, const RaceAtk& y) { return x.pow > y.pow; });
    for (int t = 1; t <= 60; ++t)
    {
        long long dmg = total;
        for (const RaceAtk& a : atks)
        {
            // The smallest blocker that survives it, else the smallest one that can block it at all (used up).
            int pick = -1;
            bool survives = false;
            for (int b = 0; b < static_cast<int>(blks.size()); ++b)
            {
                const RaceBlk& k = blks[static_cast<std::size_t>(b)];
                if (a.fly && !k.reach) { continue; }
                const bool sv = k.tough > a.pow;
                if (pick < 0 || (sv && !survives)
                    || (sv == survives && k.tough < blks[static_cast<std::size_t>(pick)].tough))
                { pick = b; survives = sv; }
            }
            if (pick < 0) { continue; }
            dmg -= a.pow;
            if (!survives) { blks.erase(blks.begin() + pick); }
            break;   // one block per turn
        }
        life -= dmg;
        if (life <= 0) { return t; }
    }
    return kInf;
}
}  // namespace

LeafScore DefenderLeaf(const GameState& s)
{
    const int att = s.active_player_index;
    const int def = 1 - att;
    LeafScore r;
    const Player& me  = s.players[static_cast<std::size_t>(def)];
    const Player& opp = s.players[static_cast<std::size_t>(att)];
    if (me.HasLost()) { return r; }
    long long my_mat = 0, opp_mat = 0;
    std::vector<RaceAtk> my_atk, opp_atk;
    std::vector<RaceBlk> my_blk, opp_blk;
    // The Wave counter price (t_leaf_wave_left, 0 = off): the attacker's `wave_left` biggest creatures (by power, ties
    // in battlefield order) count as already exiled.
    std::vector<int> priced_out;   // battlefield indices
    if (t_leaf_wave_left > 0)
    {
        std::vector<std::pair<int, int>> cand;   // (power, index)
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
            if (p.controller_index == def || !CreatureNow(p) || !WaveTargetable(p, s)) { continue; }
            if (std::max(0, LethalToughness(p, s) - p.damage) <= 0) { continue; }
            cand.emplace_back(std::max(0, CombatPowerOf(p, s)), i);
        }
        std::stable_sort(cand.begin(), cand.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        for (int k = 0; k < static_cast<int>(cand.size()) && k < t_leaf_wave_left; ++k)
        { priced_out.push_back(cand[static_cast<std::size_t>(k)].second); }
    }
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (!CreatureNow(p)) { continue; }
        if (!priced_out.empty() && std::find(priced_out.begin(), priced_out.end(), i) != priced_out.end()) { continue; }
        const int pw = std::max(0, CombatPowerOf(p, s));
        const int lt = LethalToughness(p, s);
        if (lt - p.damage <= 0) { continue; }   // lethally damaged: gone at the next state-based check
        // A survivor's marked damage wears off at cleanup, so under t_leaf_heal it counts at full toughness in the
        // board and as a blocker in the race (t_leaf_heal off: the remaining toughness, the exp4 model).
        const int tg = std::max(0, t_leaf_heal ? lt : lt - p.damage);
        const bool fly = ctrlblock::HasFlying(p, s);
        const RaceAtk a{ pw, fly };
        const RaceBlk b{ tg, fly || ctrlblock::HasReach(p, s) };
        if (p.controller_index == def) { my_mat += pw + tg; if (pw > 0) { my_atk.push_back(a); } my_blk.push_back(b); }
        else                           { opp_mat += pw + tg; if (pw > 0) { opp_atk.push_back(a); } opp_blk.push_back(b); }
    }
    constexpr int kInf = 1000;
    const int t_me  = ChumpAwareTurns(opp.life, my_atk, opp_blk);   // I attack next
    const int t_opp = ChumpAwareTurns(me.life, opp_atk, my_blk);
    const bool win = t_me < kInf && t_me <= t_opp;
    r.tier     = win ? 2 : 1;
    r.clock    = win ? -t_me : t_opp;
    r.clock2   = win ? t_opp : -t_me;
    r.board    = my_mat - opp_mat;
    r.life     = static_cast<long long>(me.life) - opp.life;
    return r;
}

TrickList TricksOf(const std::vector<Card>& mainboard)
{
    TrickList out;
    for (const Card& c : mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        const bool instant = d->card.IsInstant(), flash = d->card.HasKeyword(Keyword::Flash);
        if (!instant && !flash) { continue; }
        const CardParams& p = d->params;
        const bool combat = (flash && d->card.IsCreature()) || p.damage > 0 || p.power_bonus != 0 || p.tough_bonus != 0
                         || p.destroy_target_creature_max_mv > 0 || p.bounce_opponent_nonland_permanent
                         || p.tuck_to_library || p.boros_charm_modal || p.modal_counter_or_destroy_by_controller_graveyard;
        if (!combat) { continue; }
        out.push_back(TrickCard{ d->card.m_mana_cost.ManaValue(),
                                 p.sacrifice_mountains_alternative || !p.alt_cost_requires_subtype.empty() });
    }
    return out;
}

bool TrickPossible(const TrickList& tricks, int untapped_lands)
{
    for (const TrickCard& t : tricks) { if (t.alt || t.mv <= untapped_lands) { return true; } }
    return false;
}

namespace
{
int UntappedLands(const GameState& s, int who)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == who && p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
// Remove every declaration that leaves an attacker with a SAFE single block unblocked (BlockPrune above). Returns the
// number removed. Never empties the list.
int PruneObviousNoBlocks(const GameState& s, const std::vector<int>& atk_idx, const BlockPrune& bp,
                         std::vector<ctrlblock::Plan>& cands)
{
    if (bp.atk == nullptr || bp.def == nullptr) { return 0; }
    if (TrickPossible(*bp.atk, UntappedLands(s, 0)) || TrickPossible(*bp.def, UntappedLands(s, 1))) { return 0; }
    std::vector<char> safe(atk_idx.size(), 0);
    bool any = false;
    for (const ctrlblock::Plan& c : cands)
    {
        for (std::size_t k = 0; k < atk_idx.size() && k < c.by_atk.size(); ++k)
        {
            if (safe[k] || c.by_atk[k].size() != 1) { continue; }
            const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
            const Permanent* bp_ = nullptr;   // by_atk holds the blockers' CARD NUMBERS
            for (const Permanent& q : s.battlefield) { if (q.card.m_number == c.by_atk[k][0]) { bp_ = &q; break; } }
            if (bp_ == nullptr) { continue; }
            const Permanent& b = *bp_;
            const int dmg = std::max(0, CombatPowerOf(a, s)) * (CreatureHasDoubleStrike(a, s) ? 2 : 1);
            if (LethalToughness(b, s) > dmg && !CreatureHasDeathtouch(a, s) && !ctrlblock::IsReflector(s, a))
            { safe[k] = 1; any = true; }
        }
    }
    if (!any) { return 0; }
    std::vector<ctrlblock::Plan> kept;
    for (ctrlblock::Plan& c : cands)
    {
        bool drop = false;
        for (std::size_t k = 0; k < atk_idx.size() && !drop; ++k)
        { if (safe[k] && (k >= c.by_atk.size() || c.by_atk[k].empty())) { drop = true; } }
        if (!drop) { kept.push_back(std::move(c)); }
    }
    const int removed = static_cast<int>(cands.size() - kept.size());
    if (kept.empty()) { return 0; }   // cannot happen (a safe block is a declaration), but never empty the list
    cands = std::move(kept);
    return removed;
}
}   // namespace

ctrlblock::Plan SearchBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                             bool unlimited, std::string* info, BlockSearchStats* stats, const BlockPrune* prune,
                             LeafScore* score_out)
{
    int total = 0;
    bool capped = false;
    const bool pruning = prune != nullptr && prune->atk != nullptr;
    // With the prune on, the finite-budget cap applies AFTER it, so the room it frees goes to the multi-blocks
    // (plan 7.4's sound part): enumerate up to 4x the cap, prune, then cap.
    const int cap = unlimited ? ctrlblock::kEnumerateCountLimit
                              : (pruning ? 4 * ctrlblock::kEnumerateCap : ctrlblock::kEnumerateCap);
    std::vector<ctrlblock::Plan> cands = ctrlblock::EnumerateDeclarations(s, atk_idx, cap, &total, &capped);
    int pruned = 0;
    if (pruning)
    {
        pruned = PruneObviousNoBlocks(s, atk_idx, *prune, cands);
        if (!unlimited && static_cast<int>(cands.size()) > ctrlblock::kEnumerateCap)
        { cands.resize(static_cast<std::size_t>(ctrlblock::kEnumerateCap)); }
    }
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, atk_idx);
    int rule_at = ctrlblock::MatchDeclaration(s, atk_idx, cands, rule);
    // The rule's declaration is always included -- unless the prune removed it (it left a safely blocked attacker
    // unblocked): then rule_at stays -1 and the declaration counts as deviating from the attacker's prediction.
    if (rule_at < 0 && pruned == 0) { cands.push_back(rule); rule_at = static_cast<int>(cands.size()) - 1; }
    if (cands.empty())
    {
        if (score_out) { *score_out = DefenderLeaf(s); }
        return ctrlblock::Plan{ std::vector<std::vector<int>>(atk_idx.size()) };
    }
    int best = -1;
    LeafScore best_score;
    {
        RevealLogPause pause;   // the probes' reveals and choosers are not the real game's
        for (int i = 0; i < static_cast<int>(cands.size()); ++i)
        {
            GameState probe = s;
            ctrlblock::ForcePlanForTest(&cands[static_cast<std::size_t>(i)]);
            ResolveCombatDamage(probe, atk_idx, exalted_bonus, /*collect_descs=*/false, declared_n);
            ctrlblock::ForcePlanForTest(nullptr);
            const LeafScore sc = DefenderLeaf(probe);
            if (best < 0 || best_score < sc) { best = i; best_score = sc; }
        }
    }
    if (score_out) { *score_out = best_score; }
    if (stats)
    {
        stats->cands = static_cast<int>(cands.size()); stats->chosen = best; stats->rule_at = rule_at;
        stats->pruned = pruned;
    }
    if (info)
    {
        std::string plan;
        for (const std::string& d : ctrlblock::DescribePlan(s, atk_idx, cands[static_cast<std::size_t>(best)]))
        { plan += (plan.empty() ? "" : ",") + d; }
        *info = "cands=" + std::to_string(cands.size()) + " total=" + std::to_string(total)
              + " capped=" + std::to_string(capped ? 1 : 0) + " chosen=" + std::to_string(best)
              + " rule=" + std::to_string(rule_at) + " tier=" + std::to_string(best_score.tier)
              + " clock=" + std::to_string(best_score.clock) + " plan=" + (plan.empty() ? "-" : plan);
    }
    return cands[static_cast<std::size_t>(best)];
}

bool WaveTargetable(const Permanent& p, const GameState& s)
{
    (void)s;
    return CreatureNow(p) && !p.HasKeyword(Keyword::Hexproof);
}

void RebuildAttackers(const GameState& s, const std::vector<int>& nums, int declared_n, std::vector<int>& atk_idx,
                      int& declared_out)
{
    atk_idx.clear();
    declared_out = 0;
    for (int k = 0; k < static_cast<int>(nums.size()); ++k)
    {
        const int i = FindBf(s, nums[static_cast<std::size_t>(k)]);
        if (i < 0) { continue; }
        atk_idx.push_back(i);
        if (declared_n < 0 || k < declared_n) { ++declared_out; }
    }
}

WaveChoice SearchWaveBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                            int wave_left, bool unlimited, const BlockPrune* prune, bool real_exile)
{
    WaveChoice out;
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    // Targetable attackers, biggest first (power, ties in attack order): the enumeration order within a subset size.
    std::vector<std::pair<int, int>> tg;   // (power, number)
    for (int i : atk_idx)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (WaveTargetable(p, s)) { tg.emplace_back(std::max(0, CombatPowerOf(p, s)), p.card.m_number); }
    }
    std::stable_sort(tg.begin(), tg.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    const int n = static_cast<int>(tg.size());
    const int kmax = std::min(n, std::max(0, wave_left));
    // Subsets by size (0 first), each size in lexicographic order of the sorted targets.
    std::vector<std::vector<int>> subsets;
    const int cap = unlimited ? 1 << 20 : kWaveSubsetCap;
    for (int k = 0; k <= kmax && static_cast<int>(subsets.size()) < cap; ++k)
    {
        std::vector<int> c(static_cast<std::size_t>(k));
        for (int j = 0; j < k; ++j) { c[static_cast<std::size_t>(j)] = j; }
        for (;;)
        {
            std::vector<int> w;
            for (int j : c) { w.push_back(tg[static_cast<std::size_t>(j)].second); }
            subsets.push_back(std::move(w));
            if (static_cast<int>(subsets.size()) >= cap) { break; }
            int j = k - 1;
            while (j >= 0 && c[static_cast<std::size_t>(j)] == n - k + j) { --j; }
            if (j < 0) { break; }
            ++c[static_cast<std::size_t>(j)];
            for (int q = j + 1; q < k; ++q) { c[static_cast<std::size_t>(q)] = c[static_cast<std::size_t>(q - 1)] + 1; }
        }
    }
    const int saved = t_leaf_wave_left;
    const bool saved_heal = t_leaf_heal;
    t_leaf_heal = true;   // the response searches score survivors healed (a counter is not spent to spare a blocker
                          // damage that wears off at cleanup)
    bool have = false;
    LeafScore best;
    for (const std::vector<int>& w : subsets)
    {
        GameState probe = s;
        if (!w.empty())
        {
            if (real_exile)
            {
                RevealLogPause pause;
                ctrlinject::ApplyOwnerOp(probe, ctrlinject::OwnerOp::Exile, w);
            }
            else
            {
                for (int num : w) { const int i = FindBf(probe, num); if (i >= 0) { probe.battlefield.erase(probe.battlefield.begin() + i); } }
            }
        }
        std::vector<int> atk2;
        int decl2 = 0;
        RebuildAttackers(probe, nums, declared_n, atk2, decl2);
        t_leaf_wave_left = wave_left - static_cast<int>(w.size());
        LeafScore sc;
        BlockSearchStats bs;
        ctrlblock::Plan plan = SearchBlocks(probe, atk2, exalted_bonus, decl2, unlimited, nullptr, &bs, prune, &sc);
        t_leaf_wave_left = saved;
        ++out.subsets;
        out.cands += bs.cands;
        if (!have || best < sc) { have = true; best = sc; out.exile = w; out.plan = std::move(plan); }
    }
    t_leaf_heal = saved_heal;
    return out;
}

void Determinise(GameState& s, int player, std::uint64_t seed)
{
    Player& p = s.players[static_cast<std::size_t>(player)];
    const std::size_t h = p.hand.size();
    for (Card& c : p.hand) { p.library.push_back(std::move(c)); }
    p.hand.clear();
    p.library.Shuffle(seed);
    for (std::size_t i = 0; i < h && !p.library.empty(); ++i) { p.hand.push_back(p.library.DrawTop()); }
}

FovScore FovScoreOf(const GameState& s)
{
    FovScore r;
    GameState v = s;
    v.active_player_index = 0;   // DefenderLeaf scores the non-active player: the responder (player 1)
    if (v.players[1].HasLost()) { r.outcome = 0; }
    else if (v.player_lost_on_draw || v.players[0].HasLost()) { r.outcome = 2; }
    r.leaf = DefenderLeaf(v);
    return r;
}

FovScore FovLeafScore(GameState& probe, int resume, bool cast, int det)
{
    (void)resume;
    (void)cast;
    (void)det;
    return FovScoreOf(probe);
}

std::uint64_t FovDetSeed(std::uint64_t base, int det)
{
    if (det == 0) { return base; }
    std::uint64_t z = base + static_cast<std::uint64_t>(det) * 0x9E3779B97F4A7C15ull;   // splitmix64
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::string FovForecastSchedule(int fov_turns, bool close_opp)
{
    std::string s = "X";
    for (int k = 0; k < std::max(1, fov_turns); ++k) { s += k == 0 ? "Y" : "XY"; }
    if (close_opp) { s += "X"; }
    return s;
}

int FovResumeAfter(const GameState& s)
{
    using RA = GameEngine::ResumeAt;
    switch (s.phase)
    {
        case Phase::Beginning:      return static_cast<int>(s.step == Step::Draw ? RA::Main1 : RA::Draw);
        case Phase::PreCombatMain:  return static_cast<int>(RA::Main1);
        case Phase::Combat:         return static_cast<int>(RA::Main2);
        case Phase::PostCombatMain: return static_cast<int>(RA::Main2);
        case Phase::Ending:         return static_cast<int>(s.step == Step::Cleanup ? RA::NewTurn : RA::Cleanup);
    }
    return static_cast<int>(RA::Main2);
}

std::vector<std::vector<int>> FovTargetClasses(const GameState& s, bool every_permanent_enchantment,
                                               const std::vector<int>& attackers)
{
    const int me = s.active_player_index;
    std::vector<std::vector<int>> classes;
    std::vector<std::uint64_t> keys;   // parallel; 0 = a singleton (not foldable)
    std::vector<int> linked;
    LandfallTargetLinks(s, linked);
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.HasKeyword(Keyword::Hexproof) || PermanentHasShroud(p, s)) { continue; }
        if (!(every_permanent_enchantment || p.card.HasType(CardType::Artifact) || p.card.IsEnchantment())) { continue; }
        std::uint64_t k = 0;
        bool foldable = CastTriggerTargetFoldKey(s, p, k, &linked) && k != 0;
        if (foldable && std::find(attackers.begin(), attackers.end(), p.card.m_number) != attackers.end())
        { k = (k ^ 0xA77ACCE5ull) * 0x9E3779B97F4A7C15ull; if (k == 0) { foldable = false; } }
        bool placed = false;
        if (foldable)
        {
            for (std::size_t c = 0; c < classes.size(); ++c)
            { if (keys[c] == k) { classes[c].push_back(p.card.m_number); placed = true; break; } }
        }
        if (!placed) { classes.push_back({ p.card.m_number }); keys.push_back(foldable ? k : 0); }
    }
    return classes;
}

int FovCandidateBound(const std::vector<std::vector<int>>& classes, int max_targets, bool unlimited)
{
    const int n = static_cast<int>(classes.size());
    if (max_targets < 1) { return 1; }
    if (max_targets < 2) { return 1 + n; }
    // Pairs: one per two classes and one inside each class of two or more; at a finite budget only among the
    // kFovPairTop best singles' classes.
    const int k = unlimited ? n : std::min(n, kFovPairTop);
    int same = 0;
    if (unlimited) { for (const auto& c : classes) { same += c.size() >= 2 ? 1 : 0; } }
    else { same = k; }   // a bound: the admitted classes may each hold two
    return 1 + n + k * (k - 1) / 2 + same;
}

FovSearchResult SearchFovTargets(const GameState& s, const std::vector<std::vector<int>>& classes, int max_targets,
                                 bool unlimited, std::uint64_t seed,
                                 const std::function<int(GameState& probe, std::size_t cand, int det)>& cont,
                                 const FovScorer& score, bool race_ties, int k_dets)
{
    FovSearchResult out;
    const int kd = std::max(1, k_dets);
    const int me = s.active_player_index;
    // Candidates in CANONICAL order (the tie order): pass, pairs, singles. A pair ties a single it contains only when
    // the extra target changed nothing the score sees; destroying it anyway is weakly better (SearchFov's order).
    std::vector<std::pair<int, int>> cls;   // per candidate: its classes (-1 = none)
    out.cands.push_back({});
    cls.emplace_back(-1, -1);
    if (max_targets >= 2)
    {
        for (std::size_t a = 0; a < classes.size(); ++a)
        {
            if (classes[a].size() >= 2)
            {
                out.cands.push_back({ classes[a][0], classes[a][1] });
                cls.emplace_back(static_cast<int>(a), static_cast<int>(a));
            }
            for (std::size_t b = a + 1; b < classes.size(); ++b)
            {
                out.cands.push_back({ classes[a][0], classes[b][0] });
                cls.emplace_back(static_cast<int>(a), static_cast<int>(b));
            }
        }
    }
    const std::size_t first_single = out.cands.size();
    if (max_targets >= 1)
    {
        for (std::size_t a = 0; a < classes.size(); ++a)
        {
            out.cands.push_back({ classes[a][0] });
            cls.emplace_back(static_cast<int>(a), -1);
        }
    }
    std::vector<FovScore> sc(out.cands.size());
    std::vector<char> done(out.cands.size(), 0);
    // Per determinisation: the probes already scored and their scores (the identity fold compares like with like).
    struct Seen { int det; int resume; bool cast; std::uint64_t h; GameState st; FovScore f; };
    std::vector<Seen> seen;
    auto eval = [&](std::size_t i)
    {
        done[i] = 1;
        ++out.scored;
        const bool cast = !out.cands[i].empty();
        bool all_folded = true;
        for (int d = 0; d < kd; ++d)
        {
            GameState probe = s;
            {
                RevealLogPause pause;   // the probes' reveals are not the real game's
                if (!out.cands[i].empty()) { ctrlinject::ApplyOwnerOp(probe, ctrlinject::OwnerOp::Destroy, out.cands[i]); }
            }
            const int resume = cont(probe, i, d);
            Determinise(probe, me, FovDetSeed(seed, d));
            const std::uint64_t h = boardid::BoardHash(probe);
            FovScore f;
            bool folded = false;
            for (const Seen& e : seen)
            {
                if (e.det == d && e.h == h && e.resume == resume && e.cast == cast && boardid::BoardsEqual(e.st, probe))
                {
                    f = e.f;
                    folded = true;
                    break;
                }
            }
            if (!folded)
            {
                all_folded = false;
                seen.push_back(Seen{ d, resume, cast, h, probe, FovScore{} });   // (the scorer may change `probe`)
                const std::size_t at = seen.size() - 1;
                f = score(probe, resume, cast, d);
                seen[at].f = f;
            }
            if (d == 0) { sc[i] = f; }
            else { sc[i].Add(f); }
        }
        if (all_folded) { ++out.folded; }
    };
    // Evaluation order: pass, the singles, then the admitted pairs (all of them at unlimited budget).
    eval(0);
    for (std::size_t i = first_single; i < out.cands.size(); ++i) { eval(i); }
    std::vector<char> top(classes.size(), 0);
    if (!unlimited)
    {
        std::vector<std::size_t> ord;
        for (std::size_t i = first_single; i < out.cands.size(); ++i) { ord.push_back(i); }
        std::stable_sort(ord.begin(), ord.end(), [&](std::size_t x, std::size_t y) { return sc[y] < sc[x]; });
        for (std::size_t k = 0; k < ord.size() && k < static_cast<std::size_t>(kFovPairTop); ++k)
        { top[static_cast<std::size_t>(cls[ord[k]].first)] = 1; }
    }
    for (std::size_t i = 1; i < first_single; ++i)
    {
        if (!unlimited && !(top[static_cast<std::size_t>(cls[i].first)] && top[static_cast<std::size_t>(cls[i].second)]))
        { continue; }
        eval(i);
    }
    // The best; ties go to the earlier candidate in canonical order (pass first).
    out.best = 0;
    for (std::size_t i = 1; i < out.cands.size(); ++i)
    {
        if (done[i] && sc[static_cast<std::size_t>(out.best)] < sc[i]) { out.best = static_cast<int>(i); }
    }
    // RACE TIES: the best cast is the full order's best, so it also has the best race keys of every cast; when those
    // equal pass's, no cast improves the race and the tie keeps pass.
    if (race_ties && out.best != 0 && !sc[0].RaceLess(sc[static_cast<std::size_t>(out.best)]))
    {
        out.demoted = out.best;
        out.best = 0;
    }
    out.best_score = sc[static_cast<std::size_t>(out.best)];
    out.pass_score = sc[0];
    return out;
}

FovSearchResult SearchFovCycle(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                               bool every_permanent_enchantment, bool unlimited, const FovScorer& score,
                               bool race_ties, int k_dets)
{
    const int me = s.active_player_index;
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, every_permanent_enchantment, {});
    const int resume = FovResumeAfter(s);
    auto cont = [&](GameState& probe, std::size_t, int det) -> int
    {
        // The cycle resolves: with the replacer still there, its walk (one seeded determinisation of the cycler's
        // hidden zones, determinisation `det`) and a creature hit put onto the battlefield; without it, the plain draw.
        Determinise(probe, me, FovDetSeed(seed, det));
        if (CycleDrawReplacer(probe, me, cycled) != nullptr)
        {
            CycleWalk walk;
            WalkExileUntilSharedType(probe, me, CycleWalkTypeMask(cycled.card), walk);
            const CardDefinition* hd = walk.have ? CardDatabase::Instance().LookupCached(walk.hit) : nullptr;
            if (hd != nullptr && hd->card.IsCreature() && CycleHitCastable(probe, me, hd))
            {
                Permanent q;
                q.card = hd->card;   // the definition (a library card may be a placeholder with empty masks)
                q.card.m_number = walk.hit.m_number;
                q.controller_index = me;
                q.owner_index = me;
                probe.battlefield.push_back(std::move(q));
            }
        }
        else
        {
            Player& pl = probe.players[static_cast<std::size_t>(me)];
            if (!pl.library.empty()) { pl.hand.push_back(pl.library.DrawTop()); }
        }
        return resume;
    };
    RevealLogPause pause;
    return SearchFovTargets(s, classes, max_targets, unlimited, seed ^ 0xF0F0C1C1Eull, cont, score, race_ties, k_dets);
}

std::vector<int> SearchFov(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                           bool every_permanent_enchantment)
{
    const FovSearchResult r = SearchFovCycle(s, cycled, seed, max_targets, every_permanent_enchantment,
                                             /*unlimited=*/true, &FovLeafScore);
    return r.cands[static_cast<std::size_t>(r.best)];
}

FovSearchResult SearchFovCombat(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                                int wave_left, Blocks mode, bool unlimited, const BlockPrune* prune,
                                bool every_permanent_enchantment, std::uint64_t seed, const FovScorer& score,
                                bool race_ties, int k_dets)
{
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, every_permanent_enchantment, nums);
    auto cont = [&](GameState& probe, std::size_t, int) -> int
    {
        std::vector<int> atk;
        int decl = 0;
        RebuildAttackers(probe, nums, declared_n, atk, decl);
        ctrlblock::Plan plan{ std::vector<std::vector<int>>(atk.size()) };
        if (!atk.empty())
        {
            if (mode == Blocks::Searched && wave_left > 0)
            {
                // The responder's existing joint Wave + blocks decision on this board (CombatResponse's call).
                WaveChoice wc = SearchWaveBlocks(probe, atk, exalted_bonus, decl, wave_left, unlimited, prune,
                                                 /*real_exile=*/true);
                if (!wc.exile.empty())
                {
                    RevealLogPause pause;
                    ctrlinject::ApplyOwnerOp(probe, ctrlinject::OwnerOp::Exile, wc.exile);
                    RebuildAttackers(probe, nums, declared_n, atk, decl);
                }
                plan = std::move(wc.plan);
            }
            else if (mode == Blocks::Searched)
            {
                plan = SearchBlocks(probe, atk, exalted_bonus, decl, unlimited, nullptr, nullptr, prune);
            }
            else if (mode == Blocks::Rule) { plan = ctrlblock::RulePlan(probe, atk); }
            if (!atk.empty())
            {
                RevealLogPause pause;
                ctrlblock::ForcePlanForTest(&plan);
                ResolveCombatDamage(probe, atk, exalted_bonus, /*collect_descs=*/false, decl);
                ctrlblock::ForcePlanForTest(nullptr);
            }
        }
        return static_cast<int>(GameEngine::ResumeAt::Main2);
    };
    return SearchFovTargets(s, classes, 2, unlimited, seed, cont, score, race_ties, k_dets);
}

namespace
{
// The forecast's permanent of projection number `num` in view `v`, or null.
const Permanent* InView(const PublicView& v, int num)
{
    for (const PubPerm& pp : v.perms) { if (pp.perm.card.m_number == num) { return &pp.perm; } }
    return nullptr;
}
// Bring the opponent's projections in `s` to view `v`: a projection present in both takes the view's characteristics
// (keeping its tapped flag and damage); a permanent of `v` that is in neither `prev` nor `s` is NEW (developed) and
// is added when `add` says so. Returns the number added.
int DevelopTo(GameState& s, const PublicView& v, const std::vector<int>& prev, const std::function<bool(int)>& add)
{
    int added = 0;
    for (Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        if (const Permanent* f = InView(v, p.card.m_number)) { p.card = f->card; }
    }
    for (const PubPerm& pp : v.perms)
    {
        const int num = pp.perm.card.m_number;
        if (std::find(prev.begin(), prev.end(), num) != prev.end() || FindBf(s, num) >= 0 || !add(num)) { continue; }
        Permanent q = pp.perm;
        q.damage = 0;
        s.battlefield.push_back(std::move(q));
        ++added;
    }
    return added;
}
}  // namespace

bool LookaheadOpponentCombat(GameState& s)
{
    LookaheadCfg& cfg = t_lookahead;
    // DEVELOPMENT (cfg.forecast): this notional turn is the opponent's k-th after the real turn the forecast was made
    // for (the hook runs before the turn counter advances, so our turn T is followed by its turn k = T - base + 1).
    const ForecastTurn* ft = nullptr;
    const std::vector<int>* prev = nullptr;
    std::vector<int> prev_end;
    if (cfg.forecast != nullptr)
    {
        // COUNTERFACTUALS (DuelChannel.h ForecastAlt): a permanent of its starting board that this line removed
        // switches the forecast to the one played without it. Several removed: the one whose forecast burns us least
        // (ties: board order) -- the removals' effects are not combined (a known approximation).
        const std::vector<ForecastTurn>* src = &cfg.forecast->turns;
        int src_burn = INT_MAX;
        for (const ForecastAlt& fa : cfg.forecast->alt)
        {
            if (FindBf(s, fa.num) >= 0) { continue; }
            int b = 0;
            for (const ForecastTurn& t : fa.Turns()) { b += t.burn; }
            if (b < src_burn) { src = &fa.Turns(); src_burn = b; }
        }
        if (src != &cfg.forecast->turns) { ++cfg.dev_alt_used; }
        const int k = s.turn_number - cfg.forecast->base_turn + 1;
        if (k >= 1 && k <= static_cast<int>(src->size()))
        {
            ft = &(*src)[static_cast<std::size_t>(k - 1)];
            if (k == 1) { prev = &cfg.forecast->start; }
            else
            {
                for (const PubPerm& pp : (*src)[static_cast<std::size_t>(k - 2)].end.perms)
                { prev_end.push_back(pp.perm.card.m_number); }
                prev = &prev_end;
            }
        }
    }
    // Its untap step.
    for (Permanent& p : s.battlefield) { if (p.controller_index == 1) { p.tapped = false; } }
    if (ft != nullptr)
    {
        // Its non-combat damage (burn), then its board as it attacked: pumps on what is there, and what it cast and
        // attacked with (haste) added.
        if (ft->burn > 0)
        {
            s.players[0].life -= ft->burn;
            if (s.players[0].HasLost()) { return false; }
        }
        if (ft->had_combat)
        {
            const std::vector<int>& atk_n = ft->attackers;
            cfg.dev_added += DevelopTo(s, ft->combat, *prev, [&](int num)
                { return std::find(atk_n.begin(), atk_n.end(), num) != atk_n.end(); });
        }
    }
    bool any_attacker = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        if (CreatureNow(p) && !p.card.HasKeyword(Keyword::Defender) && CombatPowerOf(p, s) > 0) { any_attacker = true; }
    }
    if (!any_attacker && ft == nullptr) { return true; }   // (as before the forecast existed)
    if (any_attacker)
    {
        // The mirrored scratch state: the opponent's projections as player 0, our public board baked as player 1. Our
        // projections get a second offset so their numbers cannot collide with the opponent's (both are kProjBase + n).
        constexpr int kMirror = 100000;
        GameState t;
        t.active_player_index = 0;
        t.turn_number = s.turn_number;
        t.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
        t.players[0].life = s.players[1].life;
        t.players[0].poison_counters = s.players[1].poison_counters;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != 1) { continue; }
            Permanent q = p;
            q.controller_index = 0;
            q.owner_index = 0;
            q.damage = 0;
            t.battlefield.push_back(std::move(q));
        }
        PublicView mine = Snapshot(s);
        std::vector<int> my_creatures;   // our card numbers of every creature we put in
        for (PubPerm& pp : mine.perms)
        {
            if (CreatureNow(pp.perm)) { my_creatures.push_back(OwnerNumber(pp.perm.card.m_number)); }
            pp.perm.card.m_number += kMirror;
        }
        Project(t, mine);
        std::vector<int> atk;
        for (int i = 0; i < static_cast<int>(t.battlefield.size()); ++i)
        {
            const Permanent& p = t.battlefield[static_cast<std::size_t>(i)];
            if (p.controller_index == 0 && !p.tapped && CreatureNow(p) && !p.card.HasKeyword(Keyword::Defender)
                && CombatPowerOf(p, t) > 0)
            { atk.push_back(i); }
        }
        ++cfg.calls;
        // RESPONSE (cfg.respond): our Parallax Wave's fade counters may exile attackers before we block.
        int wave_left = 0;
        if (cfg.respond && cfg.blocks == Blocks::Searched)
        {
            for (const Permanent& p : s.battlefield)
            {
                if (p.controller_index == 0 && p.fade_counters > 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0)
                { wave_left += p.fade_counters; }
            }
        }
        ctrlblock::Plan plan{ std::vector<std::vector<int>>(atk.size()) };
        if (cfg.blocks == Blocks::Rule) { plan = ctrlblock::RulePlan(t, atk); }
        else if (cfg.blocks == Blocks::Searched && wave_left > 0)
        {
            WaveChoice wc = SearchWaveBlocks(t, atk, /*exalted_bonus=*/0, static_cast<int>(atk.size()), wave_left,
                                             cfg.unlimited, &cfg.prune, /*real_exile=*/false);
            cfg.cands += wc.cands;
            if (!wc.exile.empty())
            {
                std::vector<int> nums;
                for (int i : atk) { nums.push_back(t.battlefield[static_cast<std::size_t>(i)].card.m_number); }
                for (int num : wc.exile) { const int i = FindBf(t, num); if (i >= 0) { t.battlefield.erase(t.battlefield.begin() + i); } }
                int decl = 0;
                RebuildAttackers(t, nums, -1, atk, decl);
                // Spend the counters (the first Waves first).
                int spend = static_cast<int>(wc.exile.size());
                for (Permanent& p : s.battlefield)
                {
                    if (spend <= 0) { break; }
                    if (p.controller_index != 0 || p.fade_counters <= 0 || p.card.m_name.str().rfind("Parallax Wave", 0) != 0) { continue; }
                    const int u = std::min(spend, p.fade_counters);
                    p.fade_counters -= u;
                    spend -= u;
                }
                cfg.wave_used += static_cast<long long>(wc.exile.size());
            }
            plan = std::move(wc.plan);
        }
        else if (cfg.blocks == Blocks::Searched)
        {
            BlockSearchStats bs;
            plan = SearchBlocks(t, atk, /*exalted_bonus=*/0, static_cast<int>(atk.size()), cfg.unlimited, nullptr, &bs,
                                &cfg.prune);
            cfg.cands += bs.cands;
            cfg.pruned += bs.pruned;
        }
        if (!atk.empty())
        {
            RevealLogPause pause;
            ctrlblock::ForcePlanForTest(&plan);
            ResolveCombatDamage(t, atk, /*exalted_bonus=*/0, /*collect_descs=*/false, static_cast<int>(atk.size()));
            ctrlblock::ForcePlanForTest(nullptr);
        }
        // Map the result back into our state.
        s.players[0].life = t.players[1].life;
        s.players[0].poison_counters = t.players[1].poison_counters;
        s.players[1].life = t.players[0].life;
        for (int i = static_cast<int>(s.battlefield.size()) - 1; i >= 0; --i)
        {
            Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
            if (p.controller_index != 1) { continue; }
            const int ti = FindBf(t, p.card.m_number);
            if (ti < 0) { s.battlefield.erase(s.battlefield.begin() + i); continue; }   // it died attacking (or exiled)
            p.tapped = t.battlefield[static_cast<std::size_t>(ti)].tapped;
        }
        std::vector<int> died;
        for (int n : my_creatures) { if (FindBf(t, kProjBase + kMirror + n) < 0) { died.push_back(n); } }
        if (!died.empty()) { ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, died); }
        if (s.players[0].HasLost()) { return false; }
    }
    if (ft != nullptr)
    {
        // Its board at the end of its turn: pumps worn off, counters kept, and what it cast after combat (or did not
        // attack with) added as it stood.
        cfg.dev_added += DevelopTo(s, ft->end, *prev, [](int) { return true; });
    }
    return !s.players[0].HasLost();
}

void PrepareDuelState(GameState& s)
{
    Player& opp = s.players[1];
    opp.library = Library{};
    opp.hand.clear();
    opp.graveyard.clear();
    s.opponent2_library = Library{};
    s.opponent2_hand.clear();
    s.opponent_library_dealt = false;
    s.opponent_plays_lands   = false;
    s.opponent_library_read  = false;
    s.opponent_spawns        = nullptr;
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [](const Permanent& p) { return p.controller_index != 0; }),
                        s.battlefield.end());
    s.own_death_live = true;
    s.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
}
}  // namespace duel
