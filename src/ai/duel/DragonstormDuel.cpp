#include "DragonstormDuel.h"
#include "../../core/EnvFlags.h"
#include "../../core/SpellEffects.h"   // CardHasSubtype
// Dragonstorm duel overrides (see DragonstormDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* DragonstormDuel::DuelName() const { return "DragonstormDuel"; }

namespace dstormduel
{
bool DeclareOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_DSTORM_DECLARE", true);   // DEFAULT ON (declarations; orders only)
    return s_env;
}

bool IsComboPieceName(const std::string& n)
{
    return n == "Dragonstorm" || n == "Lotus Bloom" || n == "Ruby Medallion";
}
}  // namespace dstormduel

// DS-P1. The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1
// default "any card the deck's provider names as a lock or combo piece"). Dragonstorm is the kill; Lotus Bloom and Ruby
// Medallion are the two artifacts the combo turn's mana leans on, and the ones Force of Vigor, Oblivion Ring,
// Terastodon and Ulamog's cast trigger can hit. Naming them turns on the readers that weigh an answer by the opponent's
// combo pieces (EeHandEval's answer density, Cyclone's, DeckPrunes' key-noncreature and ComboWithinLandReach: with Lotus
// Bloom's mana value 0 the last is true whenever a Bloom is not out, which makes Terastodon's land-destruction reading
// live against a ritual deck -- the USER's item 8: "Terastodon should also be considered if it stops the opponent from
// going off"). Read once at duel setup; never in play.
bool DragonstormDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    return dstormduel::DeclareOn() && dstormduel::IsComboPieceName(def.card.m_name.str());
}

// DS-P2. Tiers (DecisionProvider::ThreatTier: tier * kThreatTierStep + a sub-score), declared for the remover:
//   T0  Utvara Hellkite while we control another Dragon: every attacking Dragon makes a 6/6 flyer, so the board doubles
//       each turn it lives.
//   T1  the other Dragons on the battlefield (a Dragon this deck still has out after its combo turn is its clock), by
//       role: Scourge of Valkas (each later Dragon pings for the Dragon count; several stack) above Lathliss (a 5/5 per
//       nontoken Dragon) above Utvara alone above the haste lords (Dragonlord Kolaghan, Karrthus). Then Lotus Bloom on
//       the battlefield (three mana of one colour for the next combo turn) and Ruby Medallion (every red spell of the
//       combo turn costs one less). A suspended Bloom is in exile and cannot be targeted.
//   T2  Dragon tokens (Lathliss's 5/5, Utvara's 6/6), by power.
//   T3  the mana lands whose stored mana is a ritual: a storage land (Mercadian Bazaar, Dwarven Hold) with counters, by
//       counter count, and a Sandstone Needle with depletion counters left.
//   Everything else (Mountains, an empty storage land, Unclaimed Territory): untagged.
// Public information only: names, counters and the battlefield.
int DragonstormDuel::ThreatTier(const GameState& s, int perm_index, const ThreatCtx& /*ctx*/) const
{
    if (!dstormduel::DeclareOn() || perm_index < 0 || perm_index >= static_cast<int>(s.battlefield.size())) { return 0; }
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const int owner = p.controller_index;
    const std::string n = duelprov::BaseName(p);
    constexpr int T = kThreatTierStep;
    if (p.card.IsCreature() && CardHasSubtype(p.card, "Dragon"))
    {
        int other_dragons = 0;
        for (std::size_t i = 0; i < s.battlefield.size(); ++i)
        {
            const Permanent& q = s.battlefield[i];
            if (static_cast<int>(i) == perm_index || q.controller_index != owner) { continue; }
            if (q.card.IsCreature() && CardHasSubtype(q.card, "Dragon")) { ++other_dragons; }
        }
        if (p.is_token) { return 2 * T + std::min(T - 1, std::max(0, p.EffectivePower())); }
        if (n == "Utvara Hellkite") { return other_dragons > 0 ? 4 * T : 3 * T + 30; }
        if (n == "Scourge of Valkas") { return 3 * T + 50; }
        if (n == "Lathliss, Dragon Queen") { return 3 * T + 40; }
        if (n == "Dragonlord Kolaghan" || n == "Karrthus, Tyrant of Jund") { return 3 * T + 20; }
        return 3 * T + 10;   // a Dragon this list does not name (a copy effect's): the floor of T1
    }
    if (n == "Lotus Bloom") { return 3 * T + 5; }
    if (n == "Ruby Medallion") { return 3 * T + 4; }
    if (p.card.IsLand())
    {
        if (p.storage_counters > 0) { return 1 * T + std::min(T - 1, 10 * p.storage_counters); }
        if (n == "Sandstone Needle")
        {
            for (const Counter& c : p.counters)
            {
                if (c.type == Counter::Type::Depletion && c.count > 0) { return 1 * T + 15; }
            }
        }
    }
    return 0;
}
