// Control decks W1-4 (2026-12-24): the batch's artifact activations (SpellEffects.h "W1-4 RESOLVERS", TurnSolver
// EmitW14ArtifactActivations): Shrine of Burning Rage, Ratchet Bomb, Tormod's Crypt, Aetherflux Reservoir.
// Every resolution is the ONE shared resolver both worlds reach through ApplyPermAbility; the rollout path is driven
// through TurnSolver::ApplyPlan (the executor's twin installs the same CounterPingTargetPinScope pin).
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& ADef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
const GenericProvider& AGen()
{
    static const GenericProvider p;
    return p;
}
GameState ABoard()
{
    GameState s;
    s.m_provider          = &AGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k)
    {
        Card c = ADef("Island").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
Permanent& APut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = ADef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* AFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool AInGraveyard(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}
std::vector<Action> AModeActs(const std::vector<Action>& acts, Action::AbilityMode m)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == m) { out.push_back(a); } }
    return out;
}
TurnSolver::Plan AOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}
const std::string kShrine = "Shrine of Burning Rage";
}  // namespace

TEST_CASE("W1-4 Shrine of Burning Rage: a charge counter at our upkeep and per red spell WE cast; not per blue spell")
{
    GameState s = ABoard();
    APut(s, kShrine, 100);
    REQUIRE(PerformUpkeepDrawLossAndSelfReturn(s));
    CHECK(AFind(s, 100)->charge_counters == 1);
    FireOnCastTriggers(s, ADef("Lightning Bolt"), 1);
    CHECK(AFind(s, 100)->charge_counters == 2);
    FireOnCastTriggers(s, ADef("Brainstorm"), 1);
    CHECK(AFind(s, 100)->charge_counters == 2);
    // The opponent's Shrine sees neither our upkeep nor our red cast.
    GameState o = ABoard();
    APut(o, kShrine, 101, /*controller=*/1);
    REQUIRE(PerformUpkeepDrawLossAndSelfReturn(o));
    FireOnCastTriggers(o, ADef("Lightning Bolt"), 1);
    CHECK(AFind(o, 101)->charge_counters == 0);
}

TEST_CASE("W1-4 Shrine of Burning Rage: {3},{T},sac deals its counters to the PINNED target (face or creature)")
{
    GameState s = ABoard();
    APut(s, kShrine, 100).charge_counters = 3;
    {
        GameState f = s;
        const CounterPingTargetPinScope pin(0);
        REQUIRE(PermAbilitySourceLive(f, 0, 100, PermAbilityMode::SacCounterDamage, nullptr));
        ApplyPermAbility(f, 0, 100, PermAbilityMode::SacCounterDamage);
        CHECK(f.players[1].life == 17);
        CHECK(AFind(f, 100) == nullptr);
        CHECK(AInGraveyard(f, 0, 100));
    }
    {
        GameState c = s;
        APut(c, "Llanowar Elves", 200, /*controller=*/1);
        const CounterPingTargetPinScope pin(200);
        REQUIRE(PermAbilitySourceLive(c, 0, 100, PermAbilityMode::SacCounterDamage, nullptr));
        ApplyPermAbility(c, 0, 100, PermAbilityMode::SacCounterDamage);
        CHECK(AFind(c, 200) == nullptr);   // 3 damage kills the 1/1
        CHECK(c.players[1].life == 20);
    }
    // A stale pin (the creature left) is a clean no-op: nothing is paid.
    {
        const CounterPingTargetPinScope pin(777);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 100, PermAbilityMode::SacCounterDamage, nullptr));
    }
    // Tapped: not activatable.
    GameState t = s;
    t.battlefield.back().tapped = true;
    const CounterPingTargetPinScope pin(0);
    CHECK_FALSE(PermAbilitySourceLive(t, 0, 100, PermAbilityMode::SacCounterDamage, nullptr));
}

TEST_CASE("W1-4 Shrine of Burning Rage: the search fans the face + one variant per opposing creature class (rollout)")
{
    GameState s = ABoard();
    APut(s, kShrine, 100).charge_counters = 2;
    for (int k = 0; k < 3; ++k) { APut(s, "Mountain", 10 + k); }
    APut(s, "Llanowar Elves", 200, 1);
    APut(s, "Llanowar Elves", 201, 1);   // identical: folds with 200
    const std::vector<Action> acts = AModeActs(TurnSolver::CollectActionsForTest(s, true),
                                               Action::AbilityMode::SacCounterDamage);
    std::set<int> tgts;
    for (const Action& a : acts) { tgts.insert(a.sac_victim_id); CHECK(a.cost.ManaValue() == 3); }
    REQUIRE(tgts.size() == 2);
    CHECK(tgts.count(0) == 1);
    CHECK((tgts.count(200) + tgts.count(201)) == 1);
    // The rollout applies the face variant: {3} paid, Shrine sacrificed, 2 damage.
    Action face;
    for (const Action& a : acts) { if (a.sac_victim_id == 0) { face = a; } }
    GameState r = s;
    TurnSolver::ApplyPlan(r, AOnePlan(face), /*is_pre_combat=*/true);
    CHECK(r.players[1].life == 18);
    CHECK(AFind(r, 100) == nullptr);
    // No Shrine-on-our-side variant ever targets our own face.
    for (const Action& a : acts) { CHECK(a.sac_victim_id != kAbilitySelfTarget); }
}

TEST_CASE("W1-4 Ratchet Bomb: {T} ticks a charge counter; {T},sac destroys each nonland permanent of mana value X")
{
    GameState s = ABoard();
    APut(s, "Ratchet Bomb", 100);
    ApplyPermAbility(s, 0, 100, PermAbilityMode::TapChargeSelf);
    CHECK(AFind(s, 100)->charge_counters == 1);
    APut(s, "Llanowar Elves", 200, 0);     // MV 1, ours
    APut(s, "Llanowar Elves", 201, 1);     // MV 1, theirs
    APut(s, "Sol Ring", 202, 1);           // MV 1 artifact
    APut(s, "Mountain", 204, 1);           // a land is never destroyed
    APut(s, kShrine, 205, 1);              // MV 2: survives X = 1
    for (Permanent& p : s.battlefield) { p.tapped = false; }
    REQUIRE(PermAbilitySourceLive(s, 0, 100, PermAbilityMode::SacDestroyNonlandMvCharge, nullptr));
    ApplyPermAbility(s, 0, 100, PermAbilityMode::SacDestroyNonlandMvCharge);
    CHECK(AFind(s, 100) == nullptr);
    CHECK(AInGraveyard(s, 0, 100));
    CHECK(AFind(s, 200) == nullptr);
    CHECK(AFind(s, 201) == nullptr);
    CHECK(AFind(s, 202) == nullptr);
    CHECK(AFind(s, 204) != nullptr);
    CHECK(AFind(s, 205) != nullptr);
    CHECK(AInGraveyard(s, 1, 201));
}

TEST_CASE("W1-4 Ratchet Bomb: X = 0 sweeps tokens; the search offers tick AND detonate (one family), none when tapped")
{
    GameState s = ABoard();
    APut(s, "Ratchet Bomb", 100);
    Permanent& tok = APut(s, "Llanowar Elves", 300, 1);
    tok.is_token = true;
    tok.card.m_mana_cost = ManaCost{};   // a token created without a mana cost: MV 0
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    CHECK(AModeActs(acts, Action::AbilityMode::TapChargeSelf).size() == 1);
    CHECK(AModeActs(acts, Action::AbilityMode::SacDestroyNonlandMvCharge).size() == 1);
    GameState r = s;
    TurnSolver::ApplyPlan(r, AOnePlan(AModeActs(acts, Action::AbilityMode::SacDestroyNonlandMvCharge)[0]), true);
    CHECK(AFind(r, 300) == nullptr);
    CHECK(AFind(r, 100) == nullptr);
    GameState t = s;
    for (Permanent& p : t.battlefield) { if (p.card.m_number == 100) { p.tapped = true; } }
    const std::vector<Action> none = TurnSolver::CollectActionsForTest(t, true);
    CHECK(AModeActs(none, Action::AbilityMode::TapChargeSelf).empty());
    CHECK(AModeActs(none, Action::AbilityMode::SacDestroyNonlandMvCharge).empty());
}

TEST_CASE("W1-4 Tormod's Crypt: {T},sac exiles the PINNED player's graveyard; a self target exiles the Crypt too")
{
    GameState s = ABoard();
    APut(s, "Tormod's Crypt", 100);
    Card a = ADef("Lightning Bolt").card; a.m_number = 400;
    Card b = ADef("Brainstorm").card;     b.m_number = 401;
    s.players[1].graveyard.push_back(a);
    s.players[0].graveyard.push_back(b);
    {
        GameState o = s;
        const CounterPingTargetPinScope pin(0);
        ApplyPermAbility(o, 0, 100, PermAbilityMode::SacExileGraveyard);
        CHECK(o.players[1].graveyard.empty());
        CHECK(o.players[0].graveyard.size() == 2);   // Brainstorm + the sacrificed Crypt
        CHECK(AInGraveyard(o, 0, 100));
        CHECK(o.exile.size() == 1);
    }
    {
        GameState m = s;
        const CounterPingTargetPinScope pin(kAbilitySelfTarget);
        ApplyPermAbility(m, 0, 100, PermAbilityMode::SacExileGraveyard);
        CHECK(m.players[0].graveyard.empty());        // the Crypt was already there (a cost): exiled with the rest
        CHECK(m.players[1].graveyard.size() == 1);
        CHECK(m.exile.size() == 2);
    }
}

TEST_CASE("W1-4 Tormod's Crypt: one variant per target player, folded to one when both graveyards are empty")
{
    GameState s = ABoard();
    APut(s, "Tormod's Crypt", 100);
    CHECK(AModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::SacExileGraveyard).size() == 1);
    Card b = ADef("Brainstorm").card; b.m_number = 401;
    s.players[1].graveyard.push_back(b);
    const std::vector<Action> acts = AModeActs(TurnSolver::CollectActionsForTest(s, true),
                                               Action::AbilityMode::SacExileGraveyard);
    std::set<int> tgts;
    for (const Action& a : acts) { tgts.insert(a.sac_victim_id); }
    CHECK(tgts == std::set<int>{ kAbilitySelfTarget, 0 });
    // The rollout applies the opponent variant through the same pin.
    for (const Action& a : acts)
    {
        if (a.sac_victim_id != 0) { continue; }
        GameState r = s;
        TurnSolver::ApplyPlan(r, AOnePlan(a), true);
        CHECK(r.players[1].graveyard.empty());
        CHECK(AFind(r, 100) == nullptr);
    }
}

TEST_CASE("W1-4 Aetherflux Reservoir: each spell we cast gains 1 life per spell cast this turn (one gain event)")
{
    GameState s = ABoard();
    APut(s, "Aetherflux Reservoir", 100);
    s.spells_cast_this_turn = 1;
    FireOnCastTriggers(s, ADef("Brainstorm"), 1);
    CHECK(s.players[0].life == 21);
    s.spells_cast_this_turn = 3;
    FireOnCastTriggers(s, ADef("Lightning Bolt"), 1);
    CHECK(s.players[0].life == 24);
    // The opponent's Reservoir does not see our casts.
    GameState o = ABoard();
    APut(o, "Aetherflux Reservoir", 101, 1);
    o.spells_cast_this_turn = 2;
    FireOnCastTriggers(o, ADef("Brainstorm"), 1);
    CHECK(o.players[1].life == 20);
}

TEST_CASE("W1-4 Aetherflux Reservoir: pay 50 life for 50 damage -- payable only at 50+, searched target, rollout kill")
{
    GameState s = ABoard();
    APut(s, "Aetherflux Reservoir", 100);
    s.players[0].life = 49;
    {
        const CounterPingTargetPinScope pin(0);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 100, PermAbilityMode::PayLifeDamage, nullptr));
    }
    CHECK(AModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::PayLifeDamage).empty());
    s.players[0].life = 50;   // legal, but paying to 0 is a self-kill: never offered (the dominance fold)
    CHECK(AModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::PayLifeDamage).empty());
    s.players[0].life = 60;
    const std::vector<Action> acts = AModeActs(TurnSolver::CollectActionsForTest(s, true),
                                               Action::AbilityMode::PayLifeDamage);
    REQUIRE(acts.size() == 1);
    CHECK(acts[0].sac_victim_id == 0);
    CHECK(acts[0].direct_damage == 50);
    GameState r = s;
    TurnSolver::ApplyPlan(r, AOnePlan(acts[0]), true);
    CHECK(r.players[0].life == 10);
    CHECK(r.players[1].life == -30);
    CHECK(AFind(r, 100) != nullptr);   // no sacrifice, no {T}
    CHECK_FALSE(AFind(r, 100)->tapped);
}

// ---- Atemsis, All-Seeing (W1-4): the loot rides the Magus of the Bazaar TapDraw route; the reveal alt-win is
// SpellEffects.h ResolveHandMvAltWin, fired from Combat.cpp after each combat-damage event to the opponent.
namespace
{
void AHand(GameState& s, const std::vector<std::string>& names)
{
    int n = 500;
    for (const std::string& nm : names)
    {
        Card c = ADef(nm).card;
        c.m_number = n++;
        s.players[0].hand.push_back(c);
    }
}
const std::string kAtemsis = "Atemsis, All-Seeing";
}  // namespace

TEST_CASE("W1-4 Atemsis: distinct hand mana values -- lands are 0, duplicates count once")
{
    GameState s = ABoard();
    AHand(s, { "Island", "Lightning Bolt", kShrine, "Phyrexian Arena", "Aetherflux Reservoir" });
    CHECK(CountDistinctHandManaValues(s, 0) == 5);
    AHand(s, { "Mountain", "Llanowar Elves" });   // 0 and 1 again: no new class
    CHECK(CountDistinctHandManaValues(s, 0) == 5);
    AHand(s, { "Alhammarret's Archive" });         // 5: the sixth class
    CHECK(CountDistinctHandManaValues(s, 0) == 6);
}

TEST_CASE("W1-4 Atemsis: the reveal wins iff six classes (the may-fold); only the active player's Atemsis")
{
    GameState s = ABoard();
    APut(s, kAtemsis, 100);
    AHand(s, { "Island", "Lightning Bolt", kShrine, "Phyrexian Arena", "Aetherflux Reservoir" });
    CHECK_FALSE(ResolveHandMvAltWin(s, 0));
    CHECK_FALSE(s.won_by_effect);
    AHand(s, { "Alhammarret's Archive" });
    CHECK(ResolveHandMvAltWin(s, 0));
    CHECK(s.won_by_effect);
    CHECK(OpponentHasLost(s));
    // A non-Atemsis connector never wins, whatever the hand.
    GameState e = ABoard();
    APut(e, "Llanowar Elves", 101);
    AHand(e, { "Island", "Lightning Bolt", kShrine, "Phyrexian Arena", "Aetherflux Reservoir", "Alhammarret's Archive" });
    CHECK_FALSE(ResolveHandMvAltWin(e, 0));
    // The opponent's Atemsis on our turn: no win for anyone here.
    GameState o = ABoard();
    APut(o, kAtemsis, 102, 1);
    AHand(o, { "Island", "Lightning Bolt", kShrine, "Phyrexian Arena", "Aetherflux Reservoir", "Alhammarret's Archive" });
    CHECK_FALSE(ResolveHandMvAltWin(o, 0));
}

TEST_CASE("W1-4 Atemsis: the {2}{U},{T} loot is offered only once it can tap (summoning sickness)")
{
    GameState s = ABoard();
    // The Islands go in FIRST: APut returns a reference into s.battlefield, which a later push_back may reallocate.
    for (int k = 0; k < 3; ++k) { APut(s, "Island", 10 + k); }
    Permanent& a = APut(s, kAtemsis, 100);
    a.entered_this_turn = true;
    CHECK(AModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::TapDraw).empty());
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 100) { p.entered_this_turn = false; } }
    CHECK_FALSE(AModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::TapDraw).empty());
}

// ---- Thalia and The Gitrog Monster (W1-4): the mandatory attack-trigger sacrifice on the fling pin, then a draw.
namespace
{
const std::string kGitrog = "Thalia and The Gitrog Monster";
int AIndexOf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i) { if (s.battlefield[i].card.m_number == number) { return i; } }
    return -1;
}
}  // namespace

TEST_CASE("W1-4 Gitrog: victim classes = every creature and land we control (itself included), identity-folded")
{
    GameState s = ABoard();
    APut(s, kGitrog, 100);
    APut(s, "Mountain", 10);
    APut(s, "Mountain", 11);          // identical: folds with 10
    APut(s, "Llanowar Elves", 12);
    APut(s, kShrine, 13);             // an artifact: never a victim
    APut(s, "Mountain", 14, 1);       // the opponent's: never a victim
    const std::vector<int> c = GitrogVictimClasses(s, 0);
    CHECK(c.size() == 3);             // Mountain class, Elves, Gitrog
    CHECK(c.front() == 10);           // lands first (order only)
    CHECK(std::find(c.begin(), c.end(), 100) != c.end());
    CHECK(std::find(c.begin(), c.end(), 13) == c.end());
}

TEST_CASE("W1-4 Gitrog: the PINNED victim is sacrificed, then a card is drawn; attacker positions are repaired")
{
    GameState s = ABoard();
    APut(s, "Mountain", 10);
    APut(s, kGitrog, 100);
    APut(s, "Llanowar Elves", 12);
    {
        GameState g = s;
        std::vector<int> atk{ AIndexOf(g, 100), AIndexOf(g, 12) };
        g.scripted_fling_victim = 10;
        const std::size_t hand0 = g.players[0].hand.size();
        FireAttackSacGitrog(g, 0, atk, 2);
        CHECK(AFind(g, 10) == nullptr);
        CHECK(AInGraveyard(g, 0, 10));
        CHECK(g.players[0].hand.size() == hand0 + 1);
        CHECK(g.scripted_fling_victim == -1);   // consumed
        REQUIRE(atk.size() == 2);
        CHECK(g.battlefield[static_cast<std::size_t>(atk[0])].card.m_number == 100);
        CHECK(g.battlefield[static_cast<std::size_t>(atk[1])].card.m_number == 12);
    }
    {
        GameState g = s;
        std::vector<int> atk{ AIndexOf(g, 100), AIndexOf(g, 12) };
        g.scripted_fling_victim = 100;   // it may sacrifice itself: it drops out of the attack
        FireAttackSacGitrog(g, 0, atk, 2);
        CHECK(AFind(g, 100) == nullptr);
        REQUIRE(atk.size() == 1);
        CHECK(g.battlefield[static_cast<std::size_t>(atk[0])].card.m_number == 12);
    }
    {
        // Not attacking: nothing happens, the pin is untouched.
        GameState g = s;
        std::vector<int> atk{ AIndexOf(g, 12) };
        g.scripted_fling_victim = 10;
        FireAttackSacGitrog(g, 0, atk, 1);
        CHECK(AFind(g, 10) != nullptr);
        CHECK(g.scripted_fling_victim == 10);
    }
}

// ---- Lashwrithe (W1-4): living weapon (FireOwnEtbTriggersBody), +1/+1 per Swamp (EquipBonusFor /
// EquipAttachDeltaFor), and the {B/P}{B/P} equip: a full ManaCost (CardParams::equip_cost, EquipCostNow) whose Phyrexian
// pips the CollectActions PHYREXIAN post-pass fans into pay-life twins, paid at both Equip apply sites
// (EquipPhyrexianPayment: rollout trailing pass, AIEngine executor).
namespace
{
const std::string kLash = "Lashwrithe";
const Permanent* AGerm(const GameState& s)
{
    for (const Permanent& p : s.battlefield)
    { if (p.is_token && p.card.m_name == "Phyrexian Germ") { return &p; } }
    return nullptr;
}
Action ALashCast(const GameState& s, int number)
{
    const CardDefinition& d = ADef(kLash);
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.card_name  = d.card.m_name;
    a.def        = &d;
    a.cost       = d.card.m_mana_cost;
    a.card_mv    = d.card.m_mana_cost.ManaValue();
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_number == number) { a.hand_index = i; } }
    return a;
}
// Lashwrithe loose on the battlefield (no ETB), a non-sick Llanowar Elves, `swamps` untapped Swamps.
GameState ALashBoard(int swamps, int life)
{
    GameState s = ABoard();
    s.players[0].life = life;
    APut(s, kLash, 100);
    APut(s, "Llanowar Elves", 200);
    for (int k = 0; k < swamps; ++k) { APut(s, "Swamp", 10 + k); }
    return s;
}
std::vector<Action> ALashEquips(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::Equip && a.sac_source_id == 100) { out.push_back(a); } }
    return out;
}
Action ALashEquip(int life_paid)
{
    const CardDefinition& d = ADef(kLash);
    Action a;
    a.kind           = Action::Kind::Equip;
    a.card_name      = d.card.m_name;
    a.def            = &d;
    a.hand_index     = -1;
    a.cost           = *d.params.equip_cost;
    a.cost.StripPhyrexianForLife(life_paid / 2);
    a.phyrexian_life = life_paid;
    a.sac_source_id  = 100;
    a.sac_victim_id  = 200;
    a.is_noncreature = true;
    return a;
}
int AUntappedSwamps(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name == "Swamp" && !p.tapped) { ++n; } }
    return n;
}
void AResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
GameState AExec(const GameState& s, const TurnSolver::Plan& p)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    GameState t = s;
    eng.TakeTurn(t, true, AResolveAll);
    return t;
}
}  // namespace

TEST_CASE("W1-4 Lashwrithe: the equip cost is a full {B/P}{B/P} -- MV 2 for every int reader, never a free equip")
{
    const CardDefinition& d = ADef(kLash);
    REQUIRE(d.params.equip_cost.has_value());
    CHECK(d.params.equip_cost_generic == 0);
    CHECK(d.params.equip_cost->black == 2);
    CHECK(d.params.equip_cost->phyrexian_count == 2);
    CHECK(EquipPrintedCost(d).ManaValue() == 2);
    const GameState s = ALashBoard(2, 20);
    CHECK(EquipCostGenericNow(s, 0, d, 200) == 2);      // fails on the int path: equip_cost_generic 0 = a phantom free equip
    const ManaCost now = EquipCostNow(s, 0, d, 200);
    CHECK(now.black == 2);
    CHECK(now.phyrexian_count == 2);
    CHECK(EquipActionCostNow(s, 0, 100, ManaCost{}, 200) == now);
    // The payment helper: the 4-life twin pays no mana and 4 life; the base pays {B}{B}.
    int life = -1;
    CHECK(EquipPhyrexianPayment(now, 4, life).ManaValue() == 0);
    CHECK(life == 4);
    CHECK(EquipPhyrexianPayment(now, 2, life).black == 1);
    CHECK(life == 2);
    CHECK(EquipPhyrexianPayment(now, 0, life) == now);
    CHECK(life == 0);
    // A cost with no Phyrexian pips left (a metalcraft {0}) takes no life from a stale twin.
    CHECK(EquipPhyrexianPayment(ManaCost{}, 4, life).ManaValue() == 0);
    CHECK(life == 0);
}

TEST_CASE("W1-4 Lashwrithe: living weapon -- a Germ token wearing it, N/N per Swamp, in the executor and the rollout")
{
    GameState s = ABoard();
    for (int k = 0; k < 4; ++k) { APut(s, "Swamp", 10 + k); }
    Card lc = ADef(kLash).card;
    lc.m_number = 100;
    // Executor: the spell resolves through EffectHandler (EnterBattlefield -> the shared own-ETB cascade).
    {
        GameState ex = s;
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = lc;
        e.controller_index = 0;
        REQUIRE(EffectHandler::Resolve(ex, e, ADef(kLash)));
        const Permanent* germ = AGerm(ex);
        REQUIRE(germ != nullptr);                       // fails without living_weapon
        REQUIRE(AFind(ex, 100) != nullptr);
        CHECK(AFind(ex, 100)->equipped_to == germ->card.m_number);
        CHECK(germ->card.IsCreature());
        CHECK(germ->card.HasColor(Color::Black));
        CHECK(EquipBonusFor(*germ, ex).first == 4);     // fails without the per-land term
        CHECK(LethalToughness(*germ, ex) == 4);
        // A fifth Swamp grows it (counted live).
        APut(ex, "Swamp", 14);
        CHECK(LethalToughness(*AGerm(ex), ex) == 5);
    }
    // Rollout: the same cast through ApplyPlan's apply_one.
    {
        GameState ro = s;
        ro.players[0].hand.push_back(lc);
        TurnSolver::ApplyPlan(ro, AOnePlan(ALashCast(ro, 100)), /*is_pre_combat=*/true);
        const Permanent* germ = AGerm(ro);
        REQUIRE(germ != nullptr);
        REQUIRE(AFind(ro, 100) != nullptr);
        CHECK(AFind(ro, 100)->equipped_to == germ->card.m_number);
        CHECK(LethalToughness(*germ, ro) == 4);
    }
}

TEST_CASE("W1-4 Lashwrithe: a Germ with no Swamp dies at once; moving Lashwrithe off a Germ kills it (CR 704.5f)")
{
    // No Swamp: the Germ is created, attached, and swept as a 0/0 inside the same resolution.
    {
        GameState s = ABoard();
        for (int k = 0; k < 4; ++k) { APut(s, "Island", 10 + k); }
        Card lc = ADef(kLash).card;
        lc.m_number = 100;
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = lc;
        e.controller_index = 0;
        REQUIRE(EffectHandler::Resolve(s, e, ADef(kLash)));
        CHECK(AGerm(s) == nullptr);
        REQUIRE(AFind(s, 100) != nullptr);
        CHECK(AFind(s, 100)->equipped_to == 0);         // the Germ's death detached it
    }
    // Re-host: ApplyEquip (the shared attach both worlds use) sweeps the prior host at 0 toughness.
    {
        GameState s = ABoard();
        for (int k = 0; k < 3; ++k) { APut(s, "Swamp", 10 + k); }
        Card lc = ADef(kLash).card;
        lc.m_number = 100;
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = lc;
        e.controller_index = 0;
        REQUIRE(EffectHandler::Resolve(s, e, ADef(kLash)));
        REQUIRE(AGerm(s) != nullptr);
        APut(s, "Llanowar Elves", 200);
        ApplyEquip(s, 0, 100, 200);
        CHECK(AGerm(s) == nullptr);                     // fails without the re-host sweep (the rollout runs no SBA)
        CHECK(AFind(s, 100)->equipped_to == 200);
        CHECK(LethalToughness(*AFind(s, 200), s) == 1 + 3);
    }
}

TEST_CASE("W1-4 Lashwrithe: the search fans each equip into mana / 2-life / 4-life twins, life-gated")
{
    auto count = [](const std::vector<Action>& eq, int life_paid) {
        int n = 0;
        for (const Action& a : eq) { if (a.phyrexian_life == life_paid) { ++n; } }
        return n;
    };
    {
        const std::vector<Action> eq = ALashEquips(ALashBoard(2, 20));
        REQUIRE(count(eq, 0) >= 1);                     // the Elves host at least (rd = +2/+2 from 2 Swamps)
        CHECK(count(eq, 2) == count(eq, 0));            // fails without Kind::Equip in the PHYREXIAN post-pass
        CHECK(count(eq, 4) == count(eq, 0));
        for (const Action& a : eq)
        {
            if (a.phyrexian_life == 0) { CHECK(a.cost.black == 2); CHECK(a.cost.phyrexian_count == 2); }
            if (a.phyrexian_life == 2) { CHECK(a.cost.black == 1); }
            if (a.phyrexian_life == 4) { CHECK(a.cost.ManaValue() == 0); }
        }
    }
    {
        const std::vector<Action> eq = ALashEquips(ALashBoard(2, 4));   // 4 life: paying 4 is never offered
        REQUIRE(count(eq, 0) >= 1);
        CHECK(count(eq, 2) == count(eq, 0));
        CHECK(count(eq, 4) == 0);
    }
    {
        const std::vector<Action> eq = ALashEquips(ALashBoard(2, 2));   // 2 life: mana only
        REQUIRE(count(eq, 0) >= 1);
        CHECK(count(eq, 2) == 0);
        CHECK(count(eq, 4) == 0);
    }
}

TEST_CASE("W1-4 Lashwrithe: the life twins pay life, not mana, in the rollout AND the executor; never to 0")
{
    for (const int life_paid : { 0, 2, 4 })
    {
        CAPTURE(life_paid);
        const GameState s = ALashBoard(2, 20);
        const TurnSolver::Plan p = AOnePlan(ALashEquip(life_paid));
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        const GameState ex = AExec(s, p);
        for (const GameState* g : std::initializer_list<const GameState*>{ &ro, &ex })
        {
            REQUIRE(AFind(*g, 100) != nullptr);
            CHECK(AFind(*g, 100)->equipped_to == 200);
            CHECK(g->players[0].life == 20 - life_paid);              // fails without EquipPhyrexianPayment's life
            CHECK(AUntappedSwamps(*g) == 2 - (4 - life_paid) / 2);    // {B}{B} / {B} / nothing
        }
    }
    // The life gate at apply: a stamped 4-life twin at 4 life is not activated (nothing paid, nothing attached).
    {
        const GameState s = ALashBoard(2, 4);
        const TurnSolver::Plan p = AOnePlan(ALashEquip(4));
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        const GameState ex = AExec(s, p);
        for (const GameState* g : std::initializer_list<const GameState*>{ &ro, &ex })
        {
            CHECK(g->players[0].life == 4);
            CHECK(AFind(*g, 100)->equipped_to == 0);
            CHECK(AUntappedSwamps(*g) == 2);
        }
    }
    // One Swamp: the all-mana equip is unpayable, the 2-life twin pays {B} + 2 life.
    {
        GameState s = ALashBoard(1, 20);
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, AOnePlan(ALashEquip(0)), true);
        CHECK(AFind(ro, 100)->equipped_to == 0);
        CHECK(ro.players[0].life == 20);
        GameState ro2 = s;
        TurnSolver::ApplyPlan(ro2, AOnePlan(ALashEquip(2)), true);
        CHECK(AFind(ro2, 100)->equipped_to == 200);
        CHECK(ro2.players[0].life == 18);
        CHECK(AUntappedSwamps(ro2) == 0);
    }
}
