// OUR PERMANENTS AS OBJECTS in a control replay (control-mode v5 Q5; docs/design/control-inject-harness.md section 13).
// USER default 2026-12-04: "Artifact/enchantment removal never targets EE's enchantments -> Model it ... Target
// choice: the permanent the removal's owner would value most (EE's highest-value enchantment; ties by mana value)."
// Each case drives the harness hook points and the shared removal resolvers the gauntlet decks use.
#include <doctest/doctest.h>
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/CtrlPerms.h"
#include "core/HeuristicDefaults.h"
#include "ai/LandPlay.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <string>
#include <vector>

namespace {

void CpLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CpCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void CpPerm(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CpCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}

GameState CpFresh(int round = 3)
{
    CpLoadDb();
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = round;
    s.active_player_index = 0;
    return s;
}

struct CpArm
{
    CpArm(const std::string& spec, const GameState& s)
    { ctrlinject::Install(ctrlinject::Parse(spec), false, "unit", 0, s); }
    ~CpArm() { ctrlinject::Clear(); }
};

int CpFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// The battlefield index of OUR (the passive opponent's) permanent whose synthetic name contains `what`, else -1.
int CpOurs(const GameState& s, const std::string& what)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index == 1 && p.card.m_name.str().find(what) != std::string::npos) { return i; }
    }
    return -1;
}

bool CpIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

bool CpPlayLand(GameState& s, const std::string& name, int number)
{
    s.players[0].hand.push_back(CpCard(name, number));
    s.players[0].lands_played_this_turn = 0;
    LandPlayOptions o;
    return PlayLandFromHand(s, s.players[0].hand.size() - 1, *CardDatabase::Instance().Lookup(name), o);
}

// Foundation Breaker's "you may destroy target artifact or enchantment" (the resolver Curious Farm Animals shares).
void CpBreaker(GameState& s) { ResolveOptionalDestroyArtifactEnchantment(s, 0, "Foundation Breaker"); }

} // namespace

TEST_CASE("ctrl perms: grammar -- perm, id=, grove, hexproof, src= groups; refusals")
{
    const ctrlinject::Spec sp = ctrlinject::Parse(
        "perm:3-7:4:hexproof:id=30:name=Parallax Wave;body:5-9:2/2:grove:id=36:src=26,27:name=Sterling Grove;"
        "zero_toughness:5-15:land:src=40|26,27;wave:3:src=30");
    REQUIRE(sp.size() == 4);
    CHECK(sp[0].kind == ctrlinject::Kind::Perm);
    CHECK(sp[0].from == 3);
    CHECK(sp[0].to == 7);
    CHECK(sp[0].perm_mv == 4);
    CHECK(sp[0].hexproof);
    CHECK_FALSE(sp[0].grove);
    CHECK(sp[0].id == 30);
    CHECK(sp[0].name == "Parallax Wave");
    CHECK(sp[1].kind == ctrlinject::Kind::Body);
    CHECK(sp[1].grove);
    CHECK(sp[1].id == 36);
    REQUIRE(sp[1].src.size() == 1);
    CHECK(sp[1].src[0] == std::vector<int>{ 26, 27 });
    REQUIRE(sp[2].src.size() == 2);
    CHECK(sp[2].src[0] == std::vector<int>{ 40 });
    CHECK(sp[2].src[1] == std::vector<int>{ 26, 27 });
    CHECK(sp[3].src[0] == std::vector<int>{ 30 });
    CHECK_THROWS(ctrlinject::Parse("perm:3-5:id=3"));                 // no mana value
    CHECK_THROWS(ctrlinject::Parse("perm:3-5:4:flying"));             // a perm has no keywords
    CHECK_THROWS(ctrlinject::Parse("wave:3:src=x"));
    CHECK_THROWS(ctrlinject::Parse("destroy:3:land:0:src=4"));        // only effects a permanent of ours makes
}

TEST_CASE("ctrl perms: a perm is our non-creature enchantment with its mana value, for its rounds only; goldfish inert")
{
    GameState s = CpFresh(3);
    CHECK_FALSE(ctrlperm::Active(s));
    CHECK_FALSE(ctrlperm::OppHasArtEnchTarget(s, 0));
    CpArm arm("perm:3-4:5:id=40:name=Enchanted Evening", s);
    ctrlinject::OnRoundStart(s);
    const int i = CpOurs(s, "Enchanted Evening");
    REQUIRE(i >= 0);
    const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
    CHECK(p.card.IsEnchantment());
    CHECK_FALSE(p.card.IsCreature());
    CHECK(p.card.m_mana_cost.ManaValue() == 5);
    CHECK(ctrlperm::Active(s));
    CHECK(ctrlperm::OppHasArtEnchTarget(s, 0));
    s.turn_number = 5;
    ctrlinject::OnRoundStart(s);
    CHECK(CpOurs(s, "Enchanted Evening") < 0);                    // our permanent left our game
}

TEST_CASE("ctrl perms: destroying the Parallax Wave ends the wave -- every card it exiled returns at the next hook point")
{
    GameState s = CpFresh(3);
    CpPerm(s, "Llanowar Elves", 10);
    CpArm arm("wave:3:counters=3:src=30;perm:3-15:4:id=30:name=Parallax Wave", s);
    ctrlinject::OnRoundStart(s);                                  // the Wave exiles the Elves at the start point
    REQUIRE(CpFind(s, 10) < 0);
    REQUIRE(CpIn(s.exile, 10));
    CpBreaker(s);                                                 // our only enchantment: the Wave
    CHECK(CpOurs(s, "Parallax Wave") < 0);
    CHECK(ctrlinject::OnBeginCombat(s));                          // the harness sees it gone: the Wave left
    CHECK(CpFind(s, 10) >= 0);                                    // back, as a new object
    CHECK_FALSE(CpIn(s.exile, 10));
    PutCardOntoBattlefield(s, 0, CpCard("Keldon Champion", 20), "unit", 0, false, 0);
    CHECK_FALSE(ctrlinject::OnBeginCombat(s));                    // a gone Wave exiles nothing more
    CHECK(CpFind(s, 20) >= 0);
}

TEST_CASE("ctrl perms: destroying Enchanted Evening ends the land lock AT ONCE (the engine reads the sources)")
{
    GameState s = CpFresh(3);
    CpArm arm("zero_toughness:3-6:land:src=40|41;perm:3-6:5:id=40:name=Enchanted Evening;"
              "perm:3-6:4:id=41:name=Opalescence", s);
    ctrlinject::OnRoundStart(s);
    REQUIRE(s.ctrl_zt != 0);
    REQUIRE(CpPlayLand(s, "Forest", 11));
    CHECK(CpFind(s, 11) < 0);                                     // the lock: a land dies as it enters
    CpBreaker(s);
    // Both pieces are value tier 3 (a live lock); the tie goes to mana value: Enchanted Evening (5) over Opalescence.
    CHECK(CpOurs(s, "Enchanted Evening") < 0);
    CHECK(CpOurs(s, "Opalescence") >= 0);
    REQUIRE(CpPlayLand(s, "Forest", 12));
    CHECK(CpFind(s, 12) >= 0);                                    // the same turn, before any hook point
    s.turn_number = 4;
    ctrlinject::OnRoundStart(s);
    CHECK(s.ctrl_zt == 0);                                        // the harness agrees at its next hook point
    CHECK(CpFind(s, 12) >= 0);
}

TEST_CASE("ctrl perms: target choice -- the live Wave (tier 2) over a bigger inert enchantment; Acidic Slime too")
{
    GameState s = CpFresh(3);
    CpPerm(s, "Forest", 5);                                       // Acidic Slime may also take our own land
    CpArm arm("perm:3-9:6:id=60:name=Inert;wave:3:counters=0:src=30;perm:3-9:4:id=30:name=Parallax Wave", s);
    ctrlinject::OnRoundStart(s);
    REQUIRE(CpOurs(s, "Inert") >= 0);
    REQUIRE(CpOurs(s, "Parallax Wave") >= 0);
    CHECK(ctrlperm::Tier(s, s.battlefield[static_cast<std::size_t>(CpOurs(s, "Parallax Wave"))].card.m_number) == 2);
    const CardDefinition* slime = CardDatabase::Instance().Lookup("Acidic Slime");
    REQUIRE(slime != nullptr);
    ResolveEtbDestroyMandatory(s, 0, 999, *slime);
    CHECK(CpOurs(s, "Parallax Wave") < 0);
    CHECK(CpOurs(s, "Inert") >= 0);
    CHECK(CpFind(s, 5) >= 0);                                     // never our own land while theirs is legal
    ResolveEtbDestroyMandatory(s, 0, 999, *slime);                // then the only opponent target left
    CHECK(CpOurs(s, "Inert") < 0);
    CHECK(CpFind(s, 5) >= 0);
}

TEST_CASE("ctrl perms: Sterling Grove's shroud -- only the Grove is targetable; removing it lifts the shroud")
{
    GameState s = CpFresh(3);
    CpArm arm("wave:3:counters=0:src=30;perm:3-9:4:hexproof:id=30:name=Parallax Wave;"
              "perm:3-9:2:grove:id=36:name=Sterling Grove", s);
    ctrlinject::OnRoundStart(s);
    REQUIRE(CpOurs(s, "Parallax Wave") >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(CpOurs(s, "Parallax Wave"))].card.HasKeyword(Keyword::Hexproof));
    CpBreaker(s);
    CHECK(CpOurs(s, "Sterling Grove") < 0);                       // the Wave could not be targeted
    CHECK(CpOurs(s, "Parallax Wave") >= 0);
    ctrlinject::OnBeginCombat(s);                                 // the shroud lifts at the next hook point
    REQUIRE(CpOurs(s, "Parallax Wave") >= 0);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(CpOurs(s, "Parallax Wave"))].card.HasKeyword(Keyword::Hexproof));
    CpBreaker(s);
    CHECK(CpOurs(s, "Parallax Wave") < 0);
}

TEST_CASE("ctrl perms: a body is an enchantment creature; without its Opalescence it is a plain enchantment")
{
    GameState s = CpFresh(3);
    CpArm arm("perm:3-9:4:id=26:name=Opalescence;body:3-9:5/5:id=40:src=26:name=Enchanted Evening", s);
    ctrlinject::OnRoundStart(s);
    const int b = CpOurs(s, "Body: Enchanted Evening");
    REQUIRE(b >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(b)].card.IsCreature());
    CHECK(s.battlefield[static_cast<std::size_t>(b)].card.IsEnchantment());
    CHECK(s.battlefield[static_cast<std::size_t>(b)].card.m_mana_cost.ManaValue() == 5);
    // Opalescence animates the body (tier 1), so it outranks the bigger 5/5 body (tier 0): removing it takes the
    // blocker too, at the next hook point.
    CpBreaker(s);
    CHECK(CpOurs(s, "Ench: Opalescence") < 0);
    CHECK(ctrlinject::OnBeginCombat(s));
    const int b2 = CpOurs(s, "Body: Enchanted Evening");
    REQUIRE(b2 >= 0);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(b2)].card.IsCreature());
}

TEST_CASE("ctrl perms: Opalescence removed by any route -> its bodies stop being creatures; a removed id never re-enters")
{
    GameState s = CpFresh(3);
    CpArm arm("perm:3-3:4:id=26:name=Opalescence;body:3-9:2/2:id=36:src=26:name=Sterling Grove;"
              "body:4-9:4/4:id=26:name=Opalescence", s);
    ctrlinject::OnRoundStart(s);
    REQUIRE(CpOurs(s, "Ench: Opalescence") >= 0);
    // Destroy Opalescence directly (the removal route does not matter to the harness).
    s.battlefield.erase(s.battlefield.begin() + CpOurs(s, "Ench: Opalescence"));
    CHECK(ctrlinject::OnBeginCombat(s));
    const int g = CpOurs(s, "Sterling Grove");
    REQUIRE(g >= 0);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(g)].card.IsCreature());
    CHECK(s.battlefield[static_cast<std::size_t>(g)].card.IsEnchantment());
    s.turn_number = 4;
    ctrlinject::OnRoundStart(s);
    CHECK(CpOurs(s, "Body: Opalescence") < 0);                    // the same permanent cannot come back
}
