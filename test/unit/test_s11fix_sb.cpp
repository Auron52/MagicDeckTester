// s11fix-sb (logs/duel/s11fix-sb.md): the set11 Stompy / Midrange Burn group.
//   * item A (MTG_EXPIRING_SPELL_TIE): a staged instant that expires at the end of this turn is not a spare instant
//     (S11__MBurn__Cyclone__01 seq 43/46, S11__Cyclone__MBurn__01 seq 48-49: Light Up the Stage's Lightning Bolts left
//     to expire on a pass that tied them exactly).
//   * item B (MTG_DUEL_RULE_BLOCK_REACH): the in-search notional defender counts the attacker's post-combat face burn
//     (S11__MBurn__Cyclone__00 seq 51: "Blaze, attack, main-2 Chain" read T4 because the rule left Curator home).
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void SbLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card SbCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
Action SbCast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
TurnSolver::Plan SbPlan(std::vector<Action> acts)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions = std::move(acts);
    return p;
}
GameState SbRoot()
{
    SbLoad();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.duel_hex_search = true;
    Permanent q;
    q.card = SbCard("Mountain", 10);
    s.battlefield.push_back(q);
    return s;
}
}   // namespace

TEST_CASE("s11fix-sb item A: a staged instant that expires this turn is not a spare instant")
{
    GameState root = SbRoot();
    Card bolt = SbCard("Lightning Bolt", 33);
    bolt.m_is_staged = true;
    bolt.m_staged_expiry = root.TurnSeq();   // Light Up the Stage cast last turn: its window closes at this cleanup
    root.players[0].hand.push_back(bolt);
    const TurnSolver::Plan cast = SbPlan({ SbCast("Lightning Bolt") });
    const TurnSolver::Plan pass = SbPlan({});
    SUBCASE("expiring: not spare, so {<pass>} takes no order over {Bolt}")
    {
        CHECK(nck::HoldsExpiringStagedSpell(root, InternedName("Lightning Bolt")));
        CHECK(nck::InstantCastMask(cast, &root)[0] == 0);
        CHECK(nck::SpareInstantPlanOrder(cast, pass, &root) == 0);
        CHECK(nck::InstantCastMask(cast)[0] == 1);   // no root: the old mask
    }
    SUBCASE("staged this turn (playable next turn too): still spare, the old order")
    {
        root.players[0].hand[0].m_staged_expiry = root.TurnSeq() + 1;
        CHECK_FALSE(nck::HoldsExpiringStagedSpell(root, InternedName("Lightning Bolt")));
        CHECK(nck::InstantCastMask(cast, &root)[0] == 1);
        CHECK(nck::SpareInstantPlanOrder(pass, cast, &root) < 0);
    }
    SUBCASE("a plain hand Bolt: spare, the old order")
    {
        root.players[0].hand[0].m_is_staged = false;
        CHECK(nck::InstantCastMask(cast, &root)[0] == 1);
    }
}

TEST_CASE("s11fix-sb item B: the attacker's post-combat burn reach the notional defender reads")
{
    GameState s = SbRoot();                       // Mountain #10 untapped
    Permanent m2;
    m2.card = SbCard("Mountain", 11);
    m2.tapped = true;
    s.battlefield.push_back(m2);
    Permanent sw;
    sw.card = SbCard("Monastery Swiftspear", 12);
    s.battlefield.push_back(sw);
    const std::vector<int> atk{ 2 };
    s.players[0].hand.push_back(SbCard("Chain Lightning", 20));      // {R}: 3
    s.players[0].hand.push_back(SbCard("Fireblast", 21));            // two Mountains: 4, free
    s.players[0].hand.push_back(SbCard("Skewer the Critics", 22));   // {2}{R}: 3 (no spectacle yet)
    SUBCASE("outside a duel side's search: 0 (the old rule)")
    {
        CHECK(ctrlblock::AttackerBurnReach(s, atk) == 0);
    }
    SUBCASE("a duel side's search: Fireblast free + Chain on the one untapped Mountain; Skewer unaffordable")
    {
        s.duel_hex_search = true;
        CHECK(ctrlblock::AttackerBurnReach(s, atk) == 7);
        s.opponent_lost_life_this_turn = true;    // spectacle {R} now, but the Mountain already pays the Chain
        CHECK(ctrlblock::AttackerBurnReach(s, atk) == 7);
        s.battlefield[1].tapped = false;          // a second untapped Mountain: Skewer for spectacle too
        CHECK(ctrlblock::AttackerBurnReach(s, atk) == 10);
    }
}
