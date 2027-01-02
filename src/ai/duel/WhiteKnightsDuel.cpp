#include "WhiteKnightsDuel.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameState.h"
#include "../../core/SpellEffects.h"

#include <algorithm>
// White Knights duel overrides (see WhiteKnightsDuel.h; docs/design/duel-stage2-wknights.md). The out-of-line DuelName()
// anchors the class's vtable in this file.

const char* WhiteKnightsDuel::DuelName() const { return "WhiteKnightsDuel"; }

namespace wkduel
{
bool ThreatOn()
{
    if (t_force_threat >= 0) { return t_force_threat != 0; }
    static const bool s_env = EnvOn("MTG_DUEL_WK_THREAT", true);   // DEFAULT ON (an order); =0 = no declaration
    return s_env;
}
bool UaOn()
{
    if (t_force_ua >= 0) { return t_force_ua != 0; }
    static const bool s_env = EnvOn("MTG_DUEL_WK_UA", true);   // DEFAULT ON (USER R2-37 / Q3 on the same card); =0 = goldfish prune
    return s_env;
}
bool RealDuel(const GameState& s)
{
    const int opp = 1 - s.active_player_index;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == opp && p.card.m_number >= GameState::kDuelProjectionBase) { return true; } }
    return false;
}
}  // namespace wkduel

// ==== WK1: WHITE KNIGHTS' THREAT TIERS ================================================================================
// WHY. With no declaration the opponent's removal order is the generic RemovalValue (nonland, mana value, untapped), so
// Midrange Burn's Bolt, Mill's Fatal Push, EE's Oblivion Ring / Parallax Wave and 8 Rack's Dismember rank Hero of
// Bladehold (MV 4) over Knight Exemplar (MV 3) and a Benalish Marshal the same as a Silverblade Paladin -- but the deck's
// damage comes from its MULTIPLIERS: Knight Exemplar makes every other Knight indestructible (burn, destroy and combat
// damage then kill only the Exemplar), Kinsbaile Cavalier doubles every Knight's damage, Hero of Bladehold adds two
// attacking Soldiers and a battle cry each swing, Benalish Marshal pumps the whole team, a paired Silverblade doubles two
// bodies. An ORDER only: every target stays searched, ties of the search keep going to the first.
// Read from the REMOVER's state (our permanents are projections there: "<name> (opp)", baked P/T, a baked double strike;
// Knight Exemplar's grant comes from the projected lord's live twin). Public information only: the battlefield.
//   T1  Knight Exemplar while another Knight of ours is out (+45, the indestructible grant), Kinsbaile Cavalier with two
//       or more other Knights (+40), Hero of Bladehold (+38), Benalish Marshal (+30, +1 per other creature of ours, at most
//       +9), a paired Silverblade Paladin (+25; read as "has double strike" on the projection), Adeline with 4+ power
//       (+20 + her power, at most +15).
//   T2  every other creature by combat power (double strike counts twice), +5 battle cry (Accorder Paladin), +3 the
//       token maker (Worthy Knight); Knight Exemplar / Kinsbaile / Adeline outside their T1 condition; Aether Vial and
//       Sol Ring (the charge counters do not travel to a projection).
//   T3  lands, Remote Farm (two mana, nonbasic) above a Plains.
namespace
{
bool IsKnightName(const std::string& n)
{
    return n == "Dauntless Bodyguard" || n == "Basri, Tomorrow's Champion" || n == "Venerable Knight" || n == "Worthy Knight"
        || n == "Accorder Paladin" || n == "Knight Exemplar" || n == "Benalish Marshal" || n == "Silverblade Paladin"
        || n == "Adeline, Resplendent Cathar" || n == "Hero of Bladehold" || n == "Kinsbaile Cavalier";
}
bool IsBody(const Permanent& q) { return q.card.IsCreature() || q.is_animated; }
// Our OTHER Knights on the battlefield (by printed name or live subtype; projections carry the printed subtypes).
int OtherKnights(const GameState& s, const Permanent& p)
{
    int n = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != p.controller_index || q.card.m_number == p.card.m_number || !IsBody(q)) { continue; }
        if (IsKnightName(duelprov::BaseName(q)) || CardHasSubtype(q.card, "Knight")) { ++n; }
    }
    return n;
}
int OtherBodies(const GameState& s, const Permanent& p)
{
    int n = 0;
    for (const Permanent& q : s.battlefield)
    { if (q.controller_index == p.controller_index && q.card.m_number != p.card.m_number && IsBody(q)) { ++n; } }
    return n;
}
}  // namespace

int WhiteKnightsDuel::ThreatTier(const GameState& s, int perm_index, const ThreatCtx& /*ctx*/) const
{
    if (!wkduel::ThreatOn() || perm_index < 0 || perm_index >= static_cast<int>(s.battlefield.size())) { return 0; }
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const std::string n = duelprov::BaseName(p);
    constexpr int T = kThreatTierStep;
    if (p.card.IsLand() && !p.is_animated) { return 1 * T + (n == "Remote Farm" ? 5 : 0); }
    if (n == "Aether Vial" || n == "Sol Ring") { return 2 * T + (n == "Aether Vial" ? 12 : 8); }
    if (!IsBody(p)) { return 0; }
    const int power = std::max(0, CombatPowerOf(p, s));
    const bool ds = CreatureHasDoubleStrike(p, s);
    const int knights = OtherKnights(s, p);
    if (n == "Knight Exemplar" && knights >= 1) { return 3 * T + 45; }
    if (n == "Kinsbaile Cavalier" && knights >= 2) { return 3 * T + 40; }
    if (n == "Hero of Bladehold") { return 3 * T + 38; }
    if (n == "Benalish Marshal") { return 3 * T + 30 + std::min(9, OtherBodies(s, p)); }
    if (n == "Silverblade Paladin" && ds) { return 3 * T + 25; }
    if (n == "Adeline, Resplendent Cathar" && power >= 4) { return 3 * T + 20 + std::min(15, power); }
    int sub = std::min(40, power * (ds ? 2 : 1));
    if (n == "Accorder Paladin") { sub += 5; }
    if (n == "Worthy Knight") { sub += 3; }
    if (n == "Knight Exemplar" || n == "Kinsbaile Cavalier" || n == "Adeline, Resplendent Cathar") { sub += 10; }
    return 2 * T + std::min(T - 1, sub);
}

// The answer-first class (read by a remover only behind its default-OFF MER3 lever): the T1 multipliers above.
bool WhiteKnightsDuel::ThreatAnswerFirst(const GameState& s, int perm_index) const
{
    if (!wkduel::ThreatOn() || perm_index < 0 || perm_index >= static_cast<int>(s.battlefield.size())) { return false; }
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    if (!IsBody(p)) { return false; }
    const std::string n = duelprov::BaseName(p);
    if (n == "Hero of Bladehold" || n == "Benalish Marshal") { return true; }
    if (n == "Knight Exemplar") { return OtherKnights(s, p) >= 1; }
    if (n == "Kinsbaile Cavalier") { return OtherKnights(s, p) >= 2; }
    return false;
}

// ==== WK3: UNEXPECTEDLY ABSENT (the Critter Lifegain R2-37 shape; USER Q3 2026-12-06 "Yes, enable it.") ============
// The goldfish doctrine ("Unexpectedly Absent we can just not cast for now", 2026-08-14) is about a passive opponent's
// spawns; in a real duel the card is this deck's only answer to a noncreature lock piece (Parallax Wave, Opalescence,
// Enchanted Evening, The Rack, Ensnaring Bridge, Shrieking Affliction, Liliana of the Veil) and one of two to a creature.
// Real duel states only; the self-target form stays the base class's prune. Main-phase (own-turn) casts only here: the
// instant-speed cast on the opponent's turn is the W3-OFF responder package's (docs/design/duel-stage2-wknights.md C3).
bool WhiteKnightsDuel::OffersTuckRemovalCast(const GameState& s, const CardDefinition& def, bool self_target) const
{
    if (!self_target && wkduel::UaOn() && wkduel::RealDuel(s)) { return true; }
    return DuelBase<WhiteKnightsProvider>::OffersTuckRemovalCast(s, def, self_target);
}

// X is no longer dominated against a real library: X = 0 puts the permanent on top (its owner's next draw), X = 1 one
// draw later, X = the library size on the bottom (capped at what is payable). Appended to the engine's {0}; TurnSolver
// drops duplicates and anything above `max_affordable`.
void WhiteKnightsDuel::TuckRemovalX(const GameState& s, int controller, const CardDefinition& /*def*/,
                                    int max_affordable, std::vector<int>& xs) const
{
    if (!wkduel::UaOn() || !wkduel::RealDuel(s) || max_affordable < 0) { return; }
    const int owner = 1 - controller;
    const int lib = static_cast<int>(s.players[static_cast<std::size_t>(owner)].library.size());
    xs.push_back(1);
    xs.push_back(std::min(lib, max_affordable));
}
