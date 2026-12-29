// THE LIFE TWIN (src/ai/LifeTwin.h; logs/duel/s8fix-life.md). Our life spent for nothing loses an exact tie: of two root
// plans that make the same plays this turn on a different mana base (a paid shock vs a basic, a fetch crack vs a free
// land, a painland vs a fastland), the one that spent less of our life ranks first among equal scores. USER 2026-12-28:
// "the damage should be taken exactly when we need to take it to play our spells".
//
//   * SpellsKey: the land drop and the fetch cracks are not part of it; an Aura on one of OUR lands is "a land"; any
//     other difference in the plays (a different spell, X, a non-land target, dropping a land at all) is.
//   * Order / Twins: only twins are ordered, only by life, and only when both realised the same thing (drop status,
//     spells cast); an unmeasured plan is never a twin.
//   * The vote's exact-tie bit (TwinWasteBits through nck::CostTieKey / nck::Pick): the cheaper twin takes an exact
//     tie; a difference in samples won still decides first.
//   * The OFF lever's pooling (PoolTwins): a cheaper twin takes the better of the two values on every world.
//   * s9fix-life2: the declared dig choice is not part of the key (a Horizon land's dig base that did not dig is the same
//     play as a basic's plan); what the apply really dug (RootCost::dug) must match. The upkeep {1} spares a land
//     Aura's host when a plain land the host dominates can pay (upkeeppay::AuraHostSitOut).
#include <doctest/doctest.h>

#include "ai/LifeTwin.h"
#include "ai/NcK.h"
#include "ai/UpkeepAuraHost.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void EnsureCardsLifeTwin()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardLt(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c     = d->card;
    c.m_number = number;
    return c;
}
Action CastLt(const std::string& name, int number, int enchant_target = 0, int x = 0)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = CardLt(name, number).m_name;
    a.enchant_target = enchant_target;
    a.chosen_x = x;
    return a;
}
TurnSolver::Plan PlanLt(const std::string& land, std::vector<Action> acts)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = land;
    p.actions = std::move(acts);
    return p;
}
// S8__EE__Merfolk__02 seq 10's root: Temple Garden #41 and Forest #17 in hand, Utopia Sprawl #30 in hand, an opposing
// creature #90 on the battlefield, a Forest #50 in the library.
GameState RootLt()
{
    EnsureCardsLifeTwin();
    GameState s;
    s.active_player_index = 0;
    s.duel_hex_search = true;
    s.players[0].hand.push_back(CardLt("Temple Garden", 41));
    s.players[0].hand.push_back(CardLt("Forest", 17));
    s.players[0].hand.push_back(CardLt("Utopia Sprawl", 30));
    s.players[0].hand.push_back(CardLt("Wooded Foothills", 57));
    s.players[0].hand.push_back(CardLt("Plains", 18));
    s.players[0].hand.push_back(CardLt("Enchantress's Presence", 60));
    Permanent opp;
    opp.card = CardLt("Llanowar Elves", 90);
    opp.controller_index = opp.owner_index = 1;
    s.battlefield.push_back(opp);
    std::vector<Card> lib = { CardLt("Forest", 50), CardLt("Plains", 51) };
    s.players[0].library.assign(lib.begin(), lib.end());
    return s;
}
}  // namespace

TEST_CASE("life twin: the key takes out the mana base and keeps every play")
{
    const GameState s = RootLt();
    // Temple Garden paid + Sprawl on it vs Forest + Sprawl on it: one play on two mana bases.
    const auto tg = PlanLt("Temple Garden", { CastLt("Utopia Sprawl", 30, 41, 1) });
    const auto fo = PlanLt("Forest", { CastLt("Utopia Sprawl", 30, 17, 1) });
    CHECK(lifetwin::SpellsKey(tg, s) == lifetwin::SpellsKey(fo, s));
    // ...a fetched land in the library is one of our lands too.
    CHECK(lifetwin::SpellsKey(PlanLt("Wooded Foothills", { CastLt("Utopia Sprawl", 30, 50, 1) }), s)
          == lifetwin::SpellsKey(fo, s));
    // A different colour choice (X) is a different play.
    CHECK(lifetwin::SpellsKey(PlanLt("Forest", { CastLt("Utopia Sprawl", 30, 17, 5) }), s) != lifetwin::SpellsKey(fo, s));
    // A target that is not our land keeps its number.
    CHECK(lifetwin::SpellsKey(PlanLt("Forest", { CastLt("Utopia Sprawl", 30, 90, 1) }), s) != lifetwin::SpellsKey(fo, s));
    // S8__Merfolk__EE__01 seq 36: Foothills cracked (any target) + Presence vs Plains + Presence.
    Action crack;
    crack.kind = Action::Kind::ActivatePermAbility;
    crack.ability_mode = Action::AbilityMode::SacLandSearch;
    crack.card_name = CardLt("Wooded Foothills", 57).m_name;
    crack.sac_source_id = 57;
    crack.chosen_x = 1;
    REQUIRE(TurnSolver::IsLandSearchActivation(crack));
    const auto fetch = PlanLt("Wooded Foothills", { crack, CastLt("Enchantress's Presence", 60) });
    const auto plains = PlanLt("Plains", { CastLt("Enchantress's Presence", 60) });
    CHECK(lifetwin::SpellsKey(fetch, s) == lifetwin::SpellsKey(plains, s));
    // Casting nothing is not a twin of casting Presence; dropping no land is not a twin of dropping one.
    CHECK(lifetwin::SpellsKey(PlanLt("Plains", {}), s) != lifetwin::SpellsKey(plains, s));
    TurnSolver::Plan noland = plains;
    noland.land_to_play.clear();
    CHECK(lifetwin::SpellsKey(noland, s) != lifetwin::SpellsKey(plains, s));
}

TEST_CASE("life twin: only twins are ordered, by life, when both realised the same thing")
{
    lifetwin::RootCost shock{ 7, 3, false, 1 }, basic{ 7, 1, false, 1 }, other{ 8, 0, false, 1 };
    CHECK(lifetwin::Order(basic, shock) < 0);
    CHECK(lifetwin::Order(shock, basic) > 0);
    CHECK(lifetwin::Order(other, shock) == 0);                          // different plays: no order from life
    CHECK(lifetwin::Order(basic, basic) == 0);                          // equal life: no order
    lifetwin::RootCost dropped = basic; dropped.drops = true;
    CHECK(lifetwin::Order(dropped, shock) == 0);                        // a dropped cast: not the same realisation
    lifetwin::RootCost fewer = basic; fewer.casts = 0;
    CHECK(lifetwin::Order(fewer, shock) == 0);                          // fewer spells cast: not a twin
    lifetwin::RootCost unmeasured = basic; unmeasured.casts = -1;
    CHECK(lifetwin::Order(unmeasured, shock) == 0);                     // unmeasured: never a twin
}

TEST_CASE("life twin: the vote's exact tie goes to the cheaper twin; samples won still decide first")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // S8__Stompy__EE__02 seq 15: the unpinned crack (Temple Garden untapped, 3 life) and the pinned crack to a basic
    // Forest (1 life) tied exactly at 1/8 (T8 on world 6); the unpinned plan won on candidate order.
    const std::vector<int> row = { kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, 8, kNoWin };
    const std::vector<std::vector<int>> vals = { row, row };
    const std::vector<lifetwin::RootCost> rc = { { 5, 3, false, 1 }, { 5, 1, false, 1 } };
    const std::vector<int> bits = lifetwin::TwinWasteBits(rc);
    CHECK(bits == std::vector<int>{ 1, 0 });
    std::vector<int> cost;
    for (std::size_t i = 0; i < rc.size(); ++i) { cost.push_back(nck::CostTieKey(0, false, bits[i] != 0, true, true)); }
    CHECK(nck::Pick(vals, kMax) == 0);
    CHECK(nck::Pick(vals, kMax, {}, {}, {}, cost) == 1);
    // One more winning world for the pricier twin still decides first.
    std::vector<std::vector<int>> v2 = vals;
    v2[0][0] = 9;
    CHECK(nck::Pick(v2, kMax, {}, {}, {}, cost) == 0);
}

TEST_CASE("life twin: the OFF lever pools a cheaper twin with its pricier twin's values")
{
    constexpr int kNoWin = 16;
    // S8__Merfolk__Stompy__00 seq 9: Grove + Speaker (1 life) read T12 on world 1 where Sanctum + Speaker read no-win.
    std::vector<std::vector<int>> vals = { { 5, 12, 6, 6, kNoWin, 6, 6, 6 },      // Grove (pricier)
                                           { 5, kNoWin, 6, 6, kNoWin, 6, 6, -1 } }; // Sanctum (cheaper; absent on 7)
    const std::vector<lifetwin::RootCost> rc = { { 9, 1, false, 1 }, { 9, 0, false, 1 } };
    lifetwin::PoolTwins(vals, rc);
    CHECK(vals[0] == std::vector<int>{ 5, 12, 6, 6, kNoWin, 6, 6, 6 });       // the pricier twin is unchanged
    CHECK(vals[1] == std::vector<int>{ 5, 12, 6, 6, kNoWin, 6, 6, -1 });      // absent stays absent
}

TEST_CASE("life twin (s9fix-life2 item 2): the declared dig is not the play; the realised dig is")
{
    const GameState s = RootLt();
    // R13__MBurn__Merfolk__01 seq 29: "Waterlogged Grove + Master dig" (the dig base, dig_choice 2) vs "Island + Master"
    // (no dig source: -1). The base did not dig, so the two make the same plays on two mana bases.
    auto grove = PlanLt("Waterlogged Grove", { CastLt("Enchantress's Presence", 60) });
    grove.dig_choice = 2;
    auto island = PlanLt("Island", { CastLt("Enchantress's Presence", 60) });
    island.dig_choice = -1;
    auto twin0 = grove;
    twin0.dig_choice = 0;
    CHECK(lifetwin::SpellsKey(grove, s) == lifetwin::SpellsKey(island, s));
    CHECK(lifetwin::SpellsKey(twin0, s) == lifetwin::SpellsKey(island, s));
    const std::uint64_t k = lifetwin::SpellsKey(island, s);
    lifetwin::RootCost g{ k, 1, false, 1 }, i{ k, 0, false, 1 };
    CHECK(lifetwin::Order(i, g) < 0);                                   // no dig on either: the 0-life plan ranks first
    lifetwin::RootCost dug = g; dug.dug = true;
    CHECK(lifetwin::Order(i, dug) == 0);                                // the Grove line drew a card: a different play
    CHECK(lifetwin::TwinWasteBits({ g, i }) == std::vector<int>{ 1, 0 });
}

TEST_CASE("life twin (s9fix-life2 items 1, 3): a hand or library land is a land, though its Card is a placeholder")
{
    EnsureCardsLifeTwin();
    // In real play a hand / library Card is NAME-ONLY (DeckLoader::MakePlaceholder): its own type masks are empty.
    auto ph = [](const std::string& name, int number)
    {
        REQUIRE(CardDatabase::Instance().Lookup(name) != nullptr);
        Card c;
        c.m_name = name;
        c.RehashName();
        c.m_number = number;
        return c;
    };
    // S9__EE__Stompy__02 seq 31: Temple Garden #42 and Forest #18 in hand, Wild Growth #50; no land on the battlefield.
    // S9__EE__Merfolk__02 seq 9: the Forest a fetch finds is in the library (#19).
    GameState s;
    s.active_player_index = 0;
    s.duel_hex_search = true;
    s.players[0].hand.push_back(ph("Temple Garden", 42));
    s.players[0].hand.push_back(ph("Forest", 18));
    s.players[0].hand.push_back(ph("Wild Growth", 50));
    s.players[0].hand.push_back(ph("Windswept Heath", 57));
    std::vector<Card> lib = { ph("Forest", 19), ph("Opalescence", 26) };
    s.players[0].library.assign(lib.begin(), lib.end());
    REQUIRE_FALSE(s.players[0].hand[0].IsLand());   // the placeholder premise the fix rests on
    CHECK(lifetwin::OwnLand(s, 42));
    CHECK(lifetwin::OwnLand(s, 18));
    CHECK(lifetwin::OwnLand(s, 19));
    CHECK_FALSE(lifetwin::OwnLand(s, 50));         // a non-land card in hand
    CHECK_FALSE(lifetwin::OwnLand(s, 26));         // a non-land card in the library
    const auto tg = PlanLt("Temple Garden", { CastLt("Wild Growth", 50, 42) });
    const auto fo = PlanLt("Forest", { CastLt("Wild Growth", 50, 18) });
    const auto heath = PlanLt("Windswept Heath", { CastLt("Wild Growth", 50, 19) });
    CHECK(lifetwin::SpellsKey(tg, s) == lifetwin::SpellsKey(fo, s));
    CHECK(lifetwin::SpellsKey(heath, s) == lifetwin::SpellsKey(fo, s));
    // The Forest twin (0 life) ranks ahead of the paid Temple Garden (2 life).
    const std::uint64_t k = lifetwin::SpellsKey(fo, s);
    CHECK(lifetwin::Order(lifetwin::RootCost{ k, 0, false, 1 }, lifetwin::RootCost{ lifetwin::SpellsKey(tg, s), 2, false, 1 }) < 0);
}

namespace
{
Permanent LandLt(const std::string& name, int number, bool tapped = false)
{
    Permanent p;
    p.card = CardLt(name, number);
    p.controller_index = p.owner_index = 0;
    p.tapped = tapped;
    return p;
}
}  // namespace

TEST_CASE("upkeep {1} spares a land Aura's host when a land the host dominates can pay (s9fix-life2 item 5)")
{
    EnsureCardsLifeTwin();
    // R13__EE__Stompy__00 seq 60: Plains, Plains, Forest #20, Forest #18 enchanted with Wild Growth; Sterling Grove's {1}.
    GameState s;
    s.active_player_index = 0;
    s.deck_has_land_aura = true;
    s.battlefield.push_back(LandLt("Plains", 10));
    s.battlefield.push_back(LandLt("Plains", 11));
    s.battlefield.push_back(LandLt("Forest", 20));
    s.battlefield.push_back(LandLt("Forest", 18));
    Permanent wg = LandLt("Wild Growth", 30);
    wg.aura_attached_to = 18;
    s.battlefield.push_back(wg);
    ManaCost one;
    one.generic = 1;
    const std::vector<std::size_t> sit = upkeeppay::AuraHostSitOut(s, one);
    // Everything untapped of ours sits out except the plain Forest (G, which the host also makes): the Plains are not
    // dominated (W), the host is the land being spared.
    CHECK(sit == std::vector<std::size_t>{ 0, 1, 3, 4 });
    // A coloured cost is left to the payer.
    ManaCost g1;
    g1.green = 1;
    CHECK(upkeeppay::AuraHostSitOut(s, g1).empty());
    // No plain land the host dominates (the Forest tapped): pay as before.
    s.battlefield[2].tapped = true;
    CHECK(upkeeppay::AuraHostSitOut(s, one).empty());
    // No live host (the Aura gone): pay as before.
    s.battlefield[2].tapped = false;
    s.battlefield.pop_back();
    CHECK(upkeeppay::AuraHostSitOut(s, one).empty());
}
