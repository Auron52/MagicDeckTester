// STORAGE LANDS provider policy (2026-11-29, docs/design/analysis-Storage Lands.md D3 / 5i):
//   TASK 1 -- Drop of Honey is offered only in the USER's situation (MTG_STORAGELANDS_DROP_PRUNE, DEFAULT ON):
//     "when the opponent only has a small number of creatures, we aren't spend the mana for anything else and it is
//     relatively early. (so that we wouldn't risk killing Emrakul)" / "they only matter if they can be wiped out
//     quickly before Emrakul lands." Thresholds: no creature of ours, 1..2 opposing creatures, turn + creatures <= 5,
//     no other paid spell in the plan, an idle renewable {G} source.
//   TASK 2 -- the amended 5i cleanup buckets (MTG_STORAGELANDS_BUCKET_DISCARD, DEFAULT ON): "drop bloom if it is
//     later", "keep at least enough [lands] for next turn, but probably more if space allows", "keeping only one payoff
//     is a good idea if we are lacking in space", and storage lands "dropped before other lands" when late.
// Every expected order below was derived by hand from the ladder in DecisionProviders.cpp (each case's comment).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace {
const CardDefinition& SpDef(const std::string& name)
{
    static const bool loaded = [] { CardDatabase::Instance().LoadFromJson(
        ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); return true; }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card SpCard(const std::string& name, int id) { Card c = SpDef(name).card; c.m_number = id; return c; }
void SpPut(GameState& s, const std::string& name, int id, int who = 0, bool tapped = false)
{
    Permanent p; p.card = SpCard(name, id); p.controller_index = who; p.owner_index = who;
    p.tapped = tapped; p.entered_this_turn = false; s.battlefield.push_back(p);
}
void SpSpawn(GameState& s, int pt)   // a scheduled opponent spawn, as GameEngine materialises one
{
    Card t; t.m_name = std::to_string(pt) + "/" + std::to_string(pt) + " Creature"; t.RehashName();
    t.AddType(CardType::Creature); t.m_power = pt; t.m_toughness = pt; t.m_number = s.next_opp_spawn_number++;
    Permanent p; p.card = t; p.controller_index = 1; p.owner_index = 1; s.battlefield.push_back(p);
}
// A charged storage battery: "late" is read from the board's mana (StorageLandsProvider::TurnsToPayoff).
void SpBattery(GameState& s, const std::string& name, int id, int counters)
{
    SpPut(s, name, id);
    s.battlefield.back().storage_counters = counters;
}
const StorageLandsProvider& SpProv() { static const StorageLandsProvider p; return p; }
GameState SpState(int turn, const std::vector<std::string>& hand = {})
{
    GameState s; s.active_player_index = 0; s.turn_number = turn; s.m_provider = &SpProv(); s.players[1].life = 20;
    int id = 1;
    for (const std::string& n : hand) { s.players[0].hand.push_back(SpCard(n, id++)); }
    return s;
}
Action SpCast(const std::string& name)
{
    Action a; a.kind = Action::Kind::CastFromHand; a.card_name = name; a.def = &SpDef(name);
    a.cost = SpDef(name).card.m_mana_cost; return a;
}
struct SpArm   // per-thread heurarm override, restored on scope exit
{
    heurarm::Slot slot; std::int8_t saved;
    SpArm(heurarm::Slot s, int v) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = static_cast<std::int8_t>(v); }
    ~SpArm() { heurarm::t_arm[slot] = saved; }
};
std::vector<std::string> SpNames(const GameState& s, const std::vector<int>& order)
{
    std::vector<std::string> v;
    for (int i : order) { v.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return v;
}
const char* kDrop = "Drop of Honey";
}   // namespace

// ---- Task 1 ----------------------------------------------------------------------------------------------------------

TEST_CASE("Drop of Honey situation: few opposing creatures, none of ours, cleared before turn 5's Emrakul")
{
    GameState s = SpState(2);
    CHECK_FALSE(StorageLandsProvider::DropStateFits(s, 0, 2));    // no creature at all: sacrificed on resolution
    SpSpawn(s, 2);
    CHECK(StorageLandsProvider::DropStateFits(s, 0, 2));          // 1 creature, cleared by turn 3's upkeep
    SpSpawn(s, 2);
    CHECK(StorageLandsProvider::DropStateFits(s, 0, 2));          // 2 creatures: turn 2 + 2 = 4 <= 5
    CHECK(StorageLandsProvider::DropStateFits(s, 0, 3));          // 3 + 2 = 5: cleared at turn 5's upkeep
    CHECK_FALSE(StorageLandsProvider::DropStateFits(s, 0, 4));    // 4 + 2 = 6: not before Emrakul can land
    SpSpawn(s, 1);
    CHECK_FALSE(StorageLandsProvider::DropStateFits(s, 0, 1));    // 3 creatures: not "a small number"
    GameState e = SpState(2);
    SpSpawn(e, 1);
    SpPut(e, "Emrakul, the Aeons Torn", 50);
    CHECK_FALSE(StorageLandsProvider::DropStateFits(e, 0, 2));    // our Emrakul would be next
}

TEST_CASE("Drop of Honey situation: the LOOSE / STRICT threshold arms")
{
    GameState s = SpState(3);
    SpSpawn(s, 1); SpSpawn(s, 1); SpSpawn(s, 1);
    CHECK_FALSE(StorageLandsProvider::DropStateFits(s, 0, 3));
    {
        SpArm loose(heurarm::STORAGELANDS_DROP_LOOSE, 1);        // up to 3, cleared by turn 6
        CHECK(StorageLandsProvider::DropStateFits(s, 0, 3));
        CHECK_FALSE(StorageLandsProvider::DropStateFits(s, 0, 4));
    }
    GameState t = SpState(3);
    SpSpawn(t, 2);
    CHECK(StorageLandsProvider::DropStateFits(t, 0, 3));
    SpArm strict(heurarm::STORAGELANDS_DROP_STRICT, 1);          // 1 creature, cleared by turn 4
    CHECK(StorageLandsProvider::DropStateFits(t, 0, 3));
    CHECK_FALSE(StorageLandsProvider::DropStateFits(t, 0, 4));
    SpSpawn(t, 2);
    CHECK_FALSE(StorageLandsProvider::DropStateFits(t, 0, 2));
}

TEST_CASE("Drop of Honey: OffersCastNow holds the state half under the prune, every cast offered with it off")
{
    const CardDefinition& drop = SpDef(kDrop);
    GameState s = SpState(2, { kDrop });
    CHECK_FALSE(SpProv().OffersCastNow(s, 0, drop));             // empty board: pruned
    CHECK(SpProv().OffersCastNow(s, 0, SpDef("Exploration")));   // nothing else is touched
    SpSpawn(s, 2);
    CHECK(SpProv().OffersCastNow(s, 0, drop));
    s.turn_number = 5;
    CHECK_FALSE(SpProv().OffersCastNow(s, 0, drop));             // too late: 5 + 1 > 5
    SpArm off(heurarm::STORAGELANDS_DROP_PRUNE, 0);
    CHECK(SpProv().OffersCastNow(s, 0, drop));
}

TEST_CASE("Drop of Honey: the plan half -- no other paid spell, and an idle renewable {G} source")
{
    GameState s = SpState(2, { kDrop, "Exploration" });
    SpSpawn(s, 1);
    SpPut(s, "Rushwood Grove", 20);                               // a storage battery: tapping it forgoes a counter
    const std::vector<Action> drop_only = { SpCast(kDrop) };
    CHECK_FALSE(StorageLandsProvider::DropPlanFits(s, 0, drop_only, nullptr));
    const std::string forest = "Forest", hold = "Dwarven Hold";
    CHECK(StorageLandsProvider::DropPlanFits(s, 0, drop_only, &forest));     // the plan's untapped Forest drop
    CHECK_FALSE(StorageLandsProvider::DropPlanFits(s, 0, drop_only, &hold)); // enters tapped (and a battery)
    SpPut(s, "Stomping Ground", 21);
    CHECK(StorageLandsProvider::DropPlanFits(s, 0, drop_only, nullptr));     // an untapped renewable {G} land
    const std::vector<Action> with_exploration = { SpCast("Exploration"), SpCast(kDrop) };
    CHECK_FALSE(StorageLandsProvider::DropPlanFits(s, 0, with_exploration, nullptr));   // the mana has another use
    const std::vector<Action> exploration_only = { SpCast("Exploration") };
    CHECK(StorageLandsProvider::DropPlanFits(s, 0, exploration_only, nullptr));         // no Drop: untouched
    GameState g = SpState(2, { kDrop });
    SpSpawn(g, 1);
    SpPut(g, "Hickory Woodlot", 22);                              // a depletion land spends a counter
    CHECK_FALSE(StorageLandsProvider::DropPlanFits(g, 0, drop_only, nullptr));
}

TEST_CASE("Drop of Honey: PlanListAdmit drops exactly the Drop plans outside the situation")
{
    GameState s = SpState(2, { kDrop, "Exploration" });
    SpSpawn(s, 1);
    SpPut(s, "Forest", 20);
    REQUIRE(SpProv().PlanListFilterLive(s));
    const std::vector<Action> a0, a1 = { SpCast(kDrop) }, a2 = { SpCast("Exploration"), SpCast(kDrop) },
                              a3 = { SpCast("Exploration") };
    const std::string none;
    std::vector<DecisionProvider::PlanView> views = { { &a0, &none }, { &a1, &none }, { &a2, &none }, { &a3, &none } };
    std::vector<char> admit(views.size(), 1);
    SpProv().PlanListAdmit(s, views, admit);
    CHECK(admit == std::vector<char>{ 1, 1, 0, 1 });            // "do nothing" and the plans without Drop always stay
    SpArm off(heurarm::STORAGELANDS_DROP_PRUNE, 0);
    CHECK_FALSE(SpProv().PlanListFilterLive(s));
}

TEST_CASE("Drop of Honey: the budget-staged ORDER arm move-orders the same plans last, only with the prune off")
{
    GameState s = SpState(2, { kDrop, "Exploration" });
    SpPut(s, "Forest", 20);
    const std::vector<Action> cands = { SpCast(kDrop), SpCast("Exploration") };
    const std::vector<int> drop_sel = { 0 }, expl_sel = { 1 };
    SpArm last(heurarm::STORAGELANDS_DROP_LAST, 1);
    CHECK_FALSE(SpProv().PlanMoveOrderBack(s, cands, drop_sel, false));   // the prune (default ON) owns it
    SpArm off(heurarm::STORAGELANDS_DROP_PRUNE, 0);
    CHECK(SpProv().PlanMoveOrderBack(s, cands, drop_sel, false));         // empty opposing board: outside
    CHECK_FALSE(SpProv().PlanMoveOrderBack(s, cands, expl_sel, false));
    SpSpawn(s, 1);
    CHECK_FALSE(SpProv().PlanMoveOrderBack(s, cands, drop_sel, false));   // inside the situation: ordinary
}

// ---- Task 2 ----------------------------------------------------------------------------------------------------------

TEST_CASE("Storage Lands discard: drop Lotus Bloom if it is later (kept early)")
{
    const std::vector<std::string> hand = { "Lotus Bloom", "Crackle with Power", "Seething Song", "Forest", "Forest",
                                            "Hollow Trees", "Gemstone Mine", "Exploration" };
    // EARLY (turn 1): K1 Crackle, K2 Hollow Trees, K3 Seething Song + Lotus Bloom, K5 Gemstone Mine / Forest / Forest,
    // K6 Exploration (4 mana lands in hand). The lowest keep -- Exploration -- goes first.
    GameState e = SpState(1, hand);
    for (int i = 0; i < 3; ++i) { SpPut(e, "Forest", 30 + i); }
    CHECK(SpNames(e, StorageLandsProvider::BucketShedOrder(e)) == std::vector<std::string>{
        "Exploration", "Forest", "Forest", "Gemstone Mine", "Lotus Bloom", "Seething Song", "Hollow Trees",
        "Crackle with Power" });
    // LATE: a Dwarven Hold at 8 counters puts Crackle's 14 within reach next turn (3 Forests + 9 + Song 2 + a drop =
    // 15), so a Bloom suspended now would arrive too late: it is overflow and goes first.
    GameState l = e; SpBattery(l, "Dwarven Hold", 40, 8);
    CHECK(StorageLandsProvider::TurnsToPayoff(e) == 5);   // the early board: Crackle out of reach within the window
    CHECK(StorageLandsProvider::TurnsToPayoff(l) == 0);
    const std::vector<int> c = SpProv().CleanupDiscardCandidates(l, nullptr);
    REQUIRE(c.size() == 1);
    CHECK(l.players[0].hand[static_cast<std::size_t>(c[0])].m_name.str() == "Lotus Bloom");
    {
        SpArm off(heurarm::STORAGELANDS_BUCKET_DISCARD, 0);      // the generic control sheds something else
        const std::vector<int> g = SpProv().CleanupDiscardCandidates(l, nullptr);
        REQUIRE_FALSE(g.empty());
        CHECK(l.players[0].hand[static_cast<std::size_t>(g[0])].m_name.str() != "Lotus Bloom");
    }
}

TEST_CASE("Storage Lands discard: keep only one payoff when short of space, lands for next turn first")
{
    // Exploration on the battlefield: next turn has TWO land drops. K1 Crackle, K2 Rushwood Grove + Forest, K3 Irencrag
    // Feat + Seething Song, K4 Fall of the Titans. Shed: Maze of Ith (no mana), Drop of Honey (no opposing creature:
    // its situation cannot hold next turn), then the ladder reversed -- the second payoff before the accelerants and the
    // two land drops.
    GameState s = SpState(2, { "Crackle with Power", "Fall of the Titans", "Seething Song", "Irencrag Feat", "Forest",
                               "Rushwood Grove", "Maze of Ith", kDrop });
    SpPut(s, "Exploration", 30);
    SpPut(s, "Forest", 31); SpPut(s, "Dwarven Hold", 32); SpPut(s, "Stomping Ground", 33);
    CHECK(SpNames(s, StorageLandsProvider::BucketShedOrder(s)) == std::vector<std::string>{
        "Maze of Ith", kDrop, "Fall of the Titans", "Seething Song", "Irencrag Feat", "Forest", "Rushwood Grove",
        "Crackle with Power" });
    // A third payoff is shed before every kept card: two Crackles and a Fall, one land drop owed.
    GameState t = SpState(2, { "Crackle with Power", "Crackle with Power", "Fall of the Titans", "Forest",
                               "Hollow Trees", "Seething Song", "Irencrag Feat", "Gemstone Mine" });
    SpPut(t, "Forest", 31);
    const std::vector<int> c = SpProv().CleanupDiscardCandidates(t, nullptr);
    REQUIRE(c.size() == 1);
    CHECK(t.players[0].hand[static_cast<std::size_t>(c[0])].m_name.str() == "Fall of the Titans");
}

TEST_CASE("Storage Lands discard: late and nearing the win, storage lands go before the other lands")
{
    const std::vector<std::string> hand = { "Crackle with Power", "Dwarven Hold", "Forest", "Stomping Ground",
                                            "Hickory Woodlot", "Seething Song", "Irencrag Feat", "Gemstone Mine" };
    // "Late" is read from the board (USER 2026-12-05: "total mana availability vs required to cast our Crackle/Emrakul"):
    // the turns until the projected mana reaches Crackle's 14 (X = 4 at 20 life). With a Mercadian Bazaar at c counters
    // the projection is 9 + c + 2k on turn next + k (board 2 Forests + c + 1, rituals Song 2 + Feat 3, one more counter
    // and one more land drop per turn), so c = 5 -> 0 turns to go, c = 3 -> 1, c = 1 -> 2; with no Bazaar it is 8 + k:
    // out of reach.
    auto at = [&](int counters)
    {
        GameState s = SpState(2, hand);
        SpPut(s, "Forest", 31); SpPut(s, "Forest", 32);
        if (counters >= 0) { SpBattery(s, "Mercadian Bazaar", 33, counters); }
        return s;
    };
    auto first = [&](const GameState& s)
    {
        const std::vector<int> c = SpProv().CleanupDiscardCandidates(s, nullptr);
        REQUIRE(c.size() == 1);
        return s.players[0].hand[static_cast<std::size_t>(c[0])].m_name.str();
    };
    CHECK(StorageLandsProvider::TurnsToPayoff(at(5)) == 0);
    CHECK(StorageLandsProvider::TurnsToPayoff(at(3)) == 1);
    CHECK(StorageLandsProvider::TurnsToPayoff(at(1)) == 2);
    CHECK(StorageLandsProvider::TurnsToPayoff(at(-1)) == 5);
    // EARLY (out of reach): K2 keeps Dwarven Hold (the storage battery ranks first); the worst surplus land, Forest, goes.
    CHECK(first(at(-1)) == "Forest");
    // LATE (fewer than three turns to go: a battery played next turn would not out-produce a 1-mana land in time): K2
    // keeps Gemstone Mine; Dwarven Hold is the worst land.
    CHECK(first(at(1)) == "Dwarven Hold");
    CHECK(first(at(5)) == "Dwarven Hold");
    // Maze of Ith still goes before a late storage land (a Bazaar at 4: two turns to go).
    GameState m = SpState(5, { "Crackle with Power", "Dwarven Hold", "Forest", "Maze of Ith", "Seething Song",
                               "Irencrag Feat", "Gemstone Mine", "Stomping Ground" });
    SpBattery(m, "Mercadian Bazaar", 40, 4);
    const std::vector<int> order = StorageLandsProvider::BucketShedOrder(m);
    CHECK(SpNames(m, order)[0] == "Maze of Ith");
    CHECK(SpNames(m, order)[1] == "Dwarven Hold");
}

TEST_CASE("Storage Lands discard: an Emrakul out of reach is overflow; within reach it is the kept payoff")
{
    const std::vector<std::string> hand = { "Emrakul, the Aeons Torn", "Emrakul, the Aeons Torn", "Forest",
                                            "Rushwood Grove", "Seething Song", "Irencrag Feat", "Exploration",
                                            "Gemstone Mine" };
    GameState s = SpState(2, hand);
    SpPut(s, "Forest", 31);
    // Reach: 1 (board) + 0 batteries + min(3 lands, 2) + Song 2 + Irencrag 3 = 8 < 15: both Emrakuls are overflow,
    // shed before the idle-engine check (Exploration is kept: three mana lands in hand).
    std::vector<std::string> n = SpNames(s, StorageLandsProvider::BucketShedOrder(s));
    CHECK(n[0] == "Emrakul, the Aeons Torn");
    CHECK(n[1] == "Emrakul, the Aeons Torn");
    // A charged board: Rushwood Grove x2 at 5 counters (6 + 6) + 2 more counters + 2 drops + rituals 5 >= 15.
    GameState r = SpState(4, hand);
    SpPut(r, "Rushwood Grove", 40); SpPut(r, "Rushwood Grove", 41);
    for (Permanent& p : r.battlefield) { p.storage_counters = 5; }
    n = SpNames(r, StorageLandsProvider::BucketShedOrder(r));
    CHECK(n[0] == "Emrakul, the Aeons Torn");                    // the second copy is overflow
    CHECK(n.back() == "Emrakul, the Aeons Torn");                // the first is K1
}

TEST_CASE("Storage Lands discard: a Drop of Honey whose situation holds next turn is not overflow")
{
    // Exploration is IDLE (one mana land in hand). A dead Drop goes before it; a live one after it.
    const std::vector<std::string> hand = { "Crackle with Power", kDrop, "Exploration", "Forest", "Seething Song",
                                            "Irencrag Feat", "Fall of the Titans", "Lotus Bloom" };
    GameState d = SpState(2, hand);
    std::vector<std::string> n = SpNames(d, StorageLandsProvider::BucketShedOrder(d));
    CHECK(n[0] == kDrop);
    CHECK(n[1] == "Exploration");
    GameState l = SpState(2, hand);
    SpSpawn(l, 2);                                                // turn 3 + 1 creature <= 5: live
    n = SpNames(l, StorageLandsProvider::BucketShedOrder(l));
    CHECK(n[0] == "Exploration");
    CHECK(n[1] == kDrop);
}

TEST_CASE("Storage Lands discard: Tinder Farm over the 1-mana lands, unless it could only be the final-turn drop")
{
    // USER 2026-12-05: "Tinder Farm should be prioritized over 1-mana lands unless we don't have enough land drops by
    // the penultimate turn." EARLY (turn 2): K2 keeps Tinder Farm (its sacrifice bursts two) over Gemstone Mine.
    GameState e = SpState(2, { "Crackle with Power", "Gemstone Mine", "Tinder Farm", "Forest", "Stomping Ground",
                               "Seething Song", "Irencrag Feat", "Fall of the Titans" });
    CHECK(SpNames(e, StorageLandsProvider::BucketShedOrder(e)) == std::vector<std::string>{
        "Forest", "Stomping Ground", "Gemstone Mine", "Fall of the Titans", "Seething Song", "Irencrag Feat",
        "Tinder Farm", "Crackle with Power" });
    // Exploration out: two drops next turn and exactly two mana lands in hand.
    const std::vector<std::string> hand = { "Crackle with Power", "Tinder Farm", "Gemstone Mine", "Seething Song",
                                            "Irencrag Feat", "Fall of the Titans", "Lotus Bloom", "Maze of Ith" };
    GameState s = SpState(2, hand);
    SpPut(s, "Exploration", 30);
    CHECK(SpNames(s, StorageLandsProvider::BucketShedOrder(s)) == std::vector<std::string>{
        "Maze of Ith", "Lotus Bloom", "Fall of the Titans", "Seething Song", "Irencrag Feat", "Gemstone Mine",
        "Tinder Farm", "Crackle with Power" });
    // The payoff castable NEXT turn (a Mercadian Bazaar at 6: 7 + rituals 5 + two drops = 14, Crackle's cost): the Farm
    // would enter tapped on the final turn, so it falls below Gemstone Mine (and the Bloom is overflow).
    GameState l = SpState(4, hand);
    SpPut(l, "Exploration", 30);
    SpBattery(l, "Mercadian Bazaar", 31, 6);
    REQUIRE(StorageLandsProvider::TurnsToPayoff(l) == 0);
    CHECK(SpNames(l, StorageLandsProvider::BucketShedOrder(l)) == std::vector<std::string>{
        "Maze of Ith", "Lotus Bloom", "Fall of the Titans", "Seething Song", "Irencrag Feat", "Tinder Farm",
        "Gemstone Mine", "Crackle with Power" });
}

TEST_CASE("Storage Lands discard: Burgeoning is kept before Exploration")
{
    // USER 2026-12-05: "Burgeoning should go before Exploration." Kept (two mana lands in hand) or idle, Exploration
    // is shed first.
    GameState k = SpState(2, { "Crackle with Power", "Exploration", "Burgeoning", "Forest", "Gemstone Mine",
                               "Seething Song", "Irencrag Feat", "Fall of the Titans" });
    std::vector<std::string> n = SpNames(k, StorageLandsProvider::BucketShedOrder(k));
    CHECK(n[0] == "Exploration");
    CHECK(n[1] == "Burgeoning");
    GameState i = SpState(2, { "Crackle with Power", "Burgeoning", "Exploration", "Forest", "Seething Song",
                               "Irencrag Feat", "Fall of the Titans", "Lotus Bloom" });
    n = SpNames(i, StorageLandsProvider::BucketShedOrder(i));
    CHECK(n[0] == "Exploration");
    CHECK(n[1] == "Burgeoning");
}
