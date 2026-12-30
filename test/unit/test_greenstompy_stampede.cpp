// Unit tests for Overwhelming Stampede (Green Stompy onboarding, 2026-12-20): "Until end of turn, creatures you
// control gain trample and get +X/+X, where X is the greatest power among creatures you control."
//
//  1. Card data.
//  2. X is read ONCE at resolution, before any bonus lands (the recompute trap would hand the 2nd creature 20).
//  3. A creature entering later gets nothing; a second Stampede reads the pumped board.
//  4. X is the full combat power: a Rancor'd Thrun, Primordial Hydra's counters, an existing temp bonus,
//     Primalcrux's chroma.
//  5. Nothing on the battlefield: no crash, nothing pumped.
//  6. Executor (CastSpellFromHand + EffectHandler::Resolve) == rollout (TurnSolver::ApplyPlan).
//  7. GreenStompyProvider: routing, the Stampede cast-order rank (24, after creatures and Rancor).
//  8. The attack projection credits the pump (ProjectPlanWalk), so a Stampede lethal reads as a win.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{
const CardDefinition& SDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card SCard(const char* name, int number)
{
    Card c = SDef(name).card;
    c.m_number = number;
    c.RehashName();
    return c;
}
int SPut(GameState& s, const char* name, int number, int controller = 0, bool sick = false, int attached_to = 0)
{
    Permanent p;
    p.card = SCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    p.aura_attached_to = attached_to;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState SBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(SCard("Forest", 900 + k)); }
    return s;
}
const Permanent& SNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p; } }
    FAIL("no permanent " << num);
    return s.battlefield.front();
}
Action SCast(const char* name)
{
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = name;
    a.def            = &SDef(name);
    a.hand_index     = -1;
    a.cost           = SDef(name).card.m_mana_cost;
    a.is_noncreature = !SDef(name).card.IsCreature();
    return a;
}
bool OnlyStampede(const TurnSolver::Plan& p)
{
    int casts = 0;
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::PlayLand) { continue; }
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Overwhelming Stampede") { return false; }
        ++casts;
    }
    return casts == 1;
}
}   // namespace

TEST_CASE("Overwhelming Stampede: card data")
{
    const CardDefinition& d = SDef("Overwhelming Stampede");
    CHECK(d.card.IsSorcery());
    CHECK(d.card.m_mana_cost.ManaValue() == 5);
    CHECK(d.card.m_mana_cost.green == 2);
    CHECK(d.params.resolve_team_pump_greatest_power);
    CHECK(d.params.resolve_team_pump_trample);
}

TEST_CASE("Overwhelming Stampede: X is read once, before any bonus lands; sick creatures are pumped")
{
    GameState s = SBase();
    SPut(s, "Gigantosaurus", 10);
    SPut(s, "Arbor Elf", 11);
    SPut(s, "Kalonian Tusker", 12, 0, /*sick=*/true);
    SPut(s, "Gigantosaurus", 13, /*controller=*/1);   // the opponent's: neither X nor a recipient
    SPut(s, "Forest", 14);
    ResolveTeamPumpGreatestPower(s, 0, "Overwhelming Stampede");
    CHECK(SNum(s, 10).temp_power_bonus == 10);
    CHECK(SNum(s, 10).temp_tough_bonus == 10);
    CHECK(SNum(s, 11).temp_power_bonus == 10);   // +10, never +20 (the recompute trap)
    CHECK(SNum(s, 12).temp_power_bonus == 10);
    CHECK(SNum(s, 13).temp_power_bonus == 0);
    CHECK(SNum(s, 14).temp_power_bonus == 0);
    // A later entrant gets nothing (CR 611.2c); a second Stampede reads the pumped board (Gigantosaurus 20).
    SPut(s, "Leatherback Baloth", 15);
    CHECK(SNum(s, 15).temp_power_bonus == 0);
    ResolveTeamPumpGreatestPower(s, 0, "Overwhelming Stampede");
    CHECK(SNum(s, 15).temp_power_bonus == 20);
    CHECK(SNum(s, 11).temp_power_bonus == 30);
}

TEST_CASE("Overwhelming Stampede: X is the full combat power (Aura, counters, temp bonus, chroma)")
{
    {
        GameState s = SBase();
        SPut(s, "Thrun, the Last Troll", 10);
        SPut(s, "Rancor", 11, 0, false, /*attached_to=*/10);
        SPut(s, "Arbor Elf", 12);
        CHECK(TeamPumpGreatestPowerOnBoard(s, 0) == 6);   // 4 + Rancor's 2
        CHECK(SNum(s, 12).temp_power_bonus == 6);
    }
    {
        GameState s = SBase();
        const int h = SPut(s, "Primordial Hydra", 10);
        PutPlusCounters(s, s.battlefield[static_cast<std::size_t>(h)], 7);
        CHECK(TeamPumpGreatestPowerOnBoard(s, 0) == 7);
    }
    {
        GameState s = SBase();
        const int t = SPut(s, "Kalonian Tusker", 10);
        s.battlefield[static_cast<std::size_t>(t)].temp_power_bonus = 3;
        CHECK(TeamPumpGreatestPowerOnBoard(s, 0) == 6);
    }
    {
        GameState s = SBase();
        SPut(s, "Primalcrux", 10);
        SPut(s, "Kalonian Tusker", 11);                  // chroma 6 + 2
        CHECK(TeamPumpGreatestPowerOnBoard(s, 0) == 8);
        CHECK(SNum(s, 11).temp_power_bonus == 8);
    }
    {
        GameState s = SBase();                            // no creature: X = 0, nothing pumped
        SPut(s, "Forest", 10);
        int hit = -1;
        CHECK(TeamPumpGreatestPowerOnBoard(s, 0, &hit) == 0);
        CHECK(hit == 0);
        CHECK(SNum(s, 10).temp_power_bonus == 0);
    }
}

TEST_CASE("Overwhelming Stampede: executor and rollout realise the same pump from a real hand cast")
{
    auto board = [] {
        GameState s = SBase();
        SPut(s, "Gigantosaurus", 10);
        SPut(s, "Kalonian Tusker", 11);
        for (int k = 0; k < 5; ++k) { SPut(s, "Forest", 50 + k); }
        s.players[0].hand.push_back(SCard("Overwhelming Stampede", 60));
        return s;
    };
    GameState roll = board();
    TurnSolver::Plan plan;
    plan.actions = { SCast("Overwhelming Stampede") };
    TurnSolver::ApplyPlan(roll, plan, /*is_pre_combat=*/true);
    CHECK(SNum(roll, 10).temp_power_bonus == 10);
    CHECK(SNum(roll, 11).temp_power_bonus == 10);
    bool in_gy = false;
    for (const Card& c : roll.players[0].graveyard) { if (c.m_number == 60) { in_gy = true; } }
    CHECK(in_gy);

    GameState exec = board();
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(exec);
    MtgTestSeam::CastSpellFromHand(eng, exec, exec.players[0].hand.back(), avail, 0);
    REQUIRE(exec.stack.size() == 1u);
    const StackEntry e = exec.stack.back();
    exec.stack.pop_back();
    EffectHandler::Resolve(exec, e, *CardDatabase::Instance().LookupCached(e.source));
    CHECK(SNum(exec, 10).temp_power_bonus == 10);
    CHECK(SNum(exec, 11).temp_power_bonus == 10);
}

TEST_CASE("GreenStompyProvider: Stampede ranks after creatures and Rancor; the deck routes to it")
{
    GameState s = SBase();
    const GreenStompyProvider prov;
    // The USER-approved full order (2026-12-30) puts Rancor at 17 and Stampede at 18.
    CHECK(prov.CastOrderRank(s, SDef("Overwhelming Stampede")) == 18);
    CHECK(prov.CastOrderRank(s, SDef("Overwhelming Stampede")) > prov.CastOrderRank(s, SDef("Rancor")));
    CHECK(prov.CastOrderRank(s, SDef("Overwhelming Stampede")) > prov.CastOrderRank(s, SDef("Gigantosaurus")));
    CHECK(prov.CastOrderRank(s, SDef("Rancor")) == 17);
    CHECK(prov.Certificate().state == CertState::NotAssessed);

    namespace fs = std::filesystem;
    const fs::path deck = fs::path(ResolveHeuristicDefaultsPath("decks")) / "Green Stompy" / "Green Stompy.cod";
    REQUIRE_MESSAGE(fs::exists(deck), deck.string());
    const Decklist full = DeckLoader::LoadFromFile(deck);
    CHECK(std::string(SelectDecisionProvider(full).Name()) == "GreenStompy");
    // The signature survives cutting every copy of any ONE signature card.
    for (const char* cut : { "Primalcrux", "Overwhelming Stampede", "Indrik Stomphowler" })
    {
        Decklist d = full;
        std::vector<Card> keep;
        for (const Card& c : d.mainboard) { if (c.m_name.str() != cut) { keep.push_back(c); } }
        d.mainboard = keep;
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "GreenStompy", cut);
    }
}

TEST_CASE("Overwhelming Stampede: the attack projection credits the pump (a Stampede lethal reads as a win)")
{
    heurarm::Clear();
    // A ready Gigantosaurus and five Forests; Stampede in hand. Pre-plan attack 10; with Stampede, 20.
    auto board = [](int life) {
        GameState s = SBase();
        s.players[1].life = life;
        SPut(s, "Gigantosaurus", 10);
        for (int k = 0; k < 5; ++k) { SPut(s, "Forest", 50 + k); }
        s.players[0].hand.push_back(SCard("Overwhelming Stampede", 60));
        return s;
    };
    int best = 0;
    bool seen = false;
    for (int life = 11; life <= 25; ++life)
    {
        bool win = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(board(life), /*is_pre_combat=*/true))
        {
            if (!OnlyStampede(p)) { continue; }
            seen = true;
            if (p.wins_this_turn) { win = true; }
        }
        if (win) { best = life; }
    }
    CHECK(seen);
    CHECK(best == 20);
}
