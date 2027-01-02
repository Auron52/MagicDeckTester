// The discard / bottom orders and a few board reads on a hand as a real game holds it: name-only cards
// (docs/design/placeholder-card-reads.md). Every pick below was wrong while the code read types off the hand card.
#include <doctest/doctest.h>

#include "ai/BottomKeepTarget.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "name_only.h"

#include <string>
#include <vector>

namespace
{
GameState PhState()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 1;
    s.players[0].life = s.players[1].life = 20;
    return s;
}
void PhPut(GameState& s, const std::string& name, int copies)
{
    for (int k = 0; k < copies; ++k)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = 500 + static_cast<int>(s.battlefield.size());
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
}
void PhHand(GameState& s, const std::vector<std::string>& names)
{ for (const std::string& n : names) { s.players[0].hand.push_back(NameOnly(n, 1 + static_cast<int>(s.players[0].hand.size()))); } }
// The shed order as one line, first shed first, so a failure prints the picks.
std::string Shed(const GameState& s, const std::vector<int>& order)
{
    std::string out;
    for (int i : order)
    { out += (out.empty() ? "" : " > ") + s.players[0].hand[static_cast<std::size_t>(i)].m_name.str(); }
    return out;
}
std::string First(const std::string& shed) { return shed.substr(0, shed.find(" > ")); }
}   // namespace

TEST_CASE("name-only hand, Curses: three lands are kept; Birds and then Jokulhaups are bottomed")
{
    GameState s = PhState();
    PhHand(s, {"Forest", "Overgrown Tomb", "Savage Lands", "Birds of Paradise", "Curse of Misfortunes", "Curse of Thirst",
               "Jokulhaups"});
    const ScopedBottomKeepTarget target(5);
    const std::string shed = Shed(s, CursesProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(shed == "Birds of Paradise > Jokulhaups > Curse of Thirst > Forest > Curse of Misfortunes > Overgrown Tomb > Savage Lands");
}

TEST_CASE("name-only hand, Curses: a Forest in hand hosts Utopia Sprawl")
{
    GameState s = PhState();
    PhPut(s, "Swamp", 2);
    PhHand(s, {"Forest", "Utopia Sprawl", "Curse of Misfortunes", "Curse of Thirst", "Toxic Deluge"});
    const std::string with_host = Shed(s, CursesProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(with_host == "Toxic Deluge > Utopia Sprawl > Curse of Thirst > Forest > Curse of Misfortunes");
}

// The four examples of docs/design/discard-bucket-drafts-curses-pw-triple.md, Curses.
TEST_CASE("name-only hand, Curses: the doc's examples")
{
    const CursesProvider prov;
    auto shed = [&](const GameState& s) { return Shed(s, prov.CleanupDiscardShedOrder(s, nullptr)); };
    {
        GameState s = PhState();
        PhHand(s, {"Forest", "Swamp", "Wooded Foothills", "Birds of Paradise", "Curse of Misfortunes", "Curse of Thirst",
                   "Toxic Deluge"});
        const ScopedBottomKeepTarget target(6);
        CHECK(First(shed(s)) == "Toxic Deluge");
    }
    {
        GameState s = PhState();
        PhHand(s, {"Overgrown Tomb", "Savage Lands", "Utopia Sprawl", "Jokulhaups", "Jokulhaups", "Lightning Bolt",
                   "Curse of Bloodletting"});
        const ScopedBottomKeepTarget target(5);
        CHECK(shed(s).rfind("Jokulhaups > Lightning Bolt > ", 0) == 0);
    }
    {
        GameState s = PhState();
        PhHand(s, {"Forest", "Stomping Ground", "Mountain", "Kodama's Reach", "Birds of Paradise", "Utopia Sprawl", "Cruel Reality"});
        const ScopedBottomKeepTarget target(6);
        // The draft's example says Mountain. Revision 1's unrolled list keeps land #3 (line 4) above mana source #6 (line 11),
        // so the third accelerant goes; the USER has not ruled on this hand.
        CHECK(First(shed(s)) == "Birds of Paradise");
    }
    {
        GameState s = PhState();
        s.turn_number = 6;
        s.step = Step::Cleanup;
        s.players[1].life = 11;
        s.players[0].lands_played_this_turn = 1;
        PhPut(s, "Swamp", 2); PhPut(s, "Forest", 2); PhPut(s, "Mountain", 1);
        for (Permanent& p : s.battlefield) { p.tapped = true; }
        PhPut(s, "Curse of Misfortunes", 1); s.battlefield.back().enchanted_player = 1;
        PhPut(s, "Curse of Thirst", 1); s.battlefield.back().enchanted_player = 1;
        PhHand(s, {"Jokulhaups", "Curse of Fool's Wisdom", "Curse of Thirst", "Lightning Bolt", "Lightning Bolt",
                   "Wooded Foothills", "Forest", "Toxic Deluge"});
        CHECK(First(shed(s)) == "Toxic Deluge");
        for (int k = 0; k < 4; ++k) { s.battlefield[static_cast<std::size_t>(k)].tapped = false; }
        CHECK(First(shed(s)) == "Curse of Fool's Wisdom");   // its madness cost is payable
    }
}

TEST_CASE("name-only hand, Planeswalkers: a Pool or a Sanctuary beside a land in hand is live")
{
    GameState s = PhState();
    PhHand(s, {"Forest", "Reflecting Pool", "Vivid Creek", "Birds of Paradise", "Doubling Season", "Chandra Nalaar",
               "Oath of Liliana"});
    CHECK(First(Shed(s, PlaneswalkersProvider::BucketShedOrder(s))) == "Oath of Liliana");
    s.players[0].hand[1] = NameOnly("Selesnya Sanctuary", 2);
    CHECK(First(Shed(s, PlaneswalkersProvider::BucketShedOrder(s))) == "Oath of Liliana");
    // With no other land either one is stranded and goes first.
    s.players[0].hand = {NameOnly("Selesnya Sanctuary", 1), NameOnly("Birds of Paradise", 2), NameOnly("Oath of Liliana", 3)};
    CHECK(First(Shed(s, PlaneswalkersProvider::BucketShedOrder(s))) == "Selesnya Sanctuary");
}

// The draft's example sheds Karn first; the USER's later ruling (2026-12-27) puts a duplicate walker below every other live card.
TEST_CASE("name-only hand, Planeswalkers: the doc's bottom-2 hand sheds the second Oko and Karn")
{
    GameState s = PhState();
    PhHand(s, {"Interplanar Beacon", "Island", "Oath of Nissa", "Oko, Thief of Crowns", "Oko, Thief of Crowns",
               "Teferi, Time Raveler", "Karn Liberated"});
    CHECK(Shed(s, PlaneswalkersProvider::BucketShedOrder(s)).rfind("Oko, Thief of Crowns > Karn Liberated > ", 0) == 0);
}

TEST_CASE("name-only hand, Extra Turns: a needed land outlasts Mind Stone; a spare land goes before it")
{
    const ExtraTurnsProvider prov;
    GameState early = PhState();
    PhPut(early, "Snow-Covered Island", 4);
    PhPut(early, "Howling Mine", 1);
    PhHand(early, {"Snow-Covered Island", "Mind Stone", "Time Warp", "Time Warp", "Temporal Manipulation", "Walk the Aeons",
                   "Temporal Mastery", "Emrakul, the Aeons Torn"});
    CHECK(First(Shed(early, prov.CleanupDiscardCandidates(early, nullptr))) == "Mind Stone");

    GameState late = PhState();
    PhPut(late, "Snow-Covered Island", 7);
    PhPut(late, "Howling Mine", 1);
    PhHand(late, {"Mind Stone", "Snow-Covered Island", "Snow-Covered Island", "Myriad Landscape", "Snow-Covered Island",
                  "Time Warp", "Time Warp", "Emrakul, the Aeons Torn"});
    const std::string shed = Shed(late, prov.CleanupDiscardCandidates(late, nullptr));
    // One Island is kept for the next drop while a Mine draws.
    CHECK(shed.rfind("Myriad Landscape > Snow-Covered Island > Snow-Covered Island > Mind Stone > Snow-Covered Island > ", 0) == 0);
}

TEST_CASE("name-only hand: a creature or artifact in hand is a copy target for a plan that casts it first")
{
    GameState s = PhState();
    PhHand(s, {"Island", "Invisible Stalker", "Ponder", "Sentinel Tower"});
    const auto cands = CopyTokenCandidates(s, 0, /*include_hand=*/true, 0);
    REQUIRE(cands.size() == 2);
    CHECK(cands[0].number == 2);
    CHECK(cands[0].in_hand);
    CHECK(cands[0].card->IsCreature());
    CHECK(cands[1].number == 4);
}

TEST_CASE("name-only hand, Planeswalkers: Oath of Nissa's default counts the lands held")
{
    GameState s = PhState();
    PhPut(s, "Forest", 3);
    const std::vector<Card> looked = {NameOnly("Forest", 90), NameOnly("Birds of Paradise", 91)};
    CHECK(PlaneswalkersProvider().EtbDigCandidates(s, 0, looked, {0, 1}) == std::vector<int>{0, 1});   // three lands: short
    PhHand(s, {"Island", "Swamp"});
    CHECK(PlaneswalkersProvider().EtbDigCandidates(s, 0, looked, {0, 1}) == std::vector<int>{1, 0});   // five: the creature
}
