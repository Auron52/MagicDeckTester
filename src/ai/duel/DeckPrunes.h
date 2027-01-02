#pragma once
// DECK PRUNES FOR THE SMALL-SET DUEL (prunes-deck, 2026-12-31; logs/duel/prunes-deck.md; the USER prune rulings of
// 2026-12-31 evening, items 7-11, verbatim in docs/design/duel-heuristic-prunes.md). PROVIDER-layer rules only: each
// one RESTRICTS or ORDERS a provider's options, the search still branches over what is left, "do nothing" is never
// touched, and human play / the unpruned gate keep every option (the call sites check HumanPlayActive). Every rule here
// is LOSSY (it can make a line unfindable at any budget), so each sits behind its own lever, DEFAULT OFF until a
// held-out A/B, a large-budget check and the USER's agreement -- except the Burn turn-1 land rule (item 11), the USER's
// own play rule, which defaults ON with an escape lever.
//
//   item 7  MTG_DUEL_VIAL_WINDOWS          Aether Vial puts by PURPOSE (Merfolk opts in: MerfolkDuel).
//   item 8  MTG_DUEL_STOMPY_TUTOR_SHORTLIST Natural Order / Worldly Tutor situational shortlist (StompyDuel).
//   item 9  MTG_DUEL_PERM_RANK             the shared permanent ranking; first consumer Terastodon (DuelProviders.cpp).
//   item 10 MTG_DUEL_MBURN_MUSTKILL        Midrange Burn: a creature is a burn target only on the must-kill list.
//   item 11 MTG_DUEL_MBURN_T1_MOUNTAIN     Midrange Burn: the first land drop is a basic unless the hand needs the other
//                                          colour (DEFAULT ON, USER-ruled; =0 restores every land).
//
// Card facts are read from card DATA (cards.json params), never from names, except the must-kill list (item 10), which
// IS a per-card list by the USER's ruling ("a NARROW per-opponent must-kill list"); see BurnMustKillName.
#include "../../core/SpellEffects.h"
#include "../../core/EnvFlags.h"
#include "../DecisionProvider.h"
#include "../HeuristicArm.h"
#include "OpponentProfile.h"

#include <algorithm>
#include <string>
#include <vector>

namespace deckprune
{
// ---- the levers (EnvOn + a per-job heurarm slot, so one pooled batch can A/B each per job) --------------------------
inline bool VialWindowsOn()
{
    static const bool env = EnvOn("MTG_DUEL_VIAL_WINDOWS", false);
    return heurarm::Flag(heurarm::DUEL_VIAL_WINDOWS, env);
}
inline bool StompyTutorShortlistOn()
{
    static const bool env = EnvOn("MTG_DUEL_STOMPY_TUTOR_SHORTLIST", false);
    return heurarm::Flag(heurarm::DUEL_STOMPY_TUTOR_SHORTLIST, env);
}
inline bool PermRankOn()
{
    static const bool env = EnvOn("MTG_DUEL_PERM_RANK", false);
    return heurarm::Flag(heurarm::DUEL_PERM_RANK, env);
}
inline bool MBurnMustKillOn()
{
    static const bool env = EnvOn("MTG_DUEL_MBURN_MUSTKILL", false);
    return heurarm::Flag(heurarm::DUEL_MBURN_MUSTKILL, env);
}
inline bool MBurnT1MountainOn()
{
    static const bool env = EnvOn("MTG_DUEL_MBURN_T1_MOUNTAIN", true);   // DEFAULT ON (USER's own play rule)
    return heurarm::Flag(heurarm::DUEL_MBURN_T1_MOUNTAIN, env);
}

// A permanent's printed name as its owner knows it (a projection carries "<name> (opp)"; an Image copy carries the
// copied name, with copy_printed_name "Phantasmal Image").
inline std::string PrintedName(const Permanent& p)
{
    std::string n = p.card.m_name.str();
    if (n.size() > 6 && n.compare(n.size() - 6, 6, " (opp)") == 0) { n.resize(n.size() - 6); }
    return n;
}

// ==== CARD ROLES: the query interface the per-card classification table plugs into ====================================
// USER 2026-12-31: "We should probably have all cards classified with information on this to help with prune
// definitions." The table itself is wip/prunes-ee's; every rule in this file asks its card facts through CardRolesOf,
// so the table replaces the card-data fallback below without touching a rule. A table registers a lookup with
// SetCardRoleTable (process-wide, set once at startup before any game; nullptr = the fallback). A table entry that
// does not know a card returns false and the fallback answers.
struct CardRoles
{
    bool lord = false;           // a static benefit to other creatures (Merfolk lords, Elvish Archdruid)
    bool etb_value = false;      // an enter-the-battlefield effect worth its timing (a draw, a copy, tokens, a fight)
    bool combat = false;         // matters in a combat (a lord, haste, a flash blocker's body)
    bool haste = false;
    bool mana = false;           // a mana source (dork, rock, land)
    bool lock_or_combo = false;  // the owner's lock / combo piece (the owner's IsLockOrComboPiece)
};
using CardRoleLookup = bool (*)(const std::string& name, CardRoles& out);
inline CardRoleLookup& CardRoleTableSlot()
{
    static CardRoleLookup slot = nullptr;
    return slot;
}
inline void SetCardRoleTable(CardRoleLookup f) { CardRoleTableSlot() = f; }
inline CardRoles CardRolesOf(const CardDefinition& d)
{
    CardRoles r;
    if (CardRoleLookup f = CardRoleTableSlot(); f != nullptr && f(d.card.m_name.str(), r)) { return r; }
    const CardParams& p = d.params;
    r.lord = !p.subtypes_affected.empty() && d.card.IsCreature();
    r.haste = d.card.HasKeyword(Keyword::Haste);
    r.etb_value = p.etb_self_draw > 0 || p.EntersAsCopy() || p.etb_self_creates_tokens > 0
               || p.etb_creates_treasures > 0 || p.etb_fight_up_to_one_opp_creature
               || p.etb_team_pump_per_creature || p.etb_destroy_own_noncreature_max > 0
               || p.etb_put_creature_cards_from_hand;
    r.combat = r.lord || r.haste;
    r.mana = d.card.IsLand() || d.tmpl == CardTemplate::ManaDork || p.mana_rock;
    return r;
}

// ==== ITEM 7: AETHER VIAL WINDOWS BY PURPOSE =========================================================================
// USER (verbatim): "We should also do our own attack phase for surprise pumps if we have a lord or equivalent. But
// overall the choice should be generally fixed except for responding to what the opponent does. So, if the creature
// helps with ETB value we should do it then. If it helps with the attack or blocking we should do it in our or their
// attack phase. If it doesn't help until our next turn then wait until the end of the opponents turn. I would reuse the
// rules we already have for adding counters for the most part. Maybe a few tweaks if needed."
//   Etb      -> our MAIN phase (Silvergill Adept's draw, Phantasmal Image's copy);
//   Combat   -> our attack phase (the after-blockers ActivePuts window: lords only, as before) or the opponent's attack
//               phase (after attackers: any blocker; after blockers: a lord, as before); a HASTE creature, and an
//               islandwalk lord while the defender controls an Island and we hold an attacker, also in our pre-combat
//               main (the walk must exist before blocks: an after-blockers put cannot make anyone unblockable);
//   NextTurn -> the opponent's END STEP (Kumena's Speaker, unkicked Tide Shaper, Cosi's Trickster).
// Unchanged (the responses): the after-cast put when the spell threatens the Vial, the Trickster put against a
// searching spell, the Vial -> Hexcatcher counter, a put as a flash blocker after the opponent attacks. The charge
// (tick-up) rule is the shared WantVialCharge, REUSED as is: it holds the counter while a creature at the level waits,
// whatever window that creature waits for, so no tweak is needed (logs/duel/prunes-deck.md item 1).
// A Combat creature is ALSO offered at the opponent's end step (agent reading, a USER question): with no combat on
// either side -- Merfolk with no attacker against a deck that never attacks -- a lord would otherwise never be put.
enum class VialPurpose { Etb, Combat, NextTurn };
inline VialPurpose VialPutPurpose(const CardDefinition& d)
{
    const CardRoles r = CardRolesOf(d);
    if (r.etb_value) { return VialPurpose::Etb; }
    if (r.combat) { return VialPurpose::Combat; }
    return VialPurpose::NextTurn;
}
// Does player `who` control a land that has land subtype `sub` now (an islandized land included)?
inline bool ControlsLandSubtype(const GameState& s, int who, const char* sub)
{
    for (const Permanent& q : s.battlefield)
    { if (q.controller_index == who && q.card.IsLand() && LandHasSubtypeNow(s, q, sub)) { return true; } }
    return false;
}
// The OWN-TURN main-phase Vial put (TurnSolver's ActivateVial action, via CollectedActionAllowed). `me` = the active
// player. Etb always; Combat only pre-combat and only for haste or a live landwalk grant with an attacker to use it.
inline bool VialMainPutAllowed(const GameState& s, int me, const CardDefinition& d, bool is_pre_combat)
{
    const VialPurpose why = VialPutPurpose(d);
    if (why == VialPurpose::Etb) { return true; }
    if (why != VialPurpose::Combat || !is_pre_combat) { return false; }
    if (CardRolesOf(d).haste) { return true; }
    const CardParams& p = d.params;
    const bool islandwalk = (p.lord_grants_evasion & CardParams::kEvIslandwalk) != 0;
    const bool mountainwalk = (p.lord_grants_evasion & CardParams::kEvMountainwalk) != 0;
    if (!islandwalk && !mountainwalk) { return false; }
    if (!(islandwalk && ControlsLandSubtype(s, 1 - me, "Island"))
        && !(mountainwalk && ControlsLandSubtype(s, 1 - me, "Mountain"))) { return false; }
    // An attacker that the grant reaches (lord_evasion_types: empty = every creature).
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != me || !(q.card.IsCreature() || q.is_animated) || q.tapped || q.entered_this_turn)
        { continue; }
        if (p.lord_evasion_types.empty()) { return true; }
        for (const std::string& t : p.lord_evasion_types) { if (CardHasSubtype(q.card, t)) { return true; } }
    }
    return false;
}
// The OPPONENT's END STEP put (opresp's menu, filtered by MerfolkDuel::DuelResponseMenu). `face` = the copied face of a
// Phantasmal Image put (nullptr: no copy, or not an Image): the Image's purpose is its copy's; a declined copy (a 0/0)
// is never a useful end-step put.
inline bool VialEndStepPutAllowed(const CardDefinition& put, const CardDefinition* face, bool image_decline)
{
    if (image_decline) { return false; }
    // An Image copying Silvergill Adept is ETB value (our main); one copying a lord is a Combat put.
    return VialPutPurpose(face != nullptr ? *face : put) != VialPurpose::Etb;
}
// opresp's Vial put labels (OpponentResponses.cpp PutOptions): "Aether Vial -> <name>[ (copy <face> #<n> <side>)]
// [ (tutor ..)][ (choice ..)][ (hold ..)]" and "... (decline copy)". Returns false for any other label.
inline bool ParseVialPutLabel(const std::string& label, std::string& put_name, std::string& copy_face, bool& decline)
{
    static const std::string kPre = "Aether Vial -> ";
    if (label.rfind(kPre, 0) != 0) { return false; }
    const std::size_t start = kPre.size();
    const std::size_t paren = label.find(" (", start);
    put_name = label.substr(start, paren == std::string::npos ? std::string::npos : paren - start);
    copy_face.clear();
    decline = label.find("(decline copy)", start) != std::string::npos;
    const std::size_t c = label.find("(copy ", start);
    if (c != std::string::npos)
    {
        const std::size_t b = c + 6;
        const std::size_t hash = label.find(" #", b);
        copy_face = label.substr(b, hash == std::string::npos ? std::string::npos : hash - b);
    }
    return true;
}

// ==== ITEM 9: THE SHARED PERMANENT RANKING ============================================================================
// USER (verbatim): "Yes, that is probably the case. As I mentioned before we need a good ranking here of the opponents
// and our permanents so we should work on that." One key per permanent, larger = more valuable to REMOVE from its
// controller (the remover's view; public information only). Layers, high to low:
//   1. the OWNER's declared threat tier (DecisionProvider::ThreatTier via OpponentProfile::threat_owner: EE's lock
//      tiers, Merfolk's lords / charged Vial / Island-maker), read through the existing E1 interface;
//   2. the role class: an owner lock / combo piece or a linked exile holding the remover's card (6); another nonland
//      noncreature permanent (5); a land carrying an Aura or a bounceland (4); a land Aura (3); a nonbasic land (2);
//      a basic (1) -- the classes Terastodon's order already used (TeraOrderScore), now in one place;
//   3. inside a class, the generic tie-break the caller supplies (mana yield, breadth, mana value, untapped).
// The key is (declared tier << 40) + caller's class score. Consumers so far: Terastodon's opposing order and its
// "clearly hit" verdict (DuelProviders.cpp, behind MTG_DUEL_PERM_RANK). Planned consumers (design only, not wired):
// Oblivion Ring / Force of Vigor / Parallax Wave targets, which today read DuelBase::ThreatKey (the same layer 1).
// OUR OWN permanents (the "own lands only when that's the point" half) keep Terastodon's own-victim class order
// (TeraOwnVictimClass: plain Forests first, boosted / fixing lands and engines last) -- the own count stays the
// search's, and the ranking does not reorder it.
inline int OwnerDeclaredTier(const GameState& s, int perm_index, const duelprov::OpponentProfile& opp)
{
    if (opp.threat_owner == nullptr || perm_index < 0 || perm_index >= static_cast<int>(s.battlefield.size()))
    { return 0; }
    ThreatCtx ctx;   // a permanent answer; remover unknown here (EE's Wave value reads 0 without it)
    return opp.threat_owner->ThreatTier(s, perm_index, ctx);
}
inline long long PermanentRankKey(const GameState& s, int perm_index, const duelprov::OpponentProfile& opp,
                                  long long class_score)
{
    return (static_cast<long long>(std::max(0, OwnerDeclaredTier(s, perm_index, opp))) << 40) + class_score;
}
// "Clearly worth removing" from the owner's own declaration: T1 or above (3 * kThreatTierStep).
inline bool OwnerDeclaresKeyThreat(const GameState& s, int perm_index, const duelprov::OpponentProfile& opp)
{
    return OwnerDeclaredTier(s, perm_index, opp) >= 3 * DecisionProvider::kThreatTierStep;
}

// ---- the combo-reach read shared by items 8 and 9 ("Terastodon should also be considered if it stops the opponent from
// going off. So for example, you might even consider it against Cyclone destroying their lands so they cannot land
// Cyclone at all.") The opponent's printed list holds a combo / lock piece (OpponentProfile::lock_piece_names, the
// owner's IsLockOrComboPiece) that is NOT on the battlefield, and the opponent's lands reach its mana value within two
// land drops: land destruction then sets the combo back. Public: the printed list (matchup knowledge) and the board.
inline bool ComboWithinLandReach(const GameState& s, int me, const duelprov::OpponentProfile& opp)
{
    if (opp.lock_piece_names.empty()) { return false; }
    const int other = 1 - me;
    int lands = 0;
    for (const Permanent& q : s.battlefield) { if (q.controller_index == other && q.card.IsLand()) { ++lands; } }
    if (lands == 0) { return false; }
    for (const std::string& n : opp.lock_piece_names)
    {
        bool out = false;
        for (const Permanent& q : s.battlefield)
        { if (q.controller_index == other && PrintedName(q) == n) { out = true; break; } }
        if (out) { continue; }
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        if (d == nullptr || d->card.IsLand()) { continue; }
        if (lands + 2 >= d->card.m_mana_cost.ManaValue()) { return true; }
    }
    return false;
}

// ==== ITEM 8: STOMPY TUTOR SHORTLIST ==================================================================================
// USER (verbatim, 12-31): "Altisaur is just generally good against creatures and should be considered there. It is not
// useful if they don't have significant creature value on their board. Terastodon should also be considered if it stops
// the opponent from going off. So for example, you might even consider it against Cyclone destroying their lands so they
// cannot land Cyclone at all." Proposal it answers: "situational shortlist of 2-3 targets (Hoof when lethal, Hornet Queen
// vs flyers / defense, Terastodon vs EE auras/Opalescence, Altisaur vs small creatures)".
// Applied AFTER the deck's own contender list (StompyProvider::TutorCandidates): a conditional card whose condition
// fails is dropped; one whose condition holds is ADDED if the contender list left it out; every other card the
// contender list offered stays (no condition can rule it out). At least two targets survive whenever the contender list
// had two (refilled in its order); a contender list of one (the USER-approved robust-lethal collapse) is untouched.
enum class TutorRole { Other, TeamPump, Swarm, Fighter, Breaker };
inline TutorRole TutorRoleOf(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (p.etb_team_pump_per_creature) { return TutorRole::TeamPump; }      // Craterhoof Behemoth
    if (p.etb_self_creates_tokens >= 2) { return TutorRole::Swarm; }       // Hornet Queen
    if (p.etb_fight_up_to_one_opp_creature) { return TutorRole::Fighter; } // Apex Altisaur
    if (p.etb_destroy_own_noncreature_max > 0) { return TutorRole::Breaker; } // Terastodon
    return TutorRole::Other;
}
struct ShortlistBoard
{
    int my_life = 20, opp_life = 20;
    int my_creatures = 0, my_attackers_now = 0, my_power_now = 0, my_power_all = 0;
    int opp_creatures = 0, opp_power = 0, opp_toughness = 0;
    bool opp_flyer = false;
    bool pump_in_hand = false;
    bool key_noncreature = false;   // an opposing permanent worth a Terastodon slot (lock piece, Aura, declared T1+)
};
inline ShortlistBoard ReadShortlistBoard(const GameState& s, int me, const duelprov::OpponentProfile& opp)
{
    ShortlistBoard b;
    b.my_life = s.players[static_cast<std::size_t>(me)].life;
    b.opp_life = s.players[static_cast<std::size_t>(1 - me)].life;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
        const bool creature = q.card.IsCreature() || q.is_animated;
        if (q.controller_index == me)
        {
            if (!creature) { continue; }
            const int pw = std::max(0, q.EffectivePower() - q.temp_power_bonus);
            ++b.my_creatures;
            b.my_power_all += pw;
            if (!q.tapped && !q.entered_this_turn) { ++b.my_attackers_now; b.my_power_now += pw; }
            continue;
        }
        if (creature)
        {
            ++b.opp_creatures;
            b.opp_power += std::max(0, q.EffectivePower());
            b.opp_toughness += std::max(0, q.EffectiveToughness());
            if (q.card.HasKeyword(Keyword::Flying)) { b.opp_flyer = true; }
            continue;
        }
        if (q.card.IsLand()) { continue; }
        bool aura_or_lock = q.aura_attached_to != 0
            || std::find(opp.lock_piece_names.begin(), opp.lock_piece_names.end(), PrintedName(q))
                   != opp.lock_piece_names.end();
        if (aura_or_lock || OwnerDeclaresKeyThreat(s, i, opp)) { b.key_noncreature = true; }
    }
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* hd = CardDatabase::Instance().LookupCached(c);
        if (hd != nullptr && hd->params.etb_team_pump_per_creature) { b.pump_in_hand = true; }
    }
    return b;
}
// The conditions (each answers "can the board rule this card OUT?"; an unknown role is never ruled out).
//   Craterhoof: its swing (X = our creatures + 1; every attacker gets +X, the hasty Hoof swings 5 + X) reaches the
//     opponent's life. This turn's attackers for a to-battlefield tutor (Natural Order), every creature for a
//     to-top tutor (it arrives on a later turn). Blockers are ignored: optimistic, so the Hoof is kept, not cut.
//   Hornet Queen: the opponent shows a flyer, or we are on defence (the opponent's power reaches half our life, or
//     exceeds ours), or a team pump waits in hand (the goldfish rule: five bodies for the Hoof's X).
//   Apex Altisaur: "significant creature value": at least two opposing creatures, or their total power + toughness
//     reaches 8 (agent reading, a USER question).
//   Terastodon: an opposing permanent worth a slot (a lock / combo piece, an Aura -- EE's Utopia Sprawl / Wild Growth
//     on a land included -- or an owner-declared T1+ threat), or the combo is within land reach (ComboWithinLandReach).
inline bool TutorConditionHolds(TutorRole role, const ShortlistBoard& b, bool to_battlefield, bool combo_reach)
{
    switch (role)
    {
    case TutorRole::TeamPump:
    {
        const int x = b.my_creatures + 1;
        const int atk_n = to_battlefield ? b.my_attackers_now : b.my_creatures;
        const int atk_p = to_battlefield ? b.my_power_now : b.my_power_all;
        return atk_p + atk_n * x + 5 + x >= b.opp_life;
    }
    case TutorRole::Swarm:
        return b.opp_flyer || b.pump_in_hand || (b.opp_power > 0 && 2 * b.opp_power >= b.my_life)
            || (b.opp_power >= 3 && b.opp_power > b.my_power_all);
    case TutorRole::Fighter:
        return b.opp_creatures >= 2 || b.opp_power + b.opp_toughness >= 8;
    case TutorRole::Breaker:
        return b.key_noncreature || combo_reach;
    case TutorRole::Other:
        return true;
    }
    return true;
}
// `base` = the deck's contender list (in its order); `all` = every legal target (the generic list, library order).
inline std::vector<std::string> StompyTutorShortlist(const GameState& s, int me, const duelprov::OpponentProfile& opp,
                                                     const std::vector<std::string>& base,
                                                     const std::vector<std::string>& all, bool to_battlefield)
{
    if (base.size() <= 1) { return base; }
    const ShortlistBoard b = ReadShortlistBoard(s, me, opp);
    const bool reach = ComboWithinLandReach(s, me, opp);
    auto holds = [&](const std::string& n)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        return d == nullptr || TutorConditionHolds(TutorRoleOf(*d), b, to_battlefield, reach);
    };
    auto conditional = [&](const std::string& n)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        return d != nullptr && TutorRoleOf(*d) != TutorRole::Other;
    };
    std::vector<std::string> out;
    for (const std::string& n : base) { if (holds(n)) { out.push_back(n); } }
    for (const std::string& n : all)   // a conditional card the contender list left out, condition holding
    {
        if (!conditional(n) || !holds(n)) { continue; }
        if (std::find(out.begin(), out.end(), n) == out.end()) { out.push_back(n); }
    }
    for (const std::string& n : base)   // the two-target floor, refilled in the contender order
    {
        if (out.size() >= 2) { break; }
        if (std::find(out.begin(), out.end(), n) == out.end()) { out.push_back(n); }
    }
    return out;
}

// ==== ITEM 10: MIDRANGE BURN MUST-KILL LIST ===========================================================================
// USER (verbatim): "That kind of makes sense, though some of your examples are dubious. Hitting a creature like Curator
// rather than face is usually a very bad idea. It's a different story if casting Searing Blaze, though. There we need a
// target and may take advantage of a poor target to get the face damage through."
// Face first (the target list already leads with the opponent); an opposing CREATURE is a target of our own-turn fixed
// burn (Bolt, Chain Lightning, Skewer, Rift Bolt, Magma Jet, Fireblast) only when it is on this list. Searing Blaze
// (Targeting::Multi: it needs a creature) keeps every creature target; planeswalkers are untouched. PROPOSED LIST
// (a USER question, logs/duel/prunes-deck.md item 4), by opponent:
//   Stompy:   Elvish Archdruid, Priest of Titania (the mana engines that make the turn-3 Natural Order / Hoof); and
//             any mana creature while Stompy has <= 2 lands (BurnCreatureTargetAdmitted; s12fix-levers #45 (a));
//   Merfolk:  Lord of Atlantis, Master of the Pearl Trident, Merfolk Mistbinder, Vodalian Hexcatcher (each pumps every
//             other Merfolk; Hexcatcher also taxes our burn) -- and a Phantasmal Image copying one of them;
//   EE:       an animated Parallax Wave with NO fade counter (one with a counter exiles itself in response:
//             s12fix-levers #45 (b)) or Enchantress's Presence (the draw engine) -- Opalescence bodies;
//   Burn:     Grim Lavamancer (repeatable 2 damage to us or our creatures);
//   Cyclone:  none (Curator of Mysteries is the USER's own "very bad idea" example; Street Wraith cycles; the Eldrazi
//             cannot die to burn).
inline bool BurnMustKillName(const std::string& n)
{
    static const char* const kList[] = {
        "Elvish Archdruid", "Priest of Titania",
        "Lord of Atlantis", "Master of the Pearl Trident", "Merfolk Mistbinder", "Vodalian Hexcatcher",
        "Parallax Wave", "Enchantress's Presence",
        "Grim Lavamancer",
    };
    for (const char* k : kList) { if (n == k) { return true; } }
    return false;
}
// An opposing creature `p` (the caster's state: usually a projection) is an admitted burn target. An Image copy reads as
// the copied name (PrintedName), so an Image copying a lord is admitted and one copying Silvergill is not.
// s12fix-levers #45 (set11 bMK, AB-analysis-2 Q5 (a)-(c); the flag and its default are unchanged, MTG_DUEL_MBURN_MUSTKILL
// DEFAULT OFF):
//   (a) EARLY MANA DENIAL: ANY mana creature (a ManaDork-template creature or any creature whose card produces mana) is
//       admitted while the opponent controls at most two lands. The old clause admitted only the opponent's ONLY mana
//       creature, and it refused the elf kill in both Stompy games where it applied: Stompy__MBurn__00 r3 seq25 (2 dorks +
//       2 Forests -- the kill denies the turn-3 World War Hulk; Burn passed with its only Mountain unused) and
//       MBurn__Stompy__00 r2 seq19. set10 MBurn-Stompy seq 24 (the "textbook elf kill" on a lone Llanowar) stays admitted.
//   (b) PARALLAX WAVE only with NO fade counter: a Wave holding one exiles itself in response (no mana, no tap) and the
//       burn is countered for an illegal target (EE__MBurn__01 r5 seq80, a wasted Fireblast). Enchantress's Presence and
//       the rest of the list are unchanged. (FixedBurnCandidates' blink-dodge rule, DEFAULT ON, drops such a Wave from
//       every single-target burn menu anyway; this keeps the list itself honest, e.g. for the end-step window filter.)
//   (c) SUSPENDED RIFT BOLT is covered now: SpellEffects.h SuspendBurnCandidates applies this list to the cast off
//       suspend and to TurnSolver's suspended-burn node (it used FixedBurnCandidates(all_legal) and skipped it).
inline bool BurnMustKillAdmitsNow(const Permanent& p, const std::string& name)
{
    if (name == "Parallax Wave") { return p.fade_counters < 1; }   // (b)
    return BurnMustKillName(name);
}
inline bool BurnManaCreature(const Permanent& q)
{
    if (!(q.card.IsCreature() || q.is_animated) || q.card.IsLand()) { return false; }
    const CardDefinition* qd = CardDatabase::Instance().Lookup(PrintedName(q));
    return qd != nullptr && (qd->tmpl == CardTemplate::ManaDork || !qd->params.produces.empty());
}
inline bool BurnCreatureTargetAdmitted(const GameState& s, int caster, const Permanent& p)
{
    const std::string name = PrintedName(p);
    if (BurnMustKillName(name)) { return BurnMustKillAdmitsNow(p, name); }
    if (!BurnManaCreature(p)) { return false; }
    int lands = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != caster && q.card.IsLand()) { ++lands; }
    }
    return lands <= 2;   // (a)
}

// ==== ITEM 11: BURN'S TURN-1 LAND =====================================================================================
// USER (verbatim): "For a turn 1 land I would always play mountain over a land like Fiery Islet unless I need the other
// colour. (we don't in burn)". Applied to our FIRST land drop (we control no land yet): a NONBASIC land is not offered
// while the hand holds a basic land, unless the nonbasic makes a colour a nonland card in hand needs that no basic in
// hand makes. Burn's hand never needs {U}, so Fiery Islet waits. The LTP_LAND ruling (Cyclone's Long-Term Plans) does
// not touch this: different deck, different decision.
inline bool FirstLandOffered(const GameState& s, int me, const CardDefinition& land)
{
    if (!land.card.IsLand() || land.card.HasSupertype(Supertype::Basic)) { return true; }
    for (const Permanent& q : s.battlefield) { if (q.controller_index == me && q.card.IsLand()) { return true; } }
    std::vector<Color> basic_colours;
    bool basic_in_hand = false;
    std::vector<Color> needed;
    auto need = [&](Color c) { if (std::find(needed.begin(), needed.end(), c) == needed.end()) { needed.push_back(c); } };
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        if (d->card.IsLand())
        {
            if (!d->card.HasSupertype(Supertype::Basic)) { continue; }
            basic_in_hand = true;
            for (Color col : d->params.produces) { basic_colours.push_back(col); }
            continue;
        }
        const ManaCost& m = d->card.m_mana_cost;
        if (m.white > 0) { need(Color::White); }
        if (m.blue > 0) { need(Color::Blue); }
        if (m.black > 0) { need(Color::Black); }
        if (m.red > 0) { need(Color::Red); }
        if (m.green > 0) { need(Color::Green); }
    }
    if (!basic_in_hand) { return true; }
    for (Color col : land.params.produces)
    {
        const bool basic_makes = std::find(basic_colours.begin(), basic_colours.end(), col) != basic_colours.end();
        const bool wanted = std::find(needed.begin(), needed.end(), col) != needed.end();
        if (wanted && !basic_makes) { return true; }   // "unless I need the other colour"
    }
    return false;
}
}  // namespace deckprune
