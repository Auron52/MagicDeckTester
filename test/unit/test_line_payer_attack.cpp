// THE ATTACK RELEASE (MTG_LINE_PAYER_ATTACK; TurnSolver.cpp, "THE ATTACK RELEASE"): the line payer's within-turn
// payment optimisation. Given the pre-combat plan, a payment that leaves an intended attacker untapped replaces the
// payer's own only when it realises the plan identically and deals more damage -- never a search branch.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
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
const CardDefinition& ApDef(const char* name)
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
Card ApCard(const char* name, int number)
{
    Card c = ApDef(name).card;
    c.m_number = number;
    return c;
}
void ApPut(GameState& s, const char* name, int number, bool sick = false)
{
    Permanent p;
    p.card = ApCard(name, number);
    p.controller_index = p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}
const Permanent* ApNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
Action ApCast(const GameState& s, const char* name)
{
    const CardDefinition& d = ApDef(name);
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
struct ArmPin
{
    explicit ArmPin(int v) { heurarm::t_arm[heurarm::LINE_PAYER_ATTACK] = static_cast<std::int8_t>(v); }
    ~ArmPin() { heurarm::t_arm[heurarm::LINE_PAYER_ATTACK] = -1; }
};
}   // namespace

// Boars claude_s8_gi7 T3 (logs/partial-line/attack-tap-report.md section 1): Birds x2, Forest, Stomping Ground,
// Zhur-Taa Druid; the plan casts Raggadragga {2}{R}{G}. The Boars rank (MTG_BOARS_DRUID_TAP_FIRST) taps the Druid
// first -- its attack exception reads the board before the Raggadragga being paid for is on it -- so the payer's own
// line taps the Druid and a Birds, and the other Birds swings as a 2/3 (opponent 19 after the ping, 17 after combat).
// The release pays with both Birds; the Druid swings as a 3/3, Raggadragga untaps it, and it pings at the end step:
// 20 - 3 - 1 = 16 against 19 - 2 = 17.
TEST_CASE("attack release: Boars T3 -- Raggadragga paid with both Birds, the Druid attacks for 3")
{
    static const BoarsProvider boars;
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        ArmPin pin(arm);
        linepay::LiveForce lp(1);
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 3;
        s.phase               = Phase::PreCombatMain;
        s.players[0].life     = 20;
        s.players[1].life     = 20;
        s.players[0].lands_played_this_turn = 1;
        s.deck_has_attack_untap = true;
        s.deck_has_cast_target_trigger = true;
        s.m_provider          = &boars;
        ApPut(s, "Birds of Paradise", 1);
        ApPut(s, "Birds of Paradise", 2);
        ApPut(s, "Forest", 3);
        ApPut(s, "Stomping Ground", 4);
        ApPut(s, "Zhur-Taa Druid", 5);
        s.players[0].hand.push_back(ApCard("Raggadragga, Goreguts Boss", 6));
        s.players[0].hand.push_back(ApCard("Somberwald Sage", 7));
        for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(ApCard("Forest", 900 + k)); }
        TurnSolver::Plan plan;
        plan.actions = { ApCast(s, "Raggadragga, Goreguts Boss") };
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        REQUIRE(ApNum(g, 6) != nullptr);   // Raggadragga resolved either way
        if (arm == 1)
        {
            CHECK_FALSE(ApNum(g, 5)->tapped);   // the Druid is free to attack
            CHECK(ApNum(g, 1)->tapped);
            CHECK(ApNum(g, 2)->tapped);
            CHECK(g.players[1].life == 20);     // no ping in main 1
        }
        else
        {
            CHECK(ApNum(g, 5)->tapped);         // the payer's own line: the Druid pays
            CHECK(g.players[1].life == 19);
        }
        RolloutSimulateCombat(g);
        CHECK(g.players[1].life == (arm == 1 ? 17 : 17));   // 3 from the Druid / the ping + 2 from a Birds
        if (arm == 1) { CHECK_FALSE(ApNum(g, 5)->tapped); }   // Raggadragga untapped the attacking Druid
    }
}

// The Landfall Elementals hazard (attack-tap report, game 178): Smokebraider's mana pays only Elemental spells and
// Elementals' abilities, so holding it for its 1-power attack makes the lands pay Brushfire Elemental -- and the lands
// were what main 2 needed for Myriad Landscape's {2} crack. The release sees the crack in main 2's menu on the payer's
// board and not on its own, so the payer's line stands: Smokebraider pays and the lands stay up.
// Landfall Elementals 9250179 (logs/partial-line/attack-tap-report.md): the earlier probe held Smokebraider for its
// 1-power attack and the payer then spent Myriad Landscape's mana, so the Landscape's crack (an activation in the
// plan's trailing pass, outside the probe's casts-only rest check) slipped. The release's identity test covers every
// activation: whatever the payer's own line realises (the crack, the fetched lands, the cast), the release's line
// realises too, with only which permanents are tapped allowed to differ.
TEST_CASE("attack release: Smokebraider is never held at the cost of Myriad Landscape's crack")
{
    for (const bool mountain : { true, false })
    {
        CAPTURE(mountain);
        GameState end[2];
        for (int arm : { 0, 1 })
        {
            CAPTURE(arm);
            ArmPin pin(arm);
            linepay::LiveForce lp(1);
            GameState s;
            s.active_player_index = 0;
            s.turn_number         = 4;
            s.phase               = Phase::PreCombatMain;
            s.players[0].life     = 20;
            s.players[1].life     = 20;
            s.players[0].lands_played_this_turn = 1;
            ApPut(s, "Smokebraider", 1);
            ApPut(s, "Myriad Landscape", 2);
            ApPut(s, "Forest", 3);
            if (mountain) { ApPut(s, "Mountain", 4); }
            s.players[0].hand.push_back(ApCard("Brushfire Elemental", 5));
            for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(ApCard("Forest", 900 + k)); }
            for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(ApCard("Mountain", 920 + k)); }
            TurnSolver::Plan plan;
            plan.actions = { ApCast(s, "Brushfire Elemental") };
            end[arm] = s;
            TurnSolver::ApplyPlan(end[arm], plan, /*is_pre_combat=*/true);
            REQUIRE(ApNum(end[arm], 5) != nullptr);   // the cast resolved
        }
        // The same plan realised: the crack happened in both lines or in neither, the same permanents, the same library.
        CHECK((ApNum(end[0], 2) == nullptr) == (ApNum(end[1], 2) == nullptr));
        CHECK(end[0].battlefield.size() == end[1].battlefield.size());
        CHECK(end[0].players[0].library.size() == end[1].players[0].library.size());
        for (const Permanent& p : end[0].battlefield) { CHECK(ApNum(end[1], p.card.m_number) != nullptr); }
    }
}

// No hold that pays: the release changes nothing (a vanilla land-only payment, or a dork that must pay).
TEST_CASE("attack release: a dork the plan needs still pays")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        ArmPin pin(arm);
        linepay::LiveForce lp(1);
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 3;
        s.phase               = Phase::PreCombatMain;
        s.players[0].life     = 20;
        s.players[1].life     = 20;
        s.players[0].lands_played_this_turn = 1;
        ApPut(s, "Llanowar Elves", 1);
        ApPut(s, "Forest", 2);
        ApPut(s, "Forest", 3);
        s.players[0].hand.push_back(ApCard("Somberwald Sage", 4));
        for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(ApCard("Forest", 900 + k)); }
        TurnSolver::Plan plan;
        plan.actions = { ApCast(s, "Somberwald Sage") };
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        REQUIRE(ApNum(g, 4) != nullptr);
        CHECK(ApNum(g, 1)->tapped);
    }
}
