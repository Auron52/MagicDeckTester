// THE DEFENDER'S VISIBLE ANSWERS IN THE ACTIVE SIDE'S OWN-TURN SEARCH -- see DuelDefenderModel.h.
#include "DuelDefenderModel.h"

#include "../cards/CardDatabase.h"
#include "../core/DuelHooks.h"
#include "../core/EnvFlags.h"
#include "../core/SpellEffects.h"
#include "Blocking.h"
#include "EscStats.h"
#include "Combat.h"
#include "HeuristicArm.h"
#include "ManaPayment.h"
#include "TurnSolver.h"
#include "DecisionProviders.h"   // ResolveProvider (the side's OpponentProfile: the Vial ambush)
#include "duel/OpponentProfile.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace dueldef
{
thread_local const GameState* t_ah_real = nullptr;   // set by DuelRunner around a side's real turn (trace only)
// S12FIX-FC2 (d3; MTG_DUEL_DEF_WAVE_RESERVE, ApplyDefenderAttackerExile below): the number of the defender's upkeeps
// before the first of its turns with an Opalescence on its board, read off this sample (its dealt hand, its development
// forecast), 0 = none shown. Registered by the duel library (duel/DuelChannel.cpp DefenderLoopUpkeepsForModel); null
// without it. Declared there and in the unit test, not in DuelDefenderModel.h (kept untouched for the incremental build).
int (*g_loop_upkeeps)(const GameState& s) = nullptr;

const CardDefinition* ProjectionBaseDef(const Permanent& p)
{
    if (p.card.m_number < GameState::kDuelProjectionBase) { return nullptr; }
    if (!p.def_absent) { return CardDatabase::Instance().LookupCached(p.card); }   // a cross-side card keeps its own
    static const std::string kSuffix = " (opp)";
    const std::string& n = p.card.m_name.str();
    if (n.size() <= kSuffix.size() || n.compare(n.size() - kSuffix.size(), kSuffix.size(), kSuffix) != 0)
    { return nullptr; }
    return CardDatabase::Instance().Lookup(n.substr(0, n.size() - kSuffix.size()));
}

bool VialAmbushOn()
{
    static const bool env = EnvOn("MTG_DUEL_VIAL_AMBUSH");   // DEFAULT OFF (an attack-policy model, for its A/B)
    return env;
}

bool AddVialAmbushBlockers(GameState& g, int defender)
{
    if (!g.duel_hex_search || defender < 0 || defender > 1) { return false; }
    const duelprov::OpponentProfile* opp = ResolveProvider(g).DuelOpponent();
    if (opp == nullptr || opp->decklist.empty()) { return false; }
    std::vector<int> levels;
    for (const Permanent& v : g.battlefield)
    {
        if (v.controller_index != defender || v.tapped || v.charge_counters < 0) { continue; }
        const CardDefinition* vd = ProjectionBaseDef(v);
        if (vd == nullptr || !vd->params.upkeep_adds_charge || vd->card.m_name != "Aether Vial") { continue; }
        levels.push_back(v.charge_counters);
    }
    if (levels.empty()) { return false; }
    int added = 0;
    for (int k : levels)
    {
        const CardDefinition* best = nullptr;
        for (const auto& [name, copies] : opp->decklist)
        {
            if (copies <= 0) { continue; }
            const CardDefinition* d = CardDatabase::Instance().Lookup(name);
            if (d == nullptr || !d->card.IsCreature() || d->card.m_mana_cost.ManaValue() != k) { continue; }
            if (best == nullptr) { best = d; continue; }
            const int p = d->card.m_power.value_or(0), bp = best->card.m_power.value_or(0);
            const int t = d->card.m_toughness.value_or(0), bt = best->card.m_toughness.value_or(0);
            if (p > bp || (p == bp && t > bt)) { best = d; }
        }
        if (best == nullptr) { continue; }
        Card face = best->card;
        // The defender's projected lords pump it (a projection carries no definition, so its own static is read off its
        // printed card, ProjectionBaseDef; the projections' baked P/T already include each other's pumps).
        int pb = 0, tb = 0;
        for (const Permanent& q : g.battlefield)
        {
            if (q.controller_index != defender) { continue; }
            const CardDefinition* ld = ProjectionBaseDef(q);
            if (ld == nullptr || !IsLordPermanent(*ld)) { continue; }
            bool match = ld->params.affects_all_creatures;
            for (const std::string& sub : ld->params.subtypes_affected) { if (CardHasSubtype(face, sub)) { match = true; } }
            if (match) { pb += ld->params.power_bonus; tb += ld->params.tough_bonus; }
        }
        face.m_power = face.m_power.value_or(0) + pb;
        face.m_toughness = face.m_toughness.value_or(0) + tb;
        face.m_name = best->card.m_name.str() + " (opp)";   // no definition here, as every projection
        face.RehashName();
        face.m_number = GameState::kDuelProjectionBase + 95000 + added;
        Permanent p;
        p.card = face;
        p.controller_index = defender;
        p.owner_index = defender;
        p.def_absent = true;
        g.battlefield.push_back(std::move(p));
        ++added;
    }
    return added > 0;
}

bool HexTaxOrderOn()
{
    static const bool env = EnvOn("MTG_DUEL_HEX_TAX_ORDER");   // DEFAULT OFF (a heuristic order, for its A/B)
    return heurarm::Flag(heurarm::DUEL_HEX_TAX_ORDER, env);
}

bool LoopHoldsAttacker(const GameState& s, const Permanent& attacker)
{
    if (!s.duel_hex_search || attacker.controller_index != s.active_player_index) { return false; }
    static const bool env = EnvOn("MTG_DUEL_WAVE_LOOP_HOLD");   // DEFAULT OFF (an attack-policy change, for its A/B)
    if (!heurarm::Flag(heurarm::DUEL_WAVE_LOOP_HOLD, env)) { return false; }
    return DefenderAttackerExile(s).loop && FadeExileTargetLegal(s, attacker, 1 - s.active_player_index);
}

bool AttackHoldFanOn(const GameState& s)
{
    if (!s.duel_hex_search) { return false; }   // a duel side's state only (duel::PrepareDuelState stamps it)
    // DEFAULT ON; =0 disables. USER ruling 2026-12-26 (D-6): "I think we want a search for this pretty much regardless.
    // Then the question is just how much we prune this." A completeness change; its prunes are designed in
    // docs/design/duel-attack-hold-prunes.md.
    static const bool env = EnvOn("MTG_DUEL_ATTACK_HOLD", true);
    return heurarm::Flag(heurarm::DUEL_ATTACK_HOLD, env);
}

bool MayHoldToBlock(const GameState& s, const Permanent& q)
{
    const int me = s.active_player_index;
    if (q.controller_index != me || !(q.card.IsCreature() || q.is_animated)) { return false; }
    for (const Permanent& a : s.battlefield)
    {
        if (a.controller_index == me || !(a.card.IsCreature() || a.is_animated)) { continue; }
        if (a.card.HasKeyword(Keyword::Defender) || CombatPowerOf(a, s) <= 0) { continue; }
        if (ctrlblock::CanBlock(s, q, a)) { return true; }
    }
    return false;
}

bool AhPruneChumpOn()
{
    static const bool env = EnvOn("MTG_DUEL_AH_PRUNE_CHUMP");   // DEFAULT OFF (a lossy heuristic prune: A/B + USER)
    return heurarm::Flag(heurarm::DUEL_AH_PRUNE_CHUMP, env);
}
bool AhPruneSafeOn()
{
    static const bool env = EnvOn("MTG_DUEL_AH_PRUNE_SAFE");   // DEFAULT OFF (a lossy heuristic prune: A/B + USER)
    return heurarm::Flag(heurarm::DUEL_AH_PRUNE_SAFE, env);
}
bool AhThreatFirstOn()
{
    static const bool env = EnvOn("MTG_DUEL_AH_THREAT_FIRST");   // DEFAULT OFF (a heuristic order: A/B + USER)
    return heurarm::Flag(heurarm::DUEL_AH_THREAT_FIRST, env);
}
bool AhRootOnlyOn()
{
    static const bool env = EnvOn("MTG_DUEL_AH_ROOT_ONLY");   // DEFAULT OFF (a lossy restriction: A/B + USER)
    return heurarm::Flag(heurarm::DUEL_AH_ROOT_ONLY, env);
}

HoldShape HoldShapeOf(const GameState& s, const Permanent& q)
{
    HoldShape h;
    const int me = q.controller_index;
    h.life = s.players[static_cast<std::size_t>(me)].life;
    h.dmg = ctrlblock::UnblockedDamage(s, q);
    for (const Permanent& a : s.battlefield)
    {
        if (a.controller_index == me || !(a.card.IsCreature() || a.is_animated)) { continue; }
        if (a.card.HasKeyword(Keyword::Defender) || CombatPowerOf(a, s) <= 0) { continue; }
        h.threat += ctrlblock::UnblockedDamage(s, a);
        if (!ctrlblock::CanBlock(s, q, a)) { continue; }
        const ctrlblock::Duel d = ctrlblock::OneOnOne(s, q, a);
        if (d.a_dies) { h.kill = true; }
        if (!d.b_dies) { h.survive = true; }
        h.stop = std::max(h.stop, d.stopped);
    }
    return h;
}

namespace
{
struct AhStats
{
    unsigned long long seed = 0;
    long long calls[3] = {}, plans[3] = {}, holdable[3] = {}, variants[3] = {}, ns[3] = {};
    long long shape[8] = {};   // root-turn holdable classes by kill*4 + lethal-threat*2 + (dmg >= stop)
    long long pruned[4] = {};  // hold classes the heuristic prunes removed (see TurnSolver's fan)
    long long units_hold = 0, units_base = 0, cands_hold = 0, cands_base = 0;
};
thread_local std::vector<AhStats> t_ah;
AhStats& AhFor(const GameState& s)
{
    for (AhStats& a : t_ah) { if (a.seed == s.game_seed) { return a; } }
    if (t_ah.size() > 64) { t_ah.erase(t_ah.begin()); }   // a long-lived worker thread: old games' leftovers
    t_ah.emplace_back();
    t_ah.back().seed = s.game_seed;
    return t_ah.back();
}
}   // namespace

bool AhTraceOn()
{
    static const bool on = EnvOn("MTG_DUEL_AH_TRACE");   // PRINT ONLY, DEFAULT OFF
    return on;
}

void AhTraceFan(const GameState& s, int ctx, int plans, int holdable_plans, int variants, long long ns)
{
    AhStats& a = AhFor(s);
    a.calls[ctx] += 1;
    a.plans[ctx] += plans;
    a.holdable[ctx] += holdable_plans;
    a.variants[ctx] += variants;
    a.ns[ctx] += ns;
}

void AhTraceShape(const GameState& s, const HoldShape& h)
{
    AhFor(s).shape[(h.kill ? 4 : 0) + (h.threat >= h.life ? 2 : 0) + (h.dmg >= h.stop ? 1 : 0)] += 1;
}

void AhTracePruned(const GameState& s, int which) { AhFor(s).pruned[which & 3] += 1; }

void AhTraceRootCand(const GameState& s, bool hold, long long units)
{
    AhStats& a = AhFor(s);
    if (hold) { a.units_hold += units; ++a.cands_hold; }
    else { a.units_base += units; ++a.cands_base; }
}

void AhTraceDeclare(const GameState& s, const std::vector<int>& declared_numbers)
{
    const int me = s.active_player_index;
    AhStats& a = AhFor(s);
    auto pt = [&](const Permanent& p) {
        return p.card.m_name.str() + " " + std::to_string(CombatPowerOf(p, s)) + "/"
             + std::to_string(LethalToughness(p, s) - p.damage) + (p.tapped ? "T" : "");
    };
    std::string held, atk, mine, opp;
    for (const Permanent& p : s.battlefield)
    {
        if (!(p.card.IsCreature() || p.is_animated)) { continue; }
        if (p.controller_index != me) { opp += (opp.empty() ? "" : ", ") + pt(p); continue; }
        mine += (mine.empty() ? "" : ", ") + pt(p);
        const bool declared = std::find(declared_numbers.begin(), declared_numbers.end(), p.card.m_number)
                           != declared_numbers.end();
        if (declared) { atk += (atk.empty() ? "" : ", ") + p.card.m_name.str(); }
        else if (dmgrx::AttackHeld(s, p.card.m_number))
        {
            const HoldShape h = HoldShapeOf(s, p);
            held += (held.empty() ? "" : ", ") + p.card.m_name.str() + "{kill=" + std::to_string(h.kill ? 1 : 0)
                  + " surv=" + std::to_string(h.survive ? 1 : 0) + " stop=" + std::to_string(h.stop) + " dmg="
                  + std::to_string(h.dmg) + " threat=" + std::to_string(h.threat) + "}";
        }
    }
    std::string fan;
    for (int c = 0; c < 3; ++c)
    {
        fan += " c" + std::to_string(c) + "=" + std::to_string(a.calls[c]) + "/" + std::to_string(a.plans[c]) + "/"
             + std::to_string(a.holdable[c]) + "/" + std::to_string(a.variants[c]) + "/"
             + std::to_string(a.ns[c] / 1000) + "us";
    }
    std::string shp;
    for (int k = 0; k < 8; ++k) { shp += (k ? "," : "") + std::to_string(a.shape[k]); }
    std::string prn;
    for (int k = 0; k < 4; ++k) { prn += (k ? "," : "") + std::to_string(a.pruned[k]); }
    // The batch job (arms share seeds): a duel side's thread carries heurarm::t_job_name (DuelRunner
    // InstallThreadSettings); a goldfish batch game carries escstats::t_job.
    const char* job = heurarm::t_job_name != nullptr ? heurarm::t_job_name
                    : (escstats::t_job != nullptr ? escstats::t_job : "-");
    std::fprintf(stderr,
                 "[ah] job=%s real=%d seed=%llu T%d me=%d life=%d opp_life=%d held=[%s] atk=[%s] mine=[%s] opp=[%s]%s "
                 "shape=[%s] pruned=[%s] root_units hold=%lld/%lld base=%lld/%lld\n",
                 job, &s == t_ah_real ? 1 : 0, static_cast<unsigned long long>(s.game_seed), s.turn_number, me,
                 s.players[static_cast<std::size_t>(me)].life, s.players[static_cast<std::size_t>(1 - me)].life,
                 held.c_str(), atk.c_str(), mine.c_str(), opp.c_str(), fan.c_str(), shp.c_str(), prn.c_str(),
                 a.units_hold, a.cands_hold, a.units_base, a.cands_base);
    const unsigned long long seed = a.seed;
    a = AhStats{};
    a.seed = seed;
}

ExileAnswer DefenderAttackerExile(const GameState& s)
{
    ExileAnswer out;
    if (!s.duel_hex_search) { return out; }   // a duel side's state only (duel::PrepareDuelState stamps it)
    const int def = 1 - s.active_player_index;
    // Pass 1 (the common case ends here): a defender projection with a fade counter whose printed card exiles.
    int counters = 0, most = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != def || p.fade_counters < 1) { continue; }
        const CardDefinition* d = ProjectionBaseDef(p);
        if (d == nullptr || !d->params.fade_exile_target_creature) { continue; }
        counters += p.fade_counters;
        most = std::max(most, p.fade_counters);
    }
    if (counters <= 0) { return out; }
    out.capacity = counters;
    // Pass 2: the loop (SpellEffects.h PerformWaveOpalSweep's legality, on public facts). Opalescence crosses with its
    // definition (CrossSideCard); a Sterling Grove is a projection. With one Grove the Wave must exile it first (it
    // shrouds the Wave), so the loop needs a counter more; with two or more no loop is possible.
    bool opal = false;
    int groves = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != def || p.card.m_number < GameState::kDuelProjectionBase) { continue; }
        const CardDefinition* d = ProjectionBaseDef(p);
        if (d == nullptr) { continue; }
        if (d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; }
        if (d->params.grants_other_enchantments_shroud) { ++groves; }
    }
    if (opal && groves <= 1 && most >= 1 + groves)
    {
        out.loop = true;
        out.capacity = kUnbounded;
    }
    return out;
}

namespace
{
// This combat's damage to the defender from the attackers still on the battlefield (`nums`), blocks ignored: the
// defender's after-attackers exile comes before its blocks, and what it removes is what would have connected.
int IncomingDamage(const GameState& s, const std::vector<int>& nums)
{
    int dmg = 0;
    for (const int n : nums)
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number != n) { continue; }
            dmg += ctrlblock::UnblockedDamage(s, p);
            break;
        }
    }
    return dmg;
}
}   // namespace

int ApplyDefenderAttackerExile(GameState& s, std::vector<int>& atk_idx, int& declared_n)
{
    if (atk_idx.empty() || !s.duel_hex_search) { return 0; }
    const ExileAnswer ans = DefenderAttackerExile(s);
    if (ans.capacity <= 0) { return 0; }
    const int def = 1 - s.active_player_index;
    const int me = s.active_player_index;
    std::vector<int> ids;
    for (const int i : atk_idx) { ids.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::vector<int> decl_nums = DeclaredNumbers(s, atk_idx, declared_n);

    // S12FIX-FC2 (d3; logs/duel/s12fix-fc2.md; MTG_DUEL_DEF_WAVE_RESERVE, DEFAULT OFF -- a model of the defender's CHOICE,
    // a lever for its A/B and the USER's call, USER question Q3). THE DEFENDER KEEPS ITS WAVE'S LAST COUNTERS FOR THE LOOP.
    // The picks below spend a counter on every attacker whose exile removes damage, until the counters run out, so a
    // Wave that would have looped next turn is drained: S10r__Merfolk__EE__00 r4 (seq 46-50), the model took EE's Wave
    // from 5 to 0 over Merfolk's T4 and T5 attacks in every T5-T6 lookahead turn that had a Wave and an Opalescence
    // (11853 of 11853), while the real Enchanted Evening exiled 2 of 3 attackers, kept 3 counters, cast Opalescence and
    // looped at its next turn. With the lever on, when this sample shows the defender's Opalescence arriving (its dealt
    // hand holds one, or its development forecast puts one on its board: g_loop_upkeeps, the number
    // of its upkeeps before that turn) and the loop is not live yet, the most-charged Wave keeps
    //     reserve = upkeeps + 1 (the self-exile) + groves (one Sterling Grove to exile first)
    // counters -- exactly what the loop needs once fading has taken its counters (the real EE kept 3 = 1 + 1 + 1) -- and
    // only the rest is spent. Not kept when it cannot help (two or more Groves: no loop; the Wave already below the
    // reserve: the loop is out of reach), and never when this combat would then kill the defender (its unblocked damage
    // after the reserved picks reaches its life): facing lethal it spends everything, as before. Only the spend changes:
    // every line is still offered, the capacity (DefenderShowsAnswer) is unchanged.
    static const bool s_reserve_on = EnvOn("MTG_DUEL_DEF_WAVE_RESERVE");   // DEFAULT OFF
    int reserve = 0, keeper = 0;   // keeper = the reserving Wave's card number
    if (s_reserve_on && !ans.loop && g_loop_upkeeps != nullptr)
    {
        const int upkeeps = g_loop_upkeeps(s);
        int groves = 0, most = 0;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != def) { continue; }
            const CardDefinition* d = ProjectionBaseDef(p);
            if (d == nullptr) { continue; }
            if (d->params.grants_other_enchantments_shroud) { ++groves; }
            if (d->params.fade_exile_target_creature && p.fade_counters > most) { most = p.fade_counters; keeper = p.card.m_number; }
        }
        if (upkeeps > 0 && groves <= 1 && most >= upkeeps + 1 + groves) { reserve = upkeeps + 1 + groves; }
    }

    // The defender's picks, best first. A candidate is any creature of ours the Wave may target (an attacker, or a
    // creature at home whose leaving shrinks the attack: a lord). Its worth is the damage its leaving removes, measured
    // by taking it off the battlefield for the count (a lord's grant goes with it). Ties: the attacker over a creature at
    // home, then the higher combat value, then battlefield order. Without the loop a pick must remove damage (a spent
    // counter on a creature that deals none is no answer); under the loop every attacker goes (the always-sweep).
    std::vector<int> alive;   // attackers still counted
    std::vector<int> picks;
    const auto choose = [&](int cap)
    {
        alive = ids;
        picks.clear();
        while (static_cast<int>(picks.size()) < cap)
        {
            const int base = IncomingDamage(s, alive);
            if (base <= 0 && !ans.loop) { break; }
            int best_num = 0, best_gain = -1, best_atk = -1, best_val = -1;
            for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
            {
                const Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
                if (q.controller_index != me) { continue; }
                const int num = q.card.m_number;
                if (std::find(picks.begin(), picks.end(), num) != picks.end()) { continue; }
                if (!FadeExileTargetLegal(s, q, def)) { continue; }
                const bool attacking = std::find(alive.begin(), alive.end(), num) != alive.end();
                if (ans.loop && !attacking) { continue; }   // the loop sweeps the attack itself
                const int val = std::max(0, CombatPowerOf(q, s)) + std::max(0, LethalToughness(q, s));
                // Off the battlefield for the count, then back in place (nothing else reads `s` meanwhile).
                Permanent held = std::move(s.battlefield[static_cast<std::size_t>(bi)]);
                s.battlefield.erase(s.battlefield.begin() + bi);
                std::vector<int> rest;
                for (const int n : alive) { if (n != num) { rest.push_back(n); } }
                const int gain = base - IncomingDamage(s, rest);
                s.battlefield.insert(s.battlefield.begin() + bi, std::move(held));
                if (!ans.loop && gain <= 0) { continue; }
                const bool better = gain != best_gain ? gain > best_gain
                                  : (attacking ? 1 : 0) != best_atk ? attacking
                                  : val > best_val;
                if (better) { best_num = num; best_gain = gain; best_atk = attacking ? 1 : 0; best_val = val; }
            }
            if (best_num == 0) { break; }
            picks.push_back(best_num);
            alive.erase(std::remove(alive.begin(), alive.end(), best_num), alive.end());
        }
    };
    choose(ans.capacity - reserve);
    if (reserve > 0 && IncomingDamage(s, alive) >= s.players[static_cast<std::size_t>(def)].life)
    {
        reserve = 0;   // d3: facing lethal the defender spends everything
        choose(ans.capacity);
    }
    if (picks.empty()) { return 0; }

    // Pay and exile. Each exile spends one counter of a Wave projection that still has one (the most-charged first);
    // under the loop the self-exile refunds them and the creature is exiled for good (no link).
    int exiled = 0;
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;   // a projection of the other side's response: no play events, ever
    for (const int target : picks)
    {
        int wi = -1;
        // d3: the spendable counters of a Wave -- all of them, less the reserve on the keeping Wave.
        const auto spendable = [&](const Permanent& w) { return w.fade_counters - (w.card.m_number == keeper ? reserve : 0); };
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            const Permanent& w = s.battlefield[static_cast<std::size_t>(i)];
            if (w.controller_index != def || spendable(w) < 1) { continue; }
            const CardDefinition* d = ProjectionBaseDef(w);
            if (d == nullptr || !d->params.fade_exile_target_creature) { continue; }
            if (wi < 0 || spendable(w) > spendable(s.battlefield[static_cast<std::size_t>(wi)])) { wi = i; }
        }
        if (wi < 0) { break; }
        Permanent& w = s.battlefield[static_cast<std::size_t>(wi)];
        if (!ans.loop) { --w.fade_counters; }
        const int src = w.card.m_number;
        const std::string src_name = w.card.m_name.str();
        if (FadeExilePermanent(s, def, src, src_name, target, /*linked=*/!ans.loop)) { ++exiled; }
    }
    g_tap_speculating = spec;
    RefindAttackersAfterCombat(s, atk_idx, ids);
    declared_n = RecountDeclared(s, atk_idx, decl_nums);
    return exiled;
}

int ApplyDefenderHandForce(GameState& s, std::vector<int>& atk_idx, int& declared_n)
{
    if (atk_idx.empty() || !s.duel_hex_search || duelhook::g_defender_hand == nullptr) { return 0; }
    static const bool on = EnvOn("MTG_DUEL_DEF_HAND_FOV", true);   // DEFAULT ON; =0 = the A/B control arm
    if (!on) { return 0; }
    const std::vector<Card>* hand = duelhook::g_defender_hand(s);
    if (hand == nullptr || hand->empty()) { return 0; }
    // The Forces in the sampled hand and the green nonland cards that could pay a pitch (a Force pays for another).
    const CardDefinition* fov = nullptr;
    int forces = 0, green_other = 0;
    for (const Card& c : *hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);   // hand cards are name-only handles
        if (d == nullptr || d->card.IsLand()) { continue; }
        if (d->card.m_name.str() == "Force of Vigor" && d->params.destroy_up_to_artifacts_enchantments > 0)
        {
            ++forces;
            if (fov == nullptr) { fov = d; }
        }
        else if (d->card.HasColor(Color::Green)) { ++green_other; }
    }
    if (forces == 0 || fov == nullptr) { return 0; }
    const int def = 1 - s.active_player_index;
    const int me = s.active_player_index;
    if (AllSpellsCastLocked(s, def)) { return 0; }   // P11: a responder locked this turn casts nothing
    int lands = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == def && p.card.IsLand() && !p.tapped) { ++lands; } }
    // Mana first (it dominates the pitch, DuelRunner FovPayable), then pitches: k pitched Forces need k other green
    // cards, and an uncast Force is green too.
    const int paid = std::min(forces, lands / std::max(1, fov->card.m_mana_cost.ManaValue()));
    const int left = forces - paid;
    const int pitched = std::min(left, (green_other + left) / 2);
    const int casts = paid + pitched;
    const int per = std::max(1, fov->params.destroy_up_to_artifacts_enchantments);
    const int capacity = casts * per;
    if (capacity <= 0) { return 0; }

    std::vector<int> ids;
    for (const int i : atk_idx) { ids.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::vector<int> decl_nums = DeclaredNumbers(s, atk_idx, declared_n);
    const std::uint32_t colors = fov->card.m_color_mask;
    // The defender's picks, best first: the permanent of ours whose leaving removes the most of this combat's damage
    // (measured by taking it off the board: a lord's grant goes with it). Ties: an attacker, then the higher combat value,
    // then battlefield order. A pick must remove damage (a Force on a creature that deals none is no answer).
    std::vector<int> alive = ids;
    std::vector<int> picks;
    while (static_cast<int>(picks.size()) < capacity)
    {
        const int base = IncomingDamage(s, alive);
        if (base <= 0) { break; }
        int best_num = 0, best_gain = 0, best_atk = -1, best_val = -1;
        for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
            if (q.controller_index != me) { continue; }
            const int num = q.card.m_number;
            if (std::find(picks.begin(), picks.end(), num) != picks.end()) { continue; }
            if (!DestroyUpToArtEnchTargetLegal(s, def, q, colors)) { continue; }
            const bool attacking = std::find(alive.begin(), alive.end(), num) != alive.end();
            const int val = std::max(0, CombatPowerOf(q, s)) + std::max(0, LethalToughness(q, s));
            Permanent held = std::move(s.battlefield[static_cast<std::size_t>(bi)]);
            s.battlefield.erase(s.battlefield.begin() + bi);
            std::vector<int> rest;
            for (const int n : alive) { if (n != num) { rest.push_back(n); } }
            const int gain = base - IncomingDamage(s, rest);
            s.battlefield.insert(s.battlefield.begin() + bi, std::move(held));
            if (gain <= 0) { continue; }
            const bool better = gain != best_gain ? gain > best_gain
                              : (attacking ? 1 : 0) != best_atk ? attacking
                              : val > best_val;
            if (better) { best_num = num; best_gain = gain; best_atk = attacking ? 1 : 0; best_val = val; }
        }
        if (best_num == 0) { break; }
        picks.push_back(best_num);
        alive.erase(std::remove(alive.begin(), alive.end(), best_num), alive.end());
    }
    if (picks.empty()) { return 0; }

    // Resolve: one Force per `per` picks, through the real resolver (a projection of the defender's spell: no events).
    int destroyed = 0;
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;
    for (std::size_t i = 0; i < picks.size(); i += static_cast<std::size_t>(per))
    {
        std::vector<int> set(picks.begin() + static_cast<std::ptrdiff_t>(i),
                             picks.begin() + static_cast<std::ptrdiff_t>(std::min(picks.size(), i + static_cast<std::size_t>(per))));
        std::vector<int> departed;
        ResolveDestroyUpToArtEnch(s, def, *fov, DestroyUpToArtEnchPin(set), &departed);
        destroyed += static_cast<int>(departed.size());
    }
    g_tap_speculating = spec;
    RefindAttackersAfterCombat(s, atk_idx, ids);
    declared_n = RecountDeclared(s, atk_idx, decl_nums);
    return destroyed;
}

// s12fix-cyc item 5 (FIX-QUEUE #23; set11 S11__Cyclone__EE__01 seq 89-96, S10r__Cyclone__EE__01 seq 50-53): THE DEFENDER'S
// FREE FORCE OF VIGOR AT A REPLACED CYCLE, from its SAMPLED hand. ApplyDefenderHandForce above models that hand's Force only
// in the declare-attackers window, so an own-turn search of Unpredictable Cyclone never met the window the real game opens
// at each cycle whose draw a replacer would replace (AIEngine's executor, duelhook::t_cycle_response; DuelRunner
// CycleResponse): there Enchanted Evening pitches Force of Vigor on the Cyclone, the replacement no longer applies and the
// cycle simply draws. Set11 G4 r6: all 8 worlds read "win T6" for Song, Song, Long-Term Plans, Cyclone, Curator cycle
// while about 1 EE hand in 3 holds a Force and a green card to pitch; the real Force fizzled the combo, as in G6.
// The model: right before the replacement (TurnSolver's cyclone_replaced_draw, search and rollout only), on the turn the
// current development forecast was made for, the defender's hand AS THAT SAMPLE DEALT IT casts each Force it can pay (mana
// first: four of its untapped lands each, else the pitch of another green nonland card of that hand), each destroying up
// to two of our REPLACERS it may target, through the real resolver. The defender's best response: every replacer gone
// turns a free-cast walk into a plain draw. Never clairvoyant (the sample's hand, not the real one); nothing is removed
// from the search (every line stays offered; only the predicted outcome of a cycle into a live answer is the real one).
// Stated approximations, as ApplyDefenderHandForce's: the hand is the sample's at our turn start (a Force already spent
// this turn, in this window or the combat one, is not subtracted), and a projection land makes any colour.
// MTG_DUEL_DEF_HAND_CYCLE_FOV (DEFAULT ON: the window of the USER's 2026-12-13 ruling that the active side models Enchanted
// Evening's defence, which MTG_DUEL_DEF_HAND_FOV ships; =0 = the A/B control arm). Returns the permanents destroyed.
// Declared in TurnSolver.cpp and the unit test, not in DuelDefenderModel.h (kept untouched for the incremental build).
bool DefHandCycleFovOn()
{
    static const bool on = EnvOn("MTG_DUEL_DEF_HAND_CYCLE_FOV", true);   // DEFAULT ON; =0 = the A/B control arm
    return on;
}
int DefenderHandForceCasts(const std::vector<Card>& hand, int untapped_lands, const CardDefinition** fov_out)
{
    const CardDefinition* fov = nullptr;
    int forces = 0, green_other = 0;
    for (const Card& c : hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);   // hand cards are name-only handles
        if (d == nullptr || d->card.IsLand()) { continue; }
        if (d->card.m_name.str() == "Force of Vigor" && d->params.destroy_up_to_artifacts_enchantments > 0)
        {
            ++forces;
            if (fov == nullptr) { fov = d; }
        }
        else if (d->card.HasColor(Color::Green)) { ++green_other; }
    }
    if (fov_out != nullptr) { *fov_out = fov; }
    if (forces == 0 || fov == nullptr) { return 0; }
    // Mana first (it dominates the pitch, DuelRunner FovPayable), then pitches: k pitched Forces need k other green
    // cards, and an uncast Force is green too (ApplyDefenderHandForce's count).
    const int paid = std::min(forces, untapped_lands / std::max(1, fov->card.m_mana_cost.ManaValue()));
    const int left = forces - paid;
    const int pitched = std::min(left, (green_other + left) / 2);
    return paid + pitched;
}
int ApplyDefenderHandForceAtCycle(GameState& s, const CardDefinition& cycled)
{
    if (!s.duel_hex_search || duelhook::g_defender_hand == nullptr || !DefHandCycleFovOn()) { return 0; }
    const int me = s.active_player_index;
    if (me < 0 || me > 1 || CycleDrawReplacer(s, me, cycled) == nullptr) { return 0; }
    const std::vector<Card>* hand = duelhook::g_defender_hand(s);
    if (hand == nullptr || hand->empty()) { return 0; }
    const int def = 1 - me;
    if (AllSpellsCastLocked(s, def)) { return 0; }   // P11: a responder locked this turn casts nothing
    int lands = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == def && p.card.IsLand() && !p.tapped) { ++lands; } }
    const CardDefinition* fov = nullptr;
    const int casts = DefenderHandForceCasts(*hand, lands, &fov);
    if (casts <= 0 || fov == nullptr) { return 0; }
    const int per = std::max(1, fov->params.destroy_up_to_artifacts_enchantments);
    const std::uint32_t colors = fov->card.m_color_mask;
    std::vector<int> picks;
    for (const Permanent& q : s.battlefield)
    {
        if (static_cast<int>(picks.size()) >= casts * per) { break; }
        if (q.controller_index != me) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
        if (d == nullptr || !d->params.cycle_draw_exile_shared_type_freecast) { continue; }
        if (!DestroyUpToArtEnchTargetLegal(s, def, q, colors)) { continue; }
        picks.push_back(q.card.m_number);
    }
    if (picks.empty()) { return 0; }
    int destroyed = 0;
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;
    for (std::size_t i = 0; i < picks.size(); i += static_cast<std::size_t>(per))
    {
        std::vector<int> set(picks.begin() + static_cast<std::ptrdiff_t>(i),
                             picks.begin() + static_cast<std::ptrdiff_t>(std::min(picks.size(), i + static_cast<std::size_t>(per))));
        std::vector<int> departed;
        ResolveDestroyUpToArtEnch(s, def, *fov, DestroyUpToArtEnchPin(set), &departed);
        destroyed += static_cast<int>(departed.size());
    }
    g_tap_speculating = spec;
    return destroyed;
}

bool TapsOutIntoHexTax(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel)
{
    if (!s.duel_hex_search || sel.empty() || !HexTaxOrderOn()) { return false; }
    bool counterable = false;
    int mv = 0;
    for (const int j : sel)
    {
        if (j < 0 || j >= static_cast<int>(cands.size())) { continue; }
        const Action& a = cands[static_cast<std::size_t>(j)];
        mv += a.cost.ManaValue();
        if (a.kind != Action::Kind::CastFromHand || counterable) { continue; }
        const CardDefinition* d = CardDatabase::Instance().Lookup(a.card_name);
        if (d != nullptr && !d->card.IsCreature() && !SpellUncounterableNow(s, *d, s.active_player_index))   // P24 / E42
        { counterable = true; }
    }
    if (!counterable || !DuelOtherSideShowsHexcatcher(s)) { return false; }
    return mv >= AvailableManaPool(s).Total();
}

// S12FIX-DECK3 item 1 (set 11 FIX-QUEUE #39; logs/duel/s12fix-deck3.md). THE DEFENDER'S WAVE ANSWERS ITS OWN REMOVAL.
// The Wave model above (ApplyDefenderAttackerExile) prices a Parallax Wave only in the rollout COMBAT. A spell of ours
// that removes the Wave projection (Sink into Stupor's bounce; Force of Vigor's destroy) simply took it away, so the
// own-turn search saw "bounce the Wave in main 1, then swing for lethal" with no Wave in the combat:
// AB__CH__EE__Merfolk__00 r4 seq 41 -- all 8 worlds proposed {land + Sink into Stupor -> Parallax Wave} as "win T4". In the
// real game Enchanted Evening answered in its after-cast window: with the Sink on the stack it spent the Wave's counters
// exiling Kumena's Speaker, Lord of Atlantis, Master of the Pearl Trident and Merfolk Mistbinder; the Wave left, they came
// back as NEW objects (CR 400.7, summoning sick, CR 302.6), and Merfolk lost that attack -- and, after the Wave was recast,
// the next one (r5 seq 53). A Wave that is leaving loses its counters anyway, so spending them in response costs the
// defender nothing: the response is its dominant play whenever an exile removes something (a creature that could still
// attack this turn returns unable to; a token ceases to exist, CR 111.7).
// Modelled here, SEARCH AND ROLLOUT ONLY (GameState::duel_hex_search; the caller skips the active side's REAL state,
// duelhook::t_real, whose spell meets the defender's real after-cast window), called with the removal spell on the stack,
// BEFORE it resolves: the Wave projection `wave_number` (the defender's, a fade-exile source with a counter) exiles our
// creatures best-first -- tokens, then (before combat only: `pre_combat`) every creature that could still attack this turn
// (CanAttackFull) and would lose that by re-entering (no haste keyword), highest combat power first -- one counter each,
// LINKED to the Wave (FadeExilePermanent), so when the removal resolves the Wave's leave trigger returns them
// (ReturnExiledUntilLeaves: PutCardOntoBattlefield, a new object). With the Wave + Opalescence loop live
// (DefenderAttackerExile().loop) the counters come back, so every targetable creature is exiled for good (unlinked), as
// the combat model's loop branch does. Nothing is removed from the search: every line is still offered (the bounce in
// main 1, at the end step, or not at all); only the predicted outcome of removing a charged Wave is the real one.
// Stated approximations: (1) only the removed Wave's own counters answer (a second Wave's exiles would be the combat
// model's); (2) the loop's self-exile in response (the Wave dodging the removal and returning with five counters) is not
// modelled, only the for-good exiles; (3) a returning creature's enter triggers fire (the real ones would too).
// MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE (DEFAULT ON: a model correction in the line of the USER's 2026-12-13 ruling that
// the active side models Enchanted Evening's defence; =0 is the A/B control arm). Returns the creatures exiled.
bool WaveRemovalResponseOn()
{
    static const bool env = EnvOn("MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE", true);   // DEFAULT ON; =0 off
    return env;
}
int ApplyDefenderWaveRemovalResponse(GameState& s, int wave_number, bool pre_combat)
{
    if (!s.duel_hex_search || wave_number <= 0 || !WaveRemovalResponseOn()) { return 0; }
    const int def = 1 - s.active_player_index;
    const int me = s.active_player_index;
    const auto find_wave = [&s, def, wave_number]() -> int
    {
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            const Permanent& w = s.battlefield[static_cast<std::size_t>(i)];
            if (w.card.m_number != wave_number || w.controller_index != def) { continue; }
            const CardDefinition* d = ProjectionBaseDef(w);
            return (d != nullptr && d->params.fade_exile_target_creature) ? i : -1;
        }
        return -1;
    };
    const int wi0 = find_wave();
    if (wi0 < 0 || s.battlefield[static_cast<std::size_t>(wi0)].fade_counters < 1) { return 0; }
    const bool loop = DefenderAttackerExile(s).loop;
    const int cap = loop ? kUnbounded : s.battlefield[static_cast<std::size_t>(wi0)].fade_counters;
    const std::string src_name = s.battlefield[static_cast<std::size_t>(wi0)].card.m_name.str();

    // The picks, best first: rank 2 = a token (it ceases to exist), rank 1 = a creature the exile costs its attack (or,
    // under the loop, any creature: it is gone for good); ties by combat power, then battlefield order.
    struct Pick { int num; int rank; int power; int pos; };
    std::vector<Pick> picks;
    for (int bi = 0; bi < static_cast<int>(s.battlefield.size()); ++bi)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
        if (q.controller_index != me || !FadeExileTargetLegal(s, q, def)) { continue; }
        const bool token = q.is_token || GameState::IsSpawnNumber(q.card.m_number);
        int rank = 0;
        if (token) { rank = 2; }
        else if (loop) { rank = 1; }
        else if (pre_combat && CanAttackFull(q, s.battlefield, me) && !q.card.HasKeyword(Keyword::Haste)) { rank = 1; }
        if (rank == 0) { continue; }
        picks.push_back({ q.card.m_number, rank, std::max(0, CombatPowerOf(q, s)), bi });
    }
    if (picks.empty()) { return 0; }
    std::stable_sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b)
    {
        if (a.rank != b.rank) { return a.rank > b.rank; }
        if (a.power != b.power) { return a.power > b.power; }
        return a.pos < b.pos;
    });
    int exiled = 0;
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;   // a projection of the other side's response: no play events, ever
    for (const Pick& pk : picks)
    {
        if (exiled >= cap) { break; }
        const int wi = find_wave();
        if (wi < 0) { break; }
        Permanent& w = s.battlefield[static_cast<std::size_t>(wi)];
        if (!loop)
        {
            if (w.fade_counters < 1) { break; }
            --w.fade_counters;   // the cost (CR 602.2b)
        }
        if (FadeExilePermanent(s, def, wave_number, src_name, pk.num, /*linked=*/!loop)) { ++exiled; }
    }
    g_tap_speculating = spec;
    return exiled;
}
}   // namespace dueldef
