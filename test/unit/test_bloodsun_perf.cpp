// Blood Sun perf step (docs/design/blood-sun-pipeline.md §14 "Performance diagnosis"): the go-off front's test
// (BloodSunGoOffRank, ORDER only) and the Grim Tutor B12 arms (DEFAULT OFF until measured, USER 2026-11-21: "We should
// probably be measuring branching and performance more first.").
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/LandPlay.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/EnvFlags.h"
#include "core/HeuristicDefaults.h"
#include "core/RevelationPackages.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsPf()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefPf(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CardPf(const std::string& name, int number)
{
    Card c = DefPf(name).card;
    c.m_number = number;
    return c;
}
void PutPf(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardPf(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}
const BloodSunProvider& ProvPf()
{
    static const BloodSunProvider bp;
    return bp;
}
// Blood Sun out, `swamps` untapped Swamps, the opponent at `opp`.
GameState BasePf(int swamps, int opp)
{
    EnsureCardsPf();
    GameState s;
    s.m_provider          = &ProvPf();
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = opp;
    s.deck_has_land_ability_loss = true;
    s.own_death_live      = true;
    PutPf(s, "Blood Sun", 1);
    for (int i = 0; i < swamps; ++i) { PutPf(s, "Swamp", 100 + i); }
    return s;
}
Action CastPf(const std::string& name, const std::string& pkg = std::string(), int x = 0)
{
    const CardDefinition& d = DefPf(name);
    Action a;
    a.kind        = Action::Kind::CastFromHand;
    a.card_name   = InternedName(name);
    a.def         = &d;
    a.cost        = d.card.m_mana_cost;
    a.cost.generic += x;
    a.chosen_x    = x;
    if (!pkg.empty()) { a.tutor_target = InternedName(pkg); }
    return a;
}
struct GrimArms
{
    GrimArms(int prune, int gate)
    {
        heurarm::t_arm[heurarm::BLOODSUN_USER_PRUNE]    = 1;
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_PRUNE]    = static_cast<std::int8_t>(prune);
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_REV_GATE] = static_cast<std::int8_t>(gate);
    }
    ~GrimArms()
    {
        heurarm::t_arm[heurarm::BLOODSUN_USER_PRUNE]    = -1;
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_PRUNE]    = -1;
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_REV_GATE] = -1;
    }
};
bool HasPf(const std::vector<std::string>& v, const std::string& x)
{ return std::find(v.begin(), v.end(), x) != v.end(); }
struct BucketArmPf
{
    heurarm::Arm saved;
    BucketArmPf() : saved(heurarm::t_arm) { heurarm::t_arm[heurarm::BLOODSUN_BUCKET_DISCARD] = 1; }
    ~BucketArmPf() { heurarm::t_arm = saved; }
};
struct PriorityArmPf
{
    heurarm::Arm saved;
    explicit PriorityArmPf(bool on) : saved(heurarm::t_arm)
    { heurarm::t_arm[heurarm::BLOODSUN_REV_PRIORITY] = on ? 1 : 0; }
    ~PriorityArmPf() { heurarm::t_arm = saved; }
};
struct LandFoldArmPf
{
    heurarm::Arm saved;
    LandFoldArmPf() : saved(heurarm::t_arm) { heurarm::t_arm[heurarm::FOLD_LAND_ORDER_SEEN] = 1; }
    ~LandFoldArmPf() { heurarm::t_arm = saved; }
};
std::string FirstShedPf(const GameState& s)
{
    const std::vector<int> rank = ProvPf().CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(rank.empty());
    return s.players[0].hand[static_cast<std::size_t>(rank.front())].m_name.str();
}
}   // namespace

TEST_CASE("Blood Sun trial ranks the complete cast list and revisits Sun on a continuation")
{
    GameState s = BasePf(0, 20);
    const auto rank = [&](const char* name) { return ProvPf().CastOrderRank(s, DefPf(name)); };
    if (EnvOn("MTG_BLOODSUN_CAST_ORDER"))
    {
        CHECK(ProvPf().OrderOpaqueCastsByRank());
        const bool land_order = EnvOn("MTG_BLOODSUN_LAND_POSTSUN_ORDER");
        if (land_order)
        {
            CHECK(rank("Blood Sun") == 1);  // breakpoint site's nominal rank survives resolution
            CHECK(ProvPf().LandDropCastOrderRankInState(s) == 7);
            CHECK(ProvPf().CastOrderActionRank(s, CastPf("Blood Sun"), rank("Blood Sun")) == 50);
        }
        else
        {
            CHECK(rank("Blood Sun") > rank("Dimir Machinations"));   // redundant with Sun active
            CHECK(ProvPf().LandDropCastOrderRankInState(s) == -1);
        }
        s.battlefield.clear();
        CHECK(ProvPf().LandDropCastOrderRankInState(s) == -1); // fetch/cast Sun may precede the drop
        CHECK(rank("Blood Sun") < rank("Fastbond"));
        CHECK(rank("Fastbond") < rank("Exploration"));
        CHECK(rank("Exploration") < rank("Grim Tutor"));
        CHECK(rank("Grim Tutor") < rank("Diabolic Revelation"));
        CHECK(rank("Diabolic Revelation") < rank("Burgeoning"));
        CHECK(rank("Burgeoning") < rank("Time Warp"));
        CHECK(rank("Time Warp") < rank("Emrakul, the Aeons Torn"));
        CHECK(rank("Emrakul, the Aeons Torn") < rank("Ulamog, the Ceaseless Hunger"));
        CHECK(rank("Ulamog, the Ceaseless Hunger") < rank("Dimir Machinations"));
        CHECK(rank("Blood Sun") < rank("Grim Tutor"));
        CHECK(ProvPf().CastOrderActionRank(s, CastPf("Grim Tutor", "Scorched Ruins"), rank("Grim Tutor"))
              == rank("Grim Tutor"));
        CHECK(std::string(ProvPf().CastOrderTierName(rank("Blood Sun"))) == "Blood Sun");
    }
    else
    {
        CHECK_FALSE(ProvPf().OrderOpaqueCastsByRank());
        CHECK(rank("Blood Sun") == GenericProvider().CastOrderRank(s, DefPf("Blood Sun")));
    }
}

TEST_CASE("Blood Sun land twins do not cross a Sun cast")
{
    if (!EnvOn("MTG_BLOODSUN_LAND_ORDER_CLASS", true)) { return; }
    const LandFoldArmPf fold;
    GameState same_side = BasePf(0, 20);
    same_side.deck_has_static_land_drops = true;
    same_side.deck_has_landfall = false;
    same_side.battlefield.clear();
    PutPf(same_side, "Blood Sun", 1);
    PutPf(same_side, "City of Brass", 11);
    PutPf(same_side, "Graven Cairns", 12);
    for (Permanent& pm : same_side.battlefield) { pm.entered_this_turn = true; }
    CHECK(ProvPf().LandOrderSeenUniformClass(same_side) == 0);
    GameState no_sun = same_side;
    no_sun.battlefield.erase(no_sun.battlefield.begin());
    CHECK(ProvPf().LandOrderSeenUniformClass(no_sun)
          == (EnvOn("MTG_BLOODSUN_PRESUN_LAND_ORDER_CLASS") ? 0 : -1));
    GameState same_side_reversed = same_side;
    std::swap(same_side_reversed.battlefield[1], same_side_reversed.battlefield[2]);
    CHECK(ProvPf().LandEntryOrderClass(same_side, 0, DefPf("City of Brass")) == 0);
    CHECK(TurnSolver::LandOrderSeenKeyOf(same_side_reversed)
          != TurnSolver::DedupKeyOf(same_side_reversed));
    CHECK(TurnSolver::LandOrderSeenKeyOf(same_side)
          == TurnSolver::LandOrderSeenKeyOf(same_side_reversed));
    CHECK(TurnSolver::LandTwinSkipsForTest({ same_side, same_side_reversed }, { 0, 0 }) == 0b10u);

    GameState split = same_side;
    std::swap(split.battlefield[0], split.battlefield[1]);
    GameState split_reversed = split;
    std::swap(split_reversed.battlefield[0], split_reversed.battlefield[2]);
    CHECK(TurnSolver::LandTwinSkipsForTest({ split, split_reversed }, { 0, 0 }) == 0u);
    GameState revelation_chain = same_side;
    PutPf(revelation_chain, "Scorched Ruins", 13);
    PutPf(revelation_chain, "Lotus Field", 14);
    revelation_chain.battlefield[3].entered_this_turn = true;
    revelation_chain.battlefield[4].entered_this_turn = true;
    revelation_chain.players[0].lands_played_this_turn = 2;
    revelation_chain.players[0].hand.push_back(CardPf("Diabolic Revelation", 20));
    CHECK(ProvPf().LandOrderSeenUniformClass(revelation_chain)
          == (EnvOn("MTG_BLOODSUN_LAND_ORDER_KEEP_REV_CHAIN", true) ? -1 : 0));
}

TEST_CASE("Blood Sun pre-Sun land twins require the same post-apply state")
{
    if (!EnvOn("MTG_BLOODSUN_PRESUN_LAND_ORDER_CLASS")) { return; }
    const LandFoldArmPf fold;
    GameState ab = BasePf(0, 20);
    ab.battlefield.clear();
    ab.deck_has_static_land_drops = true;
    ab.deck_has_landfall = false;
    PutPf(ab, "City of Brass", 11);
    PutPf(ab, "Graven Cairns", 12);
    for (Permanent& pm : ab.battlefield) { pm.entered_this_turn = true; }
    GameState ba = ab;
    std::swap(ba.battlefield[0], ba.battlefield[1]);
    CHECK(ProvPf().LandOrderSeenUniformClass(ab) == 0);
    CHECK(ProvPf().LandEntryOrderClass(ab, 0, DefPf("City of Brass")) == -1);
    CHECK(TurnSolver::LandTwinSkipsForTest({ ab, ba }, { 0, 0 }) == 0b10u);
    GameState tapped = ba;
    tapped.battlefield[0].tapped = true;
    CHECK(TurnSolver::LandOrderSeenKeyOf(ab) != TurnSolver::LandOrderSeenKeyOf(tapped));
    GameState sun_removed = ba;
    sun_removed.exile.push_back(CardPf("Blood Sun", 1));
    CHECK(ProvPf().LandOrderSeenUniformClass(sun_removed) == -1);
}

TEST_CASE("Blood Sun B14: keep three lands ahead of the second drop-maker")
{
    GameState s = BasePf(0, 20);
    s.battlefield.clear();
    const std::vector<std::string> names = { "Blood Sun", "Diabolic Revelation", "Time Warp",
        "Exploration", "Burgeoning", "City of Brass", "Blooming Marsh", "Lotus Field" };
    int num = 300;
    for (const std::string& name : names) { s.players[0].hand.push_back(CardPf(name, num++)); }
    const BucketArmPf arm;
    CHECK(heurarm::Flag(heurarm::BLOODSUN_BUCKET_DISCARD, false));
    CHECK_FALSE(ProvPf().CleanupDiscardShedStable());
    CHECK(FirstShedPf(s) == "Burgeoning");
    // Runner hands may carry only a name; card types come from the definition.
    s.players[0].hand.clear();
    for (const std::string& name : names)
    {
        Card c;
        c.m_name = InternedName(name);
        c.m_number = num++;
        s.players[0].hand.push_back(c);
    }
    CHECK(FirstShedPf(s) == "Burgeoning");
}

TEST_CASE("Blood Sun B14: Fastbond on the board makes other drop-makers surplus")
{
    GameState s = BasePf(0, 20);
    s.battlefield.clear();
    PutPf(s, "Fastbond", 200);
    const std::vector<std::string> names = { "Blood Sun", "Diabolic Revelation", "Time Warp",
        "Exploration", "Burgeoning", "City of Brass", "Blooming Marsh", "Lotus Field" };
    int num = 300;
    for (const std::string& name : names) { s.players[0].hand.push_back(CardPf(name, num++)); }
    const BucketArmPf arm;
    const std::string first = FirstShedPf(s);
    CHECK((first == "Exploration" || first == "Burgeoning"));
}

TEST_CASE("Blood Sun B14: a Lotus supplies both black pips from the battlefield")
{
    GameState s = BasePf(0, 20);
    PutPf(s, "Lotus Field", 201);
    const std::vector<std::string> names =
        { "Blooming Marsh", "City of Brass", "Lotus Vale", "Scorched Ruins" };
    int num = 300;
    for (const std::string& name : names) { s.players[0].hand.push_back(CardPf(name, num++)); }
    const BucketArmPf arm;
    const std::string first = FirstShedPf(s);
    CHECK((first == "Blooming Marsh" || first == "City of Brass"));
}

TEST_CASE("Blood Sun go-off front: Emrakul + Time Warp at 20 life is a projected kill this round")
{
    GameState s = BasePf(25, 20);
    const std::vector<Action> cands = { CastPf("Emrakul, the Aeons Torn"), CastPf("Time Warp") };
    // Emrakul alone: one extra turn, 15 power -> 15 < 20, not a kill.
    CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 0);
    // Emrakul + Time Warp: two extra turns of 15 -> 30 >= 20.
    CHECK(BloodSunGoOffRank(s, cands, { 0, 1 }) == 2);
    // ...and at 15 life Emrakul alone is enough.
    s.players[1].life = 15;
    CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 2);
    // Time Warp alone with no creature: no damage.
    CHECK(BloodSunGoOffRank(s, cands, { 1 }) == 0);
}

TEST_CASE("Blood Sun go-off front: a Revelation fetching Emrakul ranks first only with 15 mana left to cast it")
{
    const std::string pkg = revpkg::EncodePackage(0, { "Emrakul, the Aeons Torn" });
    {
        GameState s = BasePf(21, 20);   // 21 - 6 (X = 1) = 15 left
        const std::vector<Action> cands = { CastPf("Diabolic Revelation", pkg, 1) };
        CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 1);
    }
    {
        GameState s = BasePf(20, 20);   // 14 left: not yet
        const std::vector<Action> cands = { CastPf("Diabolic Revelation", pkg, 1) };
        CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 0);
    }
}

TEST_CASE("Blood Sun go-off front: Revelation's two-Lotus Exploration bridge needs an open drop")
{
    GameState s = BasePf(10, 20);
    const std::string pkg = revpkg::EncodePackage(0,
        { "Time Warp", "Diabolic Revelation", "Exploration", "Lotus Vale", "Lotus Field" });
    const std::vector<Action> cands = { CastPf("Diabolic Revelation", pkg, 5) };
    CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 1);
    s.players[0].lands_played_this_turn = s.players[0].LandDropsAvailable();
    CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 0);
    s.players[0].lands_played_this_turn = 0;
    s.players[0].hand.push_back(CardPf("Time Warp", 900));
    const std::string hand_warp_pkg = revpkg::EncodePackage(0,
        { "Diabolic Revelation", "Exploration", "Lotus Vale", "Lotus Field" });
    CHECK(BloodSunGoOffRank(s, { CastPf("Diabolic Revelation", hand_warp_pkg, 4) }, { 0 }) == 1);
}

TEST_CASE("Blood Sun go-off front: Fastbond buys two drops only with held green and life")
{
    GameState s = BasePf(10, 20);
    PutPf(s, "City of Brass", 200);
    s.players[0].lands_played_this_turn = s.players[0].LandDropsAvailable();
    const std::string pkg = revpkg::EncodePackage(0,
        { "Time Warp", "Diabolic Revelation", "Fastbond", "Lotus Vale", "Lotus Field" });
    const std::vector<Action> cands = { CastPf("Diabolic Revelation", pkg, 5) };
    CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 1);
    const std::string larger_pkg = revpkg::EncodePackage(0,
        { "Time Warp", "Diabolic Revelation", "Fastbond", "Lotus Vale", "Lotus Field", "Ulamog, the Infinite Gyre" });
    const std::vector<Action> two_packages = { cands[0], CastPf("Diabolic Revelation", larger_pkg, 6) };
    CHECK(BloodSunGoOffRank(s, two_packages, { 0, 1 }) == 1);
    s.players[0].life = 2;
    CHECK(BloodSunGoOffRank(s, cands, { 0 }) == 0);
    GameState no_green = BasePf(11, 20);
    no_green.players[0].lands_played_this_turn = no_green.players[0].LandDropsAvailable();
    CHECK(BloodSunGoOffRank(no_green, cands, { 0 }) == 0);
}

TEST_CASE("Blood Sun go-off front: Fastbond already on board needs no second copy")
{
    GameState s = BasePf(11, 20);
    PutPf(s, "Fastbond", 301);
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 302));
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 401));
    s.players[0].library.push_back(CardPf("Lotus Vale", 402));
    s.players[0].library.push_back(CardPf("Lotus Field", 403));
    s.players[0].library.push_back(CardPf("Time Warp", 404));
    const std::vector<std::string> pkg =
        { "Diabolic Revelation", "Lotus Vale", "Lotus Field", "Time Warp" };
    const PriorityArmPf arm(true);
    const auto priority = ProvPf().RevelationPriorityPackages(s, 6);
    CHECK(std::find(priority.begin(), priority.end(), pkg) != priority.end());
    CHECK(BloodSunGoOffRank(s, { CastPf("Diabolic Revelation", revpkg::EncodePackage(0, pkg), 4) }, { 0 }) == 1);
}

TEST_CASE("Blood Sun X6 red flag: an affordable bridge wins from the first main phase")
{
    GameState s = BasePf(11, 15);
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 300));
    int num = 400;
    for (const char* name : { "Diabolic Revelation", "Fastbond", "Lotus Vale", "Lotus Field",
                              "Time Warp", "Emrakul, the Aeons Torn" })
    { s.players[0].library.push_back(CardPf(name, num++)); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(CardPf("Swamp", num++)); }
    SearchBudget budget = SearchBudget::FromVirtualMs(20);
    const TurnSolver::SearchLine line = TurnSolver::FullSearchLine(
        s, 5, 8, /*second_main=*/false, nullptr, &budget);
    CHECK(line.win_turn == s.turn_number);
    s.players[0].lands_played_this_turn = s.players[0].LandDropsAvailable();
    SearchBudget closed_budget = SearchBudget::FromVirtualMs(20);
    const TurnSolver::SearchLine closed = TurnSolver::FullSearchLine(
        s, 5, 8, /*second_main=*/false, nullptr, &closed_budget);
    CHECK(closed.win_turn > s.turn_number);
}

TEST_CASE("Blood Sun Revelation setup fills missing engine roles before extra lands")
{
    GameState s = BasePf(12, 20);
    s.battlefield.clear();
    for (int k = 0; k < 12; ++k) { PutPf(s, "City of Brass", 100 + k); }
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 300));
    for (const char* nm : { "Blood Sun", "Diabolic Revelation", "Fastbond", "Scorched Ruins",
                            "Lotus Vale", "Time Warp" })
    { s.players[0].library.push_back(CardPf(nm, 400 + static_cast<int>(s.players[0].library.size()))); }
    const PriorityArmPf arm(true);
    const auto priority = ProvPf().RevelationPriorityPackages(s, 4);
    const std::vector<std::string> expected =
        { "Blood Sun", "Diabolic Revelation", "Scorched Ruins", "Fastbond" };
    CHECK(std::find(priority.begin(), priority.end(), expected) != priority.end());
    s.players[0].hand.push_back(CardPf("Lotus Field", 301));
    const auto land_stuck = ProvPf().RevelationPriorityPackages(s, 4);
    const std::vector<std::string> fastbond_first =
        { "Blood Sun", "Diabolic Revelation", "Fastbond", "Time Warp" };
    CHECK(std::find(land_stuck.begin(), land_stuck.end(), fastbond_first) != land_stuck.end());
    const auto fifth_slot = ProvPf().RevelationPriorityPackages(s, 5);
    const std::vector<std::string> warp_before_surplus_land =
        { "Blood Sun", "Diabolic Revelation", "Fastbond", "Time Warp", "Scorched Ruins" };
    CHECK(std::find(fifth_slot.begin(), fifth_slot.end(), warp_before_surplus_land) != fifth_slot.end());

    GameState warp_now = BasePf(10, 20);
    PutPf(warp_now, "Exploration", 250);
    PutPf(warp_now, "Exploration", 251);
    warp_now.players[0].bonus_land_drops_this_turn = 2;
    warp_now.players[0].hand.push_back(CardPf("Diabolic Revelation", 310));
    warp_now.players[0].hand.push_back(CardPf("Lotus Vale", 311));
    warp_now.players[0].hand.push_back(CardPf("Dimir Machinations", 312));
    for (const char* nm : { "Grim Tutor", "Diabolic Revelation", "Fastbond",
                            "Scorched Ruins", "Scorched Ruins", "Time Warp" })
    { warp_now.players[0].library.push_back(CardPf(nm, 500 + static_cast<int>(warp_now.players[0].library.size()))); }
    const auto immediate = ProvPf().RevelationPriorityPackages(warp_now, 4);
    CHECK(std::none_of(immediate.begin(), immediate.end(),
                       [](const auto& package) { return package.size() == 4; }));
}

TEST_CASE("Blood Sun Revelation setup fetches a red source with missing Sun")
{
    GameState s = BasePf(0, 20);
    s.battlefield.clear();
    for (int k = 0; k < 11; ++k) { PutPf(s, "Swamp", 100 + k); }
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 300));
    int num = 400;
    for (const char* nm : { "Blood Sun", "City of Brass", "Diabolic Revelation", "Scorched Ruins",
                            "Fastbond", "Time Warp" })
    { s.players[0].library.push_back(CardPf(nm, num++)); }
    const PriorityArmPf arm(true);
    const auto priority = ProvPf().RevelationPriorityPackages(s, 5);
    const std::vector<std::string> expected =
        { "Blood Sun", "City of Brass", "Diabolic Revelation", "Scorched Ruins", "Fastbond" };
    CHECK(std::find(priority.begin(), priority.end(), expected) != priority.end());
}

TEST_CASE("Blood Sun go-off front: ORDER only, off under MTG_BLOODSUN_GOOFF's human-play guard")
{
    GameState s = BasePf(25, 15);
    const std::vector<Action> cands = { CastPf("Emrakul, the Aeons Torn") };
    CHECK(ProvPf().PlanMoveOrderFront(s, cands, { 0 }, false) == BloodSunGoOffOn());
}

TEST_CASE("Blood Sun Revelation priority reaches the saved bridges at high life without duplicate wave-0 actions")
{
    GameState s = BasePf(10, 20);
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 300));
    s.players[0].hand.push_back(CardPf("Scorched Ruins", 301));
    const std::vector<std::string> lib = { "Scorched Ruins", "Scorched Ruins", "Scorched Ruins",
        "Scorched Ruins", "Diabolic Revelation", "Exploration", "Lotus Vale", "Lotus Vale",
        "Time Warp", "Fastbond" };
    int num = 400;
    for (const std::string& nm : lib) { s.players[0].library.push_back(CardPf(nm, num++)); }
    const std::vector<std::string> bridge = { "Diabolic Revelation", "Exploration",
        "Lotus Vale", "Lotus Vale", "Time Warp" };
    auto wave0 = [&](const GameState& x)
    {
        std::set<std::string> enc;
        std::set<std::vector<std::string>> packs;
        for (const Action& a : TurnSolver::CollectActionsForTest(x, true))
        {
            if (a.card_name.str() != "Diabolic Revelation" || !revpkg::IsPackage(a.tutor_target.str()))
            { continue; }
            CHECK(revpkg::PackageWave(a.tutor_target.str()) == 0);
            CHECK(enc.insert(a.tutor_target.str()).second);
            packs.insert(revpkg::DecodePackage(a.tutor_target.str()));
        }
        return packs;
    };
    {
        const PriorityArmPf off(false);
        CHECK(wave0(s).count(bridge) == 0);
    }
    {
        const PriorityArmPf on(true);
        CHECK(wave0(s).count(bridge) == 1);
        GameState held = s;
        held.players[0].hand.push_back(CardPf("Emrakul, the Aeons Torn", 302));
        held.players[0].hand.push_back(CardPf("Blooming Marsh", 303));
        const std::vector<std::string> hold = { "Fastbond", "Lotus Vale", "Time Warp" };
        CHECK(wave0(held).count(hold) == 1);
        GameState grim = s;
        grim.players[0].hand.push_back(CardPf("Grim Tutor", 304));
        CHECK(wave0(grim).count(bridge) == 0);
    }
}

TEST_CASE("Blood Sun B12 arm: Grim Tutor's own targets (lever on) vs the B3 list (lever off)")
{
    GameState s = BasePf(4, 20);
    s.players[0].hand.push_back(CardPf("Grim Tutor", 40));
    for (const char* n : { "Diabolic Revelation", "Time Warp", "Emrakul, the Aeons Torn", "Fastbond", "Scorched Ruins" })
    { s.players[0].library.push_back(CardPf(n, 500 + static_cast<int>(s.players[0].library.size()))); }
    const CardParams& gp = DefPf("Grim Tutor").params;
    {
        GrimArms arms(0, 0);   // B3 list
        const std::vector<std::string> t = ProvPf().TutorCandidates(s, 0, gp);
        CHECK(HasPf(t, "Time Warp"));
        CHECK(HasPf(t, "Emrakul, the Aeons Torn"));
        CHECK(HasPf(t, "Diabolic Revelation"));
    }
    {
        GrimArms arms(1, 0);   // B12: Revelation (none in hand), the big land (4 land mana < 7); no same-turn Time Warp
        const std::vector<std::string> t = ProvPf().TutorCandidates(s, 0, gp);
        CHECK(HasPf(t, "Diabolic Revelation"));
        CHECK(HasPf(t, "Scorched Ruins"));
        CHECK_FALSE(HasPf(t, "Emrakul, the Aeons Torn"));
        CHECK_FALSE(HasPf(t, "Fastbond"));
        CHECK_FALSE(HasPf(t, "Time Warp"));   // Grim (3) + Time Warp (5) is not castable from 4 Swamps (no {U}{U})
    }
    {
        GrimArms arms(1, 0);
        GameState r = s;
        r.players[0].hand.push_back(CardPf("Diabolic Revelation", 41));
        for (int i = 0; i < 3; ++i) { PutPf(r, "Swamp", 200 + i); }   // 7 land mana: no big land either
        const std::vector<std::string> t = ProvPf().TutorCandidates(r, 0, gp);
        CHECK(t.empty());   // nothing missing -> Grim Tutor is not cast (TutorNeedsCandidate)
    }
}

TEST_CASE("Blood Sun B12 second arm: no Grim Tutor at 8+ mana with a Revelation in hand, but Grim -> Time Warp stays")
{
    GameState s = BasePf(0, 20);
    for (int i = 0; i < 9; ++i) { PutPf(s, "City of Brass", 300 + i); }   // 9 mana, every colour
    s.players[0].hand.push_back(CardPf("Grim Tutor", 40));
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 41));
    for (const char* n : { "Time Warp", "Emrakul, the Aeons Torn", "Blood Sun" })
    { s.players[0].library.push_back(CardPf(n, 500 + static_cast<int>(s.players[0].library.size()))); }
    const CardParams& gp = DefPf("Grim Tutor").params;
    {
        GrimArms arms(1, 1);
        const std::vector<std::string> t = ProvPf().TutorCandidates(s, 0, gp);
        REQUIRE(t.size() == 1);
        CHECK(t[0] == "Time Warp");   // Grim (1BB) + Time Warp (3UU) castable from 9 Cities
    }
    {
        GrimArms arms(1, 0);   // gate off: the B12 list plus the same-turn Time Warp
        const std::vector<std::string> t = ProvPf().TutorCandidates(s, 0, gp);
        CHECK(HasPf(t, "Time Warp"));
    }
}

TEST_CASE("Blood Sun Grim -> Time Warp counts a land drop still available from hand")
{
    GameState s = BasePf(0, 20);
    for (int i = 0; i < 7; ++i) { PutPf(s, "City of Brass", 300 + i); }
    s.players[0].hand.push_back(CardPf("Grim Tutor", 40));
    s.players[0].hand.push_back(CardPf("City of Brass", 41));
    s.players[0].library.push_back(CardPf("Time Warp", 500));
    const CardDefinition& tw = DefPf("Time Warp");
    CHECK(BloodSunGrimTimeWarpCastable(s, 0, tw));
    {
        GrimArms arms(1, 0);
        CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Time Warp"));
    }
    s.players[0].lands_played_this_turn = s.players[0].LandDropsAvailable();
    CHECK_FALSE(BloodSunGrimTimeWarpCastable(s, 0, tw));
    GameState lotus = BasePf(7, 20);
    lotus.players[0].hand.push_back(CardPf("Grim Tutor", 46));
    lotus.players[0].hand.push_back(CardPf("Lotus Vale", 47));
    CHECK(BloodSunGrimTimeWarpCastable(lotus, 0, tw));   // the land supplies both blue pips
}

TEST_CASE("Blood Sun B12-bis: one productive Lotus, otherwise one Ruins")
{
    GrimArms old(1, 0);
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2] = 1;
    GameState s = BasePf(0, 20);
    for (int i = 0; i < 3; ++i) { PutPf(s, "City of Brass", 300 + i); }
    s.players[0].hand.push_back(CardPf("Grim Tutor", 40));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 41));
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 42));
    for (const char* n : { "Lotus Vale", "Lotus Field", "Scorched Ruins", "Fastbond" })
    { s.players[0].library.push_back(CardPf(n, 500 + static_cast<int>(s.players[0].library.size()))); }
    const CardParams& gp = DefPf("Grim Tutor").params;
    const auto t = ProvPf().TutorCandidates(s, 0, gp);
    CHECK(HasPf(t, "Lotus Vale"));
    CHECK_FALSE(HasPf(t, "Lotus Field"));
    CHECK_FALSE(HasPf(t, "Scorched Ruins"));
    CHECK_FALSE(HasPf(t, "Fastbond"));
    s.players[0].hand.erase(s.players[0].hand.begin() + 1);   // no second Grim to unlock
    const auto u = ProvPf().TutorCandidates(s, 0, gp);
    CHECK(HasPf(u, "Scorched Ruins"));
    CHECK_FALSE(HasPf(u, "Lotus Vale"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2] = -1;
}

TEST_CASE("Blood Sun B12-bis: Fastbond surplus threshold and land cut are independent arms")
{
    GrimArms old(1, 0);
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2] = 1;
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_FASTBOND] = 1;
    GameState s = BasePf(3, 20);
    s.players[0].hand.push_back(CardPf("Grim Tutor", 40));
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 41));
    s.players[0].hand.push_back(CardPf("Lotus Vale", 42));
    s.players[0].hand.push_back(CardPf("Swamp", 43));
    s.players[0].library.push_back(CardPf("Fastbond", 500));
    s.players[0].library.push_back(CardPf("Scorched Ruins", 501));
    const CardParams& gp = DefPf("Grim Tutor").params;
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, gp), "Fastbond"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_FB_T2] = 1;
    CHECK_FALSE(HasPf(ProvPf().TutorCandidates(s, 0, gp), "Fastbond"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_FB_T2] = -1;
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_LAND_CUT] = 1;
    const auto cut = ProvPf().TutorCandidates(s, 0, gp);
    CHECK(HasPf(cut, "Fastbond"));
    CHECK_FALSE(HasPf(cut, "Scorched Ruins"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_LAND_CUT] = -1;
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_FASTBOND] = -1;
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2] = -1;
}

TEST_CASE("Blood Sun B12-bis: red-source arms and only-missing arm")
{
    GrimArms old(1, 0);
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2] = 1;
    GameState s = BasePf(3, 20);
    s.battlefield.erase(s.battlefield.begin());   // Blood Sun is held, no red source yet
    s.players[0].hand.push_back(CardPf("Blood Sun", 40));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 41));
    s.players[0].library.push_back(CardPf("City of Brass", 500));
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 501));
    s.players[0].library.push_back(CardPf("Scorched Ruins", 502));
    const CardParams& gp = DefPf("Grim Tutor").params;
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, gp), "City of Brass"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_RED_COND] = 1;
    CHECK_FALSE(HasPf(ProvPf().TutorCandidates(s, 0, gp), "City of Brass"));
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 42));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, gp), "City of Brass"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_RED_OFF] = 1;
    CHECK_FALSE(HasPf(ProvPf().TutorCandidates(s, 0, gp), "City of Brass"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_RED_OFF] = -1;
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_RED_COND] = -1;
    s = BasePf(3, 20);
    s.players[0].hand.push_back(CardPf("Blood Sun", 44));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 45));
    s.players[0].library.push_back(CardPf("City of Brass", 505));
    CHECK_FALSE(HasPf(ProvPf().TutorCandidates(s, 0, gp), "City of Brass"));   // Sun already out
    s = BasePf(3, 20);   // Sun out, Revelation missing: without ONLY_MISSING, the one-land row also fires
    s.players[0].hand.push_back(CardPf("Grim Tutor", 43));
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 503));
    s.players[0].library.push_back(CardPf("Scorched Ruins", 504));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, gp), "Scorched Ruins"));
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_ONLY_MISSING] = 1;
    const auto only = ProvPf().TutorCandidates(s, 0, gp);
    CHECK(only.size() == 1);
    CHECK(only[0] == "Diabolic Revelation");
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2_ONLY_MISSING] = -1;
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_V2] = -1;
}

namespace
{
struct LotusArm
{
    explicit LotusArm(int on)
    {
        heurarm::t_arm[heurarm::BLOODSUN_USER_PRUNE]      = 1;
        heurarm::t_arm[heurarm::BLOODSUN_LOTUS_SAC_PRUNE] = static_cast<std::int8_t>(on);
    }
    ~LotusArm()
    {
        heurarm::t_arm[heurarm::BLOODSUN_USER_PRUNE]      = -1;
        heurarm::t_arm[heurarm::BLOODSUN_LOTUS_SAC_PRUNE] = -1;
    }
};
// No Blood Sun (the only case with a Lotus sacrifice): our lands as named, all untapped.
GameState NoSunPf(const std::vector<std::string>& lands)
{
    GameState s = BasePf(0, 20);
    s.battlefield.clear();
    for (std::size_t i = 0; i < lands.size(); ++i) { PutPf(s, lands[i], 100 + static_cast<int>(i)); }
    return s;
}
}   // namespace

TEST_CASE("Blood Sun B13: the Lotus Vale sacrifice collapses to one pair -- Karoo kept, then R, G and two B (on / off)")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Swamp", "Mountain", "Forest", "Rakdos Carnarium" });
    {
        LotusArm arm(0);
        CHECK(LotusSacrificePicks(s, 0, DefPf("Lotus Vale"), -1).size() > 1);   // the full multiset menu
    }
    LotusArm arm(1);
    const std::vector<std::vector<int>> picks = LotusSacrificePicks(s, 0, DefPf("Lotus Vale"), -1);
    REQUIRE(picks.size() == 1);
    CHECK(LotusSacrificePickCount(s, 0, DefPf("Lotus Vale")) == 1);
    int r = 0, g = 0, b = 0;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const std::string& nm = s.battlefield[static_cast<std::size_t>(i)].card.m_name.str();
        const bool victim = std::find(picks[0].begin(), picks[0].end(), i) != picks[0].end();
        if (victim) { CHECK(nm != "Rakdos Carnarium"); continue; }   // (2) the Karoo is kept
        if (nm == "Mountain" || nm == "Rakdos Carnarium") { ++r; }
        if (nm == "Forest") { ++g; }
        if (nm == "Swamp" || nm == "Rakdos Carnarium") { ++b; }
    }
    CHECK(r >= 1);   // (1)
    CHECK(g >= 1);
    CHECK(b >= 2);
}

TEST_CASE("Blood Sun B13: Lotus Field takes the tapped twin before the untapped one (F-L1)")
{
    // Field (trigger: any land, itself included). Lands: Forest, Swamp (tapped), Swamp, the Field. Every pair leaves
    // the same colour shortfall (a kept Field is ONE any-colour source), so (3) decides: never the untapped Swamp
    // while its tapped twin is still there.
    GameState s = NoSunPf({ "Forest", "Swamp", "Swamp", "Lotus Field" });
    s.battlefield[1].tapped = true;
    LotusArm arm(1);
    const std::vector<std::vector<int>> picks = LotusSacrificePicks(s, 0, DefPf("Lotus Field"), 3);
    REQUIRE(picks.size() == 1);
    const std::vector<int>& v = picks[0];
    // Never the untapped Swamp while its tapped twin is KEPT (sacrificing both Swamps ties on (1)-(3) and is allowed).
    const bool untapped_gone = std::find(v.begin(), v.end(), 2) != v.end();
    const bool tapped_gone   = std::find(v.begin(), v.end(), 1) != v.end();
    CHECK(!(untapped_gone && !tapped_gone));
}

TEST_CASE("Blood Sun B13 mana-first trial retains an existing Lotus over a Karoo")
{
    GameState s = NoSunPf({ "Lotus Vale", "Blooming Marsh", "Rakdos Carnarium", "Golgari Rot Farm" });
    LotusArm arm(1);
    const auto picks = LotusSacrificePicks(s, 0, DefPf("Lotus Vale"), -1);
    REQUIRE(picks.size() == 1);
    const bool lost_lotus = std::find(picks[0].begin(), picks[0].end(), 0) != picks[0].end();
    if (EnvOn("MTG_BLOODSUN_LOTUS_SAC_MANA_FIRST"))
    { CHECK_FALSE(lost_lotus); }
    else
    { CHECK(lost_lotus); }
}

TEST_CASE("Blood Sun Lotus mana-three trial: equal output only when the sacrifice unlocks red")
{
    GameState colour = NoSunPf({ "Golgari Rot Farm", "Blooming Marsh" });
    colour.players[0].hand.push_back(CardPf("Blood Sun", 201));
    colour.players[0].hand.push_back(CardPf("Lotus Vale", 202));
    CHECK(ProvPf().LandPlayOffered(colour, 0, DefPf("Lotus Vale")));

    GameState redundant = NoSunPf({ "Blooming Marsh", "Rakdos Carnarium" });
    redundant.battlefield[1].tapped = true; // enough permanent mana and red, but not this turn's mana
    redundant.players[0].hand.push_back(CardPf("Blood Sun", 201));
    redundant.players[0].hand.push_back(CardPf("Lotus Field", 202));
    CHECK(ProvPf().LandPlayOffered(redundant, 0, DefPf("Lotus Field"))
          == !EnvOn("MTG_BLOODSUN_LOTUS_SAC_MANA3"));
}

TEST_CASE("Blood Sun Lotus mana-three trial: an existing Lotus or two Karoos are never victims")
{
    GameState lotus = NoSunPf({ "Lotus Vale", "Blooming Marsh" });
    lotus.battlefield[0].tapped = true;
    lotus.players[0].hand.push_back(CardPf("Blood Sun", 201));
    lotus.players[0].hand.push_back(CardPf("Lotus Field", 202));
    CHECK(ProvPf().LandPlayOffered(lotus, 0, DefPf("Lotus Field"))
          == !EnvOn("MTG_BLOODSUN_LOTUS_SAC_MANA3"));

    GameState karoos = NoSunPf({ "Golgari Rot Farm", "Rakdos Carnarium" });
    karoos.battlefield[0].tapped = true;
    karoos.battlefield[1].tapped = true;
    karoos.players[0].hand.push_back(CardPf("Blood Sun", 201));
    karoos.players[0].hand.push_back(CardPf("Lotus Field", 202));
    CHECK(ProvPf().LandPlayOffered(karoos, 0, DefPf("Lotus Field"))
          == !EnvOn("MTG_BLOODSUN_LOTUS_SAC_MANA3"));
}

TEST_CASE("Blood Sun Lotus mana-three trial: B13 selects an affordable pair from a mixed board")
{
    GameState s = NoSunPf({ "Golgari Rot Farm", "Golgari Rot Farm", "Blooming Marsh", "Blooming Marsh" });
    s.players[0].hand.push_back(CardPf("Blood Sun", 201));
    s.players[0].hand.push_back(CardPf("Lotus Field", 202));
    const std::vector<std::vector<int>> picks =
        LotusSacrificePicksImpl(s, 0, DefPf("Lotus Field"), -1, /*virtual_self=*/true);
    REQUIRE(picks.size() == 1);
    const std::vector<int> expected{ 2, 3 };
    CHECK(picks[0] == expected);
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Lotus Field")));
}

static bool BsTrialTutorRouteOnPf()
{
    return EnvOn("MTG_BLOODSUN_LOTUS_TUTOR_ROUTE", EnvOn("MTG_BLOODSUN_LOTUS_SAC_MANA3"));
}

TEST_CASE("Blood Sun Lotus mana-three trial: one black source can enable a tutor for Blood Sun")
{
    for (const char* tutor : { "Grim Tutor", "Dimir Machinations" })
    {
        for (const char* lotus : { "Lotus Vale", "Lotus Field" })
        {
            GameState need = NoSunPf({ "Copperline Gorge", "Golgari Rot Farm" });
            need.players[0].hand.push_back(CardPf(tutor, 201));
            need.players[0].hand.push_back(CardPf(lotus, 202));
            need.players[0].library.push_back(CardPf("Blood Sun", 301));
            CHECK(ProvPf().LandPlayOffered(need, 0, DefPf(lotus))
                  == BsTrialTutorRouteOnPf());
            if (BsTrialTutorRouteOnPf() && std::string(lotus) == "Lotus Vale")
            {
                GameState played = need;
                REQUIRE(PlayLandFromHand(played, 1, DefPf(lotus), LandPlayOptions{}));
                const CardDefinition& tutor_def = DefPf(tutor);
                const ManaCost& tutor_cost = tutor_def.params.transmute_cost.has_value()
                    ? *tutor_def.params.transmute_cost : tutor_def.card.m_mana_cost;
                CHECK(TurnSolver::CostPayableExact(played, tutor_cost, false));
                CHECK(TurnSolver::CostPayableExact(played, DefPf("Blood Sun").card.m_mana_cost, false));
            }

            // A normal Swamp drop supplies the second black while retaining red.
            need.players[0].hand.push_back(CardPf("Swamp", 203));
            CHECK_FALSE(ProvPf().LandPlayOffered(need, 0, DefPf(lotus)));
        }

        GameState redundant = NoSunPf({ "Blooming Marsh", "Rakdos Carnarium" });
        redundant.players[0].hand.push_back(CardPf(tutor, 201));
        redundant.players[0].hand.push_back(CardPf("Lotus Vale", 202));
        redundant.players[0].library.push_back(CardPf("Blood Sun", 301));
        CHECK_FALSE(ProvPf().LandPlayOffered(redundant, 0, DefPf("Lotus Vale")));
    }
}

TEST_CASE("Blood Sun Lotus tutor route: Vale can tutor now when a normal drop only fixes next turn")
{
    GameState s = NoSunPf({ "Copperline Gorge", "Golgari Rot Farm", "Forest" });
    s.players[0].hand.push_back(CardPf("Grim Tutor", 201));
    s.players[0].hand.push_back(CardPf("Lotus Vale", 202));
    s.players[0].hand.push_back(CardPf("Blooming Marsh", 203)); // enters tapped with three other lands
    s.players[0].library.push_back(CardPf("Blood Sun", 301));
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Lotus Vale"))
          == BsTrialTutorRouteOnPf());
    s.players[0].hand[1] = CardPf("Lotus Field", 202);
    CHECK_FALSE(ProvPf().LandPlayOffered(s, 0, DefPf("Lotus Field"))); // a tapped Field gains no tempo
}

TEST_CASE("Blood Sun Lotus tutor route: cast a payable tutor before sacrificing its mana")
{
    for (const char* lotus : { "Lotus Field", "Lotus Vale" })
    {
        GameState s = NoSunPf({ "Blooming Marsh", "Golgari Rot Farm" });
        s.players[0].hand.push_back(CardPf("Grim Tutor", 201));
        s.players[0].hand.push_back(CardPf(lotus, 202));
        s.players[0].library.push_back(CardPf("Blood Sun", 301));
        CHECK_FALSE(ProvPf().LandPlayOffered(s, 0, DefPf(lotus)));
        s.players[0].hand[0] = CardPf("Blood Sun", 201); // after casting the tutor
        CHECK(ProvPf().LandPlayOffered(s, 0, DefPf(lotus)));
    }
}

TEST_CASE("Blood Sun Lotus over small land trial: active Sun favors a playable Lotus")
{
    GameState s = BasePf(0, 20);
    s.players[0].hand.push_back(CardPf("Lotus Field", 201));
    s.players[0].hand.push_back(CardPf("Blooming Marsh", 202));
    s.players[0].hand.push_back(CardPf("Graven Cairns", 203));
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Blooming Marsh"))
          == !EnvOn("MTG_BLOODSUN_SUN_LOTUS_OVER_SMALL"));
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Graven Cairns")));
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Lotus Field")));

    s.active_player_index = 1; // Burgeoning put on the opponent's turn
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Blooming Marsh"))
          == !EnvOn("MTG_BLOODSUN_SUN_LOTUS_OVER_SMALL"));
    s.players[0].hand[0].m_is_staged = true;
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Blooming Marsh")));
}

TEST_CASE("Blood Sun Exploration trial: an active Fastbond already provides unlimited land drops")
{
    GameState s = BasePf(0, 20);
    CHECK(ProvPf().OffersCastNow(s, 0, DefPf("Exploration")));
    PutPf(s, "Fastbond", 202);
    CHECK(ProvPf().OffersCastNow(s, 0, DefPf("Exploration"))
          == !EnvOn("MTG_BLOODSUN_SKIP_EXPLORATION_WITH_FASTBOND"));
    CHECK(ProvPf().OffersCastNow(s, 0, DefPf("Time Warp")));
}

TEST_CASE("Blood Sun City trial: a held City covers simple land colours under Sun")
{
    GameState s = BasePf(0, 20);
    s.players[0].hand.push_back(CardPf("City of Brass", 201));
    for (const char* small : { "Blooming Marsh", "Copperline Gorge", "Overgrown Tomb" })
    {
        CHECK(ProvPf().LandPlayOffered(s, 0, DefPf(small))
              == !EnvOn("MTG_BLOODSUN_SUN_CITY_OVER_SMALL"));
    }
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("City of Brass")));
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Graven Cairns")));
    s.players[0].hand[0].m_is_staged = true;
    CHECK(ProvPf().LandPlayOffered(s, 0, DefPf("Blooming Marsh")));
}

TEST_CASE("Blood Sun Grim trial: Scorched Ruins waits for Blood Sun access")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Swamp" });
    s.players[0].hand.push_back(CardPf("Grim Tutor", 201));
    s.players[0].library.push_back(CardPf("Scorched Ruins", 301));
    s.players[0].library.push_back(CardPf("Blood Sun", 302));
    s.players[0].library.push_back(CardPf("Lotus Vale", 303));
    s.players[0].library.push_back(CardPf("Lotus Field", 304));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Scorched Ruins")
          == !(EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_RUINS")
               || EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_BIG_LANDS")));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Lotus Vale")
          == !EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_BIG_LANDS"));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Lotus Field")
          == !EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_BIG_LANDS"));
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 203));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Scorched Ruins")
          == (EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_RUINS_REV_GUARD")
              || !(EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_RUINS")
                   || EnvOn("MTG_BLOODSUN_GRIM_NO_PRE_SUN_BIG_LANDS"))));
    s.players[0].hand.pop_back();
    s.players[0].hand.push_back(CardPf("Blood Sun", 202));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Scorched Ruins"));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params), "Lotus Vale"));
}

TEST_CASE("Blood Sun setup trials: missing Sun target and visible setup enter the front")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Mountain", "Swamp", "Swamp", "Swamp" });
    s.players[0].hand.push_back(CardPf("Grim Tutor", 201));
    s.players[0].library.push_back(CardPf("Blood Sun", 301));
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 302));
    const auto targets = ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params);
    CHECK(HasPf(targets, "Blood Sun"));
    CHECK(HasPf(targets, "Diabolic Revelation")
          == !EnvOn("MTG_BLOODSUN_GRIM_MISSING_SUN_FIRST"));

    Action grim = CastPf("Grim Tutor");
    grim.tutor_target = InternedName("Blood Sun");
    CHECK(ProvPf().PlanMoveOrderFront(s, { grim }, { 0 }, false)
          == EnvOn("MTG_BLOODSUN_SUN_SETUP_FRONT"));
    Action sun = CastPf("Blood Sun");
    CHECK(ProvPf().PlanMoveOrderFront(s, { sun }, { 0 }, false)
          == EnvOn("MTG_BLOODSUN_SUN_SETUP_FRONT"));
}

TEST_CASE("Blood Sun paired tutors: Machinations secures missing Sun before Grim")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Mountain", "Swamp", "Swamp", "Swamp" });
    s.players[0].hand.push_back(CardPf("Dimir Machinations", 201));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 202));
    s.players[0].library.push_back(CardPf("Blood Sun", 301));
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 302));
    const CardParams& mp = DefPf("Dimir Machinations").params;
    const CardParams& gp = DefPf("Grim Tutor").params;
    const bool paired = EnvOn("MTG_BLOODSUN_MACH_GRIM_PAIR_SUN_ONLY");
    const auto mach = ProvPf().TutorCandidates(s, 0, mp);
    const auto grim = ProvPf().TutorCandidates(s, 0, gp);
    CHECK(HasPf(mach, "Blood Sun"));
    if (paired)
    {
        CHECK(mach.size() == 1);
        CHECK(HasPf(grim, "Diabolic Revelation"));
        Action fetch = CastPf("Dimir Machinations", "Blood Sun");
        fetch.kind = Action::Kind::Channel;
        CHECK(ProvPf().PlanMoveOrderFront(s, { fetch, CastPf("Blood Sun") }, { 0, 1 }, false));
        CHECK_FALSE(ProvPf().PlanMoveOrderFront(s, { fetch }, { 0 }, false));
        GameState low_mana = s;
        low_mana.battlefield.resize(3);
        CHECK(ProvPf().PlanMoveOrderFront(low_mana, { fetch }, { 0 }, false));
        const std::vector<Action> grim_only = { CastPf("Grim Tutor", "Diabolic Revelation") };
        const std::vector<Action> fetch_then_grim = { fetch, grim_only[0] };
        const std::vector<Action> grim_then_fetch = { grim_only[0], fetch };
        const std::vector<Action> fetch_then_sun = { fetch, CastPf("Blood Sun") };
        const std::string no_land;
        const std::vector<DecisionProvider::PlanView> plans = {
            { &grim_only, &no_land }, { &fetch_then_grim, &no_land },
            { &grim_then_fetch, &no_land }, { &fetch_then_sun, &no_land }
        };
        CHECK(ProvPf().PlanListFilterLive(s));
        std::vector<char> admit(plans.size(), 1);
        ProvPf().PlanListAdmit(s, plans, admit);
        const std::vector<char> expected = { 0, 1, 0, 1 };
        CHECK(admit == expected);
    }
    s.players[0].hand.push_back(CardPf("Blood Sun", 203));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, gp), "Diabolic Revelation"));
    s.players[0].hand.pop_back();
    s.players[0].library = Library{};
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 302));
    CHECK_FALSE(ProvPf().PlanListFilterLive(s));
    CHECK(HasPf(ProvPf().TutorCandidates(s, 0, gp), "Diabolic Revelation"));
}

TEST_CASE("Blood Sun held-Sun trial: cast a payable Sun before another setup spell")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Mountain" });
    s.players[0].hand.push_back(CardPf("Blood Sun", 201));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 202));
    s.players[0].library.push_back(CardPf("Diabolic Revelation", 301));
    const std::vector<Action> sun = { CastPf("Blood Sun") };
    const std::vector<Action> grim = { CastPf("Grim Tutor", "Diabolic Revelation") };
    const std::vector<Action> both = { sun[0], grim[0] };
    const std::string no_land;
    const std::vector<DecisionProvider::PlanView> plans = {
        { &sun, &no_land }, { &grim, &no_land }, { &both, &no_land }
    };
    const bool trial = EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_NOW");
    const bool narrow = EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_PAIR_CONTINUATION");
    const bool root_held = EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_ROOT_HELD");
    CHECK(ProvPf().PlanListFilterLive(s) == (trial && !narrow && !root_held));
    std::vector<char> admit(plans.size(), 1);
    ProvPf().PlanListAdmit(s, plans, admit);
    const std::vector<char> expected = (trial && !narrow && !root_held) ? std::vector<char>{ 1, 0, 1 }
                                                                        : std::vector<char>{ 1, 1, 1 };
    CHECK(admit == expected);
    s.players[0].hand.push_back(CardPf("Dimir Machinations", 203));
    s.players[0].graveyard.push_back(s.players[0].hand.back());
    s.players[0].hand.pop_back();
    CHECK(ProvPf().PlanListFilterLive(s) == (trial && !root_held));
    s.battlefield[2].tapped = true;
    CHECK_FALSE(ProvPf().PlanListFilterLive(s));
    GameState lethal = NoSunPf({ "City of Brass", "Swamp", "Swamp" });
    lethal.players[0].life = 1;
    lethal.players[0].hand.push_back(CardPf("Blood Sun", 401));
    lethal.players[0].hand.push_back(CardPf("Grim Tutor", 402));
    lethal.players[0].graveyard.push_back(CardPf("Dimir Machinations", 403));
    CHECK_FALSE(ProvPf().PlanListFilterLive(lethal)); // paying with City would kill us
}

TEST_CASE("Blood Sun held-Sun trial: keep a same-turn Grim mana-land route")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Swamp", "Swamp", "Swamp", "Mountain" });
    s.players[0].hand.push_back(CardPf("Blood Sun", 201));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 202));
    s.players[0].library.push_back(CardPf("Scorched Ruins", 301));
    s.players[0].library.push_back(CardPf("Time Warp", 302));
    const std::vector<Action> sun = { CastPf("Blood Sun") };
    const std::vector<Action> ruins = { CastPf("Grim Tutor", "Scorched Ruins") };
    const std::vector<Action> warp = { CastPf("Grim Tutor", "Time Warp") };
    const std::string no_land;
    const std::vector<DecisionProvider::PlanView> plans = {
        { &sun, &no_land }, { &ruins, &no_land }, { &warp, &no_land }
    };
    std::vector<char> admit(plans.size(), 1);
    ProvPf().PlanListAdmit(s, plans, admit);
    const bool restriction = EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_NOW")
        && !EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_PAIR_CONTINUATION")
        && !EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_ROOT_HELD");
    const bool route = EnvOn("MTG_BLOODSUN_HELD_SUN_TUTOR_THEN_SUN")
        || EnvOn("MTG_BLOODSUN_HELD_SUN_MISSING_BIG_TUTOR");
    CHECK(admit == (restriction ? std::vector<char>{ 1, static_cast<char>(route), 0 }
                                : std::vector<char>{ 1, 1, 1 }));
    s.battlefield.erase(s.battlefield.begin()); // five mana, retaining red, cannot pay both spells
    admit.assign(plans.size(), 1);
    ProvPf().PlanListAdmit(s, plans, admit);
    CHECK(admit == (restriction ? std::vector<char>{ 1, static_cast<char>(EnvOn("MTG_BLOODSUN_HELD_SUN_MISSING_BIG_TUTOR")), 0 }
                                : std::vector<char>{ 1, 1, 1 }));
    s.players[0].hand.push_back(CardPf("Lotus Vale", 203));
    admit.assign(plans.size(), 1);
    ProvPf().PlanListAdmit(s, plans, admit);
    CHECK(admit == (restriction ? std::vector<char>{ 1, 0, 0 }
                                : std::vector<char>{ 1, 1, 1 }));
}

TEST_CASE("Blood Sun bounceland setup keeps the source needed by Graven Cairns")
{
    const std::vector<Action> empty;
    const std::string rot = "Golgari Rot Farm", carn = "Rakdos Carnarium";
    const std::vector<DecisionProvider::PlanView> plans = { { &empty, &rot }, { &empty, &carn } };
    const bool pre = EnvOn("MTG_BLOODSUN_PRESUN_ONE_LAND_BOUNCE_PREF", true);
    for (const std::string& sole : { "City of Brass", "Graven Cairns" })
    {
        GameState s = NoSunPf({ sole });
        s.turn_number = 2;
        s.battlefield[0].tapped = true;
        PutPf(s, "Exploration", 101);
        s.players[0].hand.push_back(CardPf(rot, 201));
        s.players[0].hand.push_back(CardPf(carn, 202));
        std::vector<char> admit(2, 1);
        ProvPf().PlanListAdmit(s, plans, admit);
        CHECK(admit == (pre ? (sole == "Graven Cairns" ? std::vector<char>{ 1, 0 }
                                                     : std::vector<char>{ 0, 1 })
                            : std::vector<char>{ 1, 1 }));
        // A preference cannot discard the only admitted land plan.
        admit = sole == "Graven Cairns" ? std::vector<char>{ 0, 1 }
                                           : std::vector<char>{ 1, 0 };
        ProvPf().PlanListAdmit(s, plans, admit);
        CHECK(admit == (sole == "Graven Cairns" ? std::vector<char>{ 0, 1 }
                                                : std::vector<char>{ 1, 0 }));
        if (sole == "Graven Cairns")
        {
            s.players[0].hand.push_back(CardPf("Blooming Marsh", 203));
            admit.assign(2, 1);
            ProvPf().PlanListAdmit(s, plans, admit);
            CHECK(admit == (pre ? std::vector<char>{ 0, 1 } : std::vector<char>{ 1, 1 }));
        }
    }
    GameState sun = BasePf(1, 20);
    sun.players[0].hand.push_back(CardPf(rot, 301));
    sun.players[0].hand.push_back(CardPf(carn, 302));
    std::vector<char> admit(2, 1);
    ProvPf().PlanListAdmit(sun, plans, admit);
    CHECK(admit == (EnvOn("MTG_BLOODSUN_ACTIVE_SUN_PREFER_ROTFARM", true)
                    ? std::vector<char>{ 1, 0 } : std::vector<char>{ 1, 1 }));
    admit = { 0, 1 };
    ProvPf().PlanListAdmit(sun, plans, admit);
    CHECK(admit == std::vector<char>{ 0, 1 });
    const std::vector<Action> warp = { CastPf("Time Warp") };
    const std::vector<DecisionProvider::PlanView> spell_plans = {
        { &empty, &rot }, { &warp, &carn }
    };
    admit = { 1, 1 };
    ProvPf().PlanListAdmit(sun, spell_plans, admit);
    CHECK(admit == std::vector<char>{ 1, 1 });
}

TEST_CASE("Blood Sun held-Sun trial: held lands and Emrakul justify a Fastbond tutor")
{
    GameState s = NoSunPf({ "Swamp", "Swamp", "Mountain" });
    s.players[0].hand.push_back(CardPf("Blood Sun", 201));
    s.players[0].hand.push_back(CardPf("Grim Tutor", 202));
    s.players[0].hand.push_back(CardPf("Scorched Ruins", 203));
    s.players[0].hand.push_back(CardPf("Golgari Rot Farm", 204));
    s.players[0].hand.push_back(CardPf("Emrakul, the Aeons Torn", 205));
    s.players[0].library.push_back(CardPf("Fastbond", 301));
    const std::vector<Action> fastbond = { CastPf("Grim Tutor", "Fastbond") };
    const std::string no_land;
    const std::vector<DecisionProvider::PlanView> plans = { { &fastbond, &no_land } };
    std::vector<char> admit(1, 1);
    ProvPf().PlanListAdmit(s, plans, admit);
    const bool restriction = EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_NOW")
        && !EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_PAIR_CONTINUATION")
        && !EnvOn("MTG_BLOODSUN_CAST_HELD_SUN_ROOT_HELD");
    CHECK(admit == std::vector<char>{ static_cast<char>(!restriction
        || EnvOn("MTG_BLOODSUN_HELD_SUN_FASTBOND_TUTOR")) });
    s.players[0].hand.pop_back(); // no Emrakul route
    admit.assign(1, 1);
    ProvPf().PlanListAdmit(s, plans, admit);
    CHECK(admit == std::vector<char>{ static_cast<char>(!restriction) });
}

// ---- Blood Sun perf part 3: the cast-trigger target fan held lazily (MTG_BLOODSUN_LAZY_CTT) -------------------------
// The lever's whole claim is an IDENTITY of the candidate list: the scorer, indexing the lazy view, reads exactly the
// plans the eager axes build, in the same order. So each case builds one node's base plans, runs the axes eagerly
// (SubdecisionAxesForTest) and lazily (LazySubdecisionAxesViewForTest, as SolveWithLookahead requests the list), and
// compares every index with Plan::operator== (every member).
namespace
{
GameState UlamogBoardPf()
{
    GameState s = BasePf(3, 20);
    s.deck_has_cast_target_trigger = true;
    // GameState's deck_has_dredge DEFAULTS TO TRUE (a missing stamp must not lose the axis); the runner clears it for
    // a deck with no dredger (GoldFishRunner: garth || dredge), Blood Sun included. Left set, the dredge axis
    // materialises every lazy layout (it replays each plan), which is the eager list again: correct, but the lazy
    // count below would read 0 for a reason real Blood Sun play never meets.
    s.deck_has_dredge = false;
    PutPf(s, "Forest", 200);
    PutPf(s, "Island", 201);
    PutPf(s, "Mountain", 202);
    return s;
}
std::vector<TurnSolver::Plan> UlamogPlansPf()
{
    std::vector<TurnSolver::Plan> plans(3);
    plans[0].actions = { CastPf("Ulamog, the Ceaseless Hunger") };
    plans[0].value   = 900;
    plans[1].actions = {};                                   // the pass: no Ulamog, no fan
    plans[1].value   = 10;
    plans[2].actions = { CastPf("Ulamog, the Ceaseless Hunger"), CastPf("Time Warp") };
    plans[2].value   = 950;
    for (TurnSolver::Plan& p : plans) { p.land_decided = true; }
    return plans;
}
void CheckSameListPf(const std::vector<TurnSolver::Plan>& eager, const std::vector<TurnSolver::Plan>& lazy)
{
    REQUIRE(eager.size() == lazy.size());
    for (std::size_t i = 0; i < eager.size(); ++i) { CHECK_MESSAGE(eager[i] == lazy[i], "index ", i); }
}
}   // namespace

TEST_CASE("Blood Sun lazy cast-trigger fan: the lazy view is the eager list, index for index (no inherited pin)")
{
    const GameState s = UlamogBoardPf();
    const std::vector<TurnSolver::Plan> eager = TurnSolver::SubdecisionAxesForTest(s, true, UlamogPlansPf());
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, true, UlamogPlansPf(), lazy_n);
    // Both Ulamog plans fanned: the list holds clones beyond the three base plans...
    std::size_t clones = 0;
    for (const TurnSolver::Plan& p : eager) { clones += p.cast_trigger_target_choice >= 0 ? 1 : 0; }
    REQUIRE(clones > 2);
    // ...and with the lever on (the default) every one of them was held lazily, none built by the axes.
    CHECK(lazy_n == (BloodSunProvider().LazyCastTriggerTargetFan() ? clones : 0));
    CheckSameListPf(eager, lazy);
}

TEST_CASE("Blood Sun lazy cast-trigger fan: an inherited pin is skipped exactly as the eager ranks skip it")
{
    const GameState s = UlamogBoardPf();
    const ScriptedCastTriggerTarget pin(2, s.TurnSeq());   // a main-1 pin standing when this list is built
    const std::vector<TurnSolver::Plan> eager = TurnSolver::SubdecisionAxesForTest(s, true, UlamogPlansPf());
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, true, UlamogPlansPf(), lazy_n);
    CheckSameListPf(eager, lazy);
    bool saw0 = false, saw2 = false;
    for (const TurnSolver::Plan& p : lazy)
    {
        saw0 = saw0 || p.cast_trigger_target_choice == 0;
        saw2 = saw2 || p.cast_trigger_target_choice == 2;
    }
    CHECK(saw0);    // rank 0 is a variant now (the inherited pin is the base's)...
    CHECK(!saw2);   // ...and the inherited rank is not repeated
}

TEST_CASE("Blood Sun lazy cast-trigger fan: another deck's provider keeps the eager fan (byte-identical by construction)")
{
    GameState s = UlamogBoardPf();
    s.m_provider = nullptr;   // the generic provider: LazyCastTriggerTargetFan() == false
    const std::vector<TurnSolver::Plan> eager = TurnSolver::SubdecisionAxesForTest(s, true, UlamogPlansPf());
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, true, UlamogPlansPf(), lazy_n);
    CHECK(lazy_n == 0);
    CheckSameListPf(eager, lazy);
}

// ---- Blood Sun perf part 6: the Grim prune's three AMENDMENT ARMS (DEFAULT OFF; the USER's call). Fixtures are the
// boards of the four d8 b0 games the prune lost (gi 7 / 277 DROP, gi 141 BOARD, gi 431 TWNEXT).
namespace
{
struct GrimAmend
{
    GrimAmend(int drop, int board, int tw)
    {
        heurarm::t_arm[heurarm::BLOODSUN_USER_PRUNE]      = 1;
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_PRUNE]      = 1;
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_REV_GATE]   = 0;
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_LAND_DROP]  = static_cast<std::int8_t>(drop);
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_LAND_BOARD] = static_cast<std::int8_t>(board);
        heurarm::t_arm[heurarm::BLOODSUN_GRIM_TW_ANY]     = static_cast<std::int8_t>(tw);
    }
    ~GrimAmend()
    {
        for (int k : { heurarm::BLOODSUN_USER_PRUNE, heurarm::BLOODSUN_GRIM_PRUNE, heurarm::BLOODSUN_GRIM_REV_GATE,
                       heurarm::BLOODSUN_GRIM_LAND_DROP, heurarm::BLOODSUN_GRIM_LAND_BOARD, heurarm::BLOODSUN_GRIM_TW_ANY })
        { heurarm::t_arm[k] = -1; }
    }
};
// Blood Sun out, `swamps` untapped Swamps, Grim Tutor in hand, a library holding every B3 target Grim can name here.
GameState GrimBoardPf(int swamps)
{
    GameState s = BasePf(swamps, 20);
    s.players[0].hand.push_back(CardPf("Grim Tutor", 40));
    for (const char* n : { "Diabolic Revelation", "Time Warp", "Scorched Ruins", "Lotus Vale" })
    { s.players[0].library.push_back(CardPf(n, 500 + static_cast<int>(s.players[0].library.size()))); }
    s.players[0].hand.push_back(CardPf("Diabolic Revelation", 41));   // Revelation not missing
    return s;
}
std::vector<std::string> GrimTargetsPf(const GameState& s)
{
    return ProvPf().TutorCandidates(s, 0, DefPf("Grim Tutor").params);
}
}   // namespace

TEST_CASE("Blood Sun Grim amendment DROP: a big land at 7+ mana only while a land play is open this turn")
{
    // gi 277 / gi 7: 7+ land mana, no land in hand, the drop (or Fastbond's) still open.
    GameState s = GrimBoardPf(7);
    {
        GrimAmend a(0, 0, 0);   // the B12 list: 7 mana closes the big lands
        CHECK_FALSE(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    }
    GrimAmend a(1, 0, 0);
    CHECK(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    CHECK(HasPf(GrimTargetsPf(s), "Lotus Vale"));
    s.players[0].lands_played_this_turn = 1;   // the drop is used: closed again
    CHECK_FALSE(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    s.players[0].bonus_land_drops_this_turn = 1;   // Exploration's (or Fastbond's) extra drop: open
    CHECK(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    s.active_player_index = 1;   // not our turn: no land play of ours this turn
    CHECK_FALSE(BloodSunGrimTargetAdmitted(s, 0, DefPf("Scorched Ruins")));
}

TEST_CASE("Blood Sun Grim amendment BOARD: the 7-mana test counts battlefield lands only")
{
    // gi 141: Blood Sun out, 6 mana of lands on the battlefield (3 Swamps + Lotus Vale), Golgari Rot Farm (2) in hand.
    GameState s = GrimBoardPf(3);
    PutPf(s, "Lotus Vale", 120);
    s.players[0].hand.push_back(CardPf("Golgari Rot Farm", 42));
    s.players[0].lands_played_this_turn = 2;
    s.players[0].bonus_land_drops_this_turn = 1;   // both drops used
    {
        GrimAmend a(0, 0, 0);   // 6 + the Karoo's 2 = 8 >= 7: closed
        CHECK_FALSE(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    }
    {
        GrimAmend a(1, 0, 0);   // DROP alone: no drop is open, still closed
        CHECK_FALSE(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    }
    GrimAmend a(0, 1, 0);
    CHECK(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
    PutPf(s, "Swamp", 121);   // 7 on the battlefield: closed under BOARD too
    CHECK_FALSE(HasPf(GrimTargetsPf(s), "Scorched Ruins"));
}

TEST_CASE("Blood Sun Grim amendment TWNEXT: Time Warp whenever none is in hand")
{
    // gi 431: 4 lands, no blue -- Grim + Time Warp is not castable this turn, so B12 drops Time Warp.
    GameState s = GrimBoardPf(4);
    {
        GrimAmend a(0, 0, 0);
        CHECK_FALSE(HasPf(GrimTargetsPf(s), "Time Warp"));
    }
    GrimAmend a(0, 0, 1);
    CHECK(HasPf(GrimTargetsPf(s), "Time Warp"));
    s.players[0].hand.push_back(CardPf("Time Warp", 43));   // one in hand already: not a target
    CHECK_FALSE(HasPf(GrimTargetsPf(s), "Time Warp"));
}

TEST_CASE("Blood Sun Grim amendments are inert while MTG_BLOODSUN_GRIM_PRUNE is off")
{
    GameState s = GrimBoardPf(7);
    GrimAmend a(1, 1, 1);
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_PRUNE] = 0;   // the B3 list: every big land and Time Warp, as before
    const std::vector<std::string> t = GrimTargetsPf(s);
    CHECK(HasPf(t, "Scorched Ruins"));
    CHECK(HasPf(t, "Time Warp"));
}

TEST_CASE("Blood Sun Grim amendment LATE: amendment-only targets rank after the base B12 targets, none refused")
{
    GameState s = GrimBoardPf(7);
    s.players[0].hand.pop_back();   // no Revelation in hand: Revelation is a base B12 target
    GrimAmend a(1, 0, 0);
    {
        const std::vector<std::string> t = GrimTargetsPf(s);
        REQUIRE(!t.empty());
        CHECK(t.front() != "Diabolic Revelation");   // BloodSunRole: the big lands first
        CHECK(HasPf(t, "Scorched Ruins"));
    }
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_AMEND_LATE] = 1;
    const std::vector<std::string> t = GrimTargetsPf(s);
    heurarm::t_arm[heurarm::BLOODSUN_GRIM_AMEND_LATE] = -1;
    REQUIRE(!t.empty());
    CHECK(t.front() == "Diabolic Revelation");   // the base target first, the DROP-only lands after it
    CHECK(HasPf(t, "Scorched Ruins"));
    CHECK(HasPf(t, "Lotus Vale"));
}
