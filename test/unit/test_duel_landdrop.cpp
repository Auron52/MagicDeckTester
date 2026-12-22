// THE LAND-DROP PRUNE (USER suggestion 2026-12-19; docs/design/duel-heuristic-prunes.md "a land-drop prune";
// logs/duel/landdrop/findings.md). Enchanted Evening's duel provider, two arms (P1 DEFAULT ON since USER Q6 2026-12-22, P2 off):
//   * P1 (MTG_EE_LANDDROP_P1): with a land in hand and no land drop made, the no-land CAST plans are gone from the
//     enumeration; the pure idle pass is still appended by the hosts (IdlePassOwed).
//   * P2 (MTG_EE_LANDDROP_P2): P1, and the pure idle pass is not appended while a land-drop plan is on the list.
//   * Exceptions keep everything: an opponent with hand disruption, or enough mana out (MTG_EE_LANDDROP_ENOUGH, 6).
//   * Not applicable once the drop is made, or with no land in hand.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& Dld(const std::string& name)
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

Card Cld(const std::string& name, int number)
{
    Card c = Dld(name).card;
    c.m_number = number;
    return c;
}

void PutLd(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = Cld(name, number);
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
}

// The heurarm arm of this thread, restored on scope exit (other tests run on the same thread).
struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    ArmScope(int p1, int p2)
    {
        heurarm::t_arm[heurarm::EE_LANDDROP_P1] = static_cast<std::int8_t>(p1);
        heurarm::t_arm[heurarm::EE_LANDDROP_P2] = static_cast<std::int8_t>(p2);
    }
    ~ArmScope() { heurarm::t_arm = saved; }
};

// Turn 2, one Forest out, hand = Forest + Wild Growth (castable with or without the land), library of Plains.
GameState Board(const DecisionProvider& prov, int lands_out = 1)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.m_provider = &prov;
    for (int i = 0; i < lands_out; ++i) { PutLd(s, "Forest", 10 + i); }
    s.players[0].hand.push_back(Cld("Forest", 1));
    s.players[0].hand.push_back(Cld("Wild Growth", 2));
    for (int k = 0; k < 30; ++k) { s.players[0].library.push_back(Cld("Plains", 100 + k)); }
    return s;
}

struct Census
{
    int noland_cast = 0;   // no land, at least one action
    int noland_idle = 0;   // no land, no action (the pure pass inside the enumeration's no-drop family)
    int land_plans = 0;    // a land drop made
};
Census Count(const std::vector<TurnSolver::Plan>& plans)
{
    Census c;
    for (const TurnSolver::Plan& p : plans)
    {
        const bool land = !p.land_to_play.empty();
        if (land) { ++c.land_plans; }
        else if (p.actions.empty()) { ++c.noland_idle; }
        else { ++c.noland_cast; }
    }
    return c;
}
}  // namespace

TEST_CASE("duel land-drop prune: arms off -> the no-land plans and the pass are all offered")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    ArmScope arm(0, 0);
    const GameState s = Board(prov);
    CHECK(prov.LandDropPruneReason(s) == 1);   // the premise holds; nothing fires with the arms off
    CHECK_FALSE(prov.NoLandPlanDominated(s));
    CHECK_FALSE(prov.LandDropBeforeIdlePass(s));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const Census c = Count(plans);
    CHECK(c.noland_cast >= 1);   // Wild Growth with no land
    CHECK(c.noland_idle == 1);   // the defer branch's pass
    CHECK(c.land_plans >= 2);    // Forest alone, Forest + Wild Growth
}

TEST_CASE("duel land-drop prune P1: no-land cast plans gone, the pure pass still offered, which land stays searched")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    ArmScope arm(1, 0);
    GameState s = Board(prov);
    s.players[0].hand.push_back(Cld("Plains", 3));   // two different lands: the choice stays on the menu
    CHECK(prov.NoLandPlanDominated(s));
    CHECK_FALSE(prov.LandDropBeforeIdlePass(s));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const Census c = Count(plans);
    CHECK(c.noland_cast == 0);
    CHECK(c.noland_idle == 0);                                   // the enumeration's no-drop family is gone...
    CHECK(TurnSolver::HoldPassAppendedForTest(s, plans));        // ...and every host appends the pure pass back
    bool forest = false, plains = false;
    for (const TurnSolver::Plan& p : plans)
    {
        forest = forest || p.land_to_play == "Forest";
        plains = plains || p.land_to_play == "Plains";
    }
    CHECK(forest);
    CHECK(plains);
}

TEST_CASE("duel land-drop prune P2: the pure no-land pass is not appended while a land-drop plan is offered")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    ArmScope arm(0, 1);
    const GameState s = Board(prov);
    CHECK(prov.NoLandPlanDominated(s));   // P2 includes P1
    CHECK(prov.LandDropBeforeIdlePass(s));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const Census c = Count(plans);
    CHECK(c.noland_cast == 0);
    CHECK(c.noland_idle == 0);
    CHECK_FALSE(TurnSolver::HoldPassAppendedForTest(s, plans));
    // "Play the land, do nothing more" is still there: the phase can still end with nothing further.
    bool land_only = false;
    for (const TurnSolver::Plan& p : plans) { land_only = land_only || (!p.land_to_play.empty() && p.actions.empty()); }
    CHECK(land_only);
    // A list with no land-drop plan keeps the pass (the drop made: the premise is gone).
    GameState t = s;
    t.players[0].lands_played_this_turn = 1;
    CHECK(prov.LandDropPruneReason(t) == 0);
    CHECK_FALSE(prov.LandDropBeforeIdlePass(t));
    const std::vector<TurnSolver::Plan> tp = TurnSolver::EnumerateMainPlans(t, true);
    CHECK(TurnSolver::HoldPassAppendedForTest(t, tp));
}

TEST_CASE("duel land-drop prune: the exceptions keep every option (discard opponent, enough mana, no land in hand)")
{
    ArmScope arm(1, 1);
    // Hand disruption: the opponent's list makes us discard.
    duelprov::OpponentProfile disc;
    disc.hand_disruption = true;
    const EnchantedEveningDuel pd{ disc };
    const GameState s1 = Board(pd);
    CHECK(pd.LandDropPruneReason(s1) == 2);
    CHECK_FALSE(pd.NoLandPlanDominated(s1));
    CHECK_FALSE(pd.LandDropBeforeIdlePass(s1));
    const Census c1 = Count(TurnSolver::EnumerateMainPlans(s1, true));
    CHECK(c1.noland_cast >= 1);
    CHECK(c1.noland_idle == 1);
    // Enough mana: six lands out.
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    const GameState s2 = Board(prov, 6);
    CHECK(prov.LandDropPruneReason(s2) == 3);
    CHECK_FALSE(prov.NoLandPlanDominated(s2));
    const Census c2 = Count(TurnSolver::EnumerateMainPlans(s2, true));
    CHECK(c2.noland_cast >= 1);
    CHECK(c2.noland_idle == 1);
    // Five lands + a Wild Growth on one of them = six mana sources: the exception too.
    GameState s3 = Board(prov, 5);
    PutLd(s3, "Wild Growth", 40);
    s3.battlefield.back().aura_attached_to = 10;
    CHECK(prov.LandDropPruneReason(s3) == 3);
    // Five lands alone: the prune's premise.
    CHECK(prov.LandDropPruneReason(Board(prov, 5)) == 1);
    // No land in hand: not applicable.
    GameState s4 = Board(prov);
    s4.players[0].hand.erase(s4.players[0].hand.begin());
    CHECK(prov.LandDropPruneReason(s4) == 0);
    CHECK_FALSE(prov.NoLandPlanDominated(s4));
}

TEST_CASE("duel land-drop prune: OpponentProfile::hand_disruption reads the opponent's printed list")
{
    Dld("Forest");
    auto prof = [](const char* path)
    {
        const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path));
        return duelprov::DeriveOpponentProfile(d, nullptr);
    };
    const duelprov::OpponentProfile sb = prof("decks/Shadowborn Apostle/Shadowborn Apostle.cod");   // Sire of Insanity
    CHECK(sb.hand_disruption);
    CHECK(sb.discard_cards >= 1);
    const duelprov::OpponentProfile mino = prof("decks/Minotaur/Minotaur.cod");                     // Neheb, the Worthy
    CHECK(mino.hand_disruption);
    const duelprov::OpponentProfile stompy = prof("decks/Stompy Surprise/Stompy Surprise.cod");
    CHECK_FALSE(stompy.hand_disruption);
    CHECK(stompy.discard_cards == 0);
}
