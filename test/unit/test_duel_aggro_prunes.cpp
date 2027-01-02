// spd-pruneaggro (2027-01-02; docs/design/duel-spd-pruneaggro.md; src/ai/duel/AggroPrunes.h): the confounder-gated prunes
// of Stompy Surprise, Merfolk and Midrange Burn. Every lossy rule is checked for (a) what it keeps, (b) each confounder
// that reopens it, (c) its lever default; the one sound fold (Natural Order's functionally identical elves) is checked
// for the identity it relies on, straight from the cards.json data.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/AggroPrunes.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/MidrangeBurnDuel.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/StompyDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
void ApLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& ApDef(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    return *d;
}
Card ApCard(const std::string& name, int number)
{
    Card c = ApDef(name).card;
    c.m_number = number;
    return c;
}
GameState ApFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    s.active_player_index = 0;
    return s;
}
Permanent& ApPut(GameState& s, const std::string& name, int number, int who, bool projection = false)
{
    Permanent p;
    p.card = ApCard(name, number);
    if (projection)
    {
        p.card.m_name = name + " (opp)";
        p.def_absent = true;
    }
    p.controller_index = who;
    p.owner_index = who;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
void ApHand(GameState& s, int who, const std::string& name, int number)
{ s.players[static_cast<std::size_t>(who)].hand.push_back(ApCard(name, number)); }
struct ApArm
{
    heurarm::Slot slot;
    ApArm(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ApArm() { heurarm::t_arm[slot] = -1; }
};
bool ApHas(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

TEST_CASE("spd-pruneaggro: the levers' slots and defaults")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_MBURN_BLAZE_SHORTLIST") == heurarm::DUEL_MBURN_BLAZE_SHORTLIST);
    CHECK(heurarm::SlotOf("MTG_DUEL_MBURN_MOUNTAIN_FIRST") == heurarm::DUEL_MBURN_MOUNTAIN_FIRST);
    CHECK(heurarm::SlotOf("MTG_DUEL_MBURN_WINDOW_MUSTKILL") == heurarm::DUEL_MBURN_WINDOW_MUSTKILL);
    CHECK(heurarm::SlotOf("MTG_DUEL_MDFC_LAND_LAST") == heurarm::DUEL_MDFC_LAND_LAST);
    CHECK(heurarm::SlotOf("MTG_DUEL_MERFOLK_ISLAND_SHORTLIST") == heurarm::DUEL_MERFOLK_ISLAND_SHORTLIST);
    CHECK(heurarm::SlotOf("MTG_DUEL_MERFOLK_IMAGE_SHORTLIST") == heurarm::DUEL_MERFOLK_IMAGE_SHORTLIST);
    CHECK(heurarm::SlotOf("MTG_DUEL_MERFOLK_HEX_VICTIM") == heurarm::DUEL_MERFOLK_HEX_VICTIM);
    CHECK(heurarm::SlotOf("MTG_DUEL_STOMPY_NO_VICTIM_FOLD") == heurarm::DUEL_STOMPY_NO_VICTIM_FOLD);
    CHECK(heurarm::SlotOf("MTG_DUEL_STOMPY_NO_VICTIM") == heurarm::DUEL_STOMPY_NO_VICTIM);
    CHECK(heurarm::SlotOf("MTG_DUEL_MBURN_FIREBLAST_HOLD") == heurarm::DUEL_MBURN_FIREBLAST_HOLD);
    if (std::getenv("MTG_DUEL_MBURN_BLAZE_SHORTLIST") == nullptr) { CHECK(!aggroprune::MBurnBlazeShortlistOn()); }
    if (std::getenv("MTG_DUEL_MBURN_MOUNTAIN_FIRST") == nullptr) { CHECK(!aggroprune::MBurnMountainFirstOn()); }
    if (std::getenv("MTG_DUEL_MBURN_WINDOW_MUSTKILL") == nullptr) { CHECK(!aggroprune::MBurnWindowMustKillOn()); }
    if (std::getenv("MTG_DUEL_MDFC_LAND_LAST") == nullptr) { CHECK(!aggroprune::MdfcLandLastOn()); }
    if (std::getenv("MTG_DUEL_MERFOLK_ISLAND_SHORTLIST") == nullptr) { CHECK(!aggroprune::MerfolkIslandShortlistOn()); }
    if (std::getenv("MTG_DUEL_MERFOLK_IMAGE_SHORTLIST") == nullptr) { CHECK(!aggroprune::MerfolkImageShortlistOn()); }
    if (std::getenv("MTG_DUEL_MERFOLK_HEX_VICTIM") == nullptr) { CHECK(!aggroprune::MerfolkHexVictimOn()); }
    if (std::getenv("MTG_DUEL_STOMPY_NO_VICTIM_FOLD") == nullptr) { CHECK(aggroprune::StompyNoVictimFoldOn()); }   // ON
    if (std::getenv("MTG_DUEL_STOMPY_NO_VICTIM") == nullptr) { CHECK(!aggroprune::StompyNoVictimOn()); }
    if (std::getenv("MTG_DUEL_MBURN_FIREBLAST_HOLD") == nullptr) { CHECK(!aggroprune::MBurnFireblastHoldOn()); }
}

TEST_CASE("spd-pruneaggro: Natural Order's victim fold rests on functionally identical elves (cards.json)")
{
    ApLoad();
    const CardDefinition& l = ApDef("Llanowar Elves");
    for (const char* n : { "Fyndhorn Elves", "Elvish Mystic" })
    {
        const CardDefinition& d = ApDef(n);
        CHECK(d.tmpl == l.tmpl);
        CHECK(d.card.m_mana_cost.ManaValue() == l.card.m_mana_cost.ManaValue());
        CHECK(d.card.m_mana_cost.green == l.card.m_mana_cost.green);
        CHECK(d.card.m_power == l.card.m_power);
        CHECK(d.card.m_toughness == l.card.m_toughness);
        CHECK(d.params.produces == l.params.produces);
        CHECK(CardHasSubtype(d.card, "Elf"));
        CHECK(CardHasSubtype(d.card, "Druid"));
        CHECK(aggroprune::IsFunctionalOneDropElf(n));
    }
    CHECK(!aggroprune::IsFunctionalOneDropElf("Priest of Titania"));

    GameState s = ApFresh();
    ApPut(s, "Llanowar Elves", 11, 0);
    ApPut(s, "Fyndhorn Elves", 12, 0);
    ApPut(s, "Priest of Titania", 13, 0);
    std::vector<int> v{ 11, 12, 13 };
    // (a) the fold: two untapped, settled elves are one victim; Priest stays (no class prune).
    CHECK(aggroprune::NoVictimShortlist(s, v, /*fold=*/true, /*prune=*/false));
    CHECK(v == std::vector<int>{ 11, 13 });
    // A tapped elf is NOT identical to an untapped one: no fold.
    s.battlefield[1].tapped = true;
    v = { 11, 12, 13 };
    CHECK(!aggroprune::NoVictimShortlist(s, v, true, false));
    CHECK(v.size() == 3);
    // (b) the class prune: Priest goes while a one-drop is there; both elves (different states) stay.
    CHECK(aggroprune::NoVictimShortlist(s, v, true, true));
    CHECK(v == std::vector<int>{ 11, 12 });
    // Only Priest and Archdruid: nothing cheaper, nothing pruned.
    GameState t = ApFresh();
    ApPut(t, "Priest of Titania", 21, 0);
    ApPut(t, "Elvish Archdruid", 22, 0);
    std::vector<int> w{ 21, 22 };
    CHECK(!aggroprune::NoVictimShortlist(t, w, true, true));
    CHECK(w.size() == 2);
}

TEST_CASE("spd-pruneaggro: Searing Blaze's creature shortlist, and through FixedBurnCandidates")
{
    ApLoad();
    GameState s = ApFresh();
    const duelprov::OpponentProfile opp;
    ApPut(s, "Silvergill Adept", 101, 1, true);      // 2/1
    ApPut(s, "Kumena's Speaker", 102, 1, true);      // 1/1
    ApPut(s, "Lord of Atlantis", 103, 1, true);      // must-kill, 2/2
    ApPut(s, "Tide Shaper", 104, 1, true);           // 1/1
    ApPut(s, "Merfolk Mistbinder", 105, 1, true);    // must-kill, 2/2
    std::vector<int> c{ 101, 102, 103, 104, 105 };
    CHECK(aggroprune::BlazeShortlist(s, 0, opp, c));   // no landfall possible (no land in hand, no drop made)
    CHECK(c.size() <= 3);
    CHECK((ApHas(c, 103) || ApHas(c, 105)));           // the most valuable (a lord) is kept
    // Three or fewer creatures: the confounder keeps all.
    std::vector<int> few{ 101, 102, 103 };
    CHECK(!aggroprune::BlazeShortlist(s, 0, opp, few));
    CHECK(few.size() == 3);

    static const MidrangeBurnDuel burn{ duelprov::OpponentProfile{} };
    s.m_provider = &burn;
    auto blaze_creatures = [&]
    {
        std::vector<int> v;
        for (const FixedBurnPin& p : FixedBurnCandidates(s, 0, ApDef("Searing Blaze")))
        { if (p.second > 0 && !ApHas(v, p.second)) { v.push_back(p.second); } }
        return v;
    };
    {
        ApArm off(heurarm::DUEL_MBURN_BLAZE_SHORTLIST, 0);
        CHECK(blaze_creatures().size() == 5);
    }
    ApArm on(heurarm::DUEL_MBURN_BLAZE_SHORTLIST, 1);
    const auto kept = blaze_creatures();
    CHECK(kept.size() <= 3);
    CHECK(!kept.empty());
}

TEST_CASE("spd-pruneaggro: Mountain before Fiery Islet, and its confounders")
{
    ApLoad();
    duelprov::OpponentProfile opp;
    GameState s = ApFresh();
    ApPut(s, "Mountain", 1, 0);
    ApPut(s, "Mountain", 2, 0);
    ApHand(s, 0, "Mountain", 3);
    ApHand(s, 0, "Fiery Islet", 4);
    ApHand(s, 0, "Lightning Bolt", 5);
    const CardDefinition& islet = ApDef("Fiery Islet");
    CHECK(!aggroprune::MountainFirstOffered(s, 0, islet, opp));
    CHECK(aggroprune::MountainFirstOffered(s, 0, ApDef("Mountain"), opp));   // basics always offered
    ApPut(s, "Mountain", 6, 0);
    ApPut(s, "Mountain", 7, 0);                                              // 4 lands: still held (USER 12-31 "always")
    CHECK(!aggroprune::MountainFirstOffered(s, 0, islet, opp));
    for (int n = 20; n < 24; ++n) { ApPut(s, "Mountain", n, 0); }            // 8 lands: no cut-off at any count
    CHECK(!aggroprune::MountainFirstOffered(s, 0, islet, opp));
    opp.punishes_nonbasics = true;                                          // nonbasic hate: the same answer
    CHECK(!aggroprune::MountainFirstOffered(s, 0, islet, opp));
    GameState t = ApFresh();
    ApHand(t, 0, "Fiery Islet", 8);                                         // no basic in hand: offered
    CHECK(aggroprune::MountainFirstOffered(t, 0, islet, duelprov::OpponentProfile{}));
}

TEST_CASE("spd-pruneaggro: an MDFC's land face last, and its confounders")
{
    ApLoad();
    duelprov::OpponentProfile opp;
    const CardDefinition* face = LandFaceDefOf(&ApDef("Sink into Stupor"));
    REQUIRE(face != nullptr);
    GameState s = ApFresh();
    ApHand(s, 0, "Sink into Stupor", 1);
    ApHand(s, 0, "Island", 2);
    CHECK(!aggroprune::MdfcLandFaceOffered(s, 0, *face, opp));
    CHECK(aggroprune::MdfcLandFaceOffered(s, 0, ApDef("Island"), opp));     // not an MDFC face
    opp.hand_disruption = true;
    CHECK(aggroprune::MdfcLandFaceOffered(s, 0, *face, opp));               // discard deck: play it
    opp.hand_disruption = false;
    ApHand(s, 0, "Sink into Stupor", 3);
    CHECK(aggroprune::MdfcLandFaceOffered(s, 0, *face, opp));               // two copies
    GameState t = ApFresh();
    ApHand(t, 0, "Sink into Stupor", 4);
    CHECK(aggroprune::MdfcLandFaceOffered(t, 0, *face, opp));               // no other land
}

TEST_CASE("spd-pruneaggro: Merfolk's islandize, Image and Hexcatcher shortlists")
{
    ApLoad();
    GameState s = ApFresh();
    ApPut(s, "Forest", 201, 1, true);
    ApPut(s, "Forest", 202, 1, true).tapped = true;
    ApPut(s, "Temple Garden", 203, 1, true);
    ApPut(s, "Island", 204, 1, true);       // already an Island: a no-op target
    ApPut(s, "Island", 205, 0);             // ours
    std::vector<int> lands{ 203, 201, 202, 204, 205 };
    CHECK(aggroprune::IslandShortlist(s, 0, lands));
    CHECK(lands == std::vector<int>{ 203, 201 });   // the order's first two opposing non-Islands
    std::vector<int> two{ 201, 202 };
    CHECK(!aggroprune::IslandShortlist(s, 0, two));

    GameState m = ApFresh();
    ApPut(m, "Lord of Atlantis", 301, 0);
    ApPut(m, "Silvergill Adept", 302, 0);
    ApPut(m, "Kumena's Speaker", 303, 0);
    ApPut(m, "Tide Shaper", 304, 0);
    ApPut(m, "Llanowar Elves", 305, 1, true);
    ApPut(m, "Elvish Archdruid", 306, 1, true);
    std::vector<int> t{ 301, 302, 303, 304, 305, 306 };
    CHECK(aggroprune::ImageCopyShortlist(m, 0, t));
    CHECK(ApHas(t, 301));     // our lord
    CHECK(ApHas(t, 302));     // our ETB draw
    CHECK(t.size() <= 3);

    const std::vector<std::string> labels{
        "pass",
        "Vodalian Hexcatcher (sacrificing Lord of Atlantis (opp)) -> Opalescence",
        "Vodalian Hexcatcher (sacrificing Silvergill Adept (opp)) -> Opalescence",
        "Vodalian Hexcatcher (sacrificing Kumena's Speaker (opp)) -> Opalescence",
        "Vodalian Hexcatcher (sacrificing Vodalian Hexcatcher (opp)) -> Opalescence",
    };
    const auto drops = aggroprune::HexVictimDrops(labels);
    CHECK(drops == std::vector<std::size_t>{ 1, 4 });   // the lord and the Hexcatcher itself go; two plain bodies stay
}

TEST_CASE("spd-pruneaggro: end-step burn at face or a must-kill creature")
{
    ApLoad();
    GameState a = ApFresh();   // the ACTIVE side's state: the responder (Burn) is player 1
    ApPut(a, "Silvergill Adept", 401, 0);
    ApPut(a, "Merfolk Mistbinder", 402, 0);
    CHECK(aggroprune::BurnWindowOptionAdmitted("Lightning Bolt -> face", a));
    CHECK(aggroprune::BurnWindowOptionAdmitted("Lightning Bolt -> Merfolk Mistbinder", a));
    CHECK(!aggroprune::BurnWindowOptionAdmitted("Lightning Bolt -> Silvergill Adept", a));
    CHECK(aggroprune::BurnWindowOptionAdmitted("Searing Blaze -> face + Silvergill Adept #401", a));   // Multi: kept
    CHECK(aggroprune::BurnWindowOptionAdmitted("pass", a));
}

TEST_CASE("spd-pruneaggro: Fireblast held until lethal is projected (USER 2027-01-02)")
{
    ApLoad();
    duelprov::OpponentProfile opp;
    GameState s = ApFresh();
    ApPut(s, "Mountain", 1, 0);
    ApPut(s, "Mountain", 2, 0).tapped = true;   // tapped Mountains still pay Fireblast
    ApHand(s, 0, "Fireblast", 3);
    ApHand(s, 0, "Lightning Bolt", 4);
    ApPut(s, "Forest", 5, 1, true);
    CHECK(aggroprune::FireblastProjectedDamage(s, 0, false) == 7);   // Fireblast 4 + Bolt 3 off the untapped Mountain
    const char* why = nullptr;
    CHECK(!aggroprune::FireblastOffered(s, 0, opp, false, &why));
    CHECK(std::string(why) == "held");
    s.players[1].life = 7;
    CHECK(aggroprune::FireblastOffered(s, 0, opp, false, &why));
    CHECK(std::string(why) == "lethal");
    s.players[1].life = 20;
    opp.hand_disruption = true;
    ApHand(s, 1, "Forest", 6);
    CHECK(aggroprune::FireblastOffered(s, 0, opp, false, &why));
    CHECK(std::string(why) == "discard");
    opp.hand_disruption = false;
    ApPut(s, "Merfolk Mistbinder", 7, 1, true);   // a must-kill creature 4 damage kills
    CHECK(aggroprune::FireblastOffered(s, 0, opp, false, &why));
    CHECK(std::string(why) == "mustkill");
}
