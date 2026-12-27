// THE LIFE RELEASE (MTG_LINE_PAYER_LIFE; TurnSolver.cpp, "THE LIFE RELEASE"): the line payer's within-turn payment
// optimisation for life. A plan whose payments cost life is re-paid with painless taps first, and the re-paid line
// replaces the payer's own only when it realises the plan identically at more life and the rest of the turn does not
// miss what it spent -- never a search branch, never a dropped cast.
// docs/design/ancient-tomb-pain-ordering-2026-12-25.md; logs/payer-life/report.md.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/LinePayProbe.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <cstdint>
#include <string>

namespace
{
const CardDefinition& LrDef(const char* name)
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
Card LrCard(const char* name, int number)
{
    Card c = LrDef(name).card;
    c.m_number = number;
    return c;
}
void LrPut(GameState& s, const char* name, int number, bool sick = false)
{
    Permanent p;
    p.card = LrCard(name, number);
    p.controller_index = p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}
const Permanent* LrNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
Action LrCast(const GameState& s, const char* name)
{
    const CardDefinition& d = LrDef(name);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = d.card.m_name;
    a.def            = &d;
    a.cost           = d.card.m_mana_cost;
    a.is_noncreature = !d.card.IsCreature();
    a.card_mv        = d.card.m_mana_cost.ManaValue();
    a.hand_index     = -1;
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == name) { a.hand_index = i; break; } }
    return a;
}
struct LifeArmPin
{
    explicit LifeArmPin(int v) { heurarm::t_arm[heurarm::LINE_PAYER_LIFE] = static_cast<std::int8_t>(v); }
    ~LifeArmPin() { heurarm::t_arm[heurarm::LINE_PAYER_LIFE] = -1; }
};
GameState LrBoard(int turn)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(LrCard("Forest", 900 + k)); }
    return s;
}
}   // namespace

// Fungus game 1065 T4 (docs/design/ancient-tomb-pain-ordering-2026-12-25.md): Saproling Migration {1}{G} paid with
// Ancient Tomb's {C}{C} and a Forest, two Forests untapped all turn, life 20 -> 18. Nothing else this turn wants a
// Forest (no card in hand, no land drop open), so the release pays with two Forests and the Tomb stays up.
TEST_CASE("life release: Fungus -- Saproling Migration paid with Forests, Ancient Tomb stays up")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(4);
        LrPut(s, "Ancient Tomb", 1);
        LrPut(s, "Forest", 2);
        LrPut(s, "Forest", 3);
        LrPut(s, "Forest", 4);
        s.players[0].hand.push_back(LrCard("Saproling Migration", 5));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Saproling Migration") };
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        REQUIRE(g.players[0].hand.empty());   // the Migration resolved either way
        if (arm == 1)
        {
            CHECK_FALSE(LrNum(g, 1)->tapped);
            CHECK(g.players[0].life == 20);
        }
        else
        {
            CHECK(LrNum(g, 1)->tapped);   // the payer's own line: the Tomb pays the generic pip
            CHECK(g.players[0].life == 18);
        }
    }
}

// Fungus game 1035 T4: Beastmaster Ascension {2}{G} paid with a Forest and the Tomb while two Forests stayed up.
TEST_CASE("life release: Fungus -- Beastmaster Ascension paid with three Forests")
{
    LifeArmPin pin(1);
    GameState s = LrBoard(4);
    LrPut(s, "Ancient Tomb", 1);
    LrPut(s, "Forest", 2);
    LrPut(s, "Forest", 3);
    LrPut(s, "Forest", 4);
    s.players[0].hand.push_back(LrCard("Beastmaster Ascension", 5));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Beastmaster Ascension") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    REQUIRE(LrNum(s, 5) != nullptr);
    CHECK_FALSE(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 20);
}

// THE TOMB MUST PAY: the plan's later green pip needs the second Forest. Under the hold the Migration takes both
// Forests, Llanowar Elves {G} is left with the Tomb's {C}, and the line payer re-pays the Migration with the Tomb: the
// line is never dropped for life, and the payer's own line (Tomb + Forest, then Forest) stands.
TEST_CASE("life release: the Tomb still pays when a later green pip needs the Forest")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(4);
        LrPut(s, "Ancient Tomb", 1);
        LrPut(s, "Forest", 2);
        LrPut(s, "Forest", 3);
        s.players[0].hand.push_back(LrCard("Saproling Migration", 4));
        s.players[0].hand.push_back(LrCard("Llanowar Elves", 5));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Saproling Migration"), LrCast(s, "Llanowar Elves") };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.empty());   // both casts resolved
        REQUIRE(LrNum(s, 5) != nullptr);
        CHECK(LrNum(s, 1)->tapped);
        CHECK(LrNum(s, 2)->tapped);
        CHECK(LrNum(s, 3)->tapped);
        CHECK(s.players[0].life == 18);
    }
}

// Melira Pod 7310003 gi2 T2 (census 2026-12-27, DOMINATED-LIFE): {land=Branchloft Pathway + cast:Carrion Feeder}.
// Carrion Feeder {B} took Llanowar Wastes' {B} (1 life): the land band outranks a mana creature's painless {B}. With
// Birds of Paradise (a 0-power body, no attack lost) the release pays the {B} with Birds -- a trade, Birds for the Wastes,
// that the rest of the turn does not miss (Melira {1}{G} stays castable in main 2 off Branchloft's {G} and the Wastes'
// painless {C}). With Ignoble Hierarch, whose exalted attack deals 1, the trade costs damage, and LIFE IS ONLY A
// TIE-BREAK: the payer's own line stands.
TEST_CASE("life release: Melira Pod -- Carrion Feeder's {B} from a mana creature only when no attack is lost")
{
    for (const char* dork : { "Birds of Paradise", "Ignoble Hierarch" })
    {
        CAPTURE(dork);
        const bool birds = std::string(dork) == "Birds of Paradise";
        for (int arm : { 0, 1 })
        {
            CAPTURE(arm);
            LifeArmPin pin(arm);
            GameState s = LrBoard(2);
            s.players[0].life = 19;
            LrPut(s, "Llanowar Wastes", 1);
            LrPut(s, dork, 2);
            LrPut(s, "Branchloft Pathway", 3);
            s.players[0].hand.push_back(LrCard("Carrion Feeder", 4));
            s.players[0].hand.push_back(LrCard("Melira, Sylvok Outcast", 5));
            TurnSolver::Plan plan;
            plan.actions = { LrCast(s, "Carrion Feeder") };
            TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
            REQUIRE(LrNum(s, 4) != nullptr);
            if (arm == 1 && birds)
            {
                CHECK(s.players[0].life == 19);
                CHECK_FALSE(LrNum(s, 1)->tapped);
                CHECK(LrNum(s, 2)->tapped);
            }
            else
            {
                CHECK(s.players[0].life == 18);
                CHECK(LrNum(s, 1)->tapped);
                CHECK_FALSE(LrNum(s, 2)->tapped);
            }
        }
    }
}

// Both casts in the plan: every source ends tapped either way, and the payer's own line already pays painlessly
// (Feeder off Hierarch, Melira off Branchloft and the Wastes' {C}); the release leaves it alone.
TEST_CASE("life release: Melira Pod -- Feeder and Melira in one plan pay painlessly in both arms")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(2);
        LrPut(s, "Llanowar Wastes", 1);
        LrPut(s, "Ignoble Hierarch", 2);
        LrPut(s, "Branchloft Pathway", 3);
        s.players[0].hand.push_back(LrCard("Carrion Feeder", 4));
        s.players[0].hand.push_back(LrCard("Melira, Sylvok Outcast", 5));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Carrion Feeder"), LrCast(s, "Melira, Sylvok Outcast") };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.empty());
        CHECK(LrNum(s, 1)->tapped);
        CHECK(LrNum(s, 2)->tapped);
        CHECK(LrNum(s, 3)->tapped);
        CHECK(s.players[0].life == 20);
    }
}

// Ordering only: a pip only a painful source can pay is still paid (a lone Llanowar Wastes, Carrion Feeder {B}).
TEST_CASE("life release: a painful source that must pay still pays")
{
    LifeArmPin pin(1);
    GameState s = LrBoard(2);
    LrPut(s, "Llanowar Wastes", 1);
    LrPut(s, "Forest", 2);
    s.players[0].hand.push_back(LrCard("Carrion Feeder", 3));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Carrion Feeder") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    REQUIRE(LrNum(s, 3) != nullptr);
    CHECK(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 19);
}

// THE JOINT SOLVE (BatchPrepayMainCasts -> TapForCostBacktrack): a multi-cast line is paid up front by the backtracker,
// not the per-pip greedy, so the hold must reach it too (g_bt_pain_allow's minimum-pain solve, SpellEffects.cpp).
// {Saproling Migration, Llanowar Elves} = {1}{G}{G} with the Tomb first in battlefield order and three Forests: three
// Forests pay it, and the Tomb stays up at life 20.
TEST_CASE("life release: a two-cast joint solve pays with Forests and leaves the Tomb up")
{
    LifeArmPin pin(1);
    GameState s = LrBoard(4);
    LrPut(s, "Ancient Tomb", 1);
    LrPut(s, "Forest", 2);
    LrPut(s, "Forest", 3);
    LrPut(s, "Forest", 4);
    s.players[0].hand.push_back(LrCard("Saproling Migration", 5));
    s.players[0].hand.push_back(LrCard("Llanowar Elves", 6));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Saproling Migration"), LrCast(s, "Llanowar Elves") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    CHECK(s.players[0].hand.empty());
    CHECK_FALSE(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 20);
}

// THE 1v1-ONLY ARM (MTG_LINE_PAYER_LIFE_1V1_ONLY; TurnSolver.cpp liferel::On). With the arm on, goldfish pays the payer's
// own line (the Fungus 1065 board: the Tomb pays, life 18, as with the release off), and under 1v1 observable rules the
// release still runs: Blood Scrivener {1}{B} off Llanowar Wastes and Birds of Paradise. The payer's line takes the {B}
// from the Wastes (the land band outranks a mana creature) and the {1} from Birds, life 19; the held line takes the {B}
// from Birds and the {1} from the Wastes' painless {C}. Both lines tap both sources, so it is dominance (no trade), which
// 1v1 rules accept: life 20. With the release off it stays 19.
namespace
{
struct OnlyOneVOnePin
{
    explicit OnlyOneVOnePin(int v) { heurarm::t_arm[heurarm::LINE_PAYER_LIFE_1V1_ONLY] = static_cast<std::int8_t>(v); }
    ~OnlyOneVOnePin() { heurarm::t_arm[heurarm::LINE_PAYER_LIFE_1V1_ONLY] = -1; }
};
}   // namespace

TEST_CASE("life release: 1v1-only arm -- goldfish pays the payer's own line")
{
    LifeArmPin pin(1);
    OnlyOneVOnePin only(1);
    GameState s = LrBoard(4);
    LrPut(s, "Ancient Tomb", 1);
    LrPut(s, "Forest", 2);
    LrPut(s, "Forest", 3);
    LrPut(s, "Forest", 4);
    s.players[0].hand.push_back(LrCard("Saproling Migration", 5));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Saproling Migration") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    REQUIRE(s.players[0].hand.empty());
    CHECK(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 18);
}

TEST_CASE("life release: 1v1-only arm -- under 1v1 rules the release still takes a dominating line")
{
    for (int only : { 0, 1 })
    {
        for (int arm : { 0, 1 })
        {
            CAPTURE(only);
            CAPTURE(arm);
            LifeArmPin pin(arm);
            OnlyOneVOnePin o(only);
            GameState s = LrBoard(3);
            s.triad_rules_observable = true;
            LrPut(s, "Llanowar Wastes", 1);
            LrPut(s, "Birds of Paradise", 2);
            s.players[0].hand.push_back(LrCard("Blood Scrivener", 3));
            TurnSolver::Plan plan;
            plan.actions = { LrCast(s, "Blood Scrivener") };
            TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
            REQUIRE(LrNum(s, 3) != nullptr);
            CHECK(LrNum(s, 1)->tapped);
            CHECK(LrNum(s, 2)->tapped);
            CHECK(s.players[0].life == (arm == 1 ? 20 : 19));
        }
    }
}
