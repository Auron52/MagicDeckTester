// Discard orders: the 2027-01-02 audit's wrong picks (colour cover of kept lands, fetchland colours, multi-mana sources).
// Hands and libraries are name-only placeholders, as DeckLoader makes them; every expectation is worked out by hand.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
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

TEST_CASE("Order fixes: Stolen Identity defaults to a creature when we have none, whatever the hand holds")
{
    // USER 2026-12-24: with no creature of ours the token is a creature, so the spell has something to be encoded on.
    GameState s = OfState({ "Invisible Stalker", "Hidden Strings" }, { "Island", "Aetherflux Reservoir" });
    Permanent opp;
    opp.card             = OfDef("Silhana Ledgewalker").card;
    opp.card.m_number    = 900;
    opp.controller_index = opp.owner_index = 1;
    s.battlefield.push_back(opp);
    std::vector<CopyTokenCand> cands;
    for (const Permanent& p : s.battlefield)
    { if (!p.card.IsLand()) { cands.push_back({ p.card.m_number, &p.card, false }); } }
    cands.push_back({ s.players[0].hand[0].m_number, &OfDef("Invisible Stalker").card, true });
    CipherProvider provider;
    provider.RestrictCopyTokenTargets(s, 0, cands);
    REQUIRE(!cands.empty());
    CHECK(cands.front().number == 900);
    // the Reservoir stays searchable: a plan may cast the hand creature first
    CHECK(std::any_of(cands.begin(), cands.end(), [](const CopyTokenCand& c)
                      { return c.card->m_name == "Aetherflux Reservoir"; }));
}

TEST_CASE("Order fixes: Loran's Escape stays castable for its scry while a reflector is only in hand")
{
    GameState s = OfState({ "Loran's Escape", "Spiteful Sliver" }, { "Forbidden Orchard" });
    Permanent spirit;
    spirit.card             = OfDef("Nomads en-Kor").card;   // any opposing creature that is no reflector
    spirit.card.m_number    = 900;
    spirit.controller_index = spirit.owner_index = 1;
    s.battlefield.push_back(spirit);
    const int sliver = s.players[0].hand[1].m_number;
    std::vector<int> io{ sliver, 900 };
    StuffyDollProvider provider;
    provider.IndestructibleGrantTargetCandidates(s, OfDef("Loran's Escape"), 0, io);
    CHECK(std::find(io.begin(), io.end(), sliver) != io.end());
    CHECK(std::find(io.begin(), io.end(), 900) != io.end());
}

// USER 2027-01-02: "Hulk is an enabler like Natural order, but likely still worse since dropping a creature from your deck is
// usually better. The only time it would be better is if we have a good set of things in hand including Ghalta."
TEST_CASE("Order fixes: Stompy Surprise ranks World War Hulk as an enabler")
{
    const auto shed = [](const GameState& s)
    {
        Names out;
        for (int i : StompyProvider().CleanupDiscardCandidates(s, nullptr)) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
        REQUIRE(out.size() == s.players[0].hand.size());
        return out;
    };
    const auto before = [](const Names& v, const std::string& a, const std::string& b)
    { return std::find(v.begin(), v.end(), a) < std::find(v.begin(), v.end(), b); };
    const Names lib = { "Craterhoof Behemoth", "Terastodon", "Forest" };
    const Names two = { "Forest", "Forest" };

    SUBCASE("nothing to cast free: both Hulks go before the mana creatures and Natural Order")
    {
        const Names v = shed(OfState({ "World War Hulk", "World War Hulk", "Priest of Titania", "Elvish Archdruid", "Llanowar Elves",
                                       "Natural Order", "Forest", "Forest" }, two, lib));
        const auto kept = std::find_if(v.begin(), v.end(), [](const std::string& n) { return n != "World War Hulk" && n != "Forest"; });
        CHECK(std::count(v.begin(), kept, "World War Hulk") == 2);   // a surplus land may go first
    }
    SUBCASE("beside a creature one Hulk is kept with it, just behind Natural Order; the second is spare")
    {
        const Names v = shed(OfState({ "Natural Order", "World War Hulk", "World War Hulk", "Craterhoof Behemoth", "Terastodon",
                                       "Priest of Titania", "Llanowar Elves", "Forest" }, two, lib));
        CHECK(v[0] == "Terastodon");        // the library still holds one
        CHECK(v[1] == "World War Hulk");
        CHECK(v[5] == "World War Hulk");    // after the mana, then the Craterhoof it would have cast
        CHECK(v[6] == "Craterhoof Behemoth");
        CHECK(v[7] == "Natural Order");
    }
    SUBCASE("with Ghalta and another creature in hand the Hulk is the better enabler")
    {
        const Names v = shed(OfState({ "Natural Order", "World War Hulk", "Ghalta, Stampede Tyrant", "Terastodon",
                                       "Priest of Titania", "Llanowar Elves", "Forest", "Forest" }, two, lib));
        CHECK(before(v, "Natural Order", "World War Hulk"));
        CHECK(before(v, "Natural Order", "Terastodon"));
        // Ghalta alone brings nothing along: Natural Order stays ahead
        const Names w = shed(OfState({ "Natural Order", "World War Hulk", "Ghalta, Stampede Tyrant", "Priest of Titania",
                                       "Llanowar Elves", "Elvish Mystic", "Forest", "Forest" }, two, lib));
        CHECK(before(w, "World War Hulk", "Natural Order"));
    }
    SUBCASE("ahead of a Worldly Tutor while there is a creature to cast")
    {
        const Names v = shed(OfState({ "Worldly Tutor", "World War Hulk", "Terastodon", "Priest of Titania", "Llanowar Elves",
                                       "Elvish Mystic", "Forest", "Forest" }, two, lib));
        CHECK(before(v, "Worldly Tutor", "World War Hulk"));
    }
}

// USER 2027-01-02: "we should keep an aura that enables Daybreak Coronet over the first Coronet in most situations." ... "If it is 2
// coronets that makes it even more obvious." Measured slower with one Coronet in hand, so it applies with two or more.
TEST_CASE("Order fixes: Modern Auras keeps the Aura that enables Daybreak Coronet")
{
    const Names three = { "Slippery Bogle", "Horizon Canopy", "Temple Garden", "Daybreak Coronet", "Daybreak Coronet", "Daybreak Coronet", "Hyena Umbra" };
    const Names one   = { "Slippery Bogle", "Horizon Canopy", "Temple Garden", "Razorverge Thicket", "Daybreak Coronet", "Keen Sense" };
    const auto last_aura = [](GameState s)   // the Aura kept longest, discarding one card at a time (the policy names one)
    {
        std::string out;
        while (!s.players[0].hand.empty())
        {
            const int i = ModernAurasProvider().CleanupDiscardCandidates(s, nullptr).front();
            const std::string n = s.players[0].hand[static_cast<std::size_t>(i)].m_name.str();
            if (OfDef(n).params.is_aura) { out = n; }
            s.players[0].hand.erase(s.players[0].hand.begin() + i);
        }
        return out;
    };
    CHECK(First<ModernAurasProvider>(OfState(three, {})) == "Daybreak Coronet");
    {
        // two Coronets and the Umbra: a Coronet goes first, so what stays is a Coronet and the Aura that turns it on
        GameState s = OfState({ "Slippery Bogle", "Horizon Canopy", "Temple Garden", "Daybreak Coronet", "Daybreak Coronet", "Hyena Umbra" }, {});
        for (;;)
        {
            const int i = ModernAurasProvider().CleanupDiscardCandidates(s, nullptr).front();
            const std::string n = s.players[0].hand[static_cast<std::size_t>(i)].m_name.str();
            if (OfDef(n).params.is_aura) { CHECK(n == "Daybreak Coronet"); break; }
            s.players[0].hand.erase(s.players[0].hand.begin() + i);
        }
    }
    CHECK(last_aura(OfState(one, {})) == "Daybreak Coronet");
    CHECK(last_aura(OfState(one, { "Slippery Bogle", "Rancor" })) == "Daybreak Coronet");   // enabled already
}

// USER 2027-01-02, by card: "Cosmic Spider-Man, Geist, Neheb are not useful in multiples", "Inferno is useless in multiples";
// Nicol Bolas, Atsushi and Lathliss do a little; "the second Jared really is not bad at all."
TEST_CASE("Order fixes: a legend's second copy goes first, or before the other threats when it does a little")
{
    CHECK(First<SpiritsProvider>(OfState({ "Geist of Saint Traft", "Metallic Mimic", "Usher of the Fallen", "Mausoleum Wanderer" },
                                         { "Geist of Saint Traft", "Plains", "Island" })) == "Geist of Saint Traft");
    CHECK(First<MinotaurProvider>(OfState({ "Neheb, the Worthy", "Fanatic of Mogis", "Gnarled Scarhide", "Mountain" },
                                          { "Neheb, the Worthy", "Ragemonger", "Mountain", "Mountain", "Mountain" })) == "Neheb, the Worthy");
    CHECK(First<DragonsProvider>(OfState({ "Inferno of the Star Mounts", "Inferno of the Star Mounts", "Utvara Hellkite", "Mountain", "Mountain" },
                                         { "Mountain", "Mountain" })) == "Inferno of the Star Mounts");
    CHECK(First<FirebreathingProvider>(OfState({ "Inferno of the Star Mounts", "Inferno of the Star Mounts", "Akroma, Angel of Fury",
                                                 "Snow-Covered Mountain", "Snow-Covered Mountain", "Snow-Covered Mountain", "Wayfarer's Bauble" }, {})) == "Inferno of the Star Mounts");
    // weak: no threat slot, ahead of the other Dragons, behind a surplus land
    const Names lands5 = { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" };
    CHECK(First<DragonsProvider>(OfState({ "Lathliss, Dragon Queen", "Utvara Hellkite", "Glorybringer", "Scourge of Valkas" },
                                         { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Lathliss, Dragon Queen" })) == "Lathliss, Dragon Queen");
    CHECK(First<DragonsProvider>(OfState({ "Lathliss, Dragon Queen", "Utvara Hellkite", "Glorybringer", "Mountain" },
                                         { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Lathliss, Dragon Queen" })) == "Mountain");
    // "Inferno is not useless with Lathliss in play" (nor beside a Scourge of Valkas); "Lathliss comes in second and Atsushi in third"
    for (const char* const payoff : { "Lathliss, Dragon Queen", "Scourge of Valkas" })
    {
        CHECK(First<DragonsProvider>(OfState({ "Inferno of the Star Mounts", "Utvara Hellkite", "Glorybringer", "Mountain" },
                                             { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Inferno of the Star Mounts", payoff })) == "Mountain");
    }
    CHECK(First<DragonsProvider>(OfState({ "Lathliss, Dragon Queen", "Atsushi, the Blazing Sky", "Glorybringer", "Scourge of Valkas" },
                                         { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Lathliss, Dragon Queen", "Atsushi, the Blazing Sky" })) == "Atsushi, the Blazing Sky");
    // Five Colour: a second Jared keeps his own rank ("actually a pretty good line"), a second Spider-Man goes before the surplus land
    const Names five = { "Stomping Ground", "Overgrown Tomb", "Breeding Pool", "Steam Vents", "Godless Shrine", "Blood Crypt", "Zagoth Triome" };
    Names jared = five, spider = five;
    jared.push_back("Jared Carthalion");
    spider.push_back("Cosmic Spider-Man");
    CHECK(First<FiveColourProvider>(OfState({ "Jared Carthalion", "Progenitus", "Garth One-Eye", "Nicol Bolas, Planeswalker" }, jared)) == "Progenitus");
    CHECK(First<FiveColourProvider>(OfState({ "Cosmic Spider-Man", "Progenitus", "Garth One-Eye", "Island", "Mountain" }, spider)) == "Cosmic Spider-Man");
    // ...but it is five damage with a Mana Cannons in play: behind the surplus land
    spider.push_back("Mana Cannons");
    CHECK(First<FiveColourProvider>(OfState({ "Cosmic Spider-Man", "Progenitus", "Garth One-Eye", "Island", "Mountain" }, spider)) != "Cosmic Spider-Man");
}

// A second legendary Dragon beside a payoff for a Dragon entering is a play the search must be offered (it was for Lathliss
// only: Scourge of Valkas and Dragon Tempest were not read, 2027-01-02).
TEST_CASE("Order fixes: the search is offered a second Inferno beside Lathliss, Scourge of Valkas or Dragon Tempest")
{
    TurnSolver::SetSearchedPlay(true);
    const CardDefinition& inferno = OfDef("Inferno of the Star Mounts");
    CHECK_FALSE(DragonsProvider().OfferDuplicateLegendCast(OfState({}, { "Inferno of the Star Mounts" }), 0, inferno));
    for (const char* const payoff : { "Lathliss, Dragon Queen", "Scourge of Valkas", "Dragon Tempest" })
    { CHECK(DragonsProvider().OfferDuplicateLegendCast(OfState({}, { "Inferno of the Star Mounts", payoff }), 0, inferno)); }
    const CardDefinition& spider = OfDef("Cosmic Spider-Man");
    CHECK_FALSE(FiveColourProvider().OfferDuplicateLegendCast(OfState({}, { "Cosmic Spider-Man" }), 0, spider));
    CHECK(FiveColourProvider().OfferDuplicateLegendCast(OfState({}, { "Cosmic Spider-Man", "Mana Cannons" }), 0, spider));
    TurnSolver::SetSearchedPlay(false);
}

// USER 2027-01-02: Jared +1 (a Kavu), a fresh Jared, and his -3 on both Kavu. Outside the search the legend rule kept the
// spent copy (seven loyalty) and binned the fresh one.
TEST_CASE("Order fixes: the legend rule keeps the fresh Jared over the spent one")
{
    GameState s = OfState({}, { "Jared Carthalion", "Jared Carthalion", "Nicol Bolas, Planeswalker", "Nicol Bolas, Planeswalker" });
    s.battlefield[0].loyalty = 7;
    s.battlefield[0].loyalty_activated_this_turn = true;
    s.battlefield[1].loyalty = 5;
    CHECK(FiveColourProvider().LegendKeepIndex(s, 0, { 0, 1 }) == 1);
    s.battlefield[0].loyalty = 8;   // a tie in value: the oldest
    CHECK(FiveColourProvider().LegendKeepIndex(s, 0, { 0, 1 }) == 0);
    s.battlefield[2].loyalty = 8;
    s.battlefield[2].loyalty_activated_this_turn = true;
    s.battlefield[3].loyalty = 5;
    CHECK(FiveColourProvider().LegendKeepIndex(s, 0, { 2, 3 }) == 2);
}
