// Gorgons: VISARA THE DREADFUL ({T}: destroy target creature, it can't be regenerated -- the P18 tap-ability family's
// first NO-DISCARD row), VRASKA THE UNSEEN (+1 combat-damage deterrent until her controller's next turn; -3 destroy
// target nonland permanent, searched; -7 three Assassin tokens whose combat damage to a player loses that player the
// game) and GAZE OF GRANITE ({X}{B}{B}{G}: destroy each nonland permanent with mana value X or less, X searched with the
// sound cheapest-X fold). Covers the params; enumeration (targets, folds, the empty-hand Visara); resolution in BOTH
// worlds (lockstep); the deterrent in combat (regular and first-strike damage) and its expiry; the Assassin's loss; the
// defender leaf; the state keys; the duel's responder and active-side options. Every case fails without the change.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

const CardDefinition& VvDef(const std::string& name)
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

Card VvCard(const std::string& name, int number)
{
    Card c = VvDef(name).card;
    c.m_number = number;
    return c;
}

int VvPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = VvCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int VvWalker(GameState& s, int number, int loyalty, int controller = 0)
{
    const int i = VvPut(s, "Vraska the Unseen", number, controller);
    Permanent& w = s.battlefield[static_cast<std::size_t>(i)];
    w.loyalty = loyalty;
    w.counters.Add(Counter::Type::Loyalty, loyalty);
    return i;
}

GameState VvBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(VvCard("Swamp", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(VvCard("Swamp", 100900 + k)); }
    return s;
}

const Permanent* VvFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int VvIdx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool VvIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

// Visara's activations (the P18 TapDiscardAbility mode, source `src`) and their pinned targets.
std::vector<Action> VvTapActs(const GameState& s, int src)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapDiscardAbility
            && a.sac_source_id == src)
        { out.push_back(a); }
    }
    return out;
}

int VvPinTarget(const Action& a)
{
    TapDiscardPin tp;
    REQUIRE(DecodeTapDiscardPin(a.tutor_target.str(), tp));
    return tp.target;
}

std::vector<Action> VvLoyaltyActs(const GameState& s, int walker, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}

std::vector<Action> VvGazeActs(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Gaze of Granite") { out.push_back(a); }
    }
    return out;
}

TurnSolver::Plan VvOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}

struct VvWorlds
{
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  roll;
    GameState  exec;
    void Run(const GameState& s, const TurnSolver::Plan& plan)
    {
        roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        exec = s;
        eng.TakeTurn(exec, true, [this](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    }
    void Check(const std::function<void(const GameState&)>& f) const
    {
        for (const GameState* g : { &roll, &exec })
        {
            INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
            f(*g);
        }
    }
};

GameState VvFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

void VvOurs(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    VvPut(own, name, number, 0, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

std::vector<Option> VvMenuAt(const GameState& X, const GameState& own, Window w, const std::vector<int>& atk)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.atk_idx = &atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

std::vector<const Option*> VvLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    std::vector<const Option*> out;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { out.push_back(&o); } }
    return out;
}
}   // namespace

TEST_CASE("Gorgons params: Visara's no-discard row, Vraska's three abilities, the Assassin token, Gaze of Granite")
{
    const CardParams& v = VvDef("Visara the Dreadful").params;
    REQUIRE(v.tap_discard_abilities.size() == 1u);
    CHECK(v.tap_discard_abilities[0].effect == "destroy_target_creature");
    CHECK_FALSE(v.tap_discard_abilities[0].discard);
    CHECK(v.tap_discard_abilities[0].no_regen);
    CHECK(v.tap_discard_abilities[0].src_colors == VvDef("Visara the Dreadful").card.m_color_mask);   // load-time stamp
    // Every pre-Gorgons tap row still discards (the default).
    for (const CardParams::TapDiscardAbilityParam& r : VvDef("Jaya Ballard, Task Mage").params.tap_discard_abilities)
    { CHECK(r.discard); }
    const CardParams& w = VvDef("Vraska the Unseen").params;
    REQUIRE(w.loyalty_abilities.size() == 3u);
    CHECK(w.loyalty_abilities[0].delta == 1);
    CHECK(w.loyalty_abilities[0].effect == "walker_deterrent_until_next_turn");
    CHECK(w.loyalty_abilities[1].delta == -3);
    CHECK(w.loyalty_abilities[1].effect == "destroy_target_nonland_permanent");
    CHECK(w.loyalty_abilities[2].delta == -7);
    CHECK(w.loyalty_abilities[2].effect == "assassin_tokens_lose_game");
    CHECK(VvDef("1/1 Assassin Token").params.combat_damage_to_player_loses_game);
    CHECK_FALSE(VvDef("Monastery Swiftspear").params.combat_damage_to_player_loses_game);
    const CardDefinition& g = VvDef("Gaze of Granite");
    CHECK(g.params.destroy_each_nonland_mv_le_x);
    CHECK(g.card.m_mana_cost.x_pips == 1);
    CHECK(g.card.m_mana_cost.ManaValue() == 3);
}

TEST_CASE("Gorgons Visara: offered on an EMPTY hand, one variant per legal creature; never hexproof; not while sick")
{
    GameState s = VvBoard();
    VvPut(s, "Visara the Dreadful", 5);
    VvPut(s, "Llanowar Elves", 100030, 1);
    VvPut(s, "Birds of Paradise", 100032, 1);
    VvPut(s, "Slippery Bogle", 100034, 1);                 // hexproof against us
    VvPut(s, "Forest", 100035, 1);                         // not a creature
    REQUIRE(s.players[0].hand.empty());
    std::set<int> t;
    for (const Action& a : VvTapActs(s, 5))
    {
        t.insert(VvPinTarget(a));
        CHECK(a.discard_name.str().empty());               // nothing is discarded
    }
    CHECK(t.count(100030) == 1);
    CHECK(t.count(100032) == 1);
    CHECK(t.count(100034) == 0);
    CHECK(t.count(100035) == 0);
    GameState sick = s;
    sick.battlefield[static_cast<std::size_t>(VvIdx(sick, 5))].entered_this_turn = true;
    CHECK(VvTapActs(sick, 5).empty());
    GameState tapped = s;
    tapped.battlefield[static_cast<std::size_t>(VvIdx(tapped, 5))].tapped = true;
    CHECK(VvTapActs(tapped, 5).empty());
}

TEST_CASE("Gorgons Visara resolution: the creature dies through a regeneration shield, no card is discarded -- lockstep")
{
    GameState s = VvBoard();
    VvPut(s, "Visara the Dreadful", 5);
    s.players[0].hand.push_back(VvCard("Swamp", 40));    // a card in hand stays there
    const int ei = VvPut(s, "Llanowar Elves", 100030, 1);
    s.battlefield[static_cast<std::size_t>(ei)].regen_shield_b0 = true;
    VvPut(s, "Ulamog, the Ceaseless Hunger", 100031, 1);
    std::optional<Action> pick, indes;
    for (const Action& a : VvTapActs(s, 5))
    {
        if (VvPinTarget(a) == 100030) { pick = a; }
        if (VvPinTarget(a) == 100031) { indes = a; }
    }
    REQUIRE(pick.has_value());
    VvWorlds w;
    w.Run(s, VvOnePlan(*pick));
    w.Check([](const GameState& g) {
        CHECK(VvFind(g, 100030) == nullptr);
        CHECK(VvIn(g.players[1].graveyard, 100030));
        const Permanent* v = VvFind(g, 5);
        REQUIRE(v != nullptr);
        CHECK(v->tapped);
        CHECK(VvIn(g.players[0].hand, 40));
        CHECK(g.players[0].graveyard.empty());
    });
    // An indestructible creature is a legal target and survives (the destroy does nothing).
    REQUIRE(indes.has_value());
    VvWorlds w2;
    w2.Run(s, VvOnePlan(*indes));
    w2.Check([](const GameState& g) { CHECK(VvFind(g, 100031) != nullptr); });
}

TEST_CASE("Gorgons Vraska -3: one variant per legal nonland class; never a land, hexproof, Vraska herself or indestructible")
{
    GameState s = VvBoard();
    VvWalker(s, 5, 5);
    VvPut(s, "Llanowar Elves", 100030, 1);
    VvPut(s, "Sol Ring", 100031, 1);                       // a noncreature nonland permanent
    VvPut(s, "Forest", 100032, 1);                         // a land
    VvPut(s, "Slippery Bogle", 100033, 1);                 // hexproof against us
    VvPut(s, "Ulamog, the Ceaseless Hunger", 100034, 1);   // indestructible: dominated by not activating
    std::set<int> t;
    for (const Action& a : VvLoyaltyActs(s, 5, 1)) { t.insert(a.enchant_target); }
    CHECK(t.count(100030) == 1);
    CHECK(t.count(100031) == 1);
    CHECK(t.count(100032) == 0);
    CHECK(t.count(100033) == 0);
    CHECK(t.count(5) == 0);
    CHECK(t.count(100034) == 0);
    CHECK(t.count(0) == 0);
    // Loyalty 2: the -3 is unpayable.
    GameState low = s;
    low.battlefield[static_cast<std::size_t>(VvIdx(low, 5))].loyalty = 2;
    CHECK(VvLoyaltyActs(low, 5, 1).empty());
}

TEST_CASE("Gorgons Vraska -3 resolution: the pinned permanent is destroyed, loyalty 5 -> 2 -- lockstep; a stale pin pays nothing")
{
    GameState s = VvBoard();
    VvWalker(s, 5, 5);
    VvPut(s, "Llanowar Elves", 100030, 1);
    VvPut(s, "Sol Ring", 100031, 1);
    std::optional<Action> pick;
    for (const Action& a : VvLoyaltyActs(s, 5, 1)) { if (a.enchant_target == 100031) { pick = a; } }
    REQUIRE(pick.has_value());
    VvWorlds w;
    w.Run(s, VvOnePlan(*pick));
    w.Check([](const GameState& g) {
        CHECK(VvFind(g, 100031) == nullptr);
        CHECK(VvIn(g.players[1].graveyard, 100031));
        CHECK(VvFind(g, 100030) != nullptr);
        const Permanent* v = VvFind(g, 5);
        REQUIRE(v != nullptr);
        CHECK(v->loyalty == 2);
    });
    GameState stale = s;
    stale.battlefield.erase(stale.battlefield.begin() + VvIdx(stale, 100031));
    ApplyLoyaltyAbility(stale, 0, 5, 1, /*elk_target=*/100031);
    CHECK(VvFind(stale, 5)->loyalty == 5);                 // nothing paid, nothing substituted
    CHECK(VvFind(stale, 100030) != nullptr);
}

TEST_CASE("Gorgons Vraska +1: loyalty and the deterrent bit in both worlds; it expires at her controller's next turn only")
{
    GameState s = VvBoard();
    VvWalker(s, 5, 5);
    VvPut(s, "Llanowar Elves", 100030, 1);
    const std::vector<Action> acts = VvLoyaltyActs(s, 5, 0);
    REQUIRE(acts.size() == 1u);
    VvWorlds w;
    w.Run(s, VvOnePlan(acts[0]));
    w.Check([](const GameState& g) {
        const Permanent* v = VvFind(g, 5);
        REQUIRE(v != nullptr);
        CHECK(v->loyalty == 6);
        CHECK(static_cast<bool>(v->walker_dmg_destroys));   // GCC: doctest cannot bind a bit-field
    });
    GameState e = w.roll;
    ExpireWalkerDeterrents(e, 1);                          // the opponent's turn begins: still on
    CHECK(static_cast<bool>(VvFind(e, 5)->walker_dmg_destroys));
    ExpireWalkerDeterrents(e, 0);                          // her controller's next turn: gone
    CHECK_FALSE(static_cast<bool>(VvFind(e, 5)->walker_dmg_destroys));
}

TEST_CASE("Gorgons Vraska +1 in combat: a creature that damages her is destroyed; without the bit it survives")
{
    VvDef("Vraska the Unseen");
    auto fight = [](bool deterrent) {
        GameState s = VvFresh();
        s.phase = Phase::Combat;
        const int a = VvPut(s, "Monastery Swiftspear", 20);
        const int vi = VvWalker(s, 7, 5, 1);
        s.battlefield[static_cast<std::size_t>(vi)].walker_dmg_destroys = deterrent;
        s.scripted_combat_reflect = { dmgrx::AttackPwWalkerCode(7), dmgrx::AttackPwAttackerCode(20) };
        ResolveCombatDamage(s, { a }, /*exalted_bonus=*/0, /*collect_descs=*/false);
        return s;
    };
    const GameState on = fight(true);
    CHECK(VvFind(on, 7) != nullptr);
    CHECK(VvFind(on, 7)->loyalty == 4);
    CHECK(VvFind(on, 20) == nullptr);
    CHECK(VvIn(on.players[0].graveyard, 20));
    CHECK(on.players[1].life == 20);
    const GameState off = fight(false);
    CHECK(VvFind(off, 20) != nullptr);
    CHECK(VvFind(off, 7)->loyalty == 4);
}

TEST_CASE("Gorgons Vraska +1: a double striker is destroyed after first-strike damage, before the regular step")
{
    VvDef("Vraska the Unseen");
    GameState s = VvFresh();
    s.phase = Phase::Combat;
    const int a = VvPut(s, "Swiftblade Vindicator", 20);   // 1/1 double strike
    const int vi = VvWalker(s, 7, 5, 1);
    s.battlefield[static_cast<std::size_t>(vi)].walker_dmg_destroys = true;
    s.scripted_combat_reflect = { dmgrx::AttackPwWalkerCode(7), dmgrx::AttackPwAttackerCode(20) };
    ResolveCombatDamage(s, { a }, 0, false);
    CHECK(VvFind(s, 20) == nullptr);
    REQUIRE(VvFind(s, 7) != nullptr);
    CHECK(VvFind(s, 7)->loyalty == 4);                     // one hit, not two
}

TEST_CASE("Gorgons Vraska -7: three Assassins (Vraska dies at 0); an Assassin's combat damage to a player wins -- lockstep")
{
    GameState s = VvBoard();
    VvWalker(s, 5, 7);
    const std::vector<Action> acts = VvLoyaltyActs(s, 5, 2);
    REQUIRE(acts.size() == 1u);
    VvWorlds w;
    w.Run(s, VvOnePlan(acts[0]));
    w.Check([](const GameState& g) {
        int assassins = 0;
        for (const Permanent& p : g.battlefield)
        {
            if (p.controller_index == 0 && p.card.m_name.str() == "1/1 Assassin Token") { ++assassins; }
        }
        CHECK(assassins == 3);
        CHECK(VvFind(g, 5) == nullptr);
        CHECK_FALSE(g.won_by_effect);                      // summoning sick: no attack this turn
    });
    auto hit = [](const std::string& name) {
        GameState c = VvFresh();
        c.phase = Phase::Combat;
        const int a = VvPut(c, name, 20);
        ResolveCombatDamage(c, { a }, 0, false);
        return c;
    };
    const GameState won = hit("1/1 Assassin Token");
    CHECK(won.won_by_effect);
    CHECK(won.players[1].life == 19);
    CHECK_FALSE(hit("Monastery Swiftspear").won_by_effect);
}

TEST_CASE("Gorgons duel: the defender leaf scores an Assassin's win (attacker's won_by_effect) as the defender's loss")
{
    VvDef("Llanowar Elves");
    GameState s = VvFresh();
    s.active_player_index = 0;
    VvPut(s, "Llanowar Elves", 20, 0);
    VvPut(s, "Llanowar Elves", 21, 1);
    const duel::LeafScore alive = duel::DefenderLeaf(s);
    CHECK(alive.tier != 0);
    s.won_by_effect = true;
    const duel::LeafScore dead = duel::DefenderLeaf(s);
    CHECK(dead.tier == 0);
}

TEST_CASE("Gorgons keys: the deterrent bit separates states and crosses the duel snapshot")
{
    GameState a = VvBoard();
    VvWalker(a, 5, 6);
    GameState b = a;
    b.battlefield[0].walker_dmg_destroys = true;
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(b));
    auto snap = [](GameState g) { g.step = Step::Untap; return dominance::Build(g, DefaultProvider()); };
    const dominance::DomSnap sa = snap(a), sb = snap(b);
    // A per-permanent field folds into the permanent's MATCH key (dominance::Build's mfold), not DomSnap::exact; the
    // two states must not merge in either direction (int11: the exact-key form never held for a permanent bit).
    if (sa.comparable && sb.comparable) { CHECK_FALSE(dominance::Covers(sa, sb)); CHECK_FALSE(dominance::Covers(sb, sa)); }
    bool seen = false;
    for (const duel::PubPerm& pp : duel::Snapshot(b).perms)
    {
        if (pp.perm.card.m_number != kProjBase + 5) { continue; }
        seen = true;
        CHECK(static_cast<bool>(pp.perm.walker_dmg_destroys));
    }
    CHECK(seen);
}

TEST_CASE("Gorgons Gaze of Granite: X folded to the cheapest X of each nonempty destroy set; the provider keeps 0..max")
{
    GameState s = VvBoard();
    for (int k = 0; k < 7; ++k) { VvPut(s, "Swamp", 10 + k); }
    VvPut(s, "Forest", 17);                                // 8 mana: X <= 5
    s.players[0].hand.push_back(VvCard("Gaze of Granite", 30));
    VvPut(s, "Keepsake Gorgon", 6);                        // ours, MV 5
    VvPut(s, "Slippery Bogle", 100030, 1);                 // MV 1 (hexproof does not stop a sweep)
    VvPut(s, "Sol Ring", 100031, 1);                       // MV 1
    VvPut(s, "Swiftblade Vindicator", 100032, 1);          // MV 2
    VvPut(s, "Parallax Wave", 100033, 1);                  // MV 4
    VvPut(s, "Ulamog, the Ceaseless Hunger", 100034, 1);   // MV 10, out of reach
    std::set<int> xs;
    for (const Action& a : VvGazeActs(s))
    {
        xs.insert(a.chosen_x);
        CHECK(a.cost.ManaValue() == 3 + a.chosen_x);
    }
    CHECK(xs == std::set<int>{ 1, 2, 4, 5 });              // 0: nothing to destroy; 3: the same set as 2
    const std::vector<int> all = DefaultProvider().XCandidates(s, VvDef("Gaze of Granite"), 5);
    CHECK(all == std::vector<int>{ 0, 1, 2, 3, 4, 5 });
    // An untapped doomed mana source of ours (Birds, MV 1): the DF / DN pre-float pair at every X.
    GameState b = s;
    VvPut(b, "Birds of Paradise", 7);
    std::set<std::string> pins;
    for (const Action& a : VvGazeActs(b)) { if (a.chosen_x == 1) { pins.insert(a.tutor_target.str()); } }
    CHECK(pins == std::set<std::string>{ "DF", "DN" });
}

TEST_CASE("Gorgons Gaze of Granite resolution at X=4: every nonland MV <= 4 dies (both sides), lands and bigger stay -- lockstep")
{
    GameState s = VvBoard();
    for (int k = 0; k < 7; ++k) { VvPut(s, "Swamp", 10 + k); }
    VvPut(s, "Forest", 17);
    s.players[0].hand.push_back(VvCard("Gaze of Granite", 30));
    VvPut(s, "Keepsake Gorgon", 6);                        // ours, MV 5: stays
    VvPut(s, "Sol Ring", 8);                               // ours, MV 1 (tapped below: no pre-float pair)
    s.battlefield.back().tapped = true;
    VvPut(s, "Slippery Bogle", 100030, 1);
    VvPut(s, "Swiftblade Vindicator", 100032, 1);
    VvPut(s, "Parallax Wave", 100033, 1);
    VvPut(s, "Ulamog, the Ceaseless Hunger", 100034, 1);
    VvPut(s, "Forest", 100035, 1);
    std::optional<Action> pick;
    for (const Action& a : VvGazeActs(s)) { if (a.chosen_x == 4) { pick = a; } }
    REQUIRE(pick.has_value());
    VvWorlds w;
    w.Run(s, VvOnePlan(*pick));
    w.Check([](const GameState& g) {
        CHECK(VvFind(g, 6) != nullptr);
        CHECK(VvFind(g, 8) == nullptr);
        CHECK(VvIn(g.players[0].graveyard, 8));
        CHECK(VvFind(g, 100030) == nullptr);
        CHECK(VvFind(g, 100032) == nullptr);
        CHECK(VvFind(g, 100033) == nullptr);
        CHECK(VvIn(g.players[1].graveyard, 100033));
        CHECK(VvFind(g, 100034) != nullptr);
        CHECK(VvFind(g, 100035) != nullptr);
        CHECK(VvIn(g.players[0].graveyard, 30));           // the sorcery itself
    });
}

TEST_CASE("Gorgons duel: Visara is a responder option at X's end step on an empty hand; it kills X's creature")
{
    VvDef("Visara the Dreadful");
    GameState X = VvFresh();
    GameState own = VvFresh();
    VvPut(X, "Llanowar Elves", 7, 0);
    VvPut(X, "Slippery Bogle", 8, 0);                      // hexproof: not offered
    VvOurs(own, X, "Visara the Dreadful", 50);
    REQUIRE(own.players[0].hand.empty());
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0);
    const std::vector<Option> m = VvMenuAt(X, own, Window::EndStep, {});
    const std::vector<const Option*> vs = VvLabelled(m, "Visara the Dreadful (destroy) -> ");
    REQUIRE(vs.size() == 1u);
    GameState x2 = X;
    if (vs[0]->pay_active) { vs[0]->pay_active(x2); }
    REQUIRE(vs[0]->resolve);
    vs[0]->resolve(x2);
    CHECK(VvIdx(x2, 7) < 0);
    CHECK(VvIdx(x2, 8) >= 0);
    GameState o2 = own;
    if (vs[0]->pay) { vs[0]->pay(o2); }
    REQUIRE(VvFind(o2, 50) != nullptr);
    CHECK(VvFind(o2, 50)->tapped);
    CHECK(o2.players[0].graveyard.empty());               // nothing discarded
}

TEST_CASE("Gorgons duel: an untapped Visara may destroy a blocker at our own after-blockers priority")
{
    VvDef("Visara the Dreadful");
    GameState X = VvFresh();
    VvPut(X, "Visara the Dreadful", 40, 0);
    VvPut(X, "Monastery Swiftspear", 41, 0, /*tapped=*/true);   // our attacker
    VvPut(X, "Llanowar Elves", kProjBase + 7, 1);               // the responder's blocker (a projection)
    CHECK((opresp::OffTurnActiveWindows(X) & WindowBit(Window::AfterBlockers)) != 0);
    const std::vector<int> atk{ VvIdx(X, 41) };
    const std::vector<std::vector<int>> blocks{ std::vector<int>{ kProjBase + 7 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> opts;
    opresp::OffTurnActiveOptions(X, site, opts);
    const std::vector<const Option*> vs = VvLabelled(opts, "Visara the Dreadful (destroy) -> ");
    REQUIRE(vs.size() == 1u);
    vs[0]->pay_active(X);
    CHECK(VvIdx(X, kProjBase + 7) < 0);
    REQUIRE(VvFind(X, 40) != nullptr);
    CHECK(VvFind(X, 40)->tapped);
    // A tapped Visara (it attacked): not offered.
    GameState t = X;
    VvPut(t, "Llanowar Elves", kProjBase + 9, 1);
    t.battlefield[static_cast<std::size_t>(VvIdx(t, 40))].tapped = true;
    std::vector<Option> none;
    opresp::OffTurnActiveOptions(t, site, none);
    CHECK(VvLabelled(none, "Visara the Dreadful (destroy)").empty());
}
