#pragma once
// THE DAMAGE LIFE FLOOR (Elderscale Wurm; set8 fix group `floor`, item 1, logs/duel/s8fix-floor.md).
//
// Elderscale Wurm: "As long as you have 7 or more life, damage that would reduce your life total to less than 7 reduces
// it to 7 instead." (CR 614.1a: a replacement effect on how DAMAGE changes a life total.) The card's one param
// (CardParams::etb_life_floor) names the floor of both halves: its ETB ("if your life total is less than 7, your life
// total becomes 7", SpellEffects.h) and this ongoing replacement. 0 = no floor.
//
// What the replacement does and does not touch (Gatherer rulings):
//   * only DAMAGE: a "loses N life" effect, a life payment (CR 119.4 / 119.8) or a drain is not damage and goes through;
//   * the damage is still DEALT in full -- lifelink, "deals combat damage to a player" triggers, infect and the
//     opponent-was-dealt-damage bookkeeping see the whole amount; only the life total's change is replaced;
//   * it applies while the player is AT OR ABOVE the floor: a player already below it takes damage normally;
//   * simultaneous damage (combat, CR 510.2) is one event, but flooring each part in turn gives the same total (the first
//     part to cross lands on the floor, and every later part finds the player at the floor), so the per-attacker sites
//     may floor each hit.
//
// WHY ONE HELPER. The floor used to be applied only where the opponent's damage reaches a duel side's REAL state
// (DuelChannel ReplayLife). Every PROJECTION of damage to a player ignored it: the development forecast's burn and the
// race lookahead's combat in our own-turn search, the race leaf, the clock projection of the attack hold-back, and the
// other side's own search (which sees our Elderscale as a projection "<name> (opp)"). So Stompy at 6 life against Burn
// valued Natural Order -> Elderscale Wurm exactly like a vanilla 7/7 (S8__MBurn__Stompy__02 seq 57: Rift Bolt took the
// projected 7 to 4, a burn topdeck then killed us in every world). Every such site now asks this header.
//
// COST. The floor can bind only when the damage would take the player below the LARGEST floor any loaded card has
// (CardDatabase::MaxDamageLifeFloor), so every other hit is one integer compare; the board scan runs only on a hit that
// ends below that bound (near-lethal damage). A game with no floor permanent therefore gets exactly the old result.
//
// MTG_DUEL_LIFE_FLOOR_PROJ (heurarm DUEL_LIFE_FLOOR_PROJ): DEFAULT ON (a rules-modelling fix, CR 614); =0 is the A/B
// control arm that restores the old projections (the floor only in DuelChannel ReplayLife, which ignores the lever).
#include "GameState.h"
#include "../cards/CardDatabase.h"
#include "../ai/HeuristicArm.h"
#include "EnvFlags.h"

#include <string>
#include <unordered_map>

namespace lifefloor
{
// The printed definition that carries `p`'s abilities: its own, or -- for a duel projection "<name> (opp)", which has no
// definition (def_absent) -- the printed card's, looked up by name (the dueldef::ProjectionBaseDef rule). nullptr for a
// token or an unknown card.
// The projection's answer is memoised per thread by its interned name (a name's string never moves), so the race leaf's
// per-call FloorOf costs one pointer-keyed hash per projection, not a string build and a by-name lookup.
inline const CardDefinition* FloorDefOf(const Permanent& p)
{
    if (!p.def_absent) { return CardDatabase::Instance().LookupCached(p.card); }
    const std::string& n = p.card.m_name.str();
    thread_local std::unordered_map<const std::string*, const CardDefinition*> t_proj;
    const auto it = t_proj.find(&n);
    if (it != t_proj.end()) { return it->second; }
    static const std::string kSuffix = " (opp)";
    const CardDefinition* d = nullptr;
    if (n.size() > kSuffix.size() && n.compare(n.size() - kSuffix.size(), kSuffix.size(), kSuffix) == 0)
    { d = CardDatabase::Instance().Lookup(n.substr(0, n.size() - kSuffix.size())); }
    t_proj.emplace(&n, d);
    return d;
}

// The damage life floor of `player` on `s`: the largest etb_life_floor among the permanents it controls (its own and
// projections alike); 0 = none. A board scan: callers that run per hit go through LifeAfterDamage's cheap exit first.
inline int FloorOf(const GameState& s, int player)
{
    if (CardDatabase::Instance().MaxDamageLifeFloor() <= 0) { return 0; }
    int f = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != player) { continue; }
        const CardDefinition* d = FloorDefOf(p);
        if (d != nullptr && d->params.etb_life_floor > f) { f = d->params.etb_life_floor; }
    }
    return f;
}

// The rule itself, on a known floor: the life total after `amount` damage to a player at `life` with floor `floor`.
inline int ApplyFloor(int life, int amount, int floor)
{
    const int raw = life - amount;
    return (amount > 0 && floor > 0 && life >= floor && raw < floor) ? floor : raw;
}

// MTG_DUEL_LIFE_FLOOR_PROJ (DEFAULT ON; =0 = the A/B control arm: the projections ignore the floor, as before set8).
inline bool ProjOn()
{
    static const bool env = EnvOn("MTG_DUEL_LIFE_FLOOR_PROJ", true);
    return heurarm::Flag(heurarm::DUEL_LIFE_FLOOR_PROJ, env);
}

// The floor of `player` on `s` as the projections use it: FloorOf, or 0 with the lever off.
inline int ProjFloorOf(const GameState& s, int player) { return ProjOn() ? FloorOf(s, player) : 0; }

// THE ONE HELPER: the life total of `player` (now at `life`) after `amount` DAMAGE on board `s`. Cheap exit first: the
// floor cannot bind when the result stays at or above every loaded card's floor.
inline int LifeAfterDamage(const GameState& s, int player, int life, int amount)
{
    const int raw = life - amount;
    if (amount <= 0 || raw >= CardDatabase::Instance().MaxDamageLifeFloor()) { return raw; }
    if (!ProjOn()) { return raw; }
    return ApplyFloor(life, amount, FloorOf(s, player));
}

// LoseLife for DAMAGE to a player (CR 120.3a): the floor first, then LoseLife's own "can't lose life" lock. Returns the
// life actually lost. The caller keeps every rider of the damage (MarkPlayerDealtDamage, lifelink, triggers) at the
// full amount dealt -- the floor changes only the life total.
// NOT on the other side in a duel driver's REAL state (`&s == g_duel_life_real`, player 1): there each damage to the
// other side is RECORDED at its full amount (GameState::MarkPlayerDealtDamage -> NoteDuelLife) beside the net life
// change, the owner replays every event through its own floor (DuelChannel ReplayLife), and the message's raw remainder
// is the net change minus the events -- flooring the projection here as well would hand that floor back to the owner
// as a "rest" gain. The owner's replay is the real application; the sender's projection keeps the raw subtraction.
inline int LoseLifeToDamage(GameState& s, int player, int amount)
{
    if (amount <= 0 || player < 0 || player > 1 || (player >= 1 && &s == g_duel_life_real))
    { return LoseLife(s, player, amount); }
    const int life = s.players[static_cast<std::size_t>(player)].life;
    return LoseLife(s, player, life - LifeAfterDamage(s, player, life, amount));
}
}   // namespace lifefloor
