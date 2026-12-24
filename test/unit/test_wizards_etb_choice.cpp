// W1-1 sub-batch B ("ETB choice", control-deck Wizards): Sea Gate Oracle, Aether Channeler, and E5 (a Vial put's
// ETB choice is a searched pin, not the provider default).
//
//  * Sea Gate Oracle   etb_dig_count 2 + etb_dig_subtypes ["Card"] + etb_dig_mandatory: the any-card look-take dig,
//                      a MANDATORY take (the human -1 takes the AI's pick), the searched Plan::etbdig_choice on the
//                      cast AND on a Vial put, and the same-name identity fold.
//  * E5                an ActivateVial put of an ETB-CHOICE creature (Trufflesnout's mode) is fanned on the ETB
//                      CHOICE AXIS (chosen_x) and the pin reaches FireOwnEtbTriggers in both worlds.
//  * Aether Channeler  etb_modal_modes [token, bounce_other_nonland, draw]: the searched mode (cast + Vial put), the
//                      bounce target (another nonland permanent, mandatory), executor == rollout.
//
// Every TEST_CASE name starts with "W1-1 " (the integrator's filter: -tc='W1-1*').
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

void EnsureCardsWb()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefWb(const std::string& name)
{
    EnsureCardsWb();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_wb_num = 9100;

int PutWb(GameState& s, const std::string& name, int controller = 0, int charge = 0)
{
    Permanent p;
    p.card              = DefWb(name).card;
    p.card.m_number     = g_wb_num++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.charge_counters   = charge;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

int HandWb(GameState& s, const std::string& name)
{
    Card c = DefWb(name).card; c.m_number = g_wb_num++; s.players[0].hand.push_back(c); return c.m_number;
}

int LibWb(GameState& s, const std::string& name)
{
    Card c = DefWb(name).card; c.m_number = g_wb_num++; s.players[0].library.push_back(c); return c.m_number;
}

// A fresh main phase: no land drop left (a small plan space), `lands` Islands on the battlefield, `top` on top of
// the library (in order) above ten Islands.
GameState FreshWb(int islands, const std::vector<std::string>& top)
{
    EnsureCardsWb();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < islands; ++k) { PutWb(s, "Island"); }
    for (const std::string& n : top) { LibWb(s, n); }
    for (int k = 0; k < 10; ++k) { LibWb(s, "Island"); }
    return s;
}

std::vector<std::string> HandNamesWb(const GameState& s)
{
    std::vector<std::string> v;
    for (const Card& c : s.players[0].hand) { v.push_back(c.m_name.str()); }
    std::sort(v.begin(), v.end());
    return v;
}

bool HasPermWb(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

const Action* ActOfWb(const TurnSolver::Plan& p, Action::Kind k, const std::string& name)
{
    for (const Action& a : p.actions) { if (a.kind == k && a.card_name.str() == name) { return &a; } }
    return nullptr;
}

// Resolve a creature spell of `name` (card number `num`, already removed from the hand by the caller) through the
// executor's EffectHandler, with the stack entry carrying chosen_x.
void ExecResolveWb(GameState& s, const std::string& name, int num, int chosen_x)
{
    const CardDefinition& def = DefWb(name);
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = def.card;
    e.source.m_number  = num;
    e.controller_index = 0;
    e.chosen_x         = chosen_x;
    EffectHandler::Resolve(s, e, def);
}

}   // namespace

// =====================================================================================================================
// Sea Gate Oracle
// =====================================================================================================================

TEST_CASE("W1-1 Sea Gate Oracle: the \"Card\" filter matches every card type")
{
    CHECK(CardMatchesTypeName(DefWb("Island").card, "Card"));
    CHECK(CardMatchesTypeName(DefWb("Counterspell").card, "Card"));
    CHECK(CardMatchesTypeName(DefWb("Llanowar Elves").card, "Card"));
    CHECK(CardMatchesTypeName(DefWb("Aether Vial").card, "Card"));
    // Unchanged for the type names and a subtype miss.
    CHECK_FALSE(CardMatchesTypeName(DefWb("Island").card, "Creature"));
    CHECK_FALSE(CardMatchesTypeName(DefWb("Island").card, "Cards"));
}

TEST_CASE("W1-1 Sea Gate Oracle: each pin takes one look into hand and bottoms the other; executor == rollout")
{
    const CardParams& pp = DefWb("Sea Gate Oracle").params;
    REQUIRE(pp.etb_dig_count == 2);
    REQUIRE(pp.etb_dig_mandatory);
    for (int pin : { -1, 0, 1 })
    {
        GameState s = FreshWb(0, { "Counterspell", "Llanowar Elves" });
        const std::size_t lib0 = s.players[0].library.size();
        {
            ScriptedEtbDig k(pin);
            CHECK(PerformEtbDig(s, 0, pp, nullptr));
        }
        // The base (-1) and pin 0 take the provider's front (the generic ranking = look order); pin 1 the other.
        const std::string want  = pin == 1 ? "Llanowar Elves" : "Counterspell";
        const std::string other = pin == 1 ? "Counterspell" : "Llanowar Elves";
        CHECK(HandNamesWb(s) == std::vector<std::string>{ want });
        CHECK(s.players[0].library.size() == lib0 - 1);
        CHECK(s.players[0].library.back().m_name.str() == other);   // the other card on the BOTTOM
        CHECK(s.players[0].library.front().m_name.str() == "Island");
    }
    // Executor (EffectHandler, the cast resolution) == rollout (TurnSolver::ApplyPlan) under each searched pin.
    GameState s = FreshWb(3, { "Counterspell", "Llanowar Elves" });
    HandWb(s, "Sea Gate Oracle");
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActOfWb(p, Action::Kind::CastFromHand, "Sea Gate Oracle") == nullptr) { continue; }
        pins.insert(p.etbdig_choice);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState ex = s;
        const int num = ex.players[0].hand.back().m_number;
        ex.players[0].hand.pop_back();
        {
            ScriptedEtbDig k(p.etbdig_choice);
            ExecResolveWb(ex, "Sea Gate Oracle", num, 0);
        }
        CHECK(HandNamesWb(roll) == HandNamesWb(ex));
        CHECK(roll.players[0].library.back().m_name == ex.players[0].library.back().m_name);
    }
    // The search fans BOTH picks: the base (the provider's front) and one variant for the second look.
    CHECK(pins == std::set<int>{ -1, 1 });
}

TEST_CASE("W1-1 Sea Gate Oracle: two same-name looks fold to ONE option (no duplicate variant)")
{
    GameState s = FreshWb(3, { "Counterspell", "Counterspell" });
    HandWb(s, "Sea Gate Oracle");
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActOfWb(p, Action::Kind::CastFromHand, "Sea Gate Oracle") != nullptr) { pins.insert(p.etbdig_choice); }
    }
    CHECK(pins == std::set<int>{ -1 });
    // The fold itself.
    std::vector<Card> ex{ DefWb("Island").card, DefWb("Island").card, DefWb("Counterspell").card };
    std::vector<int> ranked{ 0, 1, 2 };
    FoldSameNameDigRanks(ex, ranked);
    CHECK(ranked == std::vector<int>{ 0, 2 });
}

TEST_CASE("W1-1 Sea Gate Oracle: an Aether Vial put fans the dig pick too")
{
    GameState s = FreshWb(0, { "Counterspell", "Llanowar Elves" });
    PutWb(s, "Aether Vial", 0, /*charge=*/3);
    HandWb(s, "Sea Gate Oracle");
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActOfWb(p, Action::Kind::ActivateVial, "Sea Gate Oracle") == nullptr) { continue; }
        pins.insert(p.etbdig_choice);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        CHECK(HasPermWb(roll, "Sea Gate Oracle"));
        CHECK(HandNamesWb(roll) == std::vector<std::string>{ p.etbdig_choice == 1 ? "Llanowar Elves" : "Counterspell" });
    }
    CHECK(pins == std::set<int>{ -1, 1 });
}

TEST_CASE("W1-1 Sea Gate Oracle: the human dig chooser cannot decline (mandatory); a 'may' dig still can")
{
    std::string role_seen;
    DigChooser decline = [&role_seen](const GameState&, int, const std::string&, const std::vector<Card>&,
                                      const std::vector<int>&, int) -> int
    {
        role_seen = g_play_dig_role != nullptr ? std::string(g_play_dig_role) : std::string();
        return -1;
    };
    DigChooser* const saved = g_play_dig_chooser;
    g_play_dig_chooser = &decline;
    // Mandatory: -1 takes the AI's pick (the provider front), never nothing.
    GameState s = FreshWb(0, { "Counterspell", "Llanowar Elves" });
    CHECK(PerformEtbDig(s, 0, DefWb("Sea Gate Oracle").params, nullptr));
    CHECK(HandNamesWb(s) == std::vector<std::string>{ "Counterspell" });
    CHECK(role_seen == "dig_take_one");
    // Byte-identity guard: the same look as a "may" dig (no etb_dig_mandatory) still declines, with no role.
    role_seen = "unset";
    GameState t = FreshWb(0, { "Counterspell", "Llanowar Elves" });
    const std::size_t lib0 = t.players[0].library.size();
    CHECK_FALSE(PerformLookTakeDig(t, 0, 2, { "Card" }, -1, "may dig"));
    CHECK(t.players[0].hand.empty());
    CHECK(t.players[0].library.size() == lib0);
    CHECK(role_seen.empty());
    g_play_dig_chooser = saved;
}
