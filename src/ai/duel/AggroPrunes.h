#pragma once
// AGGRO-DECK PRUNES FOR THE SMALL-SET DUEL (spd-pruneaggro, 2027-01-02; docs/design/duel-spd-pruneaggro.md).
//
// USER 2027-01-02 ~12:30Z (verbatim): "an obvious item would be adding as many prunes as we can to simplify our choices
// and only open them up when there are confounding factors in library, hand or battlefield."
// USER 2027-01-02 ~12:55Z (verbatim): "Some of the prunes could be like "the order of these decisions don't matter so
// order them" type of thing. [...] Humans do not spend long on these decisions and its rare that there is a punish for
// doing so."
//
// PROVIDER-layer rules for Stompy Surprise, Merfolk and Midrange Burn (the decks' own search AND the forecast games the
// opponents play of them: both run through the deck's duel provider). Each rule RESTRICTS one menu of the deck's own
// options; the search still branches over what is left, "do nothing more" (the idle pass) is never touched, and human
// play / the unpruned gate keep every option (checked at each call site). Every rule names its CONFOUNDERS: the state
// reads (library / hand / battlefield / the opponent's printed list) that reopen the full menu.
//
//   lever (EnvOn + heurarm slot)              deck     menu restricted                                   class
//   MTG_DUEL_MBURN_BLAZE_SHORTLIST            MBurn    Searing Blaze's creature target                   lossy, OFF
//   MTG_DUEL_MBURN_MOUNTAIN_FIRST             MBurn    Fiery Islet while a Mountain is in hand (any turn, no lossy, OFF
//                                                      land-count cut-off: USER 12-31 "always")
//   MTG_DUEL_MBURN_WINDOW_MUSTKILL            MBurn    end-step burn at a non-must-kill creature          lossy, OFF
//   MTG_DUEL_MDFC_LAND_LAST                   Stompy, Merfolk  an MDFC's land face while another land is in hand  lossy, OFF
//   MTG_DUEL_MERFOLK_ISLAND_SHORTLIST         Merfolk  Spreading Seas / kicked Tide Shaper land target   lossy, OFF
//   MTG_DUEL_MERFOLK_IMAGE_SHORTLIST          Merfolk  Phantasmal Image's copy target                    lossy, OFF
//   MTG_DUEL_MERFOLK_HEX_VICTIM               Merfolk  Vodalian Hexcatcher's sacrifice victim            lossy, OFF
//   MTG_DUEL_STOMPY_NO_VICTIM_FOLD            Stompy   Natural Order victims: functionally identical     SOUND fold, ON
//                                                      one-drop elves in identical state are one victim
//   MTG_DUEL_STOMPY_NO_VICTIM                 Stompy   Natural Order victims: the cheapest class only    lossy, OFF
//   MTG_DUEL_MBURN_FIREBLAST_HOLD             MBurn    Fireblast held unless lethal is projected / a     lossy, OFF
//                                                      control effect threatens it (USER 01-02 ~13:20Z)
//
// CENSUS (MTG_DUEL_PRUNE_CENSUS=1, print-only): every site computes its rule when the lever is on OR the census is on,
// and prints one "[prune-census]" line per call that would remove something (applied=0 with the lever off: a SHADOW
// count, play unchanged). The name is the framework's (spd-prunefw); when its PruneGate / census API lands, Census()
// below is the one function to redirect.
//
// Card facts come from cards.json DATA where a rule is about a kind of card, and from names only where the rule is a
// per-deck declaration (the deck's own lords, its functionally identical elves), as DeckPrunes.h does.
#include "../../core/SpellEffects.h"
#include "../../core/EnvFlags.h"
#include "../DecisionProvider.h"
#include "../HeuristicArm.h"
#include "DeckPrunes.h"
#include "OpponentProfile.h"
#include "PruneGate.h"   // int13k-g: duelprune::CensusOn / NoteCount (one census report)

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace aggroprune
{
// ---- the levers ------------------------------------------------------------------------------------------------------
inline bool MBurnBlazeShortlistOn()
{
    static const bool env = EnvOn("MTG_DUEL_MBURN_BLAZE_SHORTLIST", false);
    return heurarm::Flag(heurarm::DUEL_MBURN_BLAZE_SHORTLIST, env);
}
inline bool MBurnMountainFirstOn()
{
    static const bool env = EnvOn("MTG_DUEL_MBURN_MOUNTAIN_FIRST", false);
    return heurarm::Flag(heurarm::DUEL_MBURN_MOUNTAIN_FIRST, env);
}
inline bool MBurnWindowMustKillOn()
{
    static const bool env = EnvOn("MTG_DUEL_MBURN_WINDOW_MUSTKILL", false);
    return heurarm::Flag(heurarm::DUEL_MBURN_WINDOW_MUSTKILL, env);
}
inline bool MdfcLandLastOn()
{
    static const bool env = EnvOn("MTG_DUEL_MDFC_LAND_LAST", false);
    return heurarm::Flag(heurarm::DUEL_MDFC_LAND_LAST, env);
}
inline bool MerfolkIslandShortlistOn()
{
    static const bool env = EnvOn("MTG_DUEL_MERFOLK_ISLAND_SHORTLIST", false);
    return heurarm::Flag(heurarm::DUEL_MERFOLK_ISLAND_SHORTLIST, env);
}
inline bool MerfolkImageShortlistOn()
{
    static const bool env = EnvOn("MTG_DUEL_MERFOLK_IMAGE_SHORTLIST", false);
    return heurarm::Flag(heurarm::DUEL_MERFOLK_IMAGE_SHORTLIST, env);
}
inline bool MerfolkHexVictimOn()
{
    static const bool env = EnvOn("MTG_DUEL_MERFOLK_HEX_VICTIM", false);
    return heurarm::Flag(heurarm::DUEL_MERFOLK_HEX_VICTIM, env);
}
inline bool StompyNoVictimFoldOn()
{
    static const bool env = EnvOn("MTG_DUEL_STOMPY_NO_VICTIM_FOLD", true);   // DEFAULT ON: a sound identity fold
    return heurarm::Flag(heurarm::DUEL_STOMPY_NO_VICTIM_FOLD, env);
}
inline bool StompyNoVictimOn()
{
    static const bool env = EnvOn("MTG_DUEL_STOMPY_NO_VICTIM", false);
    return heurarm::Flag(heurarm::DUEL_STOMPY_NO_VICTIM, env);
}
inline bool MBurnFireblastHoldOn()
{
    static const bool env = EnvOn("MTG_DUEL_MBURN_FIREBLAST_HOLD", false);
    return heurarm::Flag(heurarm::DUEL_MBURN_FIREBLAST_HOLD, env);
}
// int13k-g: the framework's switch (same env, one reader).
inline bool CensusOn() { return duelprune::CensusOn(); }

// One census line (print-only). `applied` = the lever was on and the menu really shrank. int13k-g: the per-call line is
// tagged `[prune-census-site]` (it was `[prune-census]`, the framework's root-record tag that scripts/duel_prune_census.py
// parses with a different key set), and the call feeds the framework's counts (cat = `prune`; every call here is a
// would-narrow, so evals = narrowed = 1).
inline void Census(const char* prune, const char* site, int before, int after, bool applied)
{
    if (!CensusOn() || after >= before) { return; }
    std::fprintf(stderr, "[prune-census-site] job=%s prune=%s site=%s before=%d after=%d applied=%d\n",
                 heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-", prune, site, before, after, applied ? 1 : 0);
    duelprune::NoteCount(prune, 1, 1, 0);
}

inline int BfIndexOf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
inline const CardDefinition* DefOfPrinted(const Permanent& p)
{
    return CardDatabase::Instance().Lookup(deckprune::PrintedName(p));
}
inline bool IsCreatureNow(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }
// A Phantasmal Image copy: "When this creature becomes the target of a spell or ability, sacrifice it." -- any
// targeting removes it, whatever the damage.
inline bool IsImageCopy(const Permanent& p)
{
    return static_cast<const std::string&>(p.copy_printed_name) == "Phantasmal Image"
        || deckprune::PrintedName(p) == "Phantasmal Image";
}

// ==== MBURN 1: SEARING BLAZE'S CREATURE TARGET =========================================================================
// USER 2026-12-31 item 10 (verbatim): "Hitting a creature like Curator rather than face is usually a very bad idea. It's
// a different story if casting Searing Blaze, though. There we need a target and may take advantage of a poor target to
// get the face damage through." Blaze's pins are {face, creature} pairs; every opposing creature is a variant today.
// SHORTLIST (at most three creatures, each still paired with every player / walker target the engine made):
//   K1  the most valuable creature one damage kills (an Image copy always dies: it is targeted);
//   K3  the most valuable creature three damage kills, when landfall is possible this turn (a land entered, or the drop is
//       open with a land in hand) -- the damage is read at resolution, so both are kept when it is not yet known;
//   V   the most valuable creature overall (the chip damage, the combat follow-up, and "a poor target" when nothing dies).
// Value (the REMOVER's view): the owner's declared threat tier (E1, DecisionProvider::ThreatTier via the opponent
// profile), then the must-kill list (DeckPrunes.h item 10), then power, then toughness.
// CONFOUNDERS (reopen: every creature): three or fewer opposing creatures (nothing to save); an opposing creature that is
// not a plain body to the rule (unknown definition). The caller keeps every target in human play / unpruned.
inline long long BlazeValue(const GameState& s, int idx, const duelprov::OpponentProfile& opp)
{
    const Permanent& p = s.battlefield[static_cast<std::size_t>(idx)];
    const long long tier = std::max(0, deckprune::OwnerDeclaredTier(s, idx, opp));
    const long long must = deckprune::BurnMustKillName(deckprune::PrintedName(p)) ? 1 : 0;
    return (tier << 24) + (must << 22) + (static_cast<long long>(std::max(0, p.EffectivePower())) << 8)
         + std::max(0, p.EffectiveToughness());
}
inline bool BlazeLandfallPossible(const GameState& s, int caster)
{
    const Player& me = s.players[static_cast<std::size_t>(caster)];
    if (me.lands_played_this_turn > 0) { return true; }
    if (me.lands_played_this_turn >= me.LandDropsAvailable()) { return false; }
    for (const Card& c : me.hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && PlayableAsLand(d)) { return true; }
    }
    return false;
}
// `creatures` = the opposing creature card numbers Blaze's pins pair with (deduplicated, any order). Shrinks in place.
// Returns true when it removed something (or would have: the census), false when a confounder reopened the menu.
inline bool BlazeShortlist(const GameState& s, int caster, const duelprov::OpponentProfile& opp,
                           std::vector<int>& creatures)
{
    if (creatures.size() <= 3) { return false; }
    std::vector<int> idx;
    for (int n : creatures)
    {
        const int i = BfIndexOf(s, n);
        if (i < 0) { return false; }   // not a battlefield creature the rule can read: keep everything
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (!IsCreatureNow(p) || DefOfPrinted(p) == nullptr) { return false; }
        idx.push_back(i);
    }
    const bool landfall = BlazeLandfallPossible(s, caster);
    int k1 = -1, k3 = -1, v = -1;
    long long b1 = -1, b3 = -1, bv = -1;
    for (int i : idx)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        const long long val = BlazeValue(s, i, opp);
        const int left = std::max(0, p.EffectiveToughness() - p.damage);
        const bool image = IsImageCopy(p);
        if ((image || left <= 1) && val > b1) { b1 = val; k1 = i; }
        if (landfall && (image || left <= 3) && val > b3) { b3 = val; k3 = i; }
        if (val > bv) { bv = val; v = i; }
    }
    std::vector<int> keep;
    for (int i : { k1, k3, v })
    {
        if (i < 0) { continue; }
        const int n = s.battlefield[static_cast<std::size_t>(i)].card.m_number;
        if (std::find(keep.begin(), keep.end(), n) == keep.end()) { keep.push_back(n); }
    }
    if (keep.empty() || keep.size() >= creatures.size()) { return false; }
    creatures.swap(keep);
    return true;
}

// ==== MBURN 2: MOUNTAIN BEFORE FIERY ISLET ON EVERY TURN ===============================================================
// USER 2026-12-31 item 11 (verbatim): "For a turn 1 land I would always play mountain over a land like Fiery Islet unless
// I need the other colour. (we don't in burn)". Item 11 (MTG_DUEL_MBURN_T1_MOUNTAIN, ON) covers the FIRST drop. This
// extends the same order to later drops -- USER 2026-12-31 (ruling, verbatim): "Mountain over Fiery Islet always". A
// nonbasic land is not offered while a basic in hand makes every colour the hand's spells need that the nonbasic would
// add. A Mountain taps for free (Islet costs 1 life per tap), is a Mountain for Fireblast's alternative cost, and dodges
// nonbasic hate; the Islet stays in hand for a later drop.
// CONFOUNDER: a colour only the nonbasic makes that a spell in hand needs -> reopen (item 11's "unless I need the other
// colour"). int13k-g: NO land-count cut-off ("always"; the branch's 4-land reopen -- Islet's sacrifice-draw -- is gone,
// so opponent nonbasic hate no longer needs its own flip: the rule holds on every drop). `opp` is kept in the signature.
inline bool MountainFirstOffered(const GameState& s, int me, const CardDefinition& land, const duelprov::OpponentProfile& opp)
{
    (void)opp;
    if (!land.card.IsLand() || land.card.HasSupertype(Supertype::Basic)) { return true; }
    std::vector<Color> basic_colours, needed;
    bool basic_in_hand = false;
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
        auto need = [&](bool b, Color col)
        { if (b && std::find(needed.begin(), needed.end(), col) == needed.end()) { needed.push_back(col); } };
        need(m.white > 0, Color::White);
        need(m.blue > 0, Color::Blue);
        need(m.black > 0, Color::Black);
        need(m.red > 0, Color::Red);
        need(m.green > 0, Color::Green);
    }
    if (!basic_in_hand) { return true; }
    for (Color col : land.params.produces)
    {
        const bool basic_makes = std::find(basic_colours.begin(), basic_colours.end(), col) != basic_colours.end();
        const bool wanted = std::find(needed.begin(), needed.end(), col) != needed.end();
        if (wanted && !basic_makes) { return true; }
    }
    return false;
}

// ==== MBURN 3: END-STEP BURN ONLY AT FACE OR A MUST-KILL CREATURE =====================================================
// Item 10's face-first rule (DeckPrunes.h BurnMustKillName / BurnCreatureTargetAdmitted) applied to the responder's
// END-STEP window menu (the opponent's end step: nothing else is happening, so a creature burn there is pure removal).
// Combat windows (after attackers / blockers) keep every creature: killing an attacker or a blocker is combat.
// Label shapes (OpponentResponses.cpp): "<burn>[ (tag)] -> face" / "<burn>[ (tag)] -> <creature name>[ #n]". Only a
// single-target DirectDamage spell is filtered; Searing Blaze (Multi) and everything else is kept.
// `active` = the ACTIVE side's state at the window (the responder is player 1 there; its opponent's creatures are real).
inline std::string StripTags(std::string n)
{
    const std::size_t p = n.find(" (");
    if (p != std::string::npos) { n.resize(p); }
    const std::size_t h = n.find(" #");
    if (h != std::string::npos) { n.resize(h); }
    return n;
}
inline bool BurnWindowOptionAdmitted(const std::string& label, const GameState& active)
{
    const std::size_t arrow = label.rfind(" -> ");
    if (arrow == std::string::npos) { return true; }
    const std::string src = StripTags(label.substr(0, label.find(" -> ")));
    const CardDefinition* sd = CardDatabase::Instance().Lookup(src);
    if (sd == nullptr || sd->tmpl != CardTemplate::DirectDamage || sd->params.targeting == Targeting::Multi) { return true; }
    const std::string tgt = StripTags(label.substr(arrow + 4));
    if (tgt == "face") { return true; }
    for (const Permanent& p : active.battlefield)
    {
        if (p.controller_index != 0 || !IsCreatureNow(p) || deckprune::PrintedName(p) != tgt) { continue; }
        return deckprune::BurnCreatureTargetAdmitted(active, /*caster=*/1, p);
    }
    return true;   // a walker, our own, or unknown: not this rule's
}

// ==== STOMPY + MERFOLK: AN MDFC'S LAND FACE LAST =======================================================================
// Order canonicalisation (USER 01-02 12:55Z): a modal double-faced card (Turntimber Symbiosis // Turntimber, Serpentine
// Wood; Sink into Stupor // Soporific Springs) played as a land gives up its spell for good and enters tapped unless 3
// life is paid; another land in hand does the same job for free and keeps the MDFC's spell. So while another playable
// land is in hand, the MDFC's land face is not offered. (Overlaps spd-prunefw's generic land-drop order; a deck opt-in
// here until that category lands -- merge into it then.)
// CONFOUNDERS (reopen): two or more copies of the MDFC in hand (one can be the land); the opponent's list has hand
// disruption (OpponentProfile::hand_disruption: play it before it is discarded); every other land in hand would enter
// tapped (the MDFC's pay-3-life untapped drop is then a real tempo line).
inline bool MdfcLandFaceOffered(const GameState& s, int me, const CardDefinition& land_face,
                                const duelprov::OpponentProfile& opp)
{
    const std::string& face = land_face.card.m_name.str();
    int mdfc_copies = 0;
    std::vector<const CardDefinition*> others;
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        if (!d->params.mdfc_back_name.empty())
        {
            if (d->params.mdfc_back_name == face) { ++mdfc_copies; }
            continue;   // another MDFC is not a free substitute
        }
        if (d->card.IsLand()) { others.push_back(d); }
    }
    if (mdfc_copies == 0) { return true; }   // not an MDFC land face
    if (mdfc_copies >= 2 || opp.hand_disruption || others.empty()) { return true; }
    bool untapped_other = false;
    for (const CardDefinition* d : others)
    { if (!LandWouldEnterTapped(s, *d, true, me)) { untapped_other = true; break; } }
    return !untapped_other;
}

// ==== MERFOLK 1: SPREADING SEAS / KICKED TIDE SHAPER LAND TARGET ======================================================
// Which opposing land becomes an Island: every land is a variant today (the identity fold joins only field-identical
// copies). After the deck's ORDER (MER4 / the land-hate need order, DuelBase), keep the first TWO opposing lands that
// are not already Islands, plus any opposing land that hosts an Aura (Utopia Sprawl / Wild Growth fall off an Island).
// Our own lands go (islandizing our own land buys nothing a Merfolk list reads; Seas' draw comes either way) unless no
// opposing land is offered. A "0" (no land) entry is kept.
// CONFOUNDERS (reopen): two or fewer candidates; an opposing nonbasic land with a nonmana activated ability (a
// sacrifice-to-draw Horizon land, a pinger) or a creature land (is_animated) -- which land loses its text then matters
// beyond colours.
inline bool IslandShortlist(const GameState& s, int controller, std::vector<int>& nums)
{
    if (nums.size() <= 2) { return false; }
    std::vector<int> opposing, other;
    bool zero = false;
    for (int n : nums)
    {
        if (n == 0) { zero = true; continue; }
        const int i = BfIndexOf(s, n);
        if (i < 0) { return false; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index == controller) { other.push_back(n); continue; }
        if (p.is_animated) { return false; }
        const CardDefinition* d = DefOfPrinted(p);
        if (d == nullptr) { return false; }
        if (!d->card.HasSupertype(Supertype::Basic) && (d->params.sacrifice_draw_cost.has_value() || d->params.tap_ping_damage > 0))
        { return false; }   // a utility land: its text matters
        opposing.push_back(n);
    }
    if (opposing.empty()) { return false; }
    std::vector<int> keep;
    for (int n : opposing)
    {
        const int i = BfIndexOf(s, n);
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        bool hosts_aura = false;
        for (const Permanent& a : s.battlefield) { if (a.aura_attached_to == n) { hosts_aura = true; break; } }
        const bool already_island = p.card.HasSupertype(Supertype::Basic) && LandHasSubtypeNow(s, p, "Island");
        if (hosts_aura || (!already_island && keep.size() < 2)) { keep.push_back(n); }
    }
    if (keep.empty()) { keep.push_back(opposing.front()); }
    if (zero) { keep.push_back(0); }
    if (keep.size() >= nums.size()) { return false; }
    nums.swap(keep);
    return true;
}

// ==== MERFOLK 2: PHANTASMAL IMAGE'S COPY TARGET =======================================================================
// Which creature the Image copies: every creature on the battlefield is a variant today. Keep at most three: our best
// lord (MER1's tiers: an islandwalk lord while the opponent controls an Island, Vodalian Hexcatcher with a spare Merfolk,
// Master of the Pearl Trident / Lord of Atlantis, Merfolk Mistbinder), our best ETB-value creature (Silvergill Adept's
// draw), and the opposing creature with the most power + toughness (ETB value first: the copy gets the ETB). The decline
// (enter as a 0/0) and the engine's rank pins are appended by the caller, untouched.
// CONFOUNDERS (reopen): three or fewer targets.
inline int MerfolkLordRank(const GameState& s, int owner, const std::string& n)
{
    auto opp_island = [&]
    {
        for (const Permanent& q : s.battlefield)
        { if (q.controller_index != owner && q.card.IsLand() && LandHasSubtypeNow(s, q, "Island")) { return true; } }
        return false;
    };
    if (n == "Lord of Atlantis" || n == "Master of the Pearl Trident") { return opp_island() ? 40 : 30; }
    if (n == "Vodalian Hexcatcher") { return 32; }
    if (n == "Merfolk Mistbinder") { return 28; }
    return 0;
}
inline bool ImageCopyShortlist(const GameState& s, int controller, std::vector<int>& targets)
{
    if (targets.size() <= 3) { return false; }
    int best_lord = -1, best_etb = -1, best_opp = -1;
    long long bl = 0, be = -1, bo = -1;
    for (int n : targets)
    {
        const int i = BfIndexOf(s, n);
        if (i < 0) { return false; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        const CardDefinition* d = DefOfPrinted(p);
        if (d == nullptr) { return false; }
        const std::string name = deckprune::PrintedName(p);
        const bool etb = deckprune::CardRolesOf(*d).etb_value;
        const long long body = std::max(0, p.EffectivePower()) + std::max(0, p.EffectiveToughness());
        if (p.controller_index == controller)
        {
            const int lr = MerfolkLordRank(s, controller, name);
            if (lr > bl) { bl = lr; best_lord = n; }
            if (etb && lr == 0 && body > be) { be = body; best_etb = n; }
            continue;
        }
        const long long v = (etb ? 100 : 0) + body;
        if (v > bo) { bo = v; best_opp = n; }
    }
    std::vector<int> keep;
    for (int n : { best_lord, best_etb, best_opp }) { if (n > 0) { keep.push_back(n); } }
    if (keep.empty() || keep.size() >= targets.size()) { return false; }
    targets.swap(keep);
    return true;
}

// ==== MERFOLK 3: VODALIAN HEXCATCHER'S SACRIFICE VICTIM ===============================================================
// "Sacrifice a Merfolk: Counter target noncreature spell unless its controller pays {1}." The response menu offers one
// option per Merfolk to sacrifice, per spell. Keep, per counter target (and per route: the Hexcatcher on the battlefield
// or an Aether Vial put of it), the two least valuable victims: plain bodies (Silvergill Adept, Kumena's Speaker, Tide
// Shaper, Cosi's Trickster, a non-lord Image) before lords, the Hexcatcher itself last (it is the counter engine).
// CONFOUNDERS (reopen): a combat window (after attackers / blockers: a creature about to die in combat is the victim).
// Labels (OpponentResponses.cpp): "[Aether Vial -> ]Vodalian Hexcatcher (sacrificing <victim>) -> <spell>".
inline bool ParseHexLabel(const std::string& label, std::string& route, std::string& victim, std::string& target)
{
    static const std::string kHex = "Vodalian Hexcatcher (sacrificing ";
    const std::size_t h = label.find(kHex);
    if (h == std::string::npos) { return false; }
    route = label.substr(0, h);
    const std::size_t b = h + kHex.size();
    const std::size_t e = label.find(") -> ", b);
    if (e == std::string::npos) { return false; }
    victim = label.substr(b, e - b);
    if (victim.size() > 6 && victim.compare(victim.size() - 6, 6, " (opp)") == 0) { victim.resize(victim.size() - 6); }
    target = label.substr(e + 5);
    return true;
}
inline int HexVictimValue(const std::string& victim)
{
    if (victim == "itself" || victim == "Vodalian Hexcatcher") { return 4; }
    if (victim == "Lord of Atlantis" || victim == "Master of the Pearl Trident" || victim == "Merfolk Mistbinder")
    { return 3; }
    if (victim == "Tide Shaper") { return 1; }   // can be the Island-maker's link
    return 0;
}
// Returns the indices (into `labels`) to DROP.
inline std::vector<std::size_t> HexVictimDrops(const std::vector<std::string>& labels)
{
    struct Item { std::size_t at; std::string key; int value; };
    std::vector<Item> items;
    for (std::size_t i = 0; i < labels.size(); ++i)
    {
        std::string route, victim, target;
        if (!ParseHexLabel(labels[i], route, victim, target)) { continue; }
        items.push_back({ i, route + "|" + target, HexVictimValue(victim) });
    }
    std::vector<std::size_t> drops;
    std::vector<std::string> keys;
    for (const Item& it : items) { if (std::find(keys.begin(), keys.end(), it.key) == keys.end()) { keys.push_back(it.key); } }
    for (const std::string& k : keys)
    {
        std::vector<Item> g;
        for (const Item& it : items) { if (it.key == k) { g.push_back(it); } }
        if (g.size() <= 2) { continue; }
        std::stable_sort(g.begin(), g.end(), [](const Item& a, const Item& b) { return a.value < b.value; });
        for (std::size_t j = 2; j < g.size(); ++j) { drops.push_back(g[j].at); }
    }
    std::sort(drops.begin(), drops.end());
    return drops;
}

// ==== STOMPY: NATURAL ORDER'S SACRIFICE VICTIM =========================================================================
// The engine offers one victim per distinct green creature NAME (TurnSolver's tutor cast axis), and every victim
// multiplies the tutor-target axis.
// (a) FOLD (SOUND, DEFAULT ON): Llanowar Elves, Fyndhorn Elves and Elvish Mystic are functionally identical cards ({G},
//     1/1 Elf Druid, "{T}: Add {G}" -- the unit test checks the cards.json data). Two of them in field-identical state
//     (LegendCopiesInterchangeable: tapped, summoning sickness, counters, attachments, damage ...) reach the same state
//     up to the sacrificed card's NAME, which nothing in this matchup set reads on the battlefield or in a graveyard
//     (Stompy's and its opponents' name-keyed rules rank the three names alike). One victim is kept per class.
// (b) PRUNE (LOSSY, DEFAULT OFF): only the cheapest victim class is offered -- mana value <= 1 creatures and tokens --
//     while one exists; Priest of Titania, Elvish Archdruid (the mana engines) and the big creatures are sacrificed only
//     when nothing cheaper is there. CONFOUNDER (reopen): none cheaper exists (then the engine's list stands).
inline bool IsFunctionalOneDropElf(const std::string& n)
{ return n == "Llanowar Elves" || n == "Fyndhorn Elves" || n == "Elvish Mystic"; }
inline int NoVictimClass(const Permanent& p)
{
    if (p.is_token) { return 0; }
    const CardDefinition* d = DefOfPrinted(p);
    const int mv = d != nullptr ? d->card.m_mana_cost.ManaValue() : p.card.m_mana_cost.ManaValue();
    return mv <= 1 ? 0 : 1;
}
// `victims` = card numbers (one per distinct name, engine order). Shrinks in place; never empties.
inline bool NoVictimShortlist(const GameState& s, std::vector<int>& victims, bool fold, bool prune)
{
    if (victims.size() <= 1) { return false; }
    std::vector<int> out;
    std::vector<int> kept_elf_idx;
    for (int n : victims)
    {
        const int i = BfIndexOf(s, n);
        if (i < 0) { out.push_back(n); continue; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (fold && IsFunctionalOneDropElf(deckprune::PrintedName(p)))
        {
            bool dup = false;
            for (int k : kept_elf_idx)
            { if (LegendCopiesInterchangeable(s, std::vector<int>{ k, i })) { dup = true; break; } }
            if (dup) { continue; }
            kept_elf_idx.push_back(i);
        }
        out.push_back(n);
    }
    if (prune)
    {
        int best = 99;
        for (int n : out)
        {
            const int i = BfIndexOf(s, n);
            if (i >= 0) { best = std::min(best, NoVictimClass(s.battlefield[static_cast<std::size_t>(i)])); }
        }
        if (best == 0)
        {
            out.erase(std::remove_if(out.begin(), out.end(), [&](int n)
            {
                const int i = BfIndexOf(s, n);
                return i >= 0 && NoVictimClass(s.battlefield[static_cast<std::size_t>(i)]) > 0;
            }), out.end());
        }
    }
    if (out.empty() || out.size() >= victims.size()) { return false; }
    victims.swap(out);
    return true;
}

// ==== MBURN 4: HOLD FIREBLAST UNTIL LETHAL (USER 2027-01-02 ~13:20Z) ===================================================
// USER (verbatim): "As a potential prune I would recommend holding fireblast until we project lethal or to avoid control
// effects stopping it. Examples would be when counterspell decks are tapped out or don't seem to have a counter or
// discard decks might try to make us discard it we may want to consider using it. (but likely not forcing it)"
// RULE: Fireblast's casts (paid or by sacrificing two Mountains) are not offered, EXCEPT (each reopens = offered and
// SEARCHED, never forced; "do nothing more" is untouched either way):
//   LETHAL    the projection below reaches the opponent's life this turn (Fireblast included);
//   COUNTER   the opponent's printed list holds counterspells, no counter source sits on its battlefield (Vodalian
//             Hexcatcher's sacrifice needs no mana), and it is TAPPED OUT (no untapped land) or holds NO CARD -- the
//             window in which a counter cannot stop it;
//   DISCARD   the opponent's list has hand disruption (OpponentProfile::hand_disruption) and it holds a card: it could
//             strip Fireblast on its turn;
//   MUSTKILL  (agent addition, a USER question) an opposing must-kill creature (DeckPrunes.h item 10 list) that 4 damage
//             kills is on the battlefield -- Fireblast as removal, which "until lethal" did not address.
// THE PROJECTION ("project lethal", optimistic on purpose: blockers and prevention ignored, so a hold happens only when
// even the best case falls short): the opponent's life <= the face damage `me` can deal this turn from what it sees:
//   * Fireblast: 4 each while two Mountains remain to sacrifice (tapped ones count), else 4 if six mana remain;
//   * the other burn in hand (DirectDamage that can hit a player), cheapest effective cost first, paid from the untapped
//     lands (+1 for an open land drop with a land in hand): its printed damage (Searing Blaze 3 with landfall possible, 1
//     otherwise; Price of Progress 2 per opposing nonbasic land; a spectacle cost counts as its cost);
//   * combat: untapped creatures that can attack (not summoning sick, or haste) -- own turn only;
//   * Grim Lavamancer untapped with two graveyard cards and {R}: 2; Chandra, Torch of Defiance on the battlefield: 2 (own
//     turn only).
// `instant_only` (a response window on the opponent's turn): only instants and Fireblast count, no combat or Chandra.
inline int FireblastProjectedDamage(const GameState& s, int me, bool instant_only)
{
    const int other = 1 - me;
    const Player& P = s.players[static_cast<std::size_t>(me)];
    int mountains = 0, mana = 0, opp_nonbasic = 0, dmg = 0;
    bool chandra = false;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == other)
        {
            if (q.card.IsLand() && !q.card.HasSupertype(Supertype::Basic)) { ++opp_nonbasic; }
            continue;
        }
        if (q.controller_index != me) { continue; }
        if (q.card.IsLand())
        {
            if (LandHasSubtypeNow(s, q, "Mountain")) { ++mountains; }
            if (!q.tapped) { ++mana; }
            continue;
        }
        const std::string n = deckprune::PrintedName(q);
        if (n == "Chandra, Torch of Defiance") { chandra = true; continue; }
        if (!IsCreatureNow(q) || q.tapped) { continue; }
        if (n == "Grim Lavamancer" && !q.entered_this_turn && P.graveyard.size() >= 2) { dmg += 2; --mana; continue; }
        if (!instant_only && (!q.entered_this_turn || q.card.HasKeyword(Keyword::Haste) || q.temp_haste))
        { dmg += std::max(0, q.EffectivePower()); }
    }
    if (!instant_only && chandra) { dmg += 2; }
    bool land_in_hand = false;
    int fireblasts = 0;
    std::vector<std::pair<int, int>> burn;   // (effective cost, damage)
    const bool landfall = BlazeLandfallPossible(s, me);
    for (const Card& c : P.hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        if (PlayableAsLand(d) && d->card.IsLand()) { land_in_hand = true; continue; }
        if (d->params.sacrifice_mountains_alternative) { ++fireblasts; continue; }
        if (d->tmpl != CardTemplate::DirectDamage) { continue; }
        if (instant_only && !d->card.IsInstant()) { continue; }
        int face = d->params.damage;
        if (d->params.landfall_damage > 0 && landfall) { face = std::max(face, d->params.landfall_damage); }
        if (d->params.damage_per_nonbasic_land > 0) { face = 2 * opp_nonbasic; }
        if (d->params.targeting == Targeting::None && d->params.damage_per_nonbasic_land == 0) { continue; }
        int cost = d->card.m_mana_cost.ManaValue();
        if (d->params.spectacle_cost.has_value()) { cost = std::min(cost, d->params.spectacle_cost->ManaValue()); }
        if (face > 0) { burn.push_back({ cost, face }); }
    }
    if (!instant_only && land_in_hand && P.lands_played_this_turn < P.LandDropsAvailable()) { ++mana; }
    mana = std::max(0, mana);
    for (int f = 0; f < fireblasts; ++f)
    {
        if (mountains >= 2) { mountains -= 2; dmg += 4; }
        else if (mana >= 6) { mana -= 6; dmg += 4; }
    }
    std::stable_sort(burn.begin(), burn.end(), [](const auto& a, const auto& b)
    { return a.first != b.first ? a.first < b.first : a.second > b.second; });
    for (const auto& b : burn) { if (b.first <= mana) { mana -= b.first; dmg += b.second; } }
    return dmg;
}
// Does the opponent's printed list hold a counterspell (the OpponentProfile decklist; card data, never a deck name)?
inline bool ListHasCounterspell(const duelprov::OpponentProfile& opp)
{
    for (const auto& e : opp.decklist)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(e.first);
        if (d == nullptr || d->card.IsLand()) { continue; }
        const CardParams& p = d->params;
        if (d->tmpl == CardTemplate::CounterSpell || p.counters_target_spell_to_library_top || p.counter_unless_pays > 0
            || p.counter_unless_discards_hand || p.bounce_target_spell || p.modal_counter_or_destroy_by_controller_graveyard
            || d->card.m_name.str() == "Vodalian Hexcatcher")
        { return true; }
    }
    return false;
}
// Is Fireblast offered on `s` for `me`? (`instant_only`: a response window.)
inline bool FireblastOffered(const GameState& s, int me, const duelprov::OpponentProfile& opp, bool instant_only,
                             const char** why = nullptr)
{
    auto say = [&](const char* w) { if (why != nullptr) { *why = w; } return true; };
    const int other = 1 - me;
    const Player& O = s.players[static_cast<std::size_t>(other)];
    if (O.life <= FireblastProjectedDamage(s, me, instant_only)) { return say("lethal"); }
    if (opp.hand_disruption && !O.hand.empty()) { return say("discard"); }
    bool opp_untapped_land = false, board_counter = false, mustkill = false;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != other) { continue; }
        if (q.card.IsLand() && !q.tapped) { opp_untapped_land = true; }
        const std::string n = deckprune::PrintedName(q);
        if (n == "Vodalian Hexcatcher") { board_counter = true; }
        // s12fix-levers #45 (b): a Wave holding a fade counter does not die to it (it exiles itself in response).
        if (IsCreatureNow(q) && deckprune::BurnMustKillName(n) && deckprune::BurnMustKillAdmitsNow(q, n)
            && q.EffectiveToughness() - q.damage <= 4) { mustkill = true; }
    }
    if (mustkill) { return say("mustkill"); }
    if (ListHasCounterspell(opp) && !board_counter && (!opp_untapped_land || O.hand.empty())) { return say("counter-window"); }
    if (why != nullptr) { *why = "held"; }
    return false;
}
}  // namespace aggroprune
