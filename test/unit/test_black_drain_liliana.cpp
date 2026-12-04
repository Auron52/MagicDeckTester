// Unit tests for Liliana of the Dark Realms (Black Drain, 2026-12-04):
//   +1  search_swamp_to_hand          -- PerformLandSearch to HAND (Swamp subtype), shuffle; fail-to-find legal.
//   -3  swamps_pump_or_shrink_target  -- any creature, +X/+X or -X/-X until EOT (X = own Swamps at resolution);
//                                        a -X kill goes through the zero-toughness SBA sweep and OnCreatureDies.
//   -6  emblem_swamps_tap_bbbb        -- Player::swamp_bbbb_emblem: each own Swamp taps for {B}{B}{B}{B} in every
//                                        payer (executor and rollout shapes), plus the site-9 continuation key.
// Plus the loyalty bookkeeping (3 -> 4, once per turn) and the enumeration of every searched branch.
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& LiDef(const char* name)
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
Card LiCard(const char* name, int number)
{
    Card c = LiDef(name).card;
    c.m_number = number;
    return c;
}
int LiPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = LiCard(name, number);
    p.controller_index = p.owner_index = controller;
    const CardDefinition& d = LiDef(name);
    if (d.params.loyalty_start > 0)
    {
        p.loyalty = d.params.loyalty_start;
        p.counters.Add(Counter::Type::Loyalty, p.loyalty);
    }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
// A def-less 2/2 creature (the opponent's body for the -X kill).
int LiPutBear(GameState& s, int number, int controller)
{
    Permanent p;
    p.card.m_name = "Test Bear";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = 2;
    p.card.m_toughness = 2;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState LiBase(int swamps)
{
    LiDef("Swamp");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < swamps; ++k) { LiPut(s, "Swamp", 100 + k); }
    return s;
}
Permanent* LiByNum(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int LiAbility(const char* effect)
{
    const CardDefinition& d = LiDef("Liliana of the Dark Realms");
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> LiLoyalty(const GameState& s, int walker, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}
ManaCost Black(int n) { ManaCost c; c.black = n; return c; }
}   // namespace

TEST_CASE("Liliana of the Dark Realms: card data")
{
    const CardDefinition& d = LiDef("Liliana of the Dark Realms");
    CHECK(d.card.m_mana_cost.ManaValue() == 4);
    CHECK(d.card.m_mana_cost.black == 2);
    CHECK(d.card.m_mana_cost.generic == 2);
    CHECK(d.card.HasType(CardType::Planeswalker));
    CHECK(d.params.loyalty_start == 3);
    REQUIRE(d.params.loyalty_abilities.size() == 3);
    CHECK(d.params.loyalty_abilities[0].delta == 1);
    CHECK(d.params.loyalty_abilities[0].effect == "search_swamp_to_hand");
    CHECK(d.params.loyalty_abilities[1].delta == -3);
    CHECK(d.params.loyalty_abilities[1].effect == "swamps_pump_or_shrink_target");
    CHECK(d.params.loyalty_abilities[2].delta == -6);
    CHECK(d.params.loyalty_abilities[2].effect == "emblem_swamps_tap_bbbb");
}

TEST_CASE("Liliana +1: a Swamp goes to hand, the library shuffles; loyalty 3 -> 4, once per turn")
{
    GameState s = LiBase(2);
    const int w = 500;
    LiPut(s, "Liliana of the Dark Realms", w);
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(LiCard("Sol Ring", 700 + k)); }
    s.players[0].library.push_back(LiCard("Swamp", 790));
    const int plus = LiAbility("search_swamp_to_hand");
    const std::vector<Action> acts = LiLoyalty(s, w, plus);
    REQUIRE(acts.size() == 1);                 // one distinct pick (the basic Swamp)
    CHECK(acts[0].chosen_x == 1);
    const int shuffles = s.search_count;
    ApplyLoyaltyAbility(s, 0, w, plus, acts[0].enchant_target, std::string(), false, acts[0].chosen_x - 1);
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_name == "Swamp");
    CHECK(s.players[0].library.size() == 6);
    CHECK(s.search_count == shuffles + 1);
    Permanent* lil = LiByNum(s, w);
    REQUIRE(lil != nullptr);
    CHECK(lil->loyalty == 4);
    CHECK(static_cast<bool>(lil->loyalty_activated_this_turn));
    // Once per turn: a second activation is a no-op, and the enumerator offers nothing more.
    ApplyLoyaltyAbility(s, 0, w, plus);
    CHECK(lil->loyalty == 4);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(LiLoyalty(s, w, plus).empty());
}

TEST_CASE("Liliana +1: with no Swamp in the library it is still legal -- finds nothing, still shuffles")
{
    GameState s = LiBase(1);
    const int w = 500;
    LiPut(s, "Liliana of the Dark Realms", w);
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(LiCard("Sol Ring", 700 + k)); }
    const int plus = LiAbility("search_swamp_to_hand");
    const std::vector<Action> acts = LiLoyalty(s, w, plus);
    REQUIRE(acts.size() == 1);
    CHECK(acts[0].chosen_x == 0);
    const int shuffles = s.search_count;
    ApplyLoyaltyAbility(s, 0, w, plus, 0, std::string(), false, acts[0].chosen_x - 1);
    CHECK(s.players[0].hand.empty());
    CHECK(s.players[0].library.size() == 6);
    CHECK(s.search_count == shuffles + 1);
    CHECK(LiByNum(s, w)->loyalty == 4);
}

TEST_CASE("Liliana -3 +X: an own creature with N Swamps gets +N/+N until end of turn; she is binned from 3")
{
    GameState s = LiBase(4);
    const int w = 500;
    LiPut(s, "Liliana of the Dark Realms", w);
    const int hawk = 600;
    LiPut(s, "Vampire Nighthawk", hawk);
    const int minus = LiAbility("swamps_pump_or_shrink_target");
    // Enumeration: every creature x both modes (only the Nighthawk here).
    const std::vector<Action> acts = LiLoyalty(s, w, minus);
    REQUIRE(acts.size() == 2);
    CHECK(acts[0].enchant_target == hawk);
    CHECK(acts[0].chosen_x == 1);
    CHECK(acts[1].chosen_x == 2);
    ApplyLoyaltyAbility(s, 0, w, minus, hawk, std::string(), false, 0);   // mode +X
    Permanent* h = LiByNum(s, hawk);
    REQUIRE(h != nullptr);
    CHECK(h->temp_power_bonus == 4);
    CHECK(h->temp_tough_bonus == 4);
    CHECK(h->EffectivePower() == 6);
    CHECK(LiByNum(s, w) == nullptr);   // 3 - 3 = 0: binned
}

TEST_CASE("Liliana -3 -X: a 2-toughness creature dies through the death path (OnCreatureDies)")
{
    GameState s = LiBase(2);
    const int w = 500;
    const int li = LiPut(s, "Liliana of the Dark Realms", w);
    s.battlefield[static_cast<std::size_t>(li)].loyalty = 4;
    LiPut(s, "Massacre Wurm", 610);        // "Whenever a creature an opponent controls dies, that player loses 2"
    const int bear = 650;
    LiPutBear(s, bear, 1);
    const int minus = LiAbility("swamps_pump_or_shrink_target");
    const std::vector<Action> acts = LiLoyalty(s, w, minus);
    CHECK(acts.size() == 4);   // Wurm x2 modes + the opponent's bear x2 modes
    ApplyLoyaltyAbility(s, 0, w, minus, bear, std::string(), false, 1);   // mode -X, X = 2
    CHECK(LiByNum(s, bear) == nullptr);
    CHECK(s.players[1].life == 18);        // the Wurm's death trigger saw it die
    CHECK(LiByNum(s, w)->loyalty == 1);
    // With no creature anywhere the -3 is not activatable (no enumeration, and a stranded action is a no-op).
    GameState e = LiBase(2);
    LiPut(e, "Liliana of the Dark Realms", w);
    CHECK(LiLoyalty(e, w, minus).empty());
    ApplyLoyaltyAbility(e, 0, w, minus, 12345, std::string(), false, 1);
    CHECK(LiByNum(e, w)->loyalty == 3);
    CHECK_FALSE(static_cast<bool>(LiByNum(e, w)->loyalty_activated_this_turn));
}

TEST_CASE("Liliana -6 emblem: each own Swamp taps for {B}{B}{B}{B} in every payer; the site-9 key appears")
{
    GameState s = LiBase(2);
    LiPut(s, "Swamp", 120, 1);   // the opponent's Swamp is not ours: no bonus for it
    const int w = 500;
    const int li = LiPut(s, "Liliana of the Dark Realms", w);
    s.battlefield[static_cast<std::size_t>(li)].loyalty = 6;
    CHECK(AvailableManaPool(s).Total() == 2);
    const std::vector<uint64_t> before = TurnSolver::SnapshotActivatableAbilities(s);
    ApplyLoyaltyAbility(s, 0, w, LiAbility("emblem_swamps_tap_bbbb"));
    CHECK(static_cast<bool>(s.players[0].swamp_bbbb_emblem));
    CHECK_FALSE(static_cast<bool>(s.players[1].swamp_bbbb_emblem));
    CHECK(LiByNum(s, w) == nullptr);   // 6 - 6 = 0
    CHECK(AnyLandTapBonusLive(s, 0));
    CHECK_FALSE(AnyLandTapBonusLive(s, 1));
    const Permanent& sw = s.battlefield[0];
    CHECK(LandAuraBonus(s, sw) == 3);
    CHECK(PermanentManaYield(s, sw, LiDef("Swamp")) == 4);
    CHECK(LandAuraBonus(s, s.battlefield[2]) == 0);   // the opponent's Swamp
    CHECK(AvailableManaPool(s).Total() == 8);
    CHECK(AvailableManaPool(s).black == 8);
    CHECK(PaymentManaCovers(s, false, 8));
    CHECK_FALSE(PaymentManaCovers(s, false, 9));
    // Executor-shape and rollout-shape greedy payers, and the backtracker: one Swamp pays {B}{B}{B}{B}.
    { GameState t = s; ManaPool pool = AvailableManaPool(t); CHECK(TapForCostShared(t, Black(8), false, &pool, false)); }
    { GameState t = s; CHECK(TapForCostShared(t, Black(8), false, nullptr, true)); }
    { GameState t = s; CHECK_FALSE(TapForCostShared(t, Black(9), false, nullptr, true)); }
    {
        GameState t = s;
        CHECK(TapForCostBacktrack(t, Black(4), false, ManaPool{}));
        int tapped = 0;
        for (const Permanent& q : t.battlefield) { if (q.controller_index == 0 && q.tapped) { ++tapped; } }
        CHECK(tapped == 1);
    }
    // A Swamp in hand is priced at its emblem yield (the land-search / land-drop def reader).
    CHECK(LandTapBonusForDef(s, 0, LiDef("Swamp")).black == 3);
    // The site-9 key: new after the -6 (the board has untapped Swamps), absent before.
    CHECK(TurnSolver::PostEntryActivationPending(s, before));
    const std::vector<uint64_t> after = TurnSolver::SnapshotActivatableAbilities(s);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(s, after));
    // A stamped-off game (no emblem source in the deck) reads nothing.
    GameState off = s;
    off.deck_has_land_tap_bonus = false;
    CHECK(LandAuraBonus(off, off.battlefield[0]) == 0);
}

TEST_CASE("Liliana -6: the emblem folds into the sim key only when held")
{
    GameState a = LiBase(1);
    GameState b = a;
    CHECK(TurnSolver::MidTurnStateKeyOf(a) == TurnSolver::MidTurnStateKeyOf(b));
    b.players[0].swamp_bbbb_emblem = true;
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != TurnSolver::MidTurnStateKeyOf(b));
}
