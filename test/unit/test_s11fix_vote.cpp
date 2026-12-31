// s11fix-vote (logs/duel/s11fix-vote.md): the NC-K vote's no-win worlds' top proposals (item 1, MTG_NCK_NOWIN_TOPS), the
// idle pass yielding to an equal play (item 3a, MTG_NCK_IDLE_YIELDS) with its hold hints (duel/HoldHints.h) and its
// escalation trigger (MTG_NCK_ADAPT_SUSPECT), survival against a lone win (item 2, MTG_NCK_ALIVE_LAMBDA), and the early
// land-drop prune's premise (item 3b, duel/DuelBase.h duelland).
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelBase.h"
#include "ai/duel/HoldHints.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
constexpr int kMax = 15;
constexpr int kNw = kMax + 1;
void VLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card VCard(const std::string& name, int number)
{
    VLoad();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
Action VCast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
GameState VState(const std::vector<std::string>& bf, const std::vector<std::string>& hand, int opp_life = 20)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 1;
    s.players[0].life = 20;
    s.players[1].life = opp_life;
    int num = 100;
    for (const std::string& n : bf)
    {
        Permanent p;
        p.card = VCard(n, num++);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    for (const std::string& n : hand) { s.players[0].hand.push_back(VCard(n, num++)); }
    return s;
}
}   // namespace

TEST_CASE("s11fix-vote item 1: the top-option capture keeps the LAST pass's FIRST option, scoped and nestable")
{
    TurnSolver::Plan a, b, c;
    a.value = 1; b.value = 2; c.value = 3;
    nck::RootTopOffer(a);   // nothing armed: a no-op
    nck::RootTopCapture cap;
    {
        nck::RootTopScope sc(&cap);
        nck::RootTopPassStart();
        nck::RootTopOffer(a);
        nck::RootTopOffer(b);   // the pass's second option: ignored
        CHECK(cap.plan.value == 1);
        nck::RootTopPassStart();   // a deeper pass: its first option replaces
        nck::RootTopOffer(c);
        CHECK(cap.plan.value == 3);
        nck::RootTopPassStart();   // a pass that scores nothing keeps the previous pass's option
        CHECK(cap.plan.value == 3);
        CHECK(cap.n == 2);
        nck::RootTopCapture inner;
        {
            nck::RootTopScope si(&inner);
            nck::RootTopOffer(b);
        }
        CHECK(inner.plan.value == 2);
        CHECK(nck::t_root_top == &cap);   // restored
    }
    CHECK(nck::t_root_top == nullptr);
}

TEST_CASE("s11fix-vote item 3a: consistent direction from the futures")
{
    // S11__Cyclone__Stompy__01 seq 4: land T4/T14/T9, pass T7/T5/T8 (3 worlds each) -- the land is better in world 3.
    const std::vector<int> land = { kNw, kNw, kNw, 4, 14, kNw, 9, kNw };
    const std::vector<int> pass = { kNw, kNw, kNw, 7, 5, kNw, 8, kNw };
    CHECK_FALSE(nck::IdleConsistent(pass, land, kMax));
    // The pass better in two worlds and the play better in none: consistent.
    const std::vector<int> p2 = { kNw, 5, kNw, 6, kNw, kNw, kNw, kNw };
    const std::vector<int> l2 = { kNw, 7, kNw, 8, kNw, kNw, kNw, kNw };
    CHECK(nck::IdleConsistent(p2, l2, kMax));
    // One world only: not consistent.
    const std::vector<int> l3 = { kNw, 7, kNw, 6, kNw, kNw, kNw, kNw };
    CHECK_FALSE(nck::IdleConsistent(p2, l3, kMax));
    // No-win everywhere: survival decides per world (alive after the forecast turn `now` = 3).
    const std::vector<int> nw(8, kNw);
    const std::vector<int> ps = { kNw, kNw, 9, 9, 9, 9, 9, 9 };
    const std::vector<int> ls = { 3, 3, 9, 9, 9, 9, 9, 9 };   // the play dies next turn in worlds 0-1
    CHECK(nck::IdleConsistent(nw, nw, kMax, ps, ls, 3));
    CHECK_FALSE(nck::IdleConsistent(nw, nw, kMax, ls, ps, 3));
    CHECK_FALSE(nck::IdleConsistent(nw, nw, kMax));   // no survival data: no evidence
}

TEST_CASE("s11fix-vote item 3a: the idle pass yields to an equal-wins play unless a reason holds")
{
    const std::vector<std::vector<int>> v = {
        { kNw, kNw, kNw, 7, 5, kNw, 8, kNw },    // 0: the pass (leader on the summed win turn)
        { kNw, kNw, kNw, 4, 14, kNw, 9, kNw },   // 1: the land
        { kNw, kNw, kNw, kNw, 5, kNw, 8, kNw },  // 2: fewer wins
    };
    const std::vector<char> keep(3, 1), isp = { 1, 0, 0 }, none(3, 0);
    const std::vector<unsigned> nohold(3, 0);
    CHECK(nck::Leader(v, keep, kMax) == 0);
    CHECK(nck::IdleRival(v, 0, keep, isp, nohold, none, kMax) == 1);
    CHECK(nck::IdleRival(v, 1, keep, isp, nohold, none, kMax) == -1);   // the leader is not the pass
    const std::vector<unsigned> hold = { 0, holdhint::kInstantAnswer, 0 };
    CHECK(nck::IdleRival(v, 0, keep, isp, hold, none, kMax) == -1);      // a hold hint keeps the pass
    const std::vector<char> useless = { 0, 1, 0 };
    CHECK(nck::IdleRival(v, 0, keep, isp, nohold, useless, kMax) == -1); // useless or worse
    // Consistent evidence for the pass keeps it.
    const std::vector<std::vector<int>> w = { { 5, 6, kNw, kNw }, { 7, 8, kNw, kNw } };
    CHECK(nck::IdleRival(w, 0, { 1, 1 }, { 1, 0 }, { 0, 0 }, { 0, 0 }, kMax) == -1);
    CHECK(nck::IdleYieldsOn());   // DEFAULT ON (USER-ruled)
    CHECK_FALSE(nck::AdaptSuspectOn());   // DEFAULT OFF
}

TEST_CASE("s11fix-vote item 2: wins + lambda x alive, measured only where it can reach the leader")
{
    // S11__MBurn__EE__01 seq 47's shape: Opalescence wins one world and dies next turn in the other seven; Parallax Wave
    // wins none and is alive everywhere.
    const std::vector<std::vector<int>> v = { { kNw, kNw, kNw, kNw, 7, kNw, kNw, kNw }, std::vector<int>(8, kNw) };
    const std::vector<std::vector<int>> surv = { { 4, 4, 4, 4, kNw, 4, 4, 4 }, std::vector<int>(8, kNw) };
    const std::vector<int> order = { 0, 1 };
    CHECK(nck::PickAliveLambda(v, kMax, surv, 4, 0.5, order) == 1);
    CHECK(nck::PickAliveLambda(v, kMax, surv, 4, 0.0, order) == 0);   // lambda 0 = wins first
    const nck::Agg lead = nck::Aggregate(v[0], kMax);
    CHECK(nck::AliveLambdaReach(nck::Aggregate(v[1], kMax), lead, 8, 0.5));
    CHECK_FALSE(nck::AliveLambdaReach(nck::Aggregate(v[1], kMax), nck::Aggregate({ 3, 3, 3, 3, 3, kNw, kNw, kNw }, kMax), 8, 0.5));
    CHECK_FALSE(nck::AliveLambdaOn());   // DEFAULT OFF (a USER design decision)
}

TEST_CASE("s11fix-vote item 3a: the hold hints")
{
    // A land-only play takes no hint.
    TurnSolver::Plan land;
    land.land_decided = true;
    land.land_to_play = "Mountain";
    CHECK(holdhint::For(VState({}, { "Mountain", "Mountain", "Remand" }), land, nullptr) == 0u);
    // ...except the landfall hold: Searing Blaze in hand and this is the only land.
    CHECK(holdhint::For(VState({}, { "Mountain", "Searing Blaze" }), land, nullptr) == holdhint::kLandfallHold);
    // Mana spent while Remand (an instant-speed counter) stays in hand.
    TurnSolver::Plan cast;
    cast.actions.push_back(VCast("Brainstorm"));
    CHECK((holdhint::For(VState({ "Island", "Island" }, { "Brainstorm", "Remand" }), cast, nullptr) & holdhint::kInstantAnswer) != 0u);
    CHECK((holdhint::For(VState({ "Island", "Island" }, { "Brainstorm", "Ponder" }), cast, nullptr) & holdhint::kInstantAnswer) == 0u);
    // Searing Blaze cast with no landfall while a land is in hand.
    TurnSolver::Plan blaze;
    blaze.actions.push_back(VCast("Searing Blaze"));
    CHECK((holdhint::For(VState({ "Mountain", "Mountain" }, { "Searing Blaze", "Mountain" }), blaze, nullptr)
           & holdhint::kLandfallBurn) != 0u);
}

TEST_CASE("s11fix-vote item 3b: the early land-drop premise (three thresholds)")
{
    const duelland::Thresholds t{ 3, 5 };
    // 1 land out, a land in hand, no drop yet: forced.
    CHECK(duelland::Premise(VState({ "Island" }, { "Mountain", "Brainstorm" }), t, false) == 1);
    // Between always and ideal: forced unless a punisher, then searched.
    const GameState mid = VState({ "Island", "Island", "Mountain" }, { "Mountain" });
    CHECK(duelland::Premise(mid, t, false) == 1);
    CHECK(duelland::Premise(mid, t, true) == 2);
    // At ideal: hold freely.
    CHECK(duelland::Premise(VState({ "Island", "Island", "Mountain", "Island", "Island" }, { "Mountain" }), t, false) == 0);
    // No land in hand / drop made / the landfall hold: not applicable.
    CHECK(duelland::Premise(VState({ "Island" }, { "Brainstorm" }), t, false) == 0);
    GameState made = VState({ "Island" }, { "Mountain" });
    made.players[0].lands_played_this_turn = 1;
    CHECK(duelland::Premise(made, t, false) == 0);
    CHECK(duelland::Premise(VState({ "Mountain" }, { "Mountain", "Searing Blaze" }), t, false) == 0);
    // The default punisher hook: none of the small set's cards; the known control cards read "unknown -> search".
    CHECK(duelland::DefaultPunisher("Spreading Seas") == duelland::Punish::None);
    CHECK(duelland::DefaultPunisher("Price of Progress") == duelland::Punish::None);
    CHECK(duelland::DefaultPunisher("Land Tax") == duelland::Punish::Unknown);
    CHECK_FALSE(duelland::EarlyLandOn());   // DEFAULT OFF until its A/B
}

// ---- s11fix-vote2 item A: the land-swap twin's pure pieces (NcK.h LandSwapGroup / LandSwapOrder) ---------------------
TEST_CASE("s11fix-vote2 item A: the land-swap group names the mana-base choice and nothing else")
{
    TurnSolver::Plan fetch_cracked;
    fetch_cracked.land_decided = true;
    fetch_cracked.land_to_play = "Wooded Foothills";
    Action crack;
    crack.kind = Action::Kind::ActivatePermAbility;
    crack.ability_mode = Action::AbilityMode::SacLandSearch;
    crack.card_name = InternedName("Wooded Foothills");
    fetch_cracked.actions = { crack, VCast("Enchantress's Presence"), VCast("Utopia Sprawl") };
    TurnSolver::Plan fetch_held = fetch_cracked;
    fetch_held.actions = { VCast("Enchantress's Presence"), VCast("Utopia Sprawl") };
    TurnSolver::Plan forest = fetch_held;
    forest.land_to_play = "Forest";
    TurnSolver::Plan forest_other_casts = forest;
    forest_other_casts.actions = { VCast("Oblivion Ring") };
    // The casts are not part of the group (the SpellsKey decides twin-ness); the land, the crack and the entry mode are.
    CHECK(nck::LandSwapGroup(forest) == nck::LandSwapGroup(forest_other_casts));
    CHECK(nck::LandSwapGroup(fetch_cracked) != nck::LandSwapGroup(fetch_held));
    CHECK(nck::LandSwapGroup(fetch_held) != nck::LandSwapGroup(forest));
    TurnSolver::Plan tg_paid = forest;
    tg_paid.land_to_play = "Temple Garden";
    tg_paid.rad_mode = 1;
    TurnSolver::Plan tg_tapped = tg_paid;
    tg_tapped.rad_mode = 0;
    CHECK(nck::LandSwapGroup(tg_paid) != nck::LandSwapGroup(tg_tapped));
    TurnSolver::Plan tarn_mtn = forest;
    tarn_mtn.land_to_play = "Scalding Tarn";
    tarn_mtn.fetch_target = "Mountain";
    TurnSolver::Plan tarn_vents = tarn_mtn;
    tarn_vents.fetch_target = "Steam Vents";
    CHECK(nck::LandSwapGroup(tarn_mtn) != nck::LandSwapGroup(tarn_vents));
}

TEST_CASE("s11fix-vote2 item A: the land-swap order keeps one plan per group, basics first, enumeration order within")
{
    auto mk = [](const std::string& land, int rank, int marker)
    {
        nck::LandSwapCand c;
        c.plan.land_decided = true;
        c.plan.land_to_play = land;
        c.plan.value = marker;
        c.group = nck::LandSwapGroup(c.plan);
        c.rank = rank;
        return c;
    };
    std::vector<nck::LandSwapCand> in = { mk("Windswept Heath", 2, 1), mk("Temple Garden", 1, 2), mk("Forest", 0, 3),
                                          mk("Forest", 0, 4), mk("Plains", 0, 5) };
    const std::vector<nck::LandSwapCand> out = nck::LandSwapOrder(std::move(in));
    REQUIRE(out.size() == 4);   // the second Forest plan is the same group
    CHECK(out[0].plan.land_to_play == "Forest");
    CHECK(out[0].plan.value == 3);   // the first of its group
    CHECK(out[1].plan.land_to_play == "Plains");
    CHECK(out[2].plan.land_to_play == "Temple Garden");
    CHECK(out[3].plan.land_to_play == "Windswept Heath");
}
