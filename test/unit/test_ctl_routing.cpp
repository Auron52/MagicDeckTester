// Control-deck project, routing write-ahead (2026-12-24): each of the sixteen new control decks routes to its OWN
// DecisionProvider (an empty DeckProvider derivation; Wizards keeps W1-1's WizardsProvider) and its own duel class,
// through ControlDeckProvider's name-keyed signatures (DecisionProviders.cpp), checked FIRST in DetectDecisionProvider.
// Before this change the lists rode other decks' providers: Humility on EnchantedEvening, Pinger on CreatureBurn, Swamps
// on Worldfire, Crucible on ShadowbornApostle, Boros Control on ModernRwBurn, six fetchland / tutor lists on
// AntiLifegain, four on Generic (DecisionProviders.cpp, the ControlDeckProvider note).
//
// What is pinned here:
//   * every new deck's provider + duel class (and that it no longer IS-A the provider it was captured by, so a
//     dynamic_cast site such as GoldFishRunner's CreatureBurnProvider check cannot still fire for Pinger);
//   * cutting any ONE signature card keeps the routing (no single deckbuilding swap loses it);
//   * no OTHER decklist under decks/ (shipping or archived v*/) reaches any of the fifteen new providers -- the static
//     audit made executable -- and the duel small set plus the decks these lists used to ride route as before.
// The every-deck table in test_pirates_provider.cpp pins all the existing decks' providers as well.
#include <doctest/doctest.h>
#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include <algorithm>
#include <exception>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
void CtlRoutingLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

// An existing deck's list, from decks/ (every existing deck is committed on every branch).
Decklist CtlLoadDeck(const std::string& folder)
{
    const std::filesystem::path p = ResolveHeuristicDefaultsPath("decks/" + folder + "/" + folder + ".cod");
    REQUIRE_MESSAGE(std::filesystem::exists(p), "no decklist ", p.string());
    return DeckLoader::LoadFromFile(p);
}

// The sixteen new lists' MAINBOARDS, embedded (the USER's decks/<Deck>/<Deck>.cod as committed 2026-12-24 on
// feature/control-mode): the control-deck work branches are cut from a base that does not hold the new decklists, so
// the test cannot rely on decks/ for them. Where the file IS present it is routed too (CtlFileRoutesTo), so an edited
// shipping list is still checked. Names pass through CanonicalName exactly as DeckLoader::MakePlaceholder does.
const std::vector<std::pair<const char*, std::vector<std::pair<const char*, int>>>>& CtlLists()
{
    static const std::vector<std::pair<const char*, std::vector<std::pair<const char*, int>>>> v = {
        { "Counterspells", {
              { "Counterspell", 4 }, { "Cryptic Command", 4 }, { "Dismiss", 4 }, { "Fact or Fiction", 2 },
              { "Island", 20 }, { "Snapcaster Mage", 2 }, { "Sapphire Medallion", 3 }, { "Memory Lapse", 4 },
              { "Torrential Gearhulk", 4 }, { "Archmage's Charm", 2 }, { "Sublime Epiphany", 2 },
              { "Mystic Sanctuary", 4 }, { "Force of Will", 2 }, { "Spell Snare", 1 }, { "Miscalculation", 2 } } },
        { "Atemsis", {
              { "Atemsis, All-Seeing", 2 }, { "Cryptic Command", 4 }, { "Counterspell", 4 }, { "Dismiss", 1 },
              { "Memory Lapse", 4 }, { "Island", 16 }, { "Ponder", 4 }, { "Commit // Memory", 3 },
              { "Treasure Cruise", 1 }, { "Dig Through Time", 1 }, { "Slip Through Space", 1 },
              { "Myriad Landscape", 2 }, { "Sapphire Medallion", 1 }, { "Teferi, Mage of Zhalfir", 1 },
              { "Archmage's Charm", 1 }, { "Narset, Parter of Veils", 2 }, { "Lórien Revealed", 3 },
              { "Mystic Sanctuary", 2 }, { "Jwari Disruption", 1 }, { "Silundi Vision", 1 }, { "Sol Ring", 1 },
              { "Flow of Knowledge", 4 } } },
        { "Boros Control", {
              { "Sol Ring", 1 }, { "Jokulhaups", 2 }, { "Isochron Scepter", 4 }, { "Pyroclasm", 2 },
              { "Mountain", 2 }, { "Clifftop Retreat", 4 }, { "Boros Garrison", 4 }, { "Plains", 4 },
              { "Ajani Vengeant", 2 }, { "Elspeth, Sun's Champion", 1 }, { "Lightning Helix", 4 },
              { "Lightning Bolt", 4 }, { "Magma Jet", 2 }, { "Wrath of God", 1 }, { "Day of Judgment", 1 },
              { "Assemble the Legion", 3 }, { "Farewell", 1 }, { "Unexpectedly Absent", 4 },
              { "Rugged Prairie", 4 }, { "Orim's Chant", 2 }, { "Everybody Lives!", 1 }, { "Sacred Foundry", 4 },
              { "Boros Charm", 1 }, { "Arid Mesa", 2 } } },
        { "Crucible", {
              { "Crucible of Worlds", 3 }, { "Exploration", 4 }, { "Sylvan Scrying", 2 }, { "Crop Rotation", 4 },
              { "Verdant Catacombs", 4 }, { "Inquisition of Kozilek", 2 }, { "Thoughtseize", 2 },
              { "Icetill Explorer", 4 }, { "Strip Mine", 1 }, { "Wasteland", 4 }, { "Toxic Deluge", 2 },
              { "Urborg, Tomb of Yawgmoth", 1 }, { "Forest", 1 }, { "Swamp", 1 }, { "Field of the Dead", 2 },
              { "Golgari Rot Farm", 1 }, { "Ancient Tomb", 2 }, { "Overgrown Tomb", 4 }, { "Maze of Ith", 1 },
              { "Karakas", 1 }, { "Thalia and The Gitrog Monster", 1 }, { "Temple Garden", 1 },
              { "Windswept Heath", 4 }, { "Indatha Triome", 1 }, { "Yavimaya, Cradle of Growth", 1 },
              { "Maelstrom Pulse", 1 }, { "Azusa, Lost but Seeking", 1 }, { "Abrupt Decay", 1 },
              { "Profane Tutor", 3 } } },
        { "Swamps", {
              { "Nightmare", 1 }, { "Consuming Corruption", 4 }, { "Swamp", 21 }, { "Phyrexian Arena", 3 },
              { "Korlash, Heir to Blackblade", 4 }, { "Hymn to Tourach", 4 }, { "Loxodon Warhammer", 2 },
              { "Go for the Throat", 1 }, { "Mind Twist", 1 }, { "Toxic Deluge", 2 },
              { "Inquisition of Kozilek", 4 }, { "Lashwrithe", 4 }, { "Witch's Cottage", 3 }, { "Sol Ring", 1 },
              { "Ob Nixilis Reignited", 1 }, { "Mutilate", 1 }, { "Sorin the Mirthless", 1 },
              { "Thoughtseize", 1 }, { "Worldfire", 1 } } },
        { "8 Rack", {
              { "Pack Rat", 4 }, { "The Rack", 4 }, { "Shrieking Affliction", 4 }, { "Liliana of the Veil", 4 },
              { "Raven's Crime", 4 }, { "Swamp", 15 }, { "Ensnaring Bridge", 4 }, { "Inquisition of Kozilek", 4 },
              { "Dismember", 3 }, { "Dakmor Salvage", 1 }, { "Thoughtseize", 4 }, { "Wrench Mind", 2 },
              { "Mutavault", 4 }, { "Urborg, Tomb of Yawgmoth", 3 } } },
        { "Isochron", {
              { "Isochron Scepter", 4 }, { "Muddle the Mixture", 4 }, { "Copy Artifact", 3 },
              { "Lightning Helix", 4 }, { "Memory Lapse", 4 }, { "Reflecting Pool", 4 }, { "Island", 3 },
              { "Mountain", 1 }, { "Plains", 1 }, { "Dawn Charm", 1 }, { "Enlightened Tutor", 4 },
              { "Unexpectedly Absent", 4 }, { "Counterspell", 4 }, { "Orim's Chant", 3 }, { "Boomerang", 2 },
              { "Azorius Chancery", 4 }, { "Raugrin Triome", 4 }, { "Hallowed Fountain", 2 }, { "Steam Vents", 1 },
              { "Flooded Strand", 2 }, { "Scalding Tarn", 1 } } },
        { "Madness", {
              { "Jaya Ballard, Task Mage", 4 }, { "Imperial Recruiter", 3 }, { "Chandra Ablaze", 3 },
              { "Mountain", 19 }, { "Fiery Temper", 4 }, { "Violent Eruption", 2 }, { "Squee, Goblin Nabob", 4 },
              { "Rings of Brighthearth", 1 }, { "Rakdos Carnarium", 4 }, { "Mind Stone", 4 },
              { "Lightning Bolt", 4 }, { "Magma Jet", 2 }, { "Plargg, Dean of Chaos", 3 },
              { "Monument to Endurance", 2 }, { "Lightning Greaves", 1 } } },
        { "Blue Lifegain", {
              { "Ivory Tower", 4 }, { "Well of Lost Dreams", 1 }, { "Paradox Haze", 4 }, { "Reliquary Tower", 4 },
              { "Island", 5 }, { "Dimir Aqueduct", 3 }, { "Fabricate", 4 }, { "Foil", 3 }, { "Trinket Mage", 2 },
              { "Azorius Chancery", 4 }, { "Land Tax", 4 }, { "Plains", 6 }, { "Hallowed Fountain", 2 },
              { "Scroll Rack", 1 }, { "Venser's Journal", 2 }, { "Porphyry Nodes", 2 },
              { "Aetherflux Reservoir", 1 }, { "Copy Artifact", 2 }, { "The One Ring", 4 }, { "Academy Ruins", 1 },
              { "Alhammarret's Archive", 1 } } },
        { "Artifact Destruction", {
              { "Liquimetal Coating", 4 }, { "Ancient Grudge", 4 }, { "Mountain", 1 }, { "Shattering Pulse", 2 },
              { "Gorilla Shaman", 3 }, { "Smash", 2 }, { "Karn, the Great Creator", 2 },
              { "Liquimetal Torque", 4 }, { "Boseiju, Who Endures", 1 }, { "Stomping Ground", 2 },
              { "Shattering Spree", 4 }, { "Copy Artifact", 2 }, { "Trygon Predator", 2 },
              { "Muddle the Mixture", 4 }, { "Izzet Boilerworks", 3 }, { "Cascade Bluffs", 1 }, { "Island", 1 },
              { "Birds of Paradise", 4 }, { "Scalding Tarn", 4 }, { "Misty Rainforest", 2 },
              { "Embereth Shieldbreaker // Battle Display", 2 }, { "Wooded Foothills", 2 }, { "Steam Vents", 1 },
              { "Breeding Pool", 1 }, { "Ketria Triome", 1 }, { "Forest", 1 } } },
        { "Red Land Destruction", {
              { "Mountain", 23 }, { "Molten Rain", 4 }, { "Roiling Terrain", 4 }, { "Pillage", 4 },
              { "Shrine of Burning Rage", 4 }, { "Pyroclasm", 3 }, { "Lightning Bolt", 4 }, { "Strip Mine", 1 },
              { "Deus of Calamity", 2 }, { "Chandra, Torch of Defiance", 4 }, { "Jaya, Fiery Negotiator", 2 },
              { "Ruination", 3 }, { "Stone Rain", 2 } } },
        // Indestructible Control (2026-12-28): holds Ruination, so it is checked BEFORE Red Land Destruction.
        { "Indestructible Control", {
              { "Elspeth, Sun's Champion", 3 }, { "Tezzeret, Betrayer of Flesh", 3 }, { "Boros Signet", 4 },
              { "Coldsteel Heart", 2 }, { "Talisman of Creativity", 4 }, { "Sol Ring", 1 }, { "Memory Lapse", 4 },
              { "Force Spike", 2 }, { "Spell Pierce", 2 }, { "Austere Command", 3 }, { "Farewell", 1 },
              { "Supreme Verdict", 4 }, { "Armageddon", 2 }, { "Ruination", 4 }, { "Darksteel Citadel", 4 },
              { "Island", 8 }, { "Plains", 5 }, { "Razortide Bridge", 2 }, { "Rustvale Bridge", 2 } } },
        { "Arcane", {
              { "Peer Through Depths", 4 }, { "Rend Flesh", 4 }, { "Glacial Ray", 4 }, { "Psychic Puppetry", 3 },
              { "Eerie Procession", 3 }, { "Evermind", 3 }, { "Pyromancer Ascension", 3 },
              { "Reflecting Pool", 1 }, { "Mountain", 1 }, { "Island", 2 }, { "Reach Through Mists", 4 },
              { "Forest", 1 }, { "Wear Away", 1 }, { "Ire of Kaminari", 1 }, { "Wild Growth", 2 },
              { "Utopia Sprawl", 4 }, { "Zagoth Triome", 1 }, { "Ketria Triome", 1 }, { "Steam Vents", 1 },
              { "Watery Grave", 1 }, { "Breeding Pool", 2 }, { "Stomping Ground", 1 }, { "Misty Rainforest", 4 },
              { "Wooded Foothills", 3 }, { "Scalding Tarn", 3 }, { "Sol Ring", 1 }, { "Kodama's Reach", 1 } } },
        { "Grandeur", {
              { "Buried Alive", 4 }, { "Pack Hunt", 3 }, { "Linessa, Zephyr Mage", 4 }, { "Birds of Paradise", 4 },
              { "Overgrown Tomb", 2 }, { "Forest", 1 }, { "Intuition", 4 }, { "Breeding Pool", 1 },
              { "Creeping Renaissance", 2 }, { "Oriss, Samite Guardian", 4 }, { "Soul of Innistrad", 4 },
              { "Gifts Ungiven", 2 }, { "Unburial Rites", 1 }, { "Reflecting Pool", 2 }, { "Dimir Aqueduct", 2 },
              { "Windswept Heath", 4 }, { "Temple Garden", 1 }, { "Sol Ring", 1 }, { "Swamp", 1 },
              { "Polluted Delta", 4 }, { "Azorius Chancery", 1 }, { "Hallowed Fountain", 1 },
              { "Godless Shrine", 1 }, { "Indatha Triome", 1 }, { "Reanimate", 2 }, { "Dance of the Dead", 1 },
              { "Animate Dead", 1 }, { "Zagoth Triome", 1 } } },
        { "Humility", {
              { "Curse of Misfortunes", 4 }, { "Curse of Death's Hold", 3 }, { "Humility", 2 },
              { "Living Plane", 2 }, { "Utopia Sprawl", 4 }, { "Oblivion Ring", 3 }, { "Wild Growth", 4 },
              { "Sterling Grove", 4 }, { "Reflecting Pool", 4 }, { "Enchantress's Presence", 4 },
              { "Temple Garden", 4 }, { "Forest", 3 }, { "Plains", 2 }, { "Swamp", 1 }, { "Overgrown Tomb", 3 },
              { "Murmuring Bosk", 3 }, { "Idyllic Tutor", 3 }, { "Enlightened Tutor", 1 },
              { "Overwhelming Splendor", 2 }, { "Indatha Triome", 4 } } },
        { "Pinger", {
              { "Curiosity", 4 }, { "Basilisk Collar", 4 }, { "Gorgon's Head", 2 }, { "Goblin Fireslinger", 4 },
              { "Goblin Sharpshooter", 4 }, { "Niv-Mizzet, the Firemind", 2 }, { "Vulshok Sorcerer", 3 },
              { "Cascade Bluffs", 1 }, { "Lightning Greaves", 2 }, { "Sulfur Falls", 2 }, { "Steam Vents", 2 },
              { "Island", 1 }, { "Mountain", 3 }, { "Izzet Boilerworks", 2 }, { "Chandra's Spitfire", 2 },
              { "Master of Cruelties", 4 }, { "Bloodstained Mire", 4 }, { "Watery Grave", 1 },
              { "Dimir Aqueduct", 1 }, { "Swamp", 1 }, { "Razorfin Hunter", 4 }, { "Rakdos Carnarium", 2 },
              { "Blood Crypt", 1 }, { "Crumbling Necropolis", 2 }, { "Izzet Signet", 1 }, { "Mind Stone", 1 } } },
        { "Reduce Cost Sorceries", {
              { "Semblance Anvil", 4 }, { "Debt to the Deathless", 2 }, { "Plains", 1 }, { "Swamp", 2 },
              { "Increasing Ambition", 4 }, { "Timely Reinforcements", 1 }, { "Farewell", 4 }, { "Grim Tutor", 4 },
              { "Diabolic Revelation", 2 }, { "Approach of the Second Sun", 1 }, { "Godless Shrine", 1 },
              { "Marsh Flats", 4 }, { "Mind Twist", 1 }, { "Orzhov Basilica", 2 }, { "Enlightened Tutor", 1 },
              { "Thoughtseize", 4 }, { "Syphon Mind", 1 }, { "Promise of Power", 1 }, { "Verdant Catacombs", 3 },
              { "Search for Tomorrow", 2 }, { "Utopia Sprawl", 4 }, { "Forest", 2 }, { "Temple Garden", 1 },
              { "Overgrown Tomb", 2 }, { "Windswept Heath", 2 }, { "Reflecting Pool", 2 }, { "Indatha Triome", 1 },
              { "Toxic Deluge", 1 } } },
        // Delver Counterspell (the USER's list, decks/Delver Counterspell, added 2026-12-28): the Counterspells sibling
        // (it shares Torrential Gearhulk and Sublime Epiphany, Counterspells' signature) with Delver of Secrets and
        // Baral, Chief of Compliance, which only it holds.
        { "Delver Counterspell", {
              { "Sapphire Medallion", 2 }, { "Counterspell", 4 }, { "Memory Lapse", 4 }, { "Dismiss", 4 },
              { "Torrential Gearhulk", 4 }, { "Delver of Secrets", 4 }, { "Fact or Fiction", 4 }, { "Island", 20 },
              { "Cryptic Command", 4 }, { "Sublime Epiphany", 2 }, { "Mystic Sanctuary", 4 },
              { "Baral, Chief of Compliance", 2 }, { "Spell Pierce", 2 } } },
        // Discard Land Destruction (USER list 2026-12-28, decks/Discard Land Destruction/*.cod).
        { "Discard Land Destruction", {
              { "Consuming Vapors", 1 }, { "Go for the Throat", 1 }, { "Mind Twist", 1 }, { "Rain of Tears", 1 },
              { "Hymn to Tourach", 4 }, { "Victim of Night", 2 }, { "Rancid Earth", 4 }, { "Dark Ritual", 4 },
              { "Sinkhole", 4 }, { "Liliana Vess", 2 }, { "Phyrexian Arena", 1 }, { "Dimir Aqueduct", 2 },
              { "Strip Mine", 1 }, { "Swamp", 22 }, { "Helldozer", 2 }, { "Hypnotic Specter", 4 },
              { "Tourach, Dread Cantor", 4 } } },
        { "Gorgons", {
              { "Exploration", 1 }, { "Urza's Incubator", 2 }, { "Damia, Sage of Stone", 3 }, { "Dimir Aqueduct", 2 },
              { "Forest", 8 }, { "Reaper of the Wilds", 4 }, { "Sisters of Stone Death", 2 },
              { "Visara the Dreadful", 2 }, { "Xathrid Gorgon", 1 }, { "Terramorphic Expanse", 3 },
              { "Birds of Paradise", 3 }, { "Swamp", 5 }, { "Utopia Sprawl", 3 }, { "Island", 1 },
              { "Kodama's Reach", 4 }, { "Vraska the Unseen", 2 }, { "Gaze of Granite", 1 },
              { "Hythonia the Cruel", 2 }, { "Keepsake Gorgon", 3 }, { "Pharika's Mender", 4 },
              { "Overgrown Tomb", 4 } } },
        { "Wizards", {
              { "Azami, Lady of Scrolls", 3 }, { "Patron Wizard", 4 }, { "Stonybrook Banneret", 4 },
              { "Island", 20 }, { "Sage of Epityr", 1 }, { "Faerie Seer", 4 }, { "Cavern of Souls", 1 },
              { "Aether Vial", 4 }, { "Step Through", 4 }, { "Aether Channeler", 4 },
              { "Harbinger of the Seas", 1 }, { "Naban, Dean of Iteration", 2 }, { "Sea Gate Oracle", 2 },
              { "Serum Visionary", 2 }, { "Thassa's Oracle", 1 }, { "Triskaidekaphile", 1 },
              { "Vedalken AEthermage", 1 }, { "Archmage of Echoes", 1 } } },
    };
    return v;
}

Decklist CtlNewDeck(const std::string& folder)
{
    for (const auto& [name, cards] : CtlLists())
    {
        if (folder != name) { continue; }
        Decklist dl;
        for (const auto& [card, n] : cards)
        {
            for (int k = 0; k < n; ++k)
            {
                Card c;
                c.m_name = CardDatabase::Instance().CanonicalName(card);
                c.RehashName();
                dl.mainboard.push_back(c);
            }
        }
        REQUIRE(dl.mainboard.size() == 60);
        return dl;
    }
    FAIL("no embedded list for ", folder);
    return {};
}

// The decks/ file's routing when the file exists in this tree, else the expected name (nothing to check).
std::string CtlFileRoutesTo(const std::string& folder, const std::string& expected)
{
    const std::filesystem::path p = ResolveHeuristicDefaultsPath("decks/" + folder + "/" + folder + ".cod");
    if (!std::filesystem::exists(p)) { return expected; }
    return DetectDecisionProvider(DeckLoader::LoadFromFile(p)).Name();
}

// One row per new deck: its folder, the provider Name() it must route to, and its signature cards. `terms` lists
// every card named in its ControlDeckProvider signature (the cut test removes each one in turn).
struct CtlDeck
{
    const char* folder;
    const char* provider;
    std::vector<const char*> terms;
};

const std::vector<CtlDeck>& CtlDecks()
{
    static const std::vector<CtlDeck> v = {
        { "Counterspells", "Counterspells", { "Torrential Gearhulk", "Sublime Epiphany", "Miscalculation" } },
        { "Atemsis", "Atemsis", { "Atemsis, All-Seeing", "Flow of Knowledge", "Slip Through Space" } },
        { "Boros Control", "BorosControl", { "Jokulhaups", "Ajani Vengeant", "Assemble the Legion",
                                             "Everybody Lives!" } },
        { "Crucible", "Crucible", { "Thalia and The Gitrog Monster", "Crucible of Worlds", "Icetill Explorer",
                                    "Wasteland", "Field of the Dead", "Maze of Ith" } },
        { "Swamps", "Swamps", { "Korlash, Heir to Blackblade", "Lashwrithe", "Consuming Corruption", "Nightmare" } },
        { "8 Rack", "EightRack", { "The Rack", "Shrieking Affliction" } },
        { "Isochron", "Isochron", { "Dawn Charm", "Isochron Scepter", "Muddle the Mixture", "Copy Artifact" } },
        { "Madness", "Madness", { "Monument to Endurance", "Plargg, Dean of Chaos", "Jaya Ballard, Task Mage",
                                  "Chandra Ablaze" } },
        { "Blue Lifegain", "BlueLifegain", { "Ivory Tower", "Venser's Journal" } },
        { "Artifact Destruction", "ArtifactDestruction", { "Liquimetal Coating", "Liquimetal Torque",
                                                           "Shattering Spree", "Gorilla Shaman" } },
        { "Red Land Destruction", "RedLandDestruction", { "Molten Rain", "Stone Rain", "Pillage", "Ruination",
                                                          "Roiling Terrain" } },
        { "Indestructible Control", "IndestructibleControl", { "Tezzeret, Betrayer of Flesh", "Austere Command",
                                                               "Darksteel Citadel" } },
        { "Arcane", "Arcane", { "Eerie Procession", "Evermind", "Psychic Puppetry", "Peer Through Depths",
                                "Reach Through Mists" } },
        { "Grandeur", "Grandeur", { "Linessa, Zephyr Mage", "Oriss, Samite Guardian", "Pack Hunt",
                                    "Creeping Renaissance" } },
        { "Humility", "Humility", { "Curse of Death's Hold", "Living Plane", "Humility" } },
        { "Pinger", "Pinger", { "Razorfin Hunter", "Master of Cruelties", "Basilisk Collar", "Gorgon's Head",
                                "Curiosity" } },
        { "Reduce Cost Sorceries", "ReduceCostSorceries", { "Increasing Ambition", "Debt to the Deathless" } },
        { "Delver Counterspell", "DelverCounterspell", { "Delver of Secrets", "Baral, Chief of Compliance" } },
        { "Discard Land Destruction", "DiscardLandDestruction", { "Rancid Earth", "Helldozer", "Sinkhole",
                                                                  "Rain of Tears", "Tourach, Dread Cantor" } },
        { "Gorgons", "Gorgons", { "Hythonia the Cruel", "Keepsake Gorgon", "Sisters of Stone Death",
                                  "Damia, Sage of Stone", "Reaper of the Wilds", "Pharika's Mender" } },
    };
    return v;
}

Decklist CtlWithout(const Decklist& deck, const char* card)
{
    const std::string canon = CardDatabase::Instance().CanonicalName(card);
    Decklist out = deck;
    out.mainboard.erase(std::remove_if(out.mainboard.begin(), out.mainboard.end(), [&](const Card& c)
                                       { return c.m_name == card || c.m_name == canon; }),
                        out.mainboard.end());
    return out;
}
}  // namespace

TEST_CASE("ROUTING each new control deck routes to its own provider and its own duel class")
{
    CtlRoutingLoadDb();
    std::set<std::string> seen;
    for (const CtlDeck& d : CtlDecks())
    {
        CAPTURE(d.folder);
        const DecisionProvider& gold = DetectDecisionProvider(CtlNewDeck(d.folder));
        CHECK(CtlFileRoutesTo(d.folder, d.provider) == d.provider);
        CHECK(std::string(gold.Name()) == d.provider);
        CHECK(seen.insert(gold.Name()).second);   // one provider per deck
        const DecisionProvider* duel = duelprov::DuelProviderFor(gold, duelprov::OpponentProfile{});
        REQUIRE(duel != nullptr);
        CHECK(duel->IsDuelProvider());
        CHECK(std::string(duel->Name()) == d.provider);
        CHECK(std::string(duel->DuelName()) == std::string(d.provider) + "Duel");
        // No longer IS-A any provider it could have been captured by: a dynamic_cast keyed site cannot still fire.
        CHECK(dynamic_cast<const EnchantedEveningProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const CreatureBurnProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const RedElementalsProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const AntiLifegainProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const WorldfireProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const ShadowbornProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const NivMizzetComboProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const ModernRwBurnProvider*>(&gold) == nullptr);
        CHECK(dynamic_cast<const VampiresProvider*>(&gold) == nullptr);   // 8 Rack: the discard-cost param signature
        CHECK(dynamic_cast<const DeckProvider*>(&gold) != nullptr);
    }
    // Wizards: W1-1's WizardsProvider (the `wizards` param flag), untouched by this change.
    const DecisionProvider& wiz = DetectDecisionProvider(CtlNewDeck("Wizards"));
    CHECK(CtlFileRoutesTo("Wizards", "Wizards") == "Wizards");
    CHECK(std::string(wiz.Name()) == "Wizards");
    CHECK(seen.count("Wizards") == 0);
}

TEST_CASE("ROUTING the control-deck signatures survive cutting any ONE signature card")
{
    CtlRoutingLoadDb();
    for (const CtlDeck& d : CtlDecks())
    {
        const Decklist deck = CtlNewDeck(d.folder);
        for (const char* card : d.terms)
        {
            CAPTURE(d.folder);
            CAPTURE(card);
            CHECK(std::string(DetectDecisionProvider(CtlWithout(deck, card)).Name()) == d.provider);
        }
    }
}

TEST_CASE("ROUTING no other decklist under decks/ reaches a control-deck provider")
{
    CtlRoutingLoadDb();
    std::map<std::string, std::string> owner;   // provider Name() -> its deck folder
    for (const CtlDeck& d : CtlDecks()) { owner[d.provider] = d.folder; }
    namespace fs = std::filesystem;
    const fs::path root = ResolveHeuristicDefaultsPath("decks");
    REQUIRE(fs::is_directory(root));
    int lists = 0;
    for (const auto& e : fs::recursive_directory_iterator(root))
    {
        const std::string ext = e.path().extension().string();
        if (!e.is_regular_file() || (ext != ".cod" && ext != ".txt")) { continue; }
        Decklist dl;
        try { dl = DeckLoader::LoadFromFile(e.path()); }
        catch (const std::exception&) { continue; }   // a non-decklist text file
        ++lists;
        const std::string got = DetectDecisionProvider(dl).Name();
        const auto it = owner.find(got);
        if (it == owner.end()) { continue; }
        // The deck folder is the first path component under decks/.
        const std::string folder = fs::relative(e.path(), root).begin()->string();
        CAPTURE(e.path().string());
        CHECK_MESSAGE(folder == it->second, e.path().string(), " routed to the control-deck provider ", got);
    }
    // A floor that proves the walk really read the deck tree: decks/ holds 80 .cod/.txt lists (2026-12-25, counted on
    // the Windows CI run 51689227022 and by `find`); the floor leaves room for a few removals without going vacuous.
    INFO("decklists read: ", lists);
    CHECK(lists >= 70);
}

TEST_CASE("ROUTING the duel small set and the decks the control lists used to ride route as before")
{
    CtlRoutingLoadDb();
    const std::vector<std::pair<const char*, const char*>> expected = {
        { "Enchanted Evening", "EnchantedEvening" },   // Humility rode it (Sterling Grove / Enchantress's Presence)
        { "Stompy Surprise", "Stompy" },
        { "Merfolk", "Merfolk" },
        { "Unpredictable Cyclone", "Cyclone" },
        { "Midrange Burn", "MidrangeBurn" },
        { "Creature Burn", "CreatureBurn" },           // Pinger rode it (the tap pingers)
        { "Anti-Lifegain", "AntiLifegain" },           // the fetchland / tutor lists rode it
        { "Worldfire", "Worldfire" },
        { "Shadowborn Apostle", "ShadowbornApostle" },
        { "NivMizzetCombo", "NivMizzetCombo" },
        { "Modern RW Burn", "ModernRwBurn" },
        { "Blood Sun", "BloodSun" },
    };
    for (const auto& [folder, want] : expected)
    {
        CAPTURE(folder);
        CHECK(std::string(DetectDecisionProvider(CtlLoadDeck(folder)).Name()) == want);
    }
}
