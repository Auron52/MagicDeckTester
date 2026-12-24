// Control-deck build batch W1-2 (Pinger + walker effects), 2026-12-24. Every case is prefixed "W1-2 " so the integrator
// can filter them (-tc='W1-2*'). Sections, in commit order:
//   * E2  -- a tap ping's damage carries its source: deathtouch / lifelink (CR 702.2b / 702.15b, last-known information)
//            and the Curiosity "deals damage to an opponent" draw (ResolveTapPing -> DealPermanentAbilityDamage).
//   * E1  -- the tap ping is a SEARCHED action (ActivatePermAbility / TapPing, target on sac_victim_id), lockstep in the
//            rollout (TurnSolver::ApplyPlan) and the executor; PG3 -- the end-step sweep is a fold only vs the passive
//            opponent with no timing reader live.
//   * cards -- Basilisk Collar / Gorgon's Head (PG5), Goblin Sharpshooter, Chandra's Spitfire, Master of Cruelties,
//            Razorfin Hunter, Ajani Vengeant, Sorin the Mirthless, Ob Nixilis Reignited, Narset, Parter of Veils.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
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
const CardDefinition& W12Def(const char* name)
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
Card W12Card(const char* name, int number)
{
    Card c = W12Def(name).card;
    c.m_number = number;
    return c;
}
Permanent& W12Put(GameState& s, const char* name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card = W12Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    const CardDefinition& d = W12Def(name);
    if (d.params.loyalty_start > 0)
    {
        p.loyalty = d.params.loyalty_start;
        p.counters.Add(Counter{Counter::Type::Loyalty, p.loyalty});
    }
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
GameState W12Board(int opp_life = 20)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.deck_has_tap_ping   = true;   // StampDeckTraits' stamp for a list with a tap pinger
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(W12Card("Island", 40 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(W12Card("Mountain", 60 + k)); }
    return s;
}
int W12Index(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
const Permanent* W12Find(const GameState& s, int number)
{
    const int i = W12Index(s, number);
    return i < 0 ? nullptr : &s.battlefield[static_cast<std::size_t>(i)];
}
TurnSolver::Plan W12Plan(const std::vector<Action>& acts) { TurnSolver::Plan p; p.actions = acts; return p; }
Action W12Ping(const char* pinger, int number, int target)
{
    Action a;
    a.kind          = Action::Kind::ActivatePermAbility;
    a.card_name     = pinger;
    a.def           = &W12Def(pinger);
    a.hand_index    = -1;
    a.sac_source_id = number;
    a.sac_victim_id = target;
    a.ability_mode  = Action::AbilityMode::TapPing;
    a.chosen_x      = 1;
    a.cost          = ManaCost{};
    return a;
}
Action W12Loyalty(const char* walker, int number, int ability, int target = 0, int keep = -1)
{
    Action a;
    a.kind            = Action::Kind::ActivateLoyalty;
    a.card_name       = walker;
    a.hand_index      = -1;
    a.cost            = ManaCost{};
    a.sac_source_id   = number;
    a.loyalty_ability = ability;
    a.enchant_target  = target;
    a.ponder_keep     = keep;
    a.is_noncreature  = true;
    return a;
}
}   // namespace

// =====================================================================================================================
// E2 -- the tap ping's damage carries its source
// =====================================================================================================================

TEST_CASE("W1-2 E2: a Curiosity'd tap pinger's face ping draws (noncombat damage to an opponent)")
{
    GameState s = W12Board();
    s.deck_has_draw_ping = true;   // the deck holds Curiosity (StampDeckTraits)
    W12Put(s, "Vulshok Sorcerer", 11);
    Permanent& cur = W12Put(s, "Curiosity", 12);
    cur.aura_attached_to = 11;
    const std::size_t hand0 = s.players[0].hand.size();
    const std::size_t lib0  = s.players[0].library.size();
    ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), /*ask_human=*/false);
    CHECK(s.players[1].life == 19);
    CHECK(s.players[0].hand.size() == hand0 + 1);       // fails without E2: ResolveTapPing never fired Curiosity
    CHECK(s.players[0].library.size() == lib0 - 1);
}

TEST_CASE("W1-2 E2: a lifelink pinger gains what its ping deals (face and creature); a deathtouch ping kills any creature")
{
    {
        GameState s = W12Board();
        Permanent& v = W12Put(s, "Vulshok Sorcerer", 11);
        v.card.AddKeyword(Keyword::Lifelink);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false);
        CHECK(s.players[1].life == 19);
        CHECK(s.players[0].life == 21);                 // fails without E2
    }
    {
        GameState s = W12Board();
        Permanent& v = W12Put(s, "Vulshok Sorcerer", 11);
        v.card.AddKeyword(Keyword::Deathtouch);
        v.card.AddKeyword(Keyword::Lifelink);
        W12Put(s, "Gray Merchant of Asphodel", 90, /*controller=*/1);   // a 2/4: only deathtouch kills it with 1
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false, 90);
        CHECK(W12Find(s, 90) == nullptr);               // fails without E2 (1 damage to a 2/4)
        CHECK(s.players[0].life == 21);
        CHECK(s.players[1].life == 20);
    }
    {
        // Last-known information: the keywords are read at activation, not from the post-resolution board.
        GameState s = W12Board();
        W12Put(s, "Vulshok Sorcerer", 11);
        W12Put(s, "Gray Merchant of Asphodel", 90, 1);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false, 90);
        REQUIRE(W12Find(s, 90) != nullptr);             // no deathtouch: 1 damage marked, survives
        CHECK(W12Find(s, 90)->damage == 1);
        CHECK(s.players[0].life == 20);
    }
}
