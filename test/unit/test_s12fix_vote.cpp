// s12fix-vote (logs/duel/s12fix-vote.md): the idle yield's three extensions (set11 item 2: MTG_NCK_IDLE_NOM2,
// MTG_NCK_IDLE_LANDONLY, MTG_NCK_IDLE_LAND_FIRST), the completeness round's no-win tops (set11 item 4,
// MTG_NCK_COMP_NOWIN_TOPS), and what the early land-drop prune (MTG_DUEL_EARLY_LAND, OFF) does at S10r__Stompy__EE__01
// seq 32.
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelBase.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
constexpr int kMax = 15;
constexpr int kNw = kMax + 1;
void S12Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card S12Card(const std::string& name, int number)
{
    S12Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
Action S12Cast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
TurnSolver::Plan S12Plan(const std::string& land, const std::vector<std::string>& casts)
{
    TurnSolver::Plan p;
    if (!land.empty())
    {
        p.land_decided = true;
        p.land_to_play = land;
    }
    for (const std::string& c : casts) { p.actions.push_back(S12Cast(c)); }
    return p;
}
GameState S12State(const std::vector<std::string>& bf, const std::vector<std::string>& hand)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 16;
    int num = 100;
    for (const std::string& n : bf)
    {
        Permanent p;
        p.card = S12Card(n, num++);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    for (const std::string& n : hand) { s.players[0].hand.push_back(S12Card(n, num++)); }
    return s;
}
}   // namespace

TEST_CASE("s12fix-vote item 2: a plan's idle shape and the land-only extension")
{
    const TurnSolver::Plan pass = S12Plan("", {});
    const TurnSolver::Plan land = S12Plan("Forest", {});
    const TurnSolver::Plan land_druid = S12Plan("Forest", { "Elvish Archdruid" });
    const TurnSolver::Plan defer_druid = S12Plan("", { "Elvish Archdruid" });
    const TurnSolver::Plan other_land_druid = S12Plan("Mountain", { "Elvish Archdruid" });
    CHECK(nck::IdleShape(pass) == 2);
    CHECK(nck::IdleShape(land) == 1);
    CHECK(nck::IdleShape(land_druid) == 0);
    CHECK(nck::IdleShape(defer_druid) == 0);
    CHECK(nck::MakesLandDrop(land));
    CHECK_FALSE(nck::MakesLandDrop(defer_druid));
    CHECK(nck::ExtendsLandOnly(land, land_druid));
    CHECK_FALSE(nck::ExtendsLandOnly(land, defer_druid));        // no land drop
    CHECK_FALSE(nck::ExtendsLandOnly(land, other_land_druid));   // a different land decision
    CHECK_FALSE(nck::ExtendsLandOnly(land, land));               // nothing more played
    // An explicit PlayLand action or a fetch crack keeps a plan land-only.
    TurnSolver::Plan land_act = land;
    Action pl;
    pl.kind = Action::Kind::PlayLand;
    pl.card_name = InternedName("Forest");
    land_act.actions.push_back(pl);
    CHECK(nck::IdleShape(land_act) == 1);
}

TEST_CASE("s12fix-vote item 2: S10r__Stompy__EE__01 seq 32 -- the pass yields to land + Archdruid")
{
    // The vote table (set11 trace): cand 0 land + Archdruid, cand 1 Archdruid with the land deferred, cand 2 the pass.
    const std::vector<std::vector<int>> v = {
        { 7, 11, 12, 11, 11, 6, 10, 14 },   // 0: land=Forest + Elvish Archdruid
        { 7, 9, 11, 11, 11, 6, 8, 15 },     // 1: land= + Elvish Archdruid (no land drop)
        { 7, 11, 9, 8, 9, 7, 9, 9 },        // 2: <pass> (Pick's leader on the summed win turn)
    };
    const std::vector<char> keep(3, 1), isp = { 0, 0, 1 }, none(3, 0), pref = { 1, 0, 0 };
    const std::vector<unsigned> nohold(3, 0);
    CHECK(nck::Leader(v, keep, kMax) == 2);
    // Neither play is consistently worse (the Archdruid lines are better in worlds 5 / 1,5,6): both qualify.
    CHECK_FALSE(nck::IdleConsistent(v[2], v[0], kMax));
    CHECK_FALSE(nck::IdleConsistent(v[2], v[1], kMax));
    // Without the land-first order the aggregate picks the no-land Archdruid (summed 78 < 82) ...
    CHECK(nck::IdleRival(v, 2, keep, isp, nohold, none, kMax) == 1);
    // ... with it, the land drop comes first (MTG_NCK_IDLE_LAND_FIRST).
    CHECK(nck::IdleRival(v, 2, keep, isp, nohold, none, kMax, {}, -1, nullptr, &pref) == 0);
    // In main 1 of a side WITH a second main the caller excludes both casts (USER X-1): no yield.
    const std::vector<char> x1 = { 1, 1, 0 };
    CHECK(nck::IdleRival(v, 2, keep, isp, nohold, x1, kMax, {}, -1, nullptr, &pref) == -1);
    CHECK(nck::IdleNoMain2On());
    CHECK(nck::IdleLandFirstOn());
}

TEST_CASE("s12fix-vote item 2: S10r__Stompy__EE__01 seq 15 -- a land-only pick yields to the same land and more")
{
    const std::vector<std::vector<int>> v = {
        { 5, 9, 10, 5, 4, 9, 5, 6 },    // 0: land=Forest + Mystic + Worldly Tutor #tut3
        { 6, 7, 10, 6, 4, 9, 5, 5 },    // 1: land=Forest + Mystic + Worldly Tutor #tut4
        { 6, 7, kNw, 6, 9, kNw, 5, 5 }, // 2: <pass>
        { 6, 7, 10, 6, 4, 8, 5, 5 },    // 3: land=Forest (the pick)
    };
    const std::vector<char> keep(4, 1), isp = { 0, 0, 1, 0 }, none(4, 0), ext = { 1, 1, 0, 0 };
    const std::vector<unsigned> nohold(4, 0);
    CHECK(nck::Leader(v, keep, kMax) == 3);
    // Without `extends` the lead must be the pass: no yield (the old behaviour).
    CHECK(nck::IdleRival(v, 3, keep, isp, nohold, none, kMax) == -1);
    // A land-only lead: the land is better in one world only (5), so not consistent; cand 1 is the better rival.
    CHECK(nck::IdleRival(v, 3, keep, isp, nohold, none, kMax, {}, -1, &ext) == 1);
    // The pass is never a rival, and a rival the caller does not mark as extending is skipped.
    const std::vector<char> ext0 = { 1, 0, 1, 0 };
    CHECK(nck::IdleRival(v, 3, keep, isp, nohold, none, kMax, {}, -1, &ext0) == 0);
    CHECK(nck::IdleLandOnlyOn());
}

TEST_CASE("s12fix-vote item 2: the early land-drop prune at seq 32 (Stompy thresholds {3, 4} mana)")
{
    // Two Forests and Llanowar Elves out; Elvish Mystic, Forest, Elvish Archdruid in hand; no drop yet. s12fix-manaland:
    // the thresholds count MANA (duelland::StandingMana = 3 here) and StompyDuel's placeholder is {3, 4}: at `always`,
    // below `ideal`; Enchanted Evening's list holds no land-drop punisher.
    const duelland::Thresholds stompy{ 3, 4 };
    const GameState s = S12State({ "Forest", "Forest", "Llanowar Elves" }, { "Elvish Mystic", "Forest", "Elvish Archdruid" });
    CHECK(duelland::Premise(s, stompy, false) == 1);   // forced: the no-land plans (the pass, Archdruid alone) are pruned
    // Seq 15 (T2, one Forest + Llanowar = 2 mana): forced too, but its pick already made the drop.
    const GameState t2 = S12State({ "Forest", "Llanowar Elves" }, { "Forest", "Elvish Mystic", "Worldly Tutor", "Forest" });
    CHECK(duelland::Premise(t2, stompy, false) == 1);
    CHECK_FALSE(duelland::EarlyLandOn());   // DEFAULT OFF: the USER's call after its A/B
}

TEST_CASE("s12fix-vote item 4: the completeness round's no-win tops are on by default")
{
    CHECK(nck::CompNowinTopsOn());
    // The capture the round reads: a search that scores options offers its last pass's first one.
    TurnSolver::Plan a = S12Plan("Forest", { "Enchantress's Presence" });
    nck::RootTopCapture cap;
    {
        nck::RootTopScope sc(&cap);
        nck::RootTopPassStart();
        nck::RootTopOffer(a);
    }
    CHECK(cap.n == 1);
    CHECK(cap.plan.land_to_play == "Forest");
}
