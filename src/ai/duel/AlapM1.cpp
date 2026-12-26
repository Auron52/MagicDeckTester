// THE DUEL ALAP MAIN-1 PRUNE's premise check and the duel cast census (AlapM1.h; docs/design/duel-main2-alap.md).
#include "AlapM1.h"

#include "../DecisionProvider.h"
#include "../TurnSolver.h"   // Action
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameLogger.h"
#include "../../core/GameState.h"
#include "../../core/SpellEffects.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace duelprov
{
namespace
{
using CD = CardDefinition;

bool CreatureCapableTargeting(Targeting t)
{
    return t == Targeting::Any || t == Targeting::Creature || t == Targeting::Multi || t == Targeting::NonlandPermanent;
}

// One of OUR creatures can attack this turn (the engine's own attack legality: sickness, haste grants, defender, tapped).
bool OwnCreatureCanAttack(const GameState& s)
{
    const int ap = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == ap && CanAttackFull(p, s.battlefield, ap)) { return true; }
    }
    return false;
}

// A haste creature in hand other than `self` (cast alongside it in main 1, it attacks this turn).
bool HandHasteCreature(const GameState& s, const CardDefinition& self)
{
    for (const Card& c : s.ActivePlayer().hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d == &self || !d->card.IsCreature()) { continue; }
        if ((d->alap_m1 & CD::kAlapHaste) != 0) { return true; }
    }
    return false;
}

bool AttackPossible(const GameState& s, const CardDefinition& self)
{
    return OwnCreatureCanAttack(s) || HandHasteCreature(s, self);
}

// The opponent controls a permanent that is not a plain land (a creature, an animated land, an enchantment, ...).
bool OppNonlandPermanent(const GameState& s)
{
    const int ap = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ap && (!p.card.IsLand() || p.is_animated)) { return true; }
    }
    return false;
}

// The opponent controls a creature (or an animated land): a would-be blocker a creature-targeting spell could remove.
bool OppCreature(const GameState& s)
{
    const int ap = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ap && (p.card.IsCreature() || p.is_animated)) { return true; }
    }
    return false;
}

// Our board grants this creature haste: a haste lord (HasHasteFromLords) or a haste equipment we could move onto it.
bool HasteAccessFor(const GameState& s, const CardDefinition& def)
{
    const int ap = s.active_player_index;
    if (HasHasteFromLords(def.card, s.battlefield, ap)) { return true; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ap) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.equip_grants_haste) { return true; }   // a haste equipment we could move onto it
    }
    return false;
}

// A cast-watcher on OUR battlefield (a cast-draw or cast-pump engine): this cast triggers it.
bool OwnBoardWatcher(const GameState& s)
{
    const int ap = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ap) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && (d->alap_m1 & CD::kAlapWatch) != 0) { return true; }
    }
    return false;
}

// We control a non-creature permanent that has been ours since the turn began (an animation would let it attack).
bool OwnSettledNoncreature(const GameState& s)
{
    const int ap = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == ap && !p.card.IsCreature() && !p.is_animated && !p.entered_this_turn) { return true; }
    }
    return false;
}

// Another nonland card waits in hand (a second copy of this card counts).
bool AnotherNonlandInHand(const GameState& s, const CardDefinition& self)
{
    int same = 0;
    for (const Card& c : s.ActivePlayer().hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        if (d != &self) { return true; }
        if (++same >= 2) { return true; }
    }
    return false;
}

const char* const kReasons[] = {
    "prune", "unlisted", "dig", "activate", "protect", "watch", "board-watch", "mana-now", "haste", "attack",
    "animate", "interact", "removal", "mana", "deck-rule",
};
}  // namespace

const char* AlapM1KeepReason(const GameState& s, const CardDefinition& def)
{
    if (def.card.IsLand()) { return "unlisted"; }   // a land play is never a cast (never asked)
    const std::uint16_t b = def.alap_m1;
    if ((b & CD::kAlapUnlisted) != 0) { return "unlisted"; }
    if ((b & CD::kAlapDig) != 0) { return "dig"; }
    if ((b & CD::kAlapActivate) != 0) { return "activate"; }
    if ((b & CD::kAlapProtect) != 0) { return "protect"; }
    if ((b & CD::kAlapWatch) != 0) { return "watch"; }
    if (s.floating_mana.Total() + s.floating_creature_mana.Total() > 0) { return "mana-now"; }
    if (OwnBoardWatcher(s)) { return "board-watch"; }
    const bool creature = def.card.IsCreature();
    if ((b & CD::kAlapHaste) != 0) { return "haste"; }
    if (creature && HasteAccessFor(s, def)) { return "haste"; }
    const bool needs_attack = (b & (CD::kAlapAttack | CD::kAlapInteract)) != 0
                            || (!creature && CreatureCapableTargeting(def.params.targeting))
                            || (creature && def.params.damage > 0 && CreatureCapableTargeting(def.params.targeting));
    if (needs_attack || (b & CD::kAlapAnimate) != 0)
    {
        const bool attack = AttackPossible(s, def);
        if ((b & CD::kAlapAttack) != 0 && attack) { return "attack"; }
        if ((b & CD::kAlapAnimate) != 0 && (attack || OwnSettledNoncreature(s))) { return "animate"; }
        if (attack && (b & CD::kAlapInteract) != 0 && OppNonlandPermanent(s)) { return "interact"; }
        if (attack && CreatureCapableTargeting(def.params.targeting) && (!creature || def.params.damage > 0))
        {
            const bool any_perm = def.params.targeting == Targeting::NonlandPermanent;
            if (any_perm ? OppNonlandPermanent(s) : OppCreature(s)) { return "removal"; }
        }
    }
    if ((b & CD::kAlapMana) != 0 && AnotherNonlandInHand(s, def)) { return "mana"; }
    return nullptr;
}

bool AlapM1DeckRuleKeeps(const DecisionProvider& prov, const GameState& s, const CardDefinition& def)
{
    const bool m2_rule = prov.RestrictsMain2Casts();
    const bool any_rule = prov.RestrictsCollectedActions();
    if (!m2_rule && !any_rule) { return false; }
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.def       = &def;
    a.card_name = def.card.m_name;
    a.cost      = def.card.m_mana_cost;
    const std::vector<Card>& hand = s.ActivePlayer().hand;
    for (std::size_t i = 0; i < hand.size(); ++i)
    {
        if (CardDatabase::Instance().LookupCached(hand[i]) == &def) { a.hand_index = static_cast<int>(i); break; }
    }
    if (m2_rule && !prov.Main2CastAllowed(s, a)) { return true; }
    if (any_rule && !prov.CollectedActionAllowed(s, a, /*is_pre_combat=*/false) && prov.CollectedActionAllowed(s, a, true))
    { return true; }
    return false;
}

int AlapReasonIndex(const char* reason)
{
    if (reason == nullptr) { return 0; }
    for (int i = 1; i < static_cast<int>(sizeof(kReasons) / sizeof(kReasons[0])); ++i)
    {
        if (std::strcmp(reason, kReasons[i]) == 0) { return i; }
    }
    return 1;
}

const char* AlapReasonName(int idx)
{
    const int n = static_cast<int>(sizeof(kReasons) / sizeof(kReasons[0]));
    return (idx >= 0 && idx < n) ? kReasons[idx] : "?";
}

void AlapCensusCast(void* ctx, const GameLogger& log, int card_num, const char* card_name, const char* mana_paid)
{
    AlapCensus& c = *static_cast<AlapCensus*>(ctx);
    if (c.st == nullptr || card_name == nullptr || &log != c.log) { return; }
    const GameState& s = *c.st;
    const CardDefinition* d = CardDatabase::Instance().Lookup(std::string(card_name));
    if (d == nullptr) { return; }
    const bool m1 = s.phase == Phase::PreCombatMain;
    const bool m2 = s.phase == Phase::PostCombatMain;
    // Only a HAND cast paid as a cast is what the pre-combat filter governs. LogCastSpell also reports an Aether Vial
    // put ("Vial"), a free cast ("free (...)": cascade / Cyclone walk / Remand chain) and a flashback: those never pass
    // through the main-phase filter, so they count as `other` (sanity run 2026-12-26: Kumena's Speaker off Vial read
    // as a main-1 "prune" under the lever). NOTE the verdict is computed HERE, after payment with the card off the hand,
    // so it can differ from the filter's verdict at enumeration (mana-now, mana's "another card in hand").
    const std::string paid = mana_paid != nullptr ? mana_paid : "";
    const bool not_hand_cast = paid == "Vial" || paid.rfind("free", 0) == 0 || paid.find("(flashback)") != std::string::npos;
    if ((!m1 && !m2) || not_hand_cast)
    {
        ++c.other;
        static const int s_lv = EnvInt("MTG_DUEL_ALAP_CENSUS", 0);
        if (s_lv >= 2)
        {
            std::fprintf(stderr, "[alap-cast] job=%s side=%s T%d %s card=%s#%d verdict=other paid=%s\n", c.job, c.side,
                         s.turn_number, m1 ? "M1" : m2 ? "M2" : "--", card_name, card_num, paid.c_str());
        }
        return;
    }
    const char* why = AlapM1KeepReason(s, *d);
    const int idx = AlapReasonIndex(why);
    if (m1) { (why != nullptr ? c.m1_keep : c.m1_prune)++; if (idx < 16) { ++c.m1_by[idx]; } }
    else    { (why != nullptr ? c.m2_keep : c.m2_prune)++; }
    static const int s_level = EnvInt("MTG_DUEL_ALAP_CENSUS", 0);
    if (s_level >= 2)
    {
        std::fprintf(stderr, "[alap-cast] job=%s side=%s T%d %s card=%s#%d verdict=%s paid=%s\n", c.job, c.side,
                     s.turn_number, m1 ? "M1" : "M2", card_name, card_num, why != nullptr ? why : "prune", paid.c_str());
    }
}

void AlapCensusReport(const AlapCensus& c)
{
    std::string by;
    for (int i = 0; i < 16; ++i)
    {
        if (c.m1_by[i] == 0) { continue; }
        by += (by.empty() ? "" : ",") + std::string(AlapReasonName(i)) + ":" + std::to_string(c.m1_by[i]);
    }
    std::fprintf(stderr, "[alap-census] job=%s side=%s m1_keep=%lld m1_prune=%lld m2_keep=%lld m2_prune=%lld other=%lld m1_by=%s\n",
                 c.job, c.side, c.m1_keep, c.m1_prune, c.m2_keep, c.m2_prune, c.other, by.empty() ? "-" : by.c_str());
}
}  // namespace duelprov
