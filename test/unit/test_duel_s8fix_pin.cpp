// s8fix-pin (logs/duel/s8fix-pin.md): plan identity between the vote and what executes.
//   item 1 -- a resolution-time Ghalta hold-back is re-decided after an opponent's response (ai/RespRedecide.h): the
//             option set, the plan's pin as option 0, and what each mask HOLDS (the set8 review read "@GH1#60" as
//             "put #60"; it holds #60).
//   item 2 -- World War Hulk chapter I's decline is its own root key (test_duel_nck.cpp, the root-key axes case).
#include <doctest/doctest.h>
#include "ai/RespRedecide.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void EnsureCardsPin()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardPin(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c     = d->card;
    c.m_number = number;
    return c;
}

// S8__Stompy__EE__02 round 2: Stompy holds Elvish Archdruid #8 and Worldspine Wurm #60 when Natural Order fetches Ghalta.
GameState StompyR2()
{
    EnsureCardsPin();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    Player& me = s.players[0];
    me.hand.push_back(CardPin("Elvish Archdruid", 8));
    me.hand.push_back(CardPin("Natural Order", 39));
    me.hand.push_back(CardPin("Worldspine Wurm", 60));
    me.hand.push_back(CardPin("Forest", 23));
    return s;
}

const respredecide::GhaltaOpt* WithHeld(const std::vector<respredecide::GhaltaOpt>& v, const std::vector<int>& held)
{
    for (const respredecide::GhaltaOpt& o : v) { if (o.held == held) { return &o; } }
    return nullptr;
}
}   // namespace

TEST_CASE("s8fix-pin item 1: a Ghalta hold-back mask names what is HELD; @GH1#60 puts Archdruid and keeps Worldspine")
{
    const GameState s = StompyR2();
    const std::string base = "Ghalta, Stampede Tyrant";
    // Classes rank by mana value: Worldspine Wurm (11) is bit 0, Elvish Archdruid (3) bit 1.
    const std::vector<std::string> classes = GhaltaHoldbackClasses(s, 0);
    REQUIRE(classes.size() == 2);
    CHECK(classes[0] == "Worldspine Wurm");
    CHECK(classes[1] == "Elvish Archdruid");
    // The vote's pin, exactly as the trace printed it.
    CHECK(GhaltaPutChoicePin(base, 1, s, 0, -1) == base + "@GH1#60");
    CHECK(GhaltaPutChoicePin(base, 2, s, 0, -1) == base + "@GH2#8");
    CHECK(GhaltaPutChoicePin(base, 3, s, 0, -1) == base + "@GH3#8,60");
    // ...and what each one keeps in hand at resolution (the resolution's own rule).
    CHECK(respredecide::CurrentHeld(s, 0, -1, base + "@GH1#60") == std::vector<int>{ 60 });
    CHECK(respredecide::CurrentHeld(s, 0, -1, base + "@GH2#8") == std::vector<int>{ 8 });
    CHECK(respredecide::CurrentHeld(s, 0, -1, base + "@GH3#8,60") == std::vector<int>{ 8, 60 });   // puts NOTHING
    CHECK(respredecide::CurrentHeld(s, 0, -1, base).empty());                                       // put all
    // A cast Ghalta reads its chosen_x; without physical pins the mask holds by class name.
    CHECK(respredecide::CurrentHeld(s, 0, 2, std::string()) == std::vector<int>{ 8 });
    CHECK(respredecide::CurrentHeld(s, 0, 8, std::string()) == std::vector<int>{ 8, 60 });
}

TEST_CASE("s8fix-pin item 1: the re-decision offers every enumerated hold-back once, the plan's own pin first")
{
    const GameState s = StompyR2();
    const std::string base = "Ghalta, Stampede Tyrant";
    const std::string cur = base + "@GH1#60";
    const std::vector<respredecide::GhaltaOpt> opts =
        respredecide::GhaltaPutOptions(s, 0, GhaltaPutChoiceBase(cur), -1, cur, respredecide::CurrentHeld(s, 0, -1, cur));
    // put all, hold Worldspine (the pin), hold Archdruid, hold both: four distinct choices; no hold-all (2 classes).
    REQUIRE(opts.size() == 4);
    CHECK(opts[0].carrier == cur);   // option 0 = the plan's pin (an exact tie keeps it)
    CHECK(opts[0].held == std::vector<int>{ 60 });
    for (std::size_t i = 0; i < opts.size(); ++i)
    {
        for (std::size_t j = i + 1; j < opts.size(); ++j) { CHECK(opts[i].held != opts[j].held); }
    }
    const respredecide::GhaltaOpt* all = WithHeld(opts, {});
    REQUIRE(all != nullptr);
    CHECK(all->carrier == base);     // put all: the carrier without a "@GH" suffix (the old put-all line)
    CHECK(all->kx == 0);
    const respredecide::GhaltaOpt* wurm = WithHeld(opts, { 8 });
    REQUIRE(wurm != nullptr);
    CHECK(wurm->carrier == base + "@GH2#8");   // the robust line after the Force of Vigor: Worldspine goes in
    // Every option's carrier reads back as its own held set (the resolution will do what was scored).
    for (const respredecide::GhaltaOpt& o : opts) { CHECK(respredecide::CurrentHeld(s, 0, -1, o.carrier) == o.held); }
}

TEST_CASE("s8fix-pin item 1: duplicated classes add a one-copy hold; a cast Ghalta's options carry chosen_x")
{
    GameState s = StompyR2();
    s.players[0].hand.push_back(CardPin("Elvish Archdruid", 7));
    const std::vector<int> cur = respredecide::CurrentHeld(s, 0, 0, std::string());   // a cast Ghalta, put all
    CHECK(cur.empty());
    const std::vector<respredecide::GhaltaOpt> opts =
        respredecide::GhaltaPutOptions(s, 0, std::string(), 0, std::string(), cur);
    CHECK(opts[0].held.empty());
    // Hold one Archdruid (9 + class 1): the lowest number, the other Archdruid is put.
    const respredecide::GhaltaOpt* one = WithHeld(opts, { 7 });
    REQUIRE(one != nullptr);
    CHECK(one->kx == 10);
    CHECK(WithHeld(opts, { 7, 8 }) != nullptr);        // both Archdruids (class mask)
    CHECK(WithHeld(opts, { 7, 8, 60 }) != nullptr);    // hold everything
    for (const respredecide::GhaltaOpt& o : opts)
    {
        if (o.kx > 0) { CHECK(respredecide::CurrentHeld(s, 0, o.kx, o.carrier) == o.held); }
    }
}
