// MTG_CURVE_EARLY_PLAY (heurarm CURVE_EARLY_PLAY, DEFAULT OFF): the static keep rule's curve_check counts a nonland
// at its CHEAPEST early start -- min(printed MV, suspend cost MV) -- instead of printed MV alone. A measurement arm
// for the USER-owned keep rule (Keep Mana keep-rule work, 2026-12-04, docs/design/keepmana-keeprule.md).
//
// The two hands are the phase C games the printed-MV rule mulliganed into 5-card hands although the search wins the
// kept 6 on T6 (77015, 77006): both hold Search for Tomorrow (Suspend 2 -- {G}) as their only cheap play.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& EDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    (void)loaded;
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
std::vector<Card> EHand(const std::vector<std::string>& names)
{
    std::vector<Card> hand;
    int n = 1;
    for (const std::string& name : names)
    {
        Card c = EDef(name).card;
        c.m_number = n++;
        hand.push_back(c);
    }
    return hand;
}
struct EarlyArm
{
    heurarm::Arm saved = heurarm::t_arm;
    explicit EarlyArm(int v) { heurarm::t_arm[heurarm::CURVE_EARLY_PLAY] = static_cast<std::int8_t>(v); }
    ~EarlyArm() { heurarm::t_arm = saved; }
};
MulliganProfile KeepManaProfile()
{
    (void)EDef("Forest");
    return LoadDeckProfile(ResolveHeuristicDefaultsPath("decks/Keep Mana/Keep Mana.profile.json"));
}
const std::vector<std::string> k77015 = { "Forest", "Forest", "Wilderness Reclamation", "Kruphix, God of Horizons",
                                          "Search for Tomorrow", "Horizon Stone", "Horizon Stone" };
const std::vector<std::string> k77006 = { "Misty Rainforest", "Forest", "Forest", "Wilderness Reclamation",
                                          "Ulamog, the Ceaseless Hunger", "Kruphix, God of Horizons",
                                          "Search for Tomorrow" };
}

TEST_CASE("CURVE_EARLY_PLAY: heurarm slot, default OFF")
{
    CHECK(heurarm::SlotOf("MTG_CURVE_EARLY_PLAY") == heurarm::CURVE_EARLY_PLAY);
    const MulliganProfile prof = KeepManaProfile();
    REQUIRE(prof.curve_check == CurveCheck::TwoDrop);
    REQUIRE(!prof.HasExhaustiveKeep());
    AIEngine eng(prof, 3, 20);
    heurarm::Clear();
    // Unset arm = the env default (unset in the test environment) = the printed-MV rule.
    CHECK_FALSE(eng.ReferenceKeep(EHand(k77015), 1, true));
    CHECK_FALSE(eng.ReferenceKeep(EHand(k77006), 1, true));
}

TEST_CASE("CURVE_EARLY_PLAY: Search for Tomorrow's {G} suspend counts as the early play (phase C hands)")
{
    AIEngine eng(KeepManaProfile(), 3, 20);
    for (int mull : { 0, 1 })
    {
        {
            EarlyArm off(0);
            CHECK_FALSE(eng.ReferenceKeep(EHand(k77015), mull, true));
            CHECK_FALSE(eng.ReferenceKeep(EHand(k77006), mull, false));
        }
        {
            EarlyArm on(1);
            CHECK(eng.ReferenceKeep(EHand(k77015), mull, true));
            CHECK(eng.ReferenceKeep(EHand(k77006), mull, false));
        }
    }
}

TEST_CASE("CURVE_EARLY_PLAY: only suspend is newly counted; the land floor is unchanged")
{
    AIEngine eng(KeepManaProfile(), 3, 20);
    EarlyArm on(1);
    // No cheap start at all: still a mulligan.
    CHECK_FALSE(eng.ReferenceKeep(EHand({ "Forest", "Forest", "Wilderness Reclamation", "Kruphix, God of Horizons",
                                          "Horizon Stone", "Horizon Stone", "Ulamog, the Ceaseless Hunger" }),
                                  1, true));
    // A Karoo is a land, not an early play: two lands with Simic Growth Chamber and only big spells stay a mulligan.
    CHECK_FALSE(eng.ReferenceKeep(EHand({ "Forest", "Simic Growth Chamber", "Wilderness Reclamation", "Awakening",
                                          "Horizon Stone", "Kruphix, God of Horizons", "Emrakul, the Aeons Torn" }),
                                  1, true));
    // Search with ONE land: the two-drop rule's land_count >= 2 floor still mulligans it.
    CHECK_FALSE(eng.ReferenceKeep(EHand({ "Forest", "Search for Tomorrow", "Wilderness Reclamation", "Awakening",
                                          "Horizon Stone", "Kruphix, God of Horizons", "Emrakul, the Aeons Torn" }),
                                  1, true));
    // Printed MV <= 2 hands are unaffected by the arm.
    CHECK(eng.ReferenceKeep(EHand({ "Forest", "Forest", "Nature's Lore", "Awakening", "Horizon Stone",
                                    "Kruphix, God of Horizons", "Emrakul, the Aeons Torn" }),
                            1, true));
}

TEST_CASE("CURVE_EARLY_PLAY: generic -- suspend cost MV also answers one_drop, and Rift Bolt counts")
{
    MulliganProfile prof = KeepManaProfile();
    prof.curve_check = CurveCheck::OneDrop;
    AIEngine one(prof, 3, 20);
    const std::vector<std::string> h = { "Forest", "Forest", "Forest", "Search for Tomorrow", "Awakening",
                                         "Horizon Stone", "Kruphix, God of Horizons" };
    {
        EarlyArm off(0);
        CHECK_FALSE(one.ReferenceKeep(EHand(h), 1, true));
    }
    {
        EarlyArm on(1);
        CHECK(one.ReferenceKeep(EHand(h), 1, true));
    }
    // Rift Bolt (printed {2}{R}, Suspend 1 -- {R}) under the two-drop rule.
    AIEngine two(KeepManaProfile(), 3, 20);
    const std::vector<std::string> rb = { "Mountain", "Mountain", "Rift Bolt", "Awakening", "Horizon Stone",
                                          "Kruphix, God of Horizons", "Emrakul, the Aeons Torn" };
    {
        EarlyArm off(0);
        CHECK_FALSE(two.ReferenceKeep(EHand(rb), 1, true));
    }
    {
        EarlyArm on(1);
        CHECK(two.ReferenceKeep(EHand(rb), 1, true));
    }
}
