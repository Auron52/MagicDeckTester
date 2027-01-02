// prunes-deck (2026-12-31; logs/duel/prunes-deck.md; src/ai/duel/DeckPrunes.h): the small-set duel deck prunes of the
// USER's 12-31 evening rulings 7-11.
//   item 7  -- Aether Vial windows by purpose (MTG_DUEL_VIAL_WINDOWS, Merfolk): every Merfolk Vial target classified;
//              the main-phase put and the end-step put filters; the lever reaches MerfolkDuel's hooks;
//   item 8  -- Stompy's tutor shortlist (MTG_DUEL_STOMPY_TUTOR_SHORTLIST): each condition, the additions, the 2 floor;
//   item 9  -- the shared permanent ranking (MTG_DUEL_PERM_RANK): the owner's declared tier, the combo-reach lands;
//   item 10 -- Midrange Burn's must-kill list (MTG_DUEL_MBURN_MUSTKILL) through FixedBurnCandidates;
//   item 11 -- Burn's first land: a Mountain over Fiery Islet unless the hand needs the other colour (DEFAULT ON).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DeckPrunes.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/MerfolkDuel.h"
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
void PdLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& PdDef(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    return *d;
}

Card PdCard(const std::string& name, int number)
{
    Card c = PdDef(name).card;
    c.m_number = number;
    return c;
}

GameState PdFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    s.active_player_index = 0;
    return s;
}

// A real permanent of `who`; `opp_name` appends " (opp)" as a duel projection carries it (no definition read).
Permanent& PdPut(GameState& s, const std::string& name, int number, int who, bool projection = false)
{
    Permanent p;
    p.card = PdCard(name, number);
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

struct ArmForce
{
    heurarm::Slot slot;
    ArmForce(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmForce() { heurarm::t_arm[slot] = -1; }
};

bool Has(const std::vector<std::string>& v, const std::string& n) { return std::find(v.begin(), v.end(), n) != v.end(); }
}  // namespace

TEST_CASE("prunes-deck: the levers' slots and defaults")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_VIAL_WINDOWS") == heurarm::DUEL_VIAL_WINDOWS);
    CHECK(heurarm::SlotOf("MTG_DUEL_STOMPY_TUTOR_SHORTLIST") == heurarm::DUEL_STOMPY_TUTOR_SHORTLIST);
    CHECK(heurarm::SlotOf("MTG_DUEL_PERM_RANK") == heurarm::DUEL_PERM_RANK);
    CHECK(heurarm::SlotOf("MTG_DUEL_MBURN_MUSTKILL") == heurarm::DUEL_MBURN_MUSTKILL);
    CHECK(heurarm::SlotOf("MTG_DUEL_MBURN_T1_MOUNTAIN") == heurarm::DUEL_MBURN_T1_MOUNTAIN);
    if (std::getenv("MTG_DUEL_VIAL_WINDOWS") == nullptr) { CHECK(!deckprune::VialWindowsOn()); }
    if (std::getenv("MTG_DUEL_STOMPY_TUTOR_SHORTLIST") == nullptr) { CHECK(!deckprune::StompyTutorShortlistOn()); }
    if (std::getenv("MTG_DUEL_PERM_RANK") == nullptr) { CHECK(!deckprune::PermRankOn()); }
    if (std::getenv("MTG_DUEL_MBURN_MUSTKILL") == nullptr) { CHECK(!deckprune::MBurnMustKillOn()); }
    if (std::getenv("MTG_DUEL_MBURN_T1_MOUNTAIN") == nullptr) { CHECK(deckprune::MBurnT1MountainOn()); }   // ON
}

// ---- item 7 ---------------------------------------------------------------------------------------------------------
TEST_CASE("prunes-deck item 7: every Merfolk Vial target has its purpose (cards.json params)")
{
    PdLoad();
    using deckprune::VialPurpose;
    // ETB value -> our main.
    CHECK(deckprune::VialPutPurpose(PdDef("Silvergill Adept")) == VialPurpose::Etb);      // etb_self_draw
    CHECK(deckprune::VialPutPurpose(PdDef("Phantasmal Image")) == VialPurpose::Etb);      // enter_as_copy_of_creature
    // Attack / block (lords) -> either attack phase (or the opponent's end step).
    CHECK(deckprune::VialPutPurpose(PdDef("Lord of Atlantis")) == VialPurpose::Combat);
    CHECK(deckprune::VialPutPurpose(PdDef("Master of the Pearl Trident")) == VialPurpose::Combat);
    CHECK(deckprune::VialPutPurpose(PdDef("Merfolk Mistbinder")) == VialPurpose::Combat);
    CHECK(deckprune::VialPutPurpose(PdDef("Vodalian Hexcatcher")) == VialPurpose::Combat);
    // Nothing until our next turn -> the opponent's end step (a Vial put never kicks Tide Shaper).
    CHECK(deckprune::VialPutPurpose(PdDef("Tide Shaper")) == VialPurpose::NextTurn);
    CHECK(deckprune::VialPutPurpose(PdDef("Kumena's Speaker")) == VialPurpose::NextTurn);
    CHECK(deckprune::VialPutPurpose(PdDef("Cosi's Trickster")) == VialPurpose::NextTurn);
}

TEST_CASE("prunes-deck item 7: the own-turn main-phase put keeps ETB value and a live islandwalk lord only")
{
    PdLoad();
    GameState s = PdFresh();
    CHECK(deckprune::VialMainPutAllowed(s, 0, PdDef("Silvergill Adept"), true));
    CHECK(deckprune::VialMainPutAllowed(s, 0, PdDef("Silvergill Adept"), false));
    CHECK(deckprune::VialMainPutAllowed(s, 0, PdDef("Phantasmal Image"), true));
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Merfolk Mistbinder"), true));
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Kumena's Speaker"), true));
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Lord of Atlantis"), true));   // no Island, no attacker
    PdPut(s, "Island", 101, 1);
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Lord of Atlantis"), true));   // an Island, still no attacker
    Permanent& sick = PdPut(s, "Silvergill Adept", 5, 0);
    sick.entered_this_turn = true;
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Lord of Atlantis"), true));   // the attacker is summoning sick
    PdPut(s, "Kumena's Speaker", 6, 0);
    CHECK(deckprune::VialMainPutAllowed(s, 0, PdDef("Lord of Atlantis"), true));    // walk before blocks
    CHECK(deckprune::VialMainPutAllowed(s, 0, PdDef("Master of the Pearl Trident"), true));
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Lord of Atlantis"), false));  // main 2: nothing to walk past
    CHECK(!deckprune::VialMainPutAllowed(s, 0, PdDef("Merfolk Mistbinder"), true)); // no walk grant
}

TEST_CASE("prunes-deck item 7: the opponent's end-step put drops ETB value (labels as opresp builds them)")
{
    PdLoad();
    auto allowed = [](const std::string& label)
    {
        std::string put, face;
        bool decline = false;
        REQUIRE(deckprune::ParseVialPutLabel(label, put, face, decline));
        const CardDefinition* fd = face.empty() ? nullptr : CardDatabase::Instance().Lookup(face);
        return deckprune::VialEndStepPutAllowed(PdDef(put), fd, decline);
    };
    CHECK(allowed("Aether Vial -> Kumena's Speaker"));
    CHECK(allowed("Aether Vial -> Lord of Atlantis"));
    CHECK(!allowed("Aether Vial -> Silvergill Adept"));
    CHECK(allowed("Aether Vial -> Phantasmal Image (copy Merfolk Mistbinder #12 ours)"));
    CHECK(!allowed("Aether Vial -> Phantasmal Image (copy Silvergill Adept #7 ours)"));
    CHECK(!allowed("Aether Vial -> Phantasmal Image (decline copy)"));
    std::string put, face;
    bool decline = false;
    CHECK(!deckprune::ParseVialPutLabel("Lightning Bolt -> Tarmogoyf", put, face, decline));
    REQUIRE(deckprune::ParseVialPutLabel("Aether Vial -> Cosi's Trickster (tutor x)", put, face, decline));
    CHECK(put == "Cosi's Trickster");
    CHECK(face.empty());
}

TEST_CASE("prunes-deck item 7: MerfolkDuel restricts its main-phase Vial puts only with the lever on")
{
    PdLoad();
    const MerfolkDuel mer{ duelprov::OpponentProfile{} };
    GameState s = PdFresh();
    Action a;
    a.kind = Action::Kind::ActivateVial;
    a.card_name = "Merfolk Mistbinder";
    a.def = &PdDef("Merfolk Mistbinder");
    {
        ArmForce off(heurarm::DUEL_VIAL_WINDOWS, 0);
        CHECK(mer.CollectedActionAllowed(s, a, true));
    }
    ArmForce on(heurarm::DUEL_VIAL_WINDOWS, 1);
    CHECK(mer.RestrictsCollectedActions());
    const bool saved = g_search_candidate_enum;
    g_search_candidate_enum = true;
    CHECK(!mer.CollectedActionAllowed(s, a, true));
    a.card_name = "Silvergill Adept";
    a.def = &PdDef("Silvergill Adept");
    CHECK(mer.CollectedActionAllowed(s, a, true));
    a.card_name = "Merfolk Mistbinder";
    a.def = &PdDef("Merfolk Mistbinder");
    g_search_candidate_enum = false;   // the beyond-horizon playout keeps its main-phase stand-in
    CHECK(mer.CollectedActionAllowed(s, a, true));
    g_search_candidate_enum = saved;
    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.card_name = "Merfolk Mistbinder";
    cast.def = &PdDef("Merfolk Mistbinder");
    CHECK(mer.CollectedActionAllowed(s, cast, true));   // casts are never this rule's
}

// ---- item 8 ---------------------------------------------------------------------------------------------------------
TEST_CASE("prunes-deck item 8: Stompy's tutor shortlist")
{
    PdLoad();
    const std::vector<std::string> all = { "Craterhoof Behemoth", "Worldspine Wurm", "Apex Altisaur", "Hornet Queen",
                                           "Terastodon", "Elderscale Wurm", "Vaultborn Tyrant" };
    SUBCASE("vs EE's Opalescence: Terastodon is added, Hoof (not lethal) and Altisaur (no creatures) are cut")
    {
        GameState s = PdFresh();
        PdPut(s, "Llanowar Elves", 1, 0);
        PdPut(s, "Fyndhorn Elves", 2, 0);
        PdPut(s, "Opalescence", 101, 1, true);
        duelprov::OpponentProfile opp;
        opp.lock_piece_names = { "Opalescence", "Enchanted Evening", "Parallax Wave" };
        const std::vector<std::string> base = { "Craterhoof Behemoth", "Worldspine Wurm", "Apex Altisaur" };
        const auto out = deckprune::StompyTutorShortlist(s, 0, opp, base, all, /*to_battlefield=*/true);
        CHECK(out == std::vector<std::string>{ "Worldspine Wurm", "Terastodon" });
    }
    SUBCASE("vs Cyclone on four Islands without its Cyclone: Terastodon (stop it going off)")
    {
        GameState s = PdFresh();
        for (int i = 0; i < 4; ++i) { PdPut(s, "Island", 101 + i, 1, true); }
        duelprov::OpponentProfile opp;
        opp.lock_piece_names = { "Unpredictable Cyclone" };
        CHECK(deckprune::ComboWithinLandReach(s, 0, opp));   // 4 lands + 2 drops >= mana value 5
        const auto out = deckprune::StompyTutorShortlist(s, 0, opp, { "Worldspine Wurm", "Elderscale Wurm" }, all, false);
        CHECK(Has(out, "Terastodon"));
        CHECK(Has(out, "Worldspine Wurm"));
        CHECK(Has(out, "Elderscale Wurm"));
        PdPut(s, "Unpredictable Cyclone", 120, 1, true);      // already down: land destruction no longer stops it
        CHECK(!deckprune::ComboWithinLandReach(s, 0, opp));
    }
    SUBCASE("vs flyers and a wide board: Hornet Queen and Altisaur stay; the floor refills to two")
    {
        GameState s = PdFresh();
        PdPut(s, "Curator of Mysteries", 101, 1, true);
        PdPut(s, "Lord of Atlantis", 102, 1, true);
        const duelprov::OpponentProfile opp;
        const auto out = deckprune::StompyTutorShortlist(s, 0, opp, { "Hornet Queen", "Apex Altisaur" }, all, true);
        CHECK(Has(out, "Hornet Queen"));
        CHECK(Has(out, "Apex Altisaur"));
        GameState empty = PdFresh();
        const auto floor = deckprune::StompyTutorShortlist(empty, 0, opp, { "Hornet Queen", "Apex Altisaur" }, all, true);
        CHECK(floor == std::vector<std::string>{ "Hornet Queen", "Apex Altisaur" });   // both cut, both refilled
    }
    SUBCASE("Craterhoof when lethal; a one-name contender list is untouched")
    {
        GameState s = PdFresh();
        s.players[1].life = 10;
        for (int i = 0; i < 3; ++i) { PdPut(s, "Llanowar Elves", 1 + i, 0); }   // 3 + 3 * 4 + 5 + 4 = 24 >= 10
        const duelprov::OpponentProfile opp;
        const auto out = deckprune::StompyTutorShortlist(s, 0, opp, { "Craterhoof Behemoth", "Worldspine Wurm" }, all, true);
        CHECK(out.front() == "Craterhoof Behemoth");
        CHECK(deckprune::StompyTutorShortlist(s, 0, opp, { "Apex Altisaur" }, all, true)
              == std::vector<std::string>{ "Apex Altisaur" });
    }
}

// ---- item 9 ---------------------------------------------------------------------------------------------------------
TEST_CASE("prunes-deck item 9: the permanent ranking reads the owner's declaration; combo-reach lands are searched")
{
    PdLoad();
    const MerfolkDuel mer{ duelprov::OpponentProfile{} };
    duelprov::OpponentProfile opp;
    opp.threat_owner = &mer;
    GameState s = PdFresh();
    Permanent& vial = PdPut(s, "Aether Vial", 101, 1, true);
    vial.charge_counters = 2;
    PdPut(s, "Spreading Seas", 102, 1, true);
    CHECK(deckprune::OwnerDeclaresKeyThreat(s, 0, opp));    // a charged Vial: Merfolk's T1
    CHECK(!deckprune::OwnerDeclaresKeyThreat(s, 1, opp));
    CHECK(deckprune::PermanentRankKey(s, 0, opp, 0) > deckprune::PermanentRankKey(s, 1, opp, 1LL << 30));

    // Terastodon's verdict against Cyclone on four basic Islands: collapsed out (-1) without the lever, searched (0)
    // with it (the combo is within land reach).
    GameState c = PdFresh();
    for (int i = 0; i < 4; ++i) { PdPut(c, "Forest", 1 + i, 0); }
    std::vector<int> reps;
    for (int i = 0; i < 4; ++i) { PdPut(c, "Island", 101 + i, 1); reps.push_back(4 + i); }
    duelprov::OpponentProfile cyc;
    cyc.lock_piece_names = { "Unpredictable Cyclone" };
    const CardDefinition& tera = PdDef("Terastodon");
    std::vector<int> verdict;
    int kmin = 0, kmax = 0;
    {
        ArmForce off(heurarm::DUEL_PERM_RANK, 0);
        REQUIRE(duelprov::TeraMenuPrune(c, 0, tera, cyc, { reps.front() }, verdict, kmin, kmax));
        CHECK(verdict.front() == -1);
    }
    ArmForce on(heurarm::DUEL_PERM_RANK, 1);
    REQUIRE(duelprov::TeraMenuPrune(c, 0, tera, cyc, { reps.front() }, verdict, kmin, kmax));
    CHECK(verdict.front() == 0);
}

// ---- item 10 --------------------------------------------------------------------------------------------------------
TEST_CASE("prunes-deck item 10: Midrange Burn's fixed burn takes an opposing creature only on the must-kill list")
{
    PdLoad();
    CHECK(deckprune::BurnMustKillName("Merfolk Mistbinder"));
    CHECK(deckprune::BurnMustKillName("Elvish Archdruid"));
    CHECK(!deckprune::BurnMustKillName("Curator of Mysteries"));   // the USER's "very bad idea" example
    CHECK(!deckprune::BurnMustKillName("Silvergill Adept"));

    static const MidrangeBurnDuel burn{ duelprov::OpponentProfile{} };
    GameState s = PdFresh();
    s.m_provider = &burn;
    PdPut(s, "Merfolk Mistbinder", 101, 1, true);
    PdPut(s, "Silvergill Adept", 102, 1, true);
    Permanent& img = PdPut(s, "Lord of Atlantis", 103, 1, true);   // an Image copying a lord
    img.copy_printed_name = "Phantasmal Image";
    auto firsts = [&](const CardDefinition& d)
    {
        std::vector<int> v;
        for (const FixedBurnPin& p : FixedBurnCandidates(s, 0, d)) { v.push_back(p.first); }
        return v;
    };
    auto has = [](const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); };
    {
        ArmForce off(heurarm::DUEL_MBURN_MUSTKILL, 0);
        const auto v = firsts(PdDef("Lightning Bolt"));
        CHECK(has(v, 102));
    }
    ArmForce on(heurarm::DUEL_MBURN_MUSTKILL, 1);
    const auto bolt = firsts(PdDef("Lightning Bolt"));
    CHECK(has(bolt, 0));       // face first, always
    CHECK(has(bolt, 101));     // a lord
    CHECK(has(bolt, 103));     // an Image copying a lord
    CHECK(!has(bolt, 102));    // Silvergill: face instead
    int blaze_silvergill = 0;  // Searing Blaze keeps every creature (it needs one)
    for (const FixedBurnPin& p : FixedBurnCandidates(s, 0, PdDef("Searing Blaze")))
    { if (p.second == 102) { ++blaze_silvergill; } }
    CHECK(blaze_silvergill > 0);

    // Early mana denial: a Stompy mana creature on two lands is a target (s12fix-levers #45 (a): any of them, not only
    // the only one); a third land ends it.
    GameState st = PdFresh();
    st.m_provider = &burn;
    PdPut(st, "Forest", 201, 1, true);
    PdPut(st, "Forest", 202, 1, true);
    const Permanent elf = PdPut(st, "Llanowar Elves", 203, 1, true);
    CHECK(deckprune::BurnCreatureTargetAdmitted(st, 0, elf));
    CHECK(has([&] { std::vector<int> v; for (const FixedBurnPin& p : FixedBurnCandidates(st, 0, PdDef("Skewer the Critics")))
                    { v.push_back(p.first); } return v; }(), 203));
    PdPut(st, "Forest", 204, 1, true);
    CHECK(!deckprune::BurnCreatureTargetAdmitted(st, 0, elf));
}

// ---- item 11 --------------------------------------------------------------------------------------------------------
TEST_CASE("prunes-deck item 11: Burn's first land is the Mountain unless the hand needs the other colour")
{
    PdLoad();
    GameState s = PdFresh();
    s.players[0].hand = { PdCard("Mountain", 1), PdCard("Fiery Islet", 2), PdCard("Lightning Bolt", 3) };
    CHECK(deckprune::FirstLandOffered(s, 0, PdDef("Mountain")));
    CHECK(!deckprune::FirstLandOffered(s, 0, PdDef("Fiery Islet")));
    static const MidrangeBurnDuel burn{ duelprov::OpponentProfile{} };
    {
        ArmForce on(heurarm::DUEL_MBURN_T1_MOUNTAIN, 1);
        CHECK(!burn.LandPlayOffered(s, 0, PdDef("Fiery Islet")));
        CHECK(burn.GreedyLandHonoursOffer());
    }
    {
        ArmForce off(heurarm::DUEL_MBURN_T1_MOUNTAIN, 0);
        CHECK(burn.LandPlayOffered(s, 0, PdDef("Fiery Islet")));
    }
    GameState later = s;
    PdPut(later, "Mountain", 50, 0);
    CHECK(deckprune::FirstLandOffered(later, 0, PdDef("Fiery Islet")));   // not the first land drop
    GameState islet_only = s;
    islet_only.players[0].hand = { PdCard("Fiery Islet", 2), PdCard("Lightning Bolt", 3) };
    CHECK(deckprune::FirstLandOffered(islet_only, 0, PdDef("Fiery Islet")));   // never strands the drop
    GameState blue = s;
    blue.players[0].hand.push_back(PdCard("Brainstorm", 4));
    CHECK(deckprune::FirstLandOffered(blue, 0, PdDef("Fiery Islet")));   // "unless I need the other colour"
}
