// Unit tests for two Gorgons cards (implementer 3, 2026-12-28):
//   * Pharika's Mender -- "When this creature enters, you may return target creature or enchantment card from your
//     graveyard to your hand." (etb_return_gy_to_hand + etb_return_gy_types [Creature, Enchantment] ->
//     CardParams::etb_return_gy_type_mask, etb_return_gy_optional -> the searched kGyReturnDeclineTarget variant)
//   * Damia, Sage of Stone -- "Deathtouch / Skip your draw step. / At the beginning of your upkeep, if you have fewer
//     than seven cards in hand, draw cards equal to the difference." (skip_draw_step, upkeep_draw_to_hand_size 7)
// Every defect here is silent: an unfiltered Mender returns a sorcery or a land; a missing decline variant makes the
// "may" a greedy collapse; a Damia rollout that still draws in the draw step (or skips the refill) scores 8 or 3 cards
// where the real game holds 7. None crashes or moves another deck's digest.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

const CardDefinition& GDef(const std::string& name)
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

const GenericProvider& GGen()
{
    static const GenericProvider p;
    return p;
}

GameState GFresh(int library = 20)
{
    GameState s;
    s.m_provider          = &GGen();
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;   // land drop spent: no land-fold plan variants
    for (int k = 0; k < library; ++k)
    {
        Card c = GDef("Forest").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

int GPut(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card              = GDef(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return number;
}

void GHand(GameState& s, const std::string& name, int number)
{
    Card c = GDef(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

// A graveyard card is a NAME-ONLY placeholder (empty type masks, DeckLoader's shape): the type filter must read the
// definition (ZoneCard), exactly as in a real game.
int GGy(GameState& s, const std::string& name, int number)
{
    Card c;
    c.m_name   = CardDatabase::Instance().CanonicalName(name);
    c.RehashName();
    c.m_number = number;
    s.players[0].graveyard.push_back(c);
    return number;
}

int GIndex(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool InHand(const GameState& s, int number)
{
    for (const Card& c : s.players[0].hand) { if (c.m_number == number) { return true; } }
    return false;
}

bool InGy(const GameState& s, int number)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

struct DigScope
{
    DigChooser fn; DigChooser* saved;
    explicit DigScope(DigChooser f) : fn(std::move(f)), saved(g_play_dig_chooser) { g_play_dig_chooser = &fn; }
    ~DigScope() { g_play_dig_chooser = saved; }
};

std::set<std::string> CastPins(const GameState& s, const std::string& card)
{
    std::set<std::string> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == card) { pins.insert(a.tutor_target.str()); }
    }
    return pins;
}

}   // namespace

// ==== Pharika's Mender ==============================================================================================

TEST_CASE("Gorgons Mender: card data -- the type mask is Creature|Enchantment and the 'may' is set")
{
    const CardParams& p = GDef("Pharika's Mender").params;
    CHECK(p.etb_return_gy_to_hand);
    CHECK(p.etb_return_gy_optional);
    CHECK(p.etb_return_gy_type_mask == (Card::Bit(CardType::Creature) | Card::Bit(CardType::Enchantment)));
    CHECK(GDef("Eternal Witness").params.etb_return_gy_type_mask == 0);   // the Witnesses stay unfiltered
    CHECK_FALSE(GDef("Eternal Witness").params.etb_return_gy_optional);
}

TEST_CASE("Gorgons Mender: unpinned returns a creature/enchantment card, never the sorcery or land the Witness would take")
{
    GameState s = GFresh();
    GGy(s, "Forest", 10);
    GGy(s, "Kodama's Reach", 11);         // MV 3: the unfiltered provider pick
    const int birds = GGy(s, "Birds of Paradise", 12);
    const int expl  = GGy(s, "Exploration", 13);
    const int m = GPut(s, "Pharika's Mender", 1, 0, true);
    FireOwnEtbTriggers(s, 0, GIndex(s, m), std::string(), -1);
    CHECK(InGy(s, 10));
    CHECK(InGy(s, 11));
    // Birds (MV 1) vs Exploration (MV 1): equal rank -> the most recent (Exploration).
    CHECK(InHand(s, expl));
    CHECK(InGy(s, birds));
}

TEST_CASE("Gorgons Mender: a pin outside the legal set resolves as the base; a legal pin returns THAT card")
{
    {
        GameState s = GFresh();
        const int reach = GGy(s, "Kodama's Reach", 11);
        const int birds = GGy(s, "Birds of Paradise", 12);
        const int m = GPut(s, "Pharika's Mender", 1, 0, true);
        FireOwnEtbTriggers(s, 0, GIndex(s, m), "Kodama's Reach", -1);
        CHECK(InGy(s, reach));
        CHECK(InHand(s, birds));
    }
    {
        GameState s = GFresh();
        const int birds = GGy(s, "Birds of Paradise", 12);
        const int expl  = GGy(s, "Exploration", 13);
        const int m = GPut(s, "Pharika's Mender", 1, 0, true);
        FireOwnEtbTriggers(s, 0, GIndex(s, m), "Birds of Paradise", -1);
        CHECK(InHand(s, birds));
        CHECK(InGy(s, expl));
    }
}

TEST_CASE("Gorgons Mender: the decline pin returns nothing; no legal card returns nothing (CR 603.3d)")
{
    {
        GameState s = GFresh();
        GGy(s, "Birds of Paradise", 12);
        const int m = GPut(s, "Pharika's Mender", 1, 0, true);
        FireOwnEtbTriggers(s, 0, GIndex(s, m), kGyReturnDeclineTarget, -1);
        CHECK(s.players[0].graveyard.size() == 1);
        CHECK(s.players[0].hand.empty());
    }
    {
        GameState s = GFresh();
        GGy(s, "Forest", 10);
        GGy(s, "Kodama's Reach", 11);
        const int m = GPut(s, "Pharika's Mender", 1, 0, true);
        FireOwnEtbTriggers(s, 0, GIndex(s, m), std::string(), -1);
        CHECK(s.players[0].graveyard.size() == 2);
        CHECK(s.players[0].hand.empty());
    }
}

TEST_CASE("Gorgons Mender cast: one variant per distinct LEGAL name + the decline + the base; none legal -> base only")
{
    {
        GameState s = GFresh();
        GHand(s, "Pharika's Mender", 1);
        GGy(s, "Forest", 10);
        GGy(s, "Birds of Paradise", 11);
        GGy(s, "Birds of Paradise", 12);
        GGy(s, "Exploration", 13);
        GGy(s, "Kodama's Reach", 14);
        for (int k = 0; k < 3; ++k) { GPut(s, "Forest", 50 + k); }
        for (int k = 0; k < 2; ++k) { GPut(s, "Swamp", 60 + k); }
        const std::set<std::string> pins = CastPins(s, "Pharika's Mender");
        CHECK(pins == std::set<std::string>{ "", "Birds of Paradise", "Exploration", kGyReturnDeclineTarget });
    }
    {
        GameState s = GFresh();
        GHand(s, "Pharika's Mender", 1);
        GGy(s, "Forest", 10);
        GGy(s, "Kodama's Reach", 14);
        for (int k = 0; k < 3; ++k) { GPut(s, "Forest", 50 + k); }
        for (int k = 0; k < 2; ++k) { GPut(s, "Swamp", 60 + k); }
        CHECK(CastPins(s, "Pharika's Mender") == std::set<std::string>{ "" });
    }
}

TEST_CASE("Gorgons Mender regression: Eternal Witness keeps every name, no decline, and its unfiltered pick")
{
    {
        GameState s = GFresh();
        GHand(s, "Eternal Witness", 1);
        GGy(s, "Forest", 10);
        GGy(s, "Birds of Paradise", 11);
        GGy(s, "Exploration", 13);
        GGy(s, "Kodama's Reach", 14);
        for (int k = 0; k < 3; ++k) { GPut(s, "Forest", 50 + k); }
        for (int k = 0; k < 2; ++k) { GPut(s, "Swamp", 60 + k); }
        CHECK(CastPins(s, "Eternal Witness")
              == std::set<std::string>{ "", "Forest", "Birds of Paradise", "Exploration", "Kodama's Reach" });
    }
    {
        GameState s = GFresh();
        GGy(s, "Forest", 10);
        const int reach = GGy(s, "Kodama's Reach", 11);
        GGy(s, "Birds of Paradise", 12);
        const int w = GPut(s, "Eternal Witness", 1, 0, true);
        FireOwnEtbTriggers(s, 0, GIndex(s, w), std::string(), -1);
        CHECK(InHand(s, reach));
    }
}

TEST_CASE("Gorgons Mender (human): the dig chooser shows the whole graveyard, only creature/enchantment legal; -1 declines")
{
    {
        GameState s = GFresh();
        GGy(s, "Kodama's Reach", 10);
        const int birds = GGy(s, "Birds of Paradise", 11);
        const int m = GPut(s, "Pharika's Mender", 1, 0, true);
        int asked = 0;
        std::vector<int> seen_legal;
        std::size_t seen_examined = 0;
        DigScope sc([&](const GameState&, int, const std::string& src, const std::vector<Card>& examined,
                        const std::vector<int>& legal, int)
        {
            ++asked;
            CHECK(src.find("(return from graveyard)") != std::string::npos);
            seen_examined = examined.size();
            seen_legal    = legal;
            return -1;
        });
        FireOwnEtbTriggers(s, 0, GIndex(s, m), std::string(), -1);
        CHECK(asked == 1);                                   // one legal card is still a choice: take it or not
        CHECK(seen_examined == 2);
        CHECK(seen_legal == std::vector<int>{ 1 });
        CHECK(InGy(s, birds));                               // declined
        CHECK(s.players[0].hand.empty());
    }
    {
        GameState s = GFresh();
        const int birds = GGy(s, "Birds of Paradise", 11);
        const int m = GPut(s, "Pharika's Mender", 1, 0, true);
        DigScope sc([&](const GameState&, int, const std::string&, const std::vector<Card>&,
                        const std::vector<int>&, int) { return 0; });
        FireOwnEtbTriggers(s, 0, GIndex(s, m), std::string(), -1);
        CHECK(InHand(s, birds));
    }
}

// ==== Damia, Sage of Stone ==========================================================================================

TEST_CASE("Gorgons Damia: the upkeep refill draws to seven, only for its controller, never discards")
{
    {
        GameState s = GFresh();
        GPut(s, "Damia, Sage of Stone", 10);
        for (int k = 0; k < 3; ++k) { GHand(s, "Island", 200 + k); }
        REQUIRE(PerformUpkeepDrawToHandSize(s));
        CHECK(s.players[0].hand.size() == 7);
        CHECK(s.players[0].cards_drawn_this_turn == 4);
    }
    {
        GameState s = GFresh();
        GPut(s, "Damia, Sage of Stone", 10);
        for (int k = 0; k < 9; ++k) { GHand(s, "Island", 200 + k); }
        REQUIRE(PerformUpkeepDrawToHandSize(s));
        CHECK(s.players[0].hand.size() == 9);
        CHECK(s.players[0].cards_drawn_this_turn == 0);
    }
    {
        GameState s = GFresh();
        GPut(s, "Damia, Sage of Stone", 10, /*controller=*/1);   // the opponent's: not our upkeep trigger
        REQUIRE(PerformUpkeepDrawToHandSize(s));
        CHECK(s.players[0].hand.empty());
    }
    {   // Library of 2, hand of 3: the third draw meets an empty library -> the game is lost (CR 704.5b).
        GameState s = GFresh(2);
        GPut(s, "Damia, Sage of Stone", 10);
        for (int k = 0; k < 3; ++k) { GHand(s, "Island", 200 + k); }
        CHECK_FALSE(PerformUpkeepDrawToHandSize(s));
        CHECK(s.player_lost_on_draw);
    }
}

TEST_CASE("Gorgons Damia: SkipsDrawStep reads only a REAL permanent its player controls")
{
    GameState s = GFresh();
    CHECK_FALSE(SkipsDrawStep(s, 0));
    GPut(s, "Damia, Sage of Stone", 10, 1);
    CHECK_FALSE(SkipsDrawStep(s, 0));
    CHECK(SkipsDrawStep(s, 1));
    GPut(s, "Damia, Sage of Stone", GameState::kDuelProjectionBase + 5, 0);   // a projection: not ours
    CHECK_FALSE(SkipsDrawStep(s, 0));
}

TEST_CASE("Gorgons Damia: the rollout crossing ends at exactly seven (refill, no draw-step draw)")
{
    GameState r = GFresh();
    GPut(r, "Damia, Sage of Stone", 10);
    for (int k = 0; k < 2; ++k) { GHand(r, "Island", 200 + k); }
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(r));
    CHECK(r.players[0].hand.size() == 7);
    GameState n = GFresh();                                    // control: no Damia -> 2 + the draw step's 1
    for (int k = 0; k < 2; ++k) { GHand(n, "Island", 200 + k); }
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(n));
    CHECK(n.players[0].hand.size() == 3);
}

TEST_CASE("Gorgons Damia: the executor reaches main 1 with seven (UpkeepStep refill + DrawStep skip), matching the rollout")
{
    GameState s = GFresh();
    GPut(s, "Damia, Sage of Stone", 10);
    for (int k = 0; k < 2; ++k) { GHand(s, "Island", 200 + k); }
    GameState exec = s;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    REQUIRE(engine.AdvanceToFirstMainForTest(exec));
    CHECK(exec.players[0].hand.size() == 7);
    GameState roll = s;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    CHECK(roll.players[0].hand.size() == exec.players[0].hand.size());
}

TEST_CASE("Gorgons Damia: refill first, then Phyrexian Arena on top (hand 8, life -1)")
{
    GameState r = GFresh();
    GPut(r, "Damia, Sage of Stone", 10);
    GPut(r, "Phyrexian Arena", 11);
    for (int k = 0; k < 3; ++k) { GHand(r, "Island", 200 + k); }
    const int life = r.players[0].life;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(r));
    CHECK(r.players[0].hand.size() == 8);
    CHECK(r.players[0].life == life - 1);
}
