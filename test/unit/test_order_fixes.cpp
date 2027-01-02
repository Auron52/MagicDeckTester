// Discard orders: the 2027-01-02 audit's wrong picks (colour cover of kept lands, fetchland colours, multi-mana sources).
// Hands and libraries are name-only placeholders, as DeckLoader makes them; every expectation is worked out by hand.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using Names = std::vector<std::string>;

const CardDefinition& OfDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState OfState(const Names& hand, const Names& board, const Names& library = {}, int turn = 5)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = 20;
    int num = 1;
    const auto add = [&](auto& zone, const Names& names)
    {
        for (const std::string& n : names)
        {
            OfDef(n);
            Card c;
            c.m_name = n;
            c.RehashName();
            c.m_number = num++;
            zone.push_back(c);
        }
    };
    add(s.players[0].hand, hand);
    add(s.players[0].library, library);
    for (const std::string& n : board)
    {
        Permanent p;
        p.card             = OfDef(n).card;
        p.card.m_number    = num++;
        p.controller_index = p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    }
    return s;
}

// The first card to go.
template <class Provider>
std::string First(const GameState& s)
{
    const std::vector<int> v = Provider().CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(v.empty());
    return s.players[0].hand[static_cast<std::size_t>(v.front())].m_name.str();
}
}   // namespace

TEST_CASE("Order fixes: Walls keeps the Flooded Strand that is the only white source")
{
    const Names hand = { "Flooded Strand", "Forest", "Wall of Omens", "Wall of Omens", "Perimeter Captain", "Assault Formation",
                         "Wall of Blossoms", "Tree of Redemption" };
    const Names board = { "Forest", "Forest", "Breeding Pool", "Boseiju, Who Endures" };
    CHECK(First<WallsProvider>(OfState(hand, board, { "Plains", "Hallowed Fountain" })) == "Forest");
    CHECK(First<WallsProvider>(OfState(hand, board)) == "Flooded Strand");   // nothing left to find
}

TEST_CASE("Order fixes: Eldrazi Displacer Flicker keeps the only green source for its Auras")
{
    GameState s = OfState({ "Brushland", "Wild Growth", "Fertile Ground", "Overgrowth", "Emiel the Blessed", "Peregrine Drake",
                                  "Living Wish", "Living Wish" }, { "Adarkar Wastes", "Mariposa Military Base" });
    Card target;   // something for the Wishes to find
    target.m_name = "Brushland";
    target.RehashName();
    target.m_number = 900;
    s.players[0].sideboard.push_back(target);
    CHECK(First<EldraziFlickerProvider>(s) == "Living Wish");
}

TEST_CASE("Order fixes: Snow draw spells take the slots an unfilled bucket leaves")
{
    const GameState s = OfState({ "Snow-Covered Forest", "Snow-Covered Island", "Frost Augur", "Ice-Fang Coatl", "Abominable Treefolk",
                                  "Abominable Treefolk", "Rimefeather Owl", "Rimescale Dragon" },
                                { "Snow-Covered Island", "Snow-Covered Forest", "Snow-Covered Forest" });
    CHECK(First<SnowProvider>(s) == "Rimescale Dragon");
}

TEST_CASE("Order fixes: Snow keeps the only blue source over a third Scrying Sheets")
{
    const GameState s = OfState({ "Scrying Sheets", "Scrying Sheets", "Snow-Covered Island", "Skred", "Boreal Druid", "Frost Augur",
                                  "Marit Lage's Slumber", "Abominable Treefolk" }, { "Scrying Sheets", "Snow-Covered Forest" });
    CHECK(First<SnowProvider>(s) == "Scrying Sheets");
}

TEST_CASE("Order fixes: Five Colour counts Faeburrow Elder's four mana toward a lethal Unite")
{
    GameState s = OfState({ "Maelstrom Archangel", "Maelstrom Archangel", "Cosmic Spider-Man", "Cosmic Spider-Man", "Jared Carthalion",
                            "Jared Carthalion", "Two-Headed Hellkite", "Unite the Coalition" },
                          { "Stomping Ground", "Breeding Pool", "Godless Shrine", "Oko, Thief of Crowns", "Mana Cannons", "Faeburrow Elder" });
    s.players[1].life = 15;
    const std::vector<int> order = FiveColourProvider().CleanupDiscardShedOrder(s, nullptr);
    REQUIRE(order.size() == 8);
    CHECK(order.back() == 7);
}

TEST_CASE("Order fixes: Recursion does not protect a Firestorm with one target for seven damage")
{
    GameState s = OfState({ "Firestorm", "Buried Alive", "Collective Defiance", "Cathartic Reunion", "Mountain", "Mountain", "Blood Crypt",
                            "Mountain" }, { "Mountain", "Mountain" });
    s.players[1].life = 7;
    CHECK(First<RecursionProvider>(s) == "Firestorm");
}

TEST_CASE("Order fixes: Recursion keeps Cavalier when the discarded Squee already covers the Krovikan")
{
    GameState s = OfState({ "Squee, Goblin Nabob", "Cavalier of Flame", "Cathartic Reunion", "Buried Alive", "Mountain", "Mountain" },
                          { "Mountain", "Mountain", "Blood Crypt" });
    Card k;
    k.m_name = "Krovikan Horror";
    k.RehashName();
    k.m_number = 900;
    s.players[0].graveyard.push_back(k);
    std::vector<int> out;
    REQUIRE(RecursionProvider().DiscardBucketPick(s, 0, 2, {}, {}, out));
    REQUIRE(out.size() == 2);
    Names picked;
    for (int i : out) { picked.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    std::sort(picked.begin(), picked.end());
    CHECK(picked == Names{ "Mountain", "Squee, Goblin Nabob" });
}

TEST_CASE("Order fixes: Unpredictable Cyclone keeps its only red land when the land quota is used up")
{
    const Names hand = { "Unpredictable Cyclone", "Seething Song", "Mountain", "Street Wraith", "Curator of Mysteries",
                         "Street Wraith", "Brainstorm", "Ponder" };
    CHECK(First<CycloneProvider>(OfState(hand, { "Island", "Island", "Watery Grave" })) == "Ponder");
    CHECK(First<CycloneProvider>(OfState(hand, { "Island", "Island", "Mountain" })) == "Mountain");   // red is covered
}

TEST_CASE("Order fixes: Keep Mana ranks one blue land over Myriad Landscape, not both")
{
    const GameState s = OfState({ "Kruphix, God of Horizons", "Breeding Pool", "Breeding Pool", "Myriad Landscape",
                                  "Emrakul, the Aeons Torn", "Awakening", "Wilderness Reclamation", "Omnath, Locus of Mana" },
                                { "Forest", "Forest" });
    CHECK(First<KeepManaProvider>(s) == "Breeding Pool");
}

TEST_CASE("Order fixes: Kitty Equipment sheds a second Sram while one is in play")
{
    const GameState s = OfState({ "Sram, Senior Edificer", "Plains", "Bone Saw", "Bone Saw", "Kite Shield", "Colossus Hammer",
                                  "Golem-Skin Gauntlets", "Shadowspear" }, { "Plains", "Plains", "Plains", "Sram, Senior Edificer" });
    CHECK(First<EquipmentProvider>(s) == "Sram, Senior Edificer");
}

TEST_CASE("Order fixes: Dragons keep Dragon Tempest over a Bolt, and rank castable Dragons by the doc's list")
{
    const Names board5 = { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Dragonspeaker Shaman" };
    CHECK(First<DragonsProvider>(OfState({ "Scourge of Valkas", "Glorybringer", "Dragonspeaker Shaman", "Dragon Tempest", "Lightning Bolt",
                                           "Lightning Bolt", "Lightning Bolt", "Lightning Bolt" }, board5)) == "Lightning Bolt");
    Names board6 = board5;
    board6.push_back("Mountain");
    CHECK(First<DragonsProvider>(OfState({ "Atsushi, the Blazing Sky", "Scourge of Valkas", "Lathliss, Dragon Queen",
                                           "Dragonspeaker Shaman", "Dragon Tempest", "Lightning Bolt", "Lightning Bolt", "Lightning Bolt" },
                                         board6)) == "Atsushi, the Blazing Sky");
    // Two lands and no reducer: the cheapest Dragon is the nearest, so the dearest goes.
    CHECK(First<DragonsProvider>(OfState({ "Atsushi, the Blazing Sky", "Scourge of Valkas", "Lathliss, Dragon Queen", "Mountain", "Mountain",
                                           "Mountain", "Dragonspeaker Shaman", "Dragonspeaker Shaman" }, { "Mountain", "Mountain" }))
          == "Lathliss, Dragon Queen");
}

TEST_CASE("Order fixes: a kept land's missing colour beats the land count")
{
    CHECK(First<MinotaurProvider>(OfState({ "Mountain", "Mountain", "Blood Crypt", "Kragma Warcaller", "Neheb, the Worthy", "Ragemonger",
                                            "Deathbellow Raider", "Burning-Fist Minotaur" }, { "Mountain", "Mountain", "Mountain" }))
          == "Mountain");
    CHECK(First<PiratesProvider>(OfState({ "Spirebluff Canal", "Corsair Captain", "Kitesail Larcenist", "Staunch Crewmate",
                                           "Siren Stormtamer", "Goblin Tomb Raider", "Goblin Tomb Raider", "Daring Buccaneer" },
                                         { "Mountain", "Mountain", "Mountain" })) != "Spirebluff Canal");
    CHECK(First<MerfolkProvider>(OfState({ "Kumena's Speaker", "Merfolk Mistbinder", "Lord of Atlantis", "Master of the Pearl Trident",
                                           "Vodalian Hexcatcher", "Silvergill Adept", "Island", "Secluded Courtyard" },
                                         { "Island", "Island", "Island" })) == "Island");
    CHECK(First<StorageLandsProvider>(OfState({ "Crackle with Power", "Fall of the Titans", "Irencrag Feat", "Seething Song",
                                                "Rushwood Grove", "Rushwood Grove", "Hollow Trees", "Stomping Ground" },
                                              { "Hollow Trees" }, {}, 1)) == "Hollow Trees");   // early
    CHECK(First<SoldiersProvider>(OfState({ "General Kudro of Drannith", "Silent Clearing", "Field Marshal", "Thalia's Lieutenant",
                                            "Coppercoat Vanguard", "Champion of the Parish", "Recruitment Officer", "Champion of the Parish" },
                                          { "Plains", "Plains", "Plains", "Fortified Beachhead" })) != "Silent Clearing");
    CHECK(First<SelesnyaLifegainProvider>(OfState({ "Brushland", "Llanowar Elves", "Priest of Titania", "Elvish Archdruid", "Ageless Entity",
                                                    "Blossoming Bogbeast", "Feed the Clan", "Feed the Clan" },
                                                  { "Blighted Steppe", "Blighted Steppe", "Wirewood Lodge" })) == "Feed the Clan");
}

TEST_CASE("Order fixes: Sea Creatures keeps the blue land whichever land was drawn first")
{
    for (const Names& lands : { Names{ "Forest", "Island" }, Names{ "Island", "Forest" } })
    {
        Names hand = lands;
        hand.insert(hand.end(), { "Sol Ring", "Overgrowth", "Spawning Kraken", "Koma, World-Eater", "Summon: Leviathan",
                                  "Kiora Bests the Sea God" });
        GameState s = OfState(hand, { "Forest", "Forest", "Wild Growth" });
        s.battlefield.back().aura_attached_to = s.battlefield.front().card.m_number;
        CHECK(First<SeaCreaturesProvider>(s) == "Forest");
    }
}
