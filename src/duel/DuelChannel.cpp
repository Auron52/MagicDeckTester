// The duel channel: projections, the diff, the owner-side appliers and the defender's searched blocks.
// See DuelChannel.h and docs/design/duel-s1-plan.md.
#include "DuelChannel.h"
#include "../ai/Combat.h"
#include "../core/ControlInject.h"
#include "../core/GameLogger.h"
#include "../core/SpellEffects.h"
#include <algorithm>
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
    for (const Permanent& p : s.battlefield)
    {
        if (!CreatureNow(p)) { continue; }
        const int pw = std::max(0, CombatPowerOf(p, s));
        const int tg = std::max(0, LethalToughness(p, s) - p.damage);
        if (tg <= 0) { continue; }   // lethally damaged: gone at the next state-based check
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

ctrlblock::Plan SearchBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                             bool unlimited, std::string* info, BlockSearchStats* stats)
{
    int total = 0;
    bool capped = false;
    std::vector<ctrlblock::Plan> cands = ctrlblock::EnumerateDeclarations(
        s, atk_idx, unlimited ? ctrlblock::kEnumerateCountLimit : ctrlblock::kEnumerateCap, &total, &capped);
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, atk_idx);
    int rule_at = ctrlblock::MatchDeclaration(s, atk_idx, cands, rule);
    if (rule_at < 0) { cands.push_back(rule); rule_at = static_cast<int>(cands.size()) - 1; }
    if (cands.empty()) { return ctrlblock::Plan{ std::vector<std::vector<int>>(atk_idx.size()) }; }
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
    if (stats) { stats->cands = static_cast<int>(cands.size()); stats->chosen = best; stats->rule_at = rule_at; }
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
