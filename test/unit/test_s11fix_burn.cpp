// s11fix-burn (logs/duel/s11fix-burn.md): the set11 Midrange Burn group.
//   * item 1 (MTG_SPARE_INSTANT_NOWMODE): a held Searing Blaze does not keep its landfall mode, so on a turn whose land
//     has entered (or whose plan drops one) it is not a spare instant (S11__MBurn__Merfolk__00 seq 31-32 and 47-48);
//   * item 2 (MTG_DUEL_WINDOW_SACDRAW_SURPLUS, carried from wip/duel-speed7): the Horizon-land surplus rule, Fiery Islet;
//   * item 3 (MTG_SPARE_MDFC_LAND_TIE): an unneeded MDFC land face yields to the deferred drop (S11__Merfolk__MBurn__01
//     seq 110, Sink into Stupor as Soporific Springs);
//   * item 4 (MTG_EXPIRING_LAND_TIE): a hand drop yields to an expiring staged land, and LifeTwin keys the two apart
//     (S11__MBurn__EE__01 seq 52, the Light Up the Stage-exiled Fiery Islet).
#include <doctest/doctest.h>

#include "ai/LifeTwin.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void S11bLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card S11bCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
Action S11bCast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
TurnSolver::Plan S11bPlan(const std::string& land, std::vector<Action> acts)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = land;
    p.actions = std::move(acts);
    return p;
}
void S11bLand(GameState& s, const std::string& name, int number)
{
    Permanent q;
    q.card = S11bCard(name, number);
    q.controller_index = 0;
    q.owner_index = 0;
    s.battlefield.push_back(q);
}
// Burn's own main phase: `lands` Mountains on the battlefield, turn 5.
GameState S11bRoot(int lands)
{
    S11bLoad();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.duel_hex_search = true;
    for (int i = 0; i < lands; ++i) { S11bLand(s, "Mountain", 10 + i); }
    return s;
}
bool Has(const std::vector<std::string>& v, const std::string& k) { return std::find(v.begin(), v.end(), k) != v.end(); }
}   // namespace

TEST_CASE("s11fix-burn item 1: a Searing Blaze cast with its landfall mode live is not a spare instant")
{
    SUBCASE("main 1, the plan drops the land first: Blaze is not spare, Lightning Bolt still is")
    {
        GameState root = S11bRoot(3);
        const TurnSolver::Plan p = S11bPlan("Mountain", { S11bCast("Searing Blaze"), S11bCast("Lightning Bolt") });
        const std::vector<char> m = nck::InstantCastMask(p, &root);
        REQUIRE(m.size() == 2);
        CHECK(m[0] == 0);   // landfall 3+3 exists only now
        CHECK(m[1] == 1);   // a plain instant: held, it keeps every option
        CHECK(nck::InstantCastMask(p)[0] == 0);   // no root: the plan's own drop decides
    }
    SUBCASE("main 2 after the drop (the root has a land played): Blaze is not spare")
    {
        GameState root = S11bRoot(4);
        root.players[0].lands_played_this_turn = 1;
        const TurnSolver::Plan blaze_skewer = S11bPlan(std::string(), { S11bCast("Searing Blaze"), S11bCast("Skewer the Critics") });
        const TurnSolver::Plan skewer = S11bPlan(std::string(), { S11bCast("Skewer the Critics") });
        // S11__MBurn__Merfolk__00 seq 32: the two read "win T5"; Skewer alone no longer ranks first.
        CHECK(nck::SpareInstantPlanOrder(skewer, blaze_skewer, &root) == 0);
        // seq 48: {Blaze, PoP} vs <pass>: only PoP is spare, so the idle pass does not take the tie...
        const TurnSolver::Plan blaze_pop = S11bPlan(std::string(), { S11bCast("Searing Blaze"), S11bCast("Price of Progress") });
        TurnSolver::Plan pass;
        CHECK(nck::SpareInstantPlanOrder(pass, blaze_pop, &root) == 0);
        // ...but {Blaze} alone still takes it from {Blaze, PoP} (PoP held keeps its options).
        const TurnSolver::Plan blaze = S11bPlan(std::string(), { S11bCast("Searing Blaze") });
        CHECK(nck::SpareInstantPlanOrder(blaze, blaze_pop, &root) < 0);
    }
    SUBCASE("no land in view (deferred drop, nothing entered): Blaze stays spare -- it can wait for the land")
    {
        GameState root = S11bRoot(3);
        const TurnSolver::Plan p = S11bPlan(std::string(), { S11bCast("Searing Blaze") });
        CHECK(nck::InstantCastMask(p, &root)[0] == 1);
        TurnSolver::Plan pass;
        CHECK(nck::SpareInstantPlanOrder(pass, p, &root) < 0);
    }
    SUBCASE("a land that entered this turn by other means (a fetched land on the battlefield) also counts")
    {
        GameState root = S11bRoot(2);
        root.battlefield.back().entered_this_turn = true;
        const TurnSolver::Plan p = S11bPlan(std::string(), { S11bCast("Searing Blaze") });
        CHECK(nck::InstantCastMask(p, &root)[0] == 0);
    }
}

TEST_CASE("s11fix-burn item 2: the Horizon-land surplus rule (duel-speed7) covers Fiery Islet's end-step draw")
{
    // S11__Merfolk__MBurn__01 seq 60 / S11__MBurn__Merfolk__01 seq 58: 2 lands, Chandra (4) in hand -> 1 left: pruned.
    CHECK_FALSE(opresp::SacDrawLandSurplus(1, 4));
    // seq 44: 3 lands, empty hand -> 2 left: offered (the draw is the search's call).
    CHECK(opresp::SacDrawLandSurplus(2, 0));
    CHECK_FALSE(opresp::SacDrawLandSurplus(3, 4));
    CHECK(opresp::SacDrawLandSurplus(4, 4));
}

TEST_CASE("s11fix-burn item 3: an unneeded MDFC land face yields to the deferred drop")
{
    S11bLoad();
    GameState root = S11bRoot(0);
    S11bLand(root, "Island", 20);
    S11bLand(root, "Island", 21);
    S11bLand(root, "Island", 22);
    S11bLand(root, "Island", 23);
    root.players[0].hand.push_back(S11bCard("Sink into Stupor", 43));
    root.players[0].hand.push_back(S11bCard("Phantasmal Image", 44));
    TurnSolver::Plan springs = S11bPlan("Sink into Stupor", { S11bCast("Phantasmal Image") });
    springs.land_face = "back";
    const TurnSolver::Plan keep = S11bPlan(std::string(), { S11bCast("Phantasmal Image") });
    SUBCASE("4 lands, hand MV 3: the land is surplus, keeping Sink ranks first on an exact tie")
    {
        CHECK(Has(nck::SpareInstantKeysOf(springs, &root), nck::RootKey(keep, &root)));
        CHECK(nck::SpareInstantPlanOrder(keep, springs, &root) < 0);
        CHECK(nck::SpareInstantPlanOrder(springs, keep, &root) > 0);
    }
    SUBCASE("2 lands, hand MV 3: the land is needed, no order")
    {
        root.battlefield.resize(2);
        CHECK(nck::SpareInstantPlanOrder(keep, springs, &root) == 0);
    }
    SUBCASE("the front face (the spell cast) is not a land drop: no land-yield key")
    {
        const TurnSolver::Plan cast = S11bPlan(std::string(), { S11bCast("Sink into Stupor") });
        CHECK(nck::LandYieldKeys(cast, &root).empty());
    }
    SUBCASE("a regular land is not an MDFC: no land-yield key")
    {
        root.players[0].hand.push_back(S11bCard("Island", 45));
        CHECK(nck::LandYieldKeys(S11bPlan("Island", { S11bCast("Phantasmal Image") }), &root).empty());
    }
}

TEST_CASE("s11fix-burn item 4: a hand drop yields to a staged land that expires this turn")
{
    GameState root = S11bRoot(3);
    root.players[0].hand.push_back(S11bCard("Mountain", 42));
    Card islet = S11bCard("Fiery Islet", 31);
    islet.m_is_staged = true;
    islet.m_staged_expiry = root.TurnSeq();   // Light Up the Stage, cast last turn: this is the last turn
    root.players[0].hand.push_back(islet);
    root.players[0].hand.push_back(S11bCard("Rift Bolt", 50));
    const TurnSolver::Plan mountain = S11bPlan("Mountain", {});
    const TurnSolver::Plan isl = S11bPlan("Fiery Islet", {});
    SUBCASE("expiring: {Fiery Islet} ranks first over {Mountain} on an exact tie; never the reverse")
    {
        CHECK(nck::ExpiringLandDrop(isl, root));
        CHECK_FALSE(nck::ExpiringLandDrop(mountain, root));
        CHECK(nck::SpareInstantPlanOrder(isl, mountain, &root) < 0);
        CHECK(nck::SpareInstantPlanOrder(mountain, isl, &root) > 0);
        // the same with the turn's casts on both
        const TurnSolver::Plan m_rift = S11bPlan("Mountain", { S11bCast("Rift Bolt") });
        const TurnSolver::Plan i_rift = S11bPlan("Fiery Islet", { S11bCast("Rift Bolt") });
        CHECK(nck::SpareInstantPlanOrder(i_rift, m_rift, &root) < 0);
        // LifeTwin: the Mountain line is not the Islet line's cheaper twin
        CHECK(lifetwin::SpellsKeyText(i_rift, root) != lifetwin::SpellsKeyText(m_rift, root));
    }
    SUBCASE("not expiring (staged this turn, playable next turn too): no order, and the two stay life twins")
    {
        root.players[0].hand[1].m_staged_expiry = root.TurnSeq() + 1;
        CHECK_FALSE(nck::ExpiringLandDrop(isl, root));
        CHECK(nck::SpareInstantPlanOrder(isl, mountain, &root) == 0);
        const TurnSolver::Plan m_rift = S11bPlan("Mountain", { S11bCast("Rift Bolt") });
        const TurnSolver::Plan i_rift = S11bPlan("Fiery Islet", { S11bCast("Rift Bolt") });
        CHECK(lifetwin::SpellsKeyText(i_rift, root) == lifetwin::SpellsKeyText(m_rift, root));
    }
    SUBCASE("a deferred drop gets no expiring-swap key (main 2 may still play the staged land)")
    {
        CHECK(nck::LandYieldKeys(S11bPlan(std::string(), {}), &root).empty());
    }
}
