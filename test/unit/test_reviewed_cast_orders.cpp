// The complete cast orders the USER reviewed on 2026-12-31 (src/ai/ReviewedCastOrders.cpp). Every expected order is
// written out from the USER's answers (docs/design/reviewed-orders-checkpoint-2026-12-31.md), not read off the code.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
using Names = std::vector<std::string>;

const CardDefinition& Def(const std::string& name)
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

struct Arm
{
    heurarm::Slot slot;
    Arm(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~Arm() { heurarm::t_arm[slot] = -1; }
};

GameState StateFor(const DecisionProvider& prov)
{
    GameState s;
    s.active_player_index = 0;
    s.players[0].life = s.players[1].life = 20;
    s.turn_number = 5;
    s.m_provider = &prov;
    return s;
}

int AddPermanent(GameState& s, const std::string& name, int number, bool token = false)
{
    Permanent p;
    p.card = Def(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.is_token = token;
    s.battlefield.push_back(p);
    return number;
}

Action Cast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = &Def(name);
    a.cost = a.def->card.m_mana_cost;
    return a;
}
Action Put(const std::string& name) { Action a = Cast(name); a.kind = Action::Kind::ActivateVial; a.cost = ManaCost{}; return a; }

// The order both apply worlds realise: the shared comparator, then the deck's arrangement.
Names Realised(const GameState& s, const std::vector<Action>& acts)
{
    std::vector<int> order(acts.size());
    for (std::size_t i = 0; i < acts.size(); ++i) { order[i] = static_cast<int>(i); }
    std::stable_sort(order.begin(), order.end(), [&](int x, int y)
    { return CastOrderLess(s, acts[static_cast<std::size_t>(x)], acts[static_cast<std::size_t>(y)]); });
    ApplyDeckCastArrangement(s, acts, order);
    Names out;
    for (int i : order)
    {
        const Action& a = acts[static_cast<std::size_t>(i)];
        out.push_back((a.kind == Action::Kind::ActivateVial ? "put " : a.bestow ? "bestow "
                       : a.kind == Action::Kind::CastFromGraveyard ? "gy " : "") + a.card_name.str());
    }
    return out;
}

// Every distinct nonland name of a decklist zone set must hold its own listed rank.
void CheckCovers(const DecisionProvider& prov, const std::string& deck, const Names& order, bool side)
{
    const GameState s = StateFor(prov);
    std::ifstream in(ResolveHeuristicDefaultsPath("decks/" + deck + "/" + deck + ".cod"));
    REQUIRE(in.good());
    std::stringstream ss; ss << in.rdbuf();
    std::string text = ss.str();
    if (!side) { text = text.substr(0, text.find("<zone name=\"side\"")); }
    std::set<std::string> names;
    const std::regex re("<card [^>]*name=\"([^\"]+)\"");   // printing attributes may follow the name
    for (std::sregex_iterator it(text.begin(), text.end(), re), end; it != end; ++it)
    {
        std::string n = std::regex_replace((*it)[1].str(), std::regex("&apos;"), "'");
        if (!Def(n).card.IsLand()) { names.insert(n); }
    }
    CHECK(names.size() >= 8);
    std::set<int> ranks;
    for (const std::string& n : names)
    {
        CAPTURE(n);
        CHECK(std::find(order.begin(), order.end(), n) != order.end());
        const int r = prov.CastOrderRank(s, Def(n));
        CHECK(r > 100);
        CHECK(r < 200);
        CHECK(ranks.insert(r).second);
    }
}

void CheckOrder(const DecisionProvider& prov, heurarm::Slot slot, const Names& order, int land_rank = 0)
{
    const GameState s = StateFor(prov);
    {
        Arm off(slot, false);
        CHECK(prov.LandDropCastOrderRank() == -1);
        CHECK_FALSE(prov.CastOrderTotalByName());
    }
    Arm on(slot, true);
    CHECK(prov.LandDropCastOrderRank() == land_rank);
    CHECK(prov.CastOrderTotalByName());
    CHECK(prov.OrderOpaqueCastsByRank());
    std::vector<Action> acts;
    for (auto it = order.rbegin(); it != order.rend(); ++it) { acts.push_back(Cast(*it)); }
    CHECK(Realised(s, acts) == order);
}
}   // namespace

TEST_CASE("Kithkin reviewed order: every card its own slot, a cast before a Vial put on a tie")
{
    const KithkinProvider prov;
    const Names order = { "Aether Vial", "Metallic Mimic", "Goldmeadow Stalwart", "Figure of Destiny", "Militia's Pride",
                          "Cenn's Heir", "Knight of Meadowgrain", "Wizened Cenn", "Adaptive Automaton",
                          "Kinsbaile Borderguard", "Unexpectedly Absent" };
    CheckOrder(prov, heurarm::KITHKIN_FULL_ORDER, order);
    Arm on(heurarm::KITHKIN_FULL_ORDER, true);
    CheckCovers(prov, "Kithkin", order, true);
    const GameState s = StateFor(prov);
    CHECK(Realised(s, { Put("Cenn's Heir"), Cast("Wizened Cenn"), Cast("Cenn's Heir"), Cast("Militia's Pride") })
          == Names({ "Militia's Pride", "Cenn's Heir", "put Cenn's Heir", "Wizened Cenn" }));
}

TEST_CASE("Merfolk reviewed order: Vial puts follow their creature's slot")
{
    const MerfolkProvider prov;
    const Names order = { "Aether Vial", "Silvergill Adept", "Spreading Seas", "Cosi's Trickster", "Kumena's Speaker",
                          "Tide Shaper", "Vodalian Hexcatcher", "Lord of Atlantis", "Master of the Pearl Trident",
                          "Merfolk Mistbinder", "Phantasmal Image", "Sink into Stupor" };
    CheckOrder(prov, heurarm::MERFOLK_FULL_ORDER, order);
    Arm on(heurarm::MERFOLK_FULL_ORDER, true);
    CheckCovers(prov, "Merfolk", order, true);
    CHECK(Realised(StateFor(prov), { Cast("Phantasmal Image"), Put("Lord of Atlantis"), Cast("Silvergill Adept") })
          == Names({ "Silvergill Adept", "put Lord of Atlantis", "Phantasmal Image" }));
}

TEST_CASE("Minotaur reviewed order: Scarhide's two faces, and Sethron before Ragemonger only when the line pays")
{
    const MinotaurProvider prov;
    const Names order = { "Ragemonger", "Sethron, Hurloon General", "Gnarled Scarhide", "Burning-Fist Minotaur",
                          "Deathbellow Raider", "Slaughter-Priest of Mogis", "Rageblood Shaman", "Boros Reckoner",
                          "Neheb, the Worthy", "Kragma Warcaller", "Fanatic of Mogis", "Aether Vial" };
    CheckOrder(prov, heurarm::MINOTAUR_FULL_ORDER, order);   // no lands: the whole line cannot pay
    Arm on(heurarm::MINOTAUR_FULL_ORDER, true);
    CheckCovers(prov, "Minotaur", order, false);
    Action bestowed = Cast("Gnarled Scarhide");
    bestowed.bestow = true;
    CHECK(Realised(StateFor(prov), { Cast("Aether Vial"), bestowed, Cast("Fanatic of Mogis"), Cast("Gnarled Scarhide") })
          == Names({ "Gnarled Scarhide", "Fanatic of Mogis", "bestow Gnarled Scarhide", "Aether Vial" }));

    const std::vector<Action> pair = { Cast("Ragemonger"), Cast("Sethron, Hurloon General") };
    auto with_lands = [&](int crypts)
    {
        GameState s = StateFor(prov);
        for (int i = 0; i < crypts; ++i) { AddPermanent(s, "Blood Crypt", 500 + i); }
        return s;
    };
    // Sethron {3}{R}{R}, Ragemonger {1}{B}{R}: 8 mana in full; Ragemonger first saves Sethron one {R}.
    CHECK(Realised(with_lands(8), pair) == Names({ "Sethron, Hurloon General", "Ragemonger" }));
    CHECK(Realised(with_lands(7), pair) == Names({ "Ragemonger", "Sethron, Hurloon General" }));

    // A Ragemonger put makes a Ragemonger cast {B}{R} cheaper, so it goes first; any other tie is the cast first.
    CHECK(Realised(StateFor(prov), { Cast("Ragemonger"), Put("Ragemonger") }) == Names({ "put Ragemonger", "Ragemonger" }));
    CHECK(Realised(StateFor(prov), { Put("Boros Reckoner"), Cast("Boros Reckoner") })
          == Names({ "Boros Reckoner", "put Boros Reckoner" }));
}

TEST_CASE("Zombies reviewed order and its three named exceptions")
{
    const ZombiesProvider prov;
    const Names order = { "Dark Ritual", "Culling the Weak", "Undead Warchief", "Blood Scrivener", "Dread Wanderer",
                          "Diregraf Ghoul", "Death Baron", "Lord of the Undead", "Cemetery Reaper",
                          "Lord of the Accursed", "Gravecrawler", "Gray Merchant of Asphodel", "Fleshbag Marauder" };
    CheckOrder(prov, heurarm::ZOMBIES_FULL_ORDER, order);
    Arm on(heurarm::ZOMBIES_FULL_ORDER, true);
    CheckCovers(prov, "Zombies", order, true);

    GameState s = StateFor(prov);
    Action culling = Cast("Culling the Weak");
    culling.trick_hand_target = "Gravecrawler";
    CHECK(Realised(s, { Cast("Undead Warchief"), culling, Cast("Gravecrawler"), Cast("Dark Ritual") })
          == Names({ "Dark Ritual", "Gravecrawler", "Culling the Weak", "Undead Warchief" }));

    Action crawler = Cast("Gravecrawler");
    crawler.kind = Action::Kind::CastFromGraveyard;
    CHECK(Realised(s, { crawler, Cast("Gray Merchant of Asphodel"), Cast("Death Baron") })
          == Names({ "Death Baron", "gy Gravecrawler", "Gray Merchant of Asphodel" }));
    CHECK(Realised(s, { crawler, Cast("Gray Merchant of Asphodel") })
          == Names({ "Gray Merchant of Asphodel", "gy Gravecrawler" }));
    AddPermanent(s, "Diregraf Ghoul", 700);
    CHECK(Realised(s, { crawler, Cast("Gray Merchant of Asphodel") })
          == Names({ "gy Gravecrawler", "Gray Merchant of Asphodel" }));

    Action fleshbag = Cast("Fleshbag Marauder");
    const std::vector<Action> kept = [&]
    { fleshbag.chosen_x = AddPermanent(s, "Diregraf Ghoul", 701, true);
      return std::vector<Action>{ fleshbag, Cast("Gray Merchant of Asphodel") }; }();
    CHECK(Realised(s, kept) == Names({ "Fleshbag Marauder", "Gray Merchant of Asphodel" }));
    for (int victim : { 0, 700, -1000700 })   // itself, a {B} body, a creature cast this turn
    {
        fleshbag.chosen_x = victim;
        CHECK(Realised(s, { fleshbag, Cast("Gray Merchant of Asphodel") })
              == Names({ "Gray Merchant of Asphodel", "Fleshbag Marauder" }));
    }
}

TEST_CASE("Bruna reviewed order: the first Greaves before the mana creatures, further copies after them")
{
    const BrunaProvider prov;
    const Names order = { "Wild Growth", "Sol Ring", "Lightning Greaves", "Birds of Paradise", "Avacyn's Pilgrim",
                          "Somberwald Sage", "Troyan, Gutsy Explorer", "Glittering Wish", "Open the Armory",
                          "Auroral Procession", "Reborn Hope", "Mother of Runes", "Bruna, Light of Alabaster",
                          "Linvala, Shield of Sea Gate", "Vexing Shusher", "Arcanum Wings", "Prodigious Growth",
                          "Mythic Proportions", "Eldrazi Conscription", "Indrik Umbra", "Almost Perfect",
                          "Unflinching Courage", "Steel of the Godhead", "Detention Sphere", "Colossification" };
    CheckOrder(prov, heurarm::BRUNA_FULL_ORDER, order);
    Arm on(heurarm::BRUNA_FULL_ORDER, true);
    CheckCovers(prov, "Bruna", order, true);
    GameState s = StateFor(prov);
    const std::vector<Action> acts = { Cast("Glittering Wish"), Cast("Lightning Greaves"), Cast("Lightning Greaves"),
                                       Cast("Somberwald Sage"), Cast("Birds of Paradise") };
    CHECK(Realised(s, acts) == Names({ "Lightning Greaves", "Birds of Paradise", "Somberwald Sage", "Lightning Greaves",
                                       "Glittering Wish" }));
    AddPermanent(s, "Lightning Greaves", 800);
    CHECK(Realised(s, acts) == Names({ "Birds of Paradise", "Somberwald Sage", "Lightning Greaves", "Lightning Greaves",
                                       "Glittering Wish" }));
}

TEST_CASE("Walls reviewed order: Zenith last, except for Arcades; defenders ahead of an anchor only to pay the line")
{
    const WallsProvider prov;
    const Names order = { "Arcades, the Strategist", "Shield Sphere", "Perimeter Captain",
                          "Wall of Omens", "Wall of Denial", "Jaddi Offshoot", "Wall of Blossoms", "Tree of Redemption",
                          "Overgrown Battlement", "Green Sun's Zenith", "Assault Formation",
                          "Birds of Paradise" };
    CheckOrder(prov, heurarm::WALLS_FULL_ORDER, order);
    Arm on(heurarm::WALLS_FULL_ORDER, true);
    CheckCovers(prov, "Walls", order, true);
    // Three lands and a ready Battlement (one green): Zenith for Arcades (X = 4, five mana) is payable only once Shield Sphere
    // has raised the Battlement to two.
    GameState s = StateFor(prov);
    AddPermanent(s, "Hallowed Fountain", 900);
    AddPermanent(s, "Hallowed Fountain", 901);
    AddPermanent(s, "Forest", 902);
    AddPermanent(s, "Overgrown Battlement", 903);
    Action zenith = Cast("Green Sun's Zenith");
    zenith.tutor_target = InternedName("Arcades, the Strategist");
    zenith.chosen_x = 4;
    zenith.cost.generic = 4;
    CHECK(Realised(s, { zenith, Cast("Shield Sphere") }) == Names({ "Shield Sphere", "Green Sun's Zenith" }));
    AddPermanent(s, "Forest", 904);   // five mana without the Sphere: early is affordable, so it is early
    CHECK(Realised(s, { zenith, Cast("Shield Sphere") }) == Names({ "Green Sun's Zenith", "Shield Sphere" }));
    zenith.tutor_target = InternedName("Wall of Blossoms");   // any other fetch is last
    zenith.chosen_x = 2;
    zenith.cost.generic = 2;
    CHECK(Realised(s, { zenith, Cast("Shield Sphere") }) == Names({ "Shield Sphere", "Green Sun's Zenith" }));
}

TEST_CASE("Beasts reviewed order and the two Herald of Ilharg exceptions")
{
    const BeastsProvider prov;
    const Names order = { "Wild Growth", "Utopia Sprawl", "Urza's Incubator", "Krosan Warchief", "Garruk's Packleader",
                          "Herald of Ilharg", "Kaheera, the Orphanguard", "Garruk's Harbinger", "Bloated Contaminator",
                          "Migloz, Maze Crusher", "Questing Beast", "Elder Gargaroth", "Thragtusk", "Woodland Bellower",
                          "Cragplate Baloth", "Garruk, Primal Hunter", "Craterhoof Behemoth" };
    CheckOrder(prov, heurarm::BEASTS_FULL_ORDER, order);   // Herald ahead of the ordinary Kaheera when both are cast
    Arm on(heurarm::BEASTS_FULL_ORDER, true);
    CheckCovers(prov, "Beasts", order, true);
    GameState s = StateFor(prov);
    const std::vector<Action> pair = { Cast("Kaheera, the Orphanguard"), Cast("Garruk's Packleader") };
    CHECK(Realised(s, pair) == Names({ "Garruk's Packleader", "Kaheera, the Orphanguard" }));
    AddPermanent(s, "Herald of Ilharg", 950);
    CHECK(Realised(s, pair) == Names({ "Kaheera, the Orphanguard", "Garruk's Packleader" }));
}

TEST_CASE("Worldfire reviewed order: tutors before the draws only on a go-off turn")
{
    const WorldfireProvider prov;
    const Names draws = { "Brainstorm", "Ponder", "Preordain", "Overmaster" };
    const Names tail = { "Seething Song", "Irencrag Feat", "Worldfire", "Rift Bolt", "Keldon Halberdier", "Memory Lapse" };
    Names setup = draws;   // an empty board: nothing goes off this turn
    setup.push_back("Mystical Tutor");
    setup.push_back("Personal Tutor");
    setup.insert(setup.end(), tail.begin(), tail.end());
    CheckOrder(prov, heurarm::WORLDFIRE_FULL_ORDER, setup, -1);
    Arm on(heurarm::WORLDFIRE_FULL_ORDER, true);
    // Twelve mana, Rift Bolt and a cantrip in hand: the tutored Worldfire is drawn and cast this turn.
    GameState s = StateFor(prov);
    for (int i = 0; i < 12; ++i) { AddPermanent(s, "Steam Vents", 400 + i); }
    int number = 450;
    for (const char* n : { "Mystical Tutor", "Rift Bolt", "Ponder" })
    { Card c = Def(n).card; c.m_number = number++; s.players[0].hand.push_back(c); }
    Card wf = Def("Worldfire").card; wf.m_number = number;
    s.players[0].library.push_back(wf);
    CHECK(Realised(s, { Cast("Ponder"), Cast("Mystical Tutor") }) == Names({ "Mystical Tutor", "Ponder" }));
    s.battlefield.resize(11);   // eleven mana: the tutor, the draw, the suspend and Worldfire need twelve
    CHECK(Realised(s, { Cast("Ponder"), Cast("Mystical Tutor") }) == Names({ "Ponder", "Mystical Tutor" }));
    CHECK(prov.CastOrderRankLatest(s, Def("Mystical Tutor")) > prov.CastOrderRank(s, Def("Overmaster")));
}

TEST_CASE("Cantrips reviewed order: payoffs, free cantrips, Brainstorm and its cleaners, Bolt, Portent")
{
    const CantripsProvider prov;
    const Names order = { "Guttersnipe", "Talrand, Sky Summoner", "Fiery Inscription", "Manamorphose", "Gitaxian Probe",
                          "Brainstorm", "Preordain", "Ponder", "Sleight of Hand", "Opt", "Lightning Bolt", "Portent" };
    CheckOrder(prov, heurarm::CANTRIPS_FULL_ORDER, order, -1);
    Arm on(heurarm::CANTRIPS_FULL_ORDER, true);
    CheckCovers(prov, "Cantrips", order, true);
}

TEST_CASE("Mill reviewed order: Visions late, after the mill")
{
    const MillProvider prov;
    const Names order = { "Ruin Crab", "Hedron Crab", "Glimpse the Unthinkable", "Fractured Sanity", "Archive Trap",
                          "Visions of Beyond", "Surgical Extraction", "Tasha's Hideous Laughter", "Fatal Push",
                          "Drown in the Loch", "Counterspell" };
    CheckOrder(prov, heurarm::MILL_FULL_ORDER, order, -1);
    Arm on(heurarm::MILL_FULL_ORDER, true);
    CheckCovers(prov, "Mill", order, false);
}

TEST_CASE("Maze's End reviewed order: Summit before Exploration")
{
    const MazesEndProvider prov;
    const Names order = { "Guild Summit", "Exploration", "Sylvan Scrying", "Archdruid's Charm", "Burgeoning", "Manabond",
                          "Gates Ablaze" };
    CheckOrder(prov, heurarm::MAZES_END_FULL_ORDER, order, -1);
    CheckOrder(prov, heurarm::MAZES_END_FULL_ORDER,   // an Amulet of Vigor in the line: Charm before Scrying
               { "Guild Summit", "Amulet of Vigor", "Exploration", "Archdruid's Charm", "Sylvan Scrying", "Burgeoning",
                 "Manabond", "Gates Ablaze" }, -1);
    // USER: Charm before Scrying when its land can tap at once (Amulet of Vigor, or a Gate found under a Gond Gate).
    Arm on(heurarm::MAZES_END_FULL_ORDER, true);
    const std::vector<Action> pair = { Cast("Archdruid's Charm"), Cast("Sylvan Scrying") };
    const Names scrying_first = { "Sylvan Scrying", "Archdruid's Charm" };
    const Names charm_first = { "Archdruid's Charm", "Sylvan Scrying" };
    GameState s = StateFor(prov);
    CHECK(Realised(s, pair) == scrying_first);
    AddPermanent(s, "Gond Gate", 960);   // no Maze's End yet: Charm finds it, and it is not a Gate
    CHECK(Realised(s, pair) == scrying_first);
    AddPermanent(s, "Maze's End", 961);  // now Charm finds a Gate, untapped under the Gond Gate
    CHECK(Realised(s, pair) == charm_first);
    GameState amulet = StateFor(prov);
    AddPermanent(amulet, "Amulet of Vigor", 962);   // untaps whatever Charm finds
    CHECK(Realised(amulet, pair) == charm_first);
    // USER: lands after Guild Summit when possible. The position is counted, and the deck prefers the later spot.
    CHECK(TurnSolver::PutsLandfallWatcher(Cast("Guild Summit")));
    CHECK_FALSE(TurnSolver::PutsLandfallWatcher(Cast("Exploration")));
    // An Amulet of Vigor counts only for a land that enters tapped, which it untaps.
    CHECK(TurnSolver::LandSlotCounts(s, Cast("Amulet of Vigor"), "Simic Guildgate"));
    CHECK_FALSE(TurnSolver::LandSlotCounts(s, Cast("Amulet of Vigor"), "Talon Gates of Madara"));
    CHECK(prov.LandEntrySpotsRule(s));
    Arm off(heurarm::MAZES_END_FULL_ORDER, false);
    CHECK_FALSE(prov.LandEntrySpotsRule(s));
}
