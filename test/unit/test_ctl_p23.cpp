// P23 (control decks batch 5, = SC5 + C7's goldfish / own-turn half): OVERLOAD (CR 702.96) and the opponent-nonland mass
// bounce. Cyclonic Rift's overload_cost makes CardDatabase synthesize a "Cyclonic Rift (Overloaded)" face on the kicked
// axis (KickedFaceFor): its cost REPLACES the printed cost (an alternative cost, CR 118.9) and every reducer applies to
// it (CR 601.2f); "target" becomes "each" -- no target, PerformBounceAllOppNonland in both worlds. Never offered on a
// free or copied cast (CR 118.9a). The search drops the overloaded variant only by the sound no-op fold. The duel's
// overloaded end-step / after-attackers option (the instant mass bounce class shared with Evacuation) is W3-eot's.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
void P23Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& P23Def(const std::string& name)
{
    P23Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card P23Card(const std::string& name, int number)
{
    Card c = P23Def(name).card;
    c.m_number = number;
    return c;
}

// A permanent controlled by `ctrl` and owned by `owner` (default: the controller).
Permanent& P23Put(GameState& s, const std::string& name, int number, int ctrl = 0, int owner = -1, bool token = false)
{
    Permanent p;
    p.card = P23Card(name, number);
    p.controller_index = ctrl;
    p.owner_index = owner < 0 ? ctrl : owner;
    p.is_token = token;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// Our turn, seven untapped Islands, the land drop used, Cyclonic Rift (number 40) in hand.
GameState P23Board()
{
    P23Load();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(P23Card("Island", 900 + k)); }
    for (int k = 0; k < 7; ++k) { P23Put(s, "Island", 10 + k, 0); }
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand.push_back(P23Card("Cyclonic Rift", 40));
    return s;
}

bool P23InZone(const std::vector<Card>& z, const std::string& name)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_name.str() == name; }); }

bool P23OnBf(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_number == number; });
}

struct P23RiftCasts { int overloaded = 0; int single = 0; std::vector<int> targets; std::vector<Action> over; };
P23RiftCasts P23Collect(const GameState& s, bool is_pre_combat = true)
{
    P23RiftCasts r;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, is_pre_combat))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Cyclonic Rift" || a.free_cast) { continue; }
        if (a.kicked) { ++r.overloaded; r.over.push_back(a); }
        else { ++r.single; r.targets.push_back(a.enchant_target); }
    }
    return r;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Data: the (Overloaded) face.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P23 overload: Cyclonic Rift's (Overloaded) face costs {6}{U} (REPLACES the printed cost), has no target, "
          "carries the mass bounce, links the printed card; a kicked cast routes to it")
{
    const CardDefinition& rift = P23Def("Cyclonic Rift");
    REQUIRE(rift.params.overload_cost.has_value());
    CHECK(rift.params.bounce_opponent_nonland_permanent);          // the printed single-target route (W1-1 Sink)
    CHECK(rift.params.targeting == Targeting::NonlandPermanent);
    CHECK_FALSE(rift.params.bounce_all_opp_nonland);
    const CardDefinition* face = OverloadedFaceFor(rift);
    REQUIRE(face != nullptr);
    CHECK(face->card.m_name.str() == "Cyclonic Rift (Overloaded)");
    CHECK(face->card.m_mana_cost.generic == 6);                     // {6}{U}, NOT {1}{U} + {6}{U}
    CHECK(face->card.m_mana_cost.blue == 1);
    CHECK(face->card.m_mana_cost.ManaValue() == 7);
    CHECK(face->card.IsInstant());
    CHECK(face->params.targeting == Targeting::None);               // "target" -> "each"
    CHECK_FALSE(face->params.bounce_opponent_nonland_permanent);
    CHECK(face->params.bounce_all_opp_nonland);
    CHECK_FALSE(face->params.overload_cost.has_value());            // a face cannot re-overload
    CHECK(face->params.kicked_base_name == "Cyclonic Rift");
    CHECK(face->tmpl == CardTemplate::None);                        // the Custom-spell resolution
    CHECK(KickedFaceFor(rift, /*kicked=*/true, 0) == face);
    CHECK(KickedFaceFor(rift, /*kicked=*/false, 0) == nullptr);
    CHECK(IsOverloadedCast(rift, true));
    CHECK_FALSE(IsOverloadedCast(rift, false));
    // A plain kicker card is never an overloaded cast (the kicked flag stays an ADDITIONAL cost there).
    CHECK_FALSE(IsOverloadedCast(P23Def("Lightning Bolt"), true));
}

TEST_CASE("P23 overload: reducers apply to the overload cost (CR 601.2f) -- Semblance Anvil imprinting an instant makes "
          "it {4}{U}, the printed cast {U}; the generic only")
{
    GameState s = P23Board();
    Permanent& anvil = P23Put(s, "Semblance Anvil", 30, 0);
    anvil.lens_imprinted_land = P23Def("Lightning Bolt").card.m_name;   // an INSTANT imprinted
    const CardDefinition& rift = P23Def("Cyclonic Rift");
    const ManaCost over = EffectiveSpellCost(*OverloadedFaceFor(rift), s);
    CHECK(over.generic == 4);
    CHECK(over.blue == 1);
    const ManaCost plain = EffectiveSpellCost(rift, s);
    CHECK(plain.generic == 0);
    CHECK(plain.blue == 1);
    // The search's overloaded variant is priced off the face (reduced), and keeps the PRINTED mana value (CR 118.9c).
    P23Put(s, "Llanowar Elves", 60, 1);
    const P23RiftCasts c = P23Collect(s);
    REQUIRE(c.overloaded == 1);
    CHECK(c.over[0].cost.generic == 4);
    CHECK(c.over[0].cost.blue == 1);
    CHECK(c.over[0].card_mv == 2);
}

// ---------------------------------------------------------------------------------------------------------------------
// Resolution: PerformBounceAllOppNonland, and the executor == the rollout.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P23 resolve: each nonland permanent an opponent controls returns to its OWNER's hand -- hexproof does not "
          "stop it, a token ceases to exist, our stolen card comes back to us; lands and our permanents stay")
{
    GameState s = P23Board();
    P23Put(s, "Slippery Bogle", 60, 1);                         // hexproof: untargetable, still returned
    P23Put(s, "Llanowar Elves", 61, 1, 1, /*token=*/true);      // a token: ceases to exist
    P23Put(s, "Llanowar Elves", 62, 1, /*owner=*/0);            // OUR card the opponent controls
    P23Put(s, "Forest", 63, 1);                                 // their land stays
    P23Put(s, "Llanowar Elves", 64, 0);                         // ours stays
    CHECK(BounceTargetCandidates(s, 0, BounceScope::OpponentNonland).size() == 2);   // the Bogle is not a target
    const int n = PerformBounceAllOppNonland(s, 0, "Cyclonic Rift (Overloaded)");
    CHECK(n == 3);
    CHECK_FALSE(P23OnBf(s, 60));
    CHECK_FALSE(P23OnBf(s, 61));
    CHECK_FALSE(P23OnBf(s, 62));
    CHECK(P23OnBf(s, 63));
    CHECK(P23OnBf(s, 64));
    CHECK(P23InZone(s.players[1].hand, "Slippery Bogle"));
    CHECK(s.players[1].hand.size() == 1);                       // the token went nowhere
    CHECK(P23InZone(s.players[0].hand, "Llanowar Elves"));      // the stolen Elves to its owner (us)
    // Nothing left to return: a no-op.
    CHECK(PerformBounceAllOppNonland(s, 0, "Cyclonic Rift (Overloaded)") == 0);
    CHECK_FALSE(AnyOpposingNonlandPermanent(s, 0));
}

TEST_CASE("P23 resolve: the executor's overloaded cast (kicked -> the face) and the rollout's ApplyPlan reach the same "
          "board; the PRINTED Cyclonic Rift goes to the graveyard")
{
    auto board = []
    {
        GameState s = P23Board();
        P23Put(s, "Slippery Bogle", 60, 1);
        P23Put(s, "Llanowar Elves", 61, 1, 1, /*token=*/true);
        P23Put(s, "Forest", 63, 1);
        P23Put(s, "Llanowar Elves", 64, 0);
        return s;
    };
    const CardDefinition& rift = P23Def("Cyclonic Rift");
    GameState ex = board();
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(ex);
    MtgTestSeam::CastKickedFromHand(eng, ex, ex.players[0].hand.front(), avail);
    REQUIRE(ex.stack.size() == 1);
    CHECK(ex.stack.back().targets.empty());                     // untargeted: nothing to fizzle on
    while (!ex.stack.empty())
    {
        const StackEntry e = ex.stack.back();
        ex.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(ex, e, *d); }
    }
    GameState ro = board();
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.card_name  = rift.card.m_name;
    a.hand_index = 0;
    a.cost       = EffectiveSpellCost(*OverloadedFaceFor(rift), ro);
    a.kicked     = true;
    TurnSolver::Plan p;
    p.actions.push_back(a);
    TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
    for (const GameState* g : { &ex, &ro })
    {
        CHECK_FALSE(P23OnBf(*g, 60));
        CHECK_FALSE(P23OnBf(*g, 61));
        CHECK(P23OnBf(*g, 63));
        CHECK(P23OnBf(*g, 64));
        CHECK(g->players[0].hand.empty());
        CHECK(g->players[1].hand.size() == 1);
        CHECK(P23InZone(g->players[0].graveyard, "Cyclonic Rift"));
        CHECK_FALSE(P23InZone(g->players[0].graveyard, "Cyclonic Rift (Overloaded)"));
        // Seven Islands paid {6}{U}: every one tapped.
        int untapped = 0;
        for (const Permanent& q : g->battlefield) { if (q.controller_index == 0 && q.card.IsLand() && !q.tapped) { ++untapped; } }
        CHECK(untapped == 0);
    }
    CHECK(ex.battlefield.size() == ro.battlefield.size());
}

// ---------------------------------------------------------------------------------------------------------------------
// The search: the overloaded variant, the target gate, the no-op fold.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P23 search: CollectActions emits the overloaded cast beside each single-target cast; with only a hexproof "
          "opposing creature the overloaded cast is the only one (no target needed)")
{
    GameState s = P23Board();
    P23Put(s, "Llanowar Elves", 60, 1);
    P23RiftCasts c = P23Collect(s);
    CHECK(c.overloaded == 1);
    CHECK(c.single == 1);
    REQUIRE(c.targets.size() == 1);
    CHECK(c.targets[0] == 60);
    CHECK(c.over[0].enchant_target == 0);
    CHECK(c.over[0].hand_index == 0);

    GameState h = P23Board();
    P23Put(h, "Slippery Bogle", 60, 1);   // hexproof: no legal target for the single-target cast (CR 601.2c)
    c = P23Collect(h);
    CHECK(c.single == 0);
    CHECK(c.overloaded == 1);
}

TEST_CASE("P23 search: the main-phase enumeration keeps the overloaded and the single-target Rift as distinct plans")
{
    GameState s = P23Board();
    P23Put(s, "Llanowar Elves", 60, 1);
    bool over = false, single = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Cyclonic Rift") { continue; }
            if (a.kicked) { over = true; } else if (a.enchant_target == 60) { single = true; }
        }
    }
    CHECK(over);
    CHECK(single);
}

TEST_CASE("P23 fold: no overloaded cast without an opposing nonland permanent (an opposing land does not count) unless "
          "something observes the cast -- a delve card in the library keeps it")
{
    GameState s = P23Board();
    P23Put(s, "Forest", 63, 1);
    P23RiftCasts c = P23Collect(s);
    CHECK(c.overloaded == 0);
    CHECK(c.single == 0);   // no target: no single-target cast (the rule, not the fold)

    s.players[0].library.push_back(P23Card("Treasure Cruise", 950));   // delve: the Rift in the graveyard is fuel
    REQUIRE(P23Def("Treasure Cruise").params.delve);
    c = P23Collect(s);
    CHECK(c.overloaded == 1);
    CHECK(c.single == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// CR 118.9a: never with another alternative cost or a free cast.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P23 CR 118.9a: a banked free cast (Maelstrom Archangel) gets a free single-target twin but never a free "
          "overloaded one")
{
    GameState s = P23Board();
    P23Put(s, "Llanowar Elves", 60, 1);
    s.phase = Phase::PostCombatMain;
    s.free_casts_available = 1;
    int free_single = 0, free_over = 0, paid_over = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/false))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Cyclonic Rift") { continue; }
        if (a.free_cast) { (a.kicked ? free_over : free_single) += 1; }
        else if (a.kicked) { ++paid_over; }
    }
    CHECK(free_single == 1);
    CHECK(free_over == 0);
    CHECK(paid_over == 1);
}

TEST_CASE("P23 CR 118.9a: the cast-copy variant fan (Isochron Scepter's copy, cast without paying its mana cost) admits "
          "the single-target casts and never the overloaded one")
{
    GameState s = P23Board();
    P23Put(s, "Llanowar Elves", 60, 1);
    P23Put(s, "Slippery Bogle", 61, 1);
    const std::vector<Action> v = TurnSolver::CastCopyVariants(s, 0, P23Def("Cyclonic Rift"), /*is_pre_combat=*/true);
    int single = 0;
    for (const Action& a : v)
    {
        CHECK_FALSE(a.kicked);
        if (a.enchant_target == 60) { ++single; }
    }
    CHECK(single == 1);
}

// ---------------------------------------------------------------------------------------------------------------------
// The census (the kicker census's twin, test_kicker_additional_cost.cpp): overload rides the KICKED axis, so a new
// overload card must prompt the same review of LineSpec::kickeds (a `kicked=` line names the overloaded MODE; the
// single-target cast's target rides its own #BN / enchant_target key, the overloaded cast has none).
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P23 census: Cyclonic Rift is the one card carrying overload_cost; no face re-carries it")
{
    P23Load();
    int with_overload = 0;
    for (const auto& name : CardDatabase::Instance().AllNames())
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        if (d != nullptr && d->params.overload_cost.has_value()) { ++with_overload; }
    }
    CHECK(with_overload == 1);
    CHECK(P23Def("Cyclonic Rift").params.overload_cost.has_value());
    CHECK_FALSE(P23Def("Cyclonic Rift").params.kicker_cost.has_value());   // overload never counts as a kicker
}
