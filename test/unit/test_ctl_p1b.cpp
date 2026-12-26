// P1b (control decks, docs/design/control-decks-integration-plan.md §5 P1, the ABILITIES and TRIGGERS half): THE TYPED
// DESTROY-TARGET ROUTE's activations and combat triggers, plus the E4 remainder.
//   * Strip Mine / Wasteland ({T}, sacrifice: destroy target (nonbasic) land; PermAbilityMode::SacDestroyLand), Sylvok
//     Replica ({G}, sacrifice: artifact or enchantment; SacDestroyTarget), Gorilla Shaman ({X}{X}{1}: noncreature
//     artifact with MV X; DestroyArtifactMvX -- X fixed by the searched target): one activation variant per class,
//     pinned on sac_victim_id, the root's S13 own-target prune, lockstep;
//   * Trygon Predator / Deus of Calamity / Sword of Sinew and Steel: CombatDestroyMenu, the destroy field of the
//     combat-time pin (bits 12-15), FireCombatDamageDestroy by rank, the main-phase fan;
//   * the pin helpers leave the dig and proliferate halves byte-identical;
//   * E4 remainder: Fulminator Mage / Curious Farm Animals sacrifice-outlet targets and Foundation Breaker's optional
//     ETB outside the duel are searched ("OT<n>");
//   * the land ORDER's fetchland-last tier.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& PbDef(const std::string& name)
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

Card PbCard(const std::string& name, int number)
{
    Card c = PbDef(name).card;
    c.m_number = number;
    return c;
}

// Returns the battlefield INDEX of the new permanent.
int PbPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = PbCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState PbBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(PbCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(PbCard("Plains", 100900 + k)); }
    return s;
}

const Permanent* PbFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool PbIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

std::vector<Action> PbModeActs(const GameState& s, Action::AbilityMode m)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == m) { out.push_back(a); } }
    return out;
}

std::set<int> PbTargets(const std::vector<Action>& acts)
{
    std::set<int> out;
    for (const Action& a : acts) { out.insert(a.sac_victim_id); }
    return out;
}

TurnSolver::Plan PbOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}

// Every distinct tutor_target pin a single-action plan of `kind` naming `name` carries.
std::set<std::string> PbPins(const std::vector<TurnSolver::Plan>& plans, const std::string& name, Action::Kind kind)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind != kind || a.card_name.str() != name) { continue; }
        out.insert(a.tutor_target.str());
    }
    return out;
}

std::optional<TurnSolver::Plan> PbPlan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                       Action::Kind kind, const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == kind && a.card_name.str() == name && a.tutor_target.str() == pin) { return p; }
    }
    return std::nullopt;
}

struct PbWorlds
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
}   // namespace

TEST_CASE("P1b params: the seven cards carry their route params")
{
    CHECK(PbDef("Strip Mine").params.tap_sac_destroy_land);
    CHECK_FALSE(PbDef("Strip Mine").params.tap_sac_destroy_land_nonbasic_only);
    CHECK(PbDef("Wasteland").params.tap_sac_destroy_land);
    CHECK(PbDef("Wasteland").params.tap_sac_destroy_land_nonbasic_only);
    REQUIRE(PbDef("Sylvok Replica").params.sac_self_destroy_art_ench_cost.has_value());
    CHECK(PbDef("Sylvok Replica").params.sac_self_destroy_art_ench_cost->ManaValue() == 1);
    REQUIRE(PbDef("Gorilla Shaman").params.destroy_noncreature_artifact_mv_x_cost.has_value());
    CHECK(GorillaShamanCostFor(PbDef("Gorilla Shaman"), 0).ManaValue() == 1);
    CHECK(GorillaShamanCostFor(PbDef("Gorilla Shaman"), 2).ManaValue() == 5);
    CHECK(PbDef("Trygon Predator").params.combat_damage_self_destroy_art_ench_of_player);
    CHECK(PbDef("Deus of Calamity").params.damage_to_opponent_min_destroy_land == 6);
    const CardParams& sw = PbDef("Sword of Sinew and Steel").params;
    CHECK(sw.equip_combat_damage_player_destroy_pw_artifact);
    CHECK(sw.equip_power_bonus == 2);
    CHECK(sw.equip_tough_bonus == 2);
    // The goldfish lock trait: land destruction IN, artifact-only destruction OUT.
    auto deck_with = [](const char* card) {
        Decklist d;
        for (int k = 0; k < 4; ++k) { d.mainboard.push_back(PbCard(card, 1 + k)); }
        for (int k = 0; k < 20; ++k) { d.mainboard.push_back(PbCard("Mountain", 10 + k)); }
        return d;
    };
    CHECK(GoldFishRunner::DeckMayLockOpponent(deck_with("Strip Mine")));
    CHECK(GoldFishRunner::DeckMayLockOpponent(deck_with("Deus of Calamity")));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(deck_with("Gorilla Shaman")));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(deck_with("Trygon Predator")));
}

TEST_CASE("P1b Strip Mine / Wasteland: one variant per opposing land class; own lands pruned; Wasteland skips basics")
{
    GameState s = PbBoard();
    PbPut(s, "Strip Mine", 5);
    PbPut(s, "Forest", 6);
    PbPut(s, "Mountain", 100030, 1);
    PbPut(s, "Mountain", 100031, 1);                      // the same class as 100030 (two untapped basic Mountains)
    PbPut(s, "Stomping Ground", 100032, 1);
    const std::vector<Action> sm = PbModeActs(s, Action::AbilityMode::SacDestroyLand);
    const std::set<int> t = PbTargets(sm);
    CHECK(t.size() == 2u);
    CHECK(t.count(100032) == 1);
    CHECK(t.count(100030) + t.count(100031) == 1);
    CHECK(t.count(5) == 0);                                // never the source itself (a fizzling, dominated variant)
    CHECK(t.count(6) == 0);                                // the root's S13 own-target prune
    for (const Action& a : sm) { CHECK(a.sac_source_id == 5); }

    GameState w = PbBoard();
    PbPut(w, "Wasteland", 5);
    PbPut(w, "Mountain", 100030, 1);
    PbPut(w, "Stomping Ground", 100032, 1);
    CHECK(PbTargets(PbModeActs(w, Action::AbilityMode::SacDestroyLand)) == std::set<int>{ 100032 });
    // Tapped: nothing (the {T} is part of the cost).
    for (Permanent& p : w.battlefield) { if (p.card.m_number == 5) { p.tapped = true; } }
    CHECK(PbModeActs(w, Action::AbilityMode::SacDestroyLand).empty());
}

TEST_CASE("P1b Strip Mine resolution: sacrificed as a cost, the pinned land destroyed -- lockstep; stale pin no-op")
{
    GameState s = PbBoard();
    PbPut(s, "Strip Mine", 5);
    PbPut(s, "Mountain", 100030, 1);
    PbPut(s, "Stomping Ground", 100032, 1);
    std::optional<Action> pick;
    for (const Action& a : PbModeActs(s, Action::AbilityMode::SacDestroyLand))
    { if (a.sac_victim_id == 100032) { pick = a; } }
    REQUIRE(pick.has_value());
    PbWorlds w;
    w.Run(s, PbOnePlan(*pick));
    w.Check([](const GameState& g) {
        CHECK(PbFind(g, 5) == nullptr);
        CHECK(PbIn(g.players[0].graveyard, 5));
        CHECK(PbFind(g, 100032) == nullptr);
        CHECK(PbIn(g.players[1].graveyard, 100032));
        CHECK(PbFind(g, 100030) != nullptr);
    });
    // A pinned target gone by resolution: PermAbilitySourceLive refuses; nothing is sacrificed for nothing.
    GameState g = s;
    g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(),
                                       [](const Permanent& p) { return p.card.m_number == 100032; }),
                        g.battlefield.end());
    const TapTargetPumpPinScope pin(100032, 0);
    CHECK_FALSE(PermAbilitySourceLive(g, 0, 5, PermAbilityMode::SacDestroyLand));
}

TEST_CASE("P1b Gorilla Shaman: X priced from the target's MV; artifact creatures and unaffordable X are not offered")
{
    GameState s = PbBoard();
    PbPut(s, "Gorilla Shaman", 7);
    for (int k = 0; k < 4; ++k) { PbPut(s, "Mountain", 10 + k); }
    PbPut(s, "Sol Ring", 100040, 1);                      // MV 1 -> {1}{1}{1} = 3
    PbPut(s, "Ancient Den", 100041, 1);                   // MV 0 -> {1}
    PbPut(s, "Metallic Mimic", 100042, 1);                // an artifact CREATURE: not a target
    PbPut(s, "Lightning Greaves", 100043, 1);             // MV 2 -> 5 > the 4 mana we have
    const std::vector<Action> g = PbModeActs(s, Action::AbilityMode::DestroyArtifactMvX);
    CHECK(PbTargets(g) == std::set<int>{ 100040, 100041 });
    for (const Action& a : g)
    {
        if (a.sac_victim_id == 100040) { CHECK(a.cost.ManaValue() == 3); }
        if (a.sac_victim_id == 100041) { CHECK(a.cost.ManaValue() == 1); }
    }
    // Resolution under the pin destroys exactly that artifact; the Shaman stays.
    GameState r = s;
    {
        const TapTargetPumpPinScope pin(100041, 0);
        REQUIRE(PermAbilitySourceLive(r, 0, 7, PermAbilityMode::DestroyArtifactMvX));
        ApplyPermAbility(r, 0, 7, PermAbilityMode::DestroyArtifactMvX);
    }
    CHECK(PbFind(r, 100041) == nullptr);
    CHECK(PbFind(r, 100040) != nullptr);
    CHECK(PbFind(r, 7) != nullptr);
}

TEST_CASE("P1b Sylvok Replica: {G} needed; never targets itself; the sacrifice is paid on resolution")
{
    GameState s = PbBoard();
    PbPut(s, "Sylvok Replica", 7);
    PbPut(s, "Forest", 10);
    PbPut(s, "Sol Ring", 100040, 1);
    const std::vector<Action> r = PbModeActs(s, Action::AbilityMode::SacDestroyTarget);
    CHECK(PbTargets(r) == std::set<int>{ 100040 });
    GameState m = PbBoard();
    PbPut(m, "Sylvok Replica", 7);
    PbPut(m, "Mountain", 10);
    PbPut(m, "Sol Ring", 100040, 1);
    CHECK(PbModeActs(m, Action::AbilityMode::SacDestroyTarget).empty());   // no {G}
    GameState e = s;
    {
        const TapTargetPumpPinScope pin(100040, 0);
        REQUIRE(PermAbilitySourceLive(e, 0, 7, PermAbilityMode::SacDestroyTarget));
        ApplyPermAbility(e, 0, 7, PermAbilityMode::SacDestroyTarget);
    }
    CHECK(PbFind(e, 7) == nullptr);
    CHECK(PbFind(e, 100040) == nullptr);
}

TEST_CASE("P1b combat pin: the destroy field round-trips and leaves the dig / proliferate halves byte-identical")
{
    CHECK(CombatDestroyRankAt(-1) == -1);
    CHECK(CombatDestroyRankAt(CombatDestroyPinWith(-1, 0)) == 0);
    CHECK(CombatDestroyRankAt(CombatDestroyPinWith(-1, 3)) == 3);
    CHECK(CombatDestroyRankAt(CombatDestroyPinWith(-1, 99)) == kCombatDestroyMaxRank);
    CHECK(CombatDestroyPinSpend(CombatDestroyPinWith(-1, 2)) == -1);
    const int dr[2] = { 1, 2 };
    const int pr[1] = { 4 };
    const int dig = CombatDigPackRanks(dr, 2);
    const int pro = ProlifPackRanks(pr, 1);
    // Pre-P1b pins (bits 12-15 zero): the old formulas.
    for (int v : { dig, pro, CombatPinMerge(dig, pro) })
    {
        const int old = ((v & 0xFFFF) >> 4) | (v & 0x7FFF0000);
        CHECK(CombatDigPinShift(v) == (old != 0 ? old : -1));
    }
    CHECK(CombatPinMerge(dig, pro) == ((dig & 0xFFFF) | (pro & 0x7FFF0000)));
    // With a destroy rank: every half keeps its own bits.
    const int all = CombatDestroyPinWith(CombatPinMerge(dig, pro), 5);
    CHECK(CombatDestroyRankAt(all) == 5);
    CHECK(CombatDigRankAt(all, 0) == 1);
    CHECK(CombatDigRankAt(all, 1) == 2);
    CHECK(ProlifRankAt(all, 0) == 4);
    const int shifted = CombatDigPinShift(all);
    CHECK(CombatDigRankAt(shifted, 0) == 2);              // the dig half advanced one ordinal
    CHECK(CombatDestroyRankAt(shifted) == 5);             // the destroy field stays
    CHECK(ProlifRankAt(shifted, 0) == 4);
    const int spent = CombatDestroyPinSpend(all);
    CHECK(CombatDestroyRankAt(spent) == -1);
    CHECK(CombatDigRankAt(spent, 0) == 1);
    CHECK(ProlifRankAt(spent, 0) == 4);
    // An axis writing the dig half keeps the inherited destroy field (and vice versa).
    const int inh = CombatDestroyPinWith(-1, 2);
    const int r1[1] = { 0 };
    CHECK(CombatDestroyRankAt(CombatPinMerge(CombatDigPackRanks(r1, 1), inh)) == 2);
    CHECK(CombatDestroyRankAt(CombatPinMerge(inh, ProlifPackRanks(r1, 1))) == 2);
}

TEST_CASE("P1b Trygon Predator: menu = each opposing artifact / enchantment class then the decline; rank resolves")
{
    GameState s = PbBoard();
    const int tri = PbPut(s, "Trygon Predator", 7);
    PbPut(s, "Lightning Greaves", 8);                     // ours: never on the damaged player's menu
    PbPut(s, "Sol Ring", 100040, 1);
    PbPut(s, "Ancient Den", 100041, 1);
    PbPut(s, "Mountain", 100042, 1);
    const std::vector<CombatDestroyOption> menu
        = CombatDestroyMenu(s, 0, PbDef("Trygon Predator"), CombatDestroyKind::Trygon, 1);
    REQUIRE(menu.size() == 3u);
    CHECK(menu.back().a == 0);                            // the decline LAST
    std::set<int> firsts{ menu[0].a, menu[1].a };
    CHECK(firsts == std::set<int>{ 100040, 100041 });
    for (int rank = 0; rank < 3; ++rank)
    {
        GameState g = s;
        g.scripted_combat_dig = CombatDestroyPinWith(-1, rank);
        FireCombatDamageDestroy(g, 0, { tri }, { 2 });
        const int target = menu[static_cast<std::size_t>(rank)].a;
        if (target != 0) { CHECK(PbFind(g, target) == nullptr); }
        const int gone = (PbFind(g, 100040) == nullptr) + (PbFind(g, 100041) == nullptr);
        CHECK(gone == (target != 0 ? 1 : 0));
        CHECK(PbFind(g, 8) != nullptr);
        CHECK(CombatDestroyRankAt(g.scripted_combat_dig) == -1);   // spent by the trigger
    }
    // Unpinned = the menu's front.
    GameState u = s;
    FireCombatDamageDestroy(u, 0, { tri }, { 2 });
    CHECK(PbFind(u, menu[0].a) == nullptr);
    // No connection (not in the damaging list) / a dead opponent: nothing.
    GameState d = s;
    d.players[1].life = 0;
    FireCombatDamageDestroy(d, 0, { tri }, { 2 });
    CHECK(PbFind(d, 100040) != nullptr);
    CHECK(PbFind(d, 100041) != nullptr);
}

TEST_CASE("P1b Deus of Calamity: fires only at 6+ damage in one event; mandatory; rank picks the land class")
{
    GameState s = PbBoard();
    const int deus = PbPut(s, "Deus of Calamity", 7);
    PbPut(s, "Mountain", 100030, 1);
    PbPut(s, "Stomping Ground", 100031, 1);
    const std::vector<CombatDestroyOption> menu
        = CombatDestroyMenu(s, 0, PbDef("Deus of Calamity"), CombatDestroyKind::Deus, 1);
    REQUIRE(menu.size() == 2u);                           // no decline: the trigger is mandatory
    GameState five = s;
    FireCombatDamageDestroy(five, 0, { deus }, { 5 });
    CHECK(PbFind(five, 100030) != nullptr);
    CHECK(PbFind(five, 100031) != nullptr);
    for (int rank = 0; rank < 2; ++rank)
    {
        GameState g = s;
        g.scripted_combat_dig = CombatDestroyPinWith(-1, rank);
        FireCombatDamageDestroy(g, 0, { deus }, { 6 });
        CHECK(PbFind(g, menu[static_cast<std::size_t>(rank)].a) == nullptr);
        CHECK(PbFind(g, menu[static_cast<std::size_t>(1 - rank)].a) != nullptr);
    }
}

TEST_CASE("P1b Sword of Sinew and Steel: (planeswalker or none) x (artifact or none), none-none last; host must connect")
{
    GameState s = PbBoard();
    const int host = PbPut(s, "Gorilla Shaman", 7);
    const int sw = PbPut(s, "Sword of Sinew and Steel", 8);
    s.battlefield[static_cast<std::size_t>(sw)].equipped_to = 7;
    PbPut(s, "Sol Ring", 100040, 1);
    const std::vector<CombatDestroyOption> menu
        = CombatDestroyMenu(s, 0, PbDef("Sword of Sinew and Steel"), CombatDestroyKind::Sword, 1);
    // No planeswalker anywhere; artifacts = Sol Ring (the Sword itself is ours: the S13 prune keeps it off).
    REQUIRE(menu.size() == 2u);
    CHECK(menu[0].a == 0);
    CHECK(menu[0].b == 100040);
    CHECK(menu[1].a == 0);
    CHECK(menu[1].b == 0);
    GameState g = s;
    g.scripted_combat_dig = CombatDestroyPinWith(-1, 0);
    FireCombatDamageDestroy(g, 0, { host }, { 3 });
    CHECK(PbFind(g, 100040) == nullptr);
    CHECK(PbFind(g, 8) != nullptr);
    GameState n = s;
    n.scripted_combat_dig = CombatDestroyPinWith(-1, 1);
    FireCombatDamageDestroy(n, 0, { host }, { 3 });
    CHECK(PbFind(n, 100040) != nullptr);
    // The Sword on a creature that did NOT connect: no trigger.
    GameState x = s;
    const int other = PbPut(x, "Trygon Predator", 9);
    FireCombatDamageDestroy(x, 0, { other }, { 2 });       // Trygon's own trigger takes Sol Ring (front) ...
    CHECK(PbFind(x, 8) != nullptr);                        // ... and the unequipped-host Sword adds nothing
}

TEST_CASE("P1b combat destroy fan: a Trygon that can attack fans the main-phase plans over the menu's ranks")
{
    GameState s = PbBoard();
    PbPut(s, "Trygon Predator", 7);
    PbPut(s, "Sol Ring", 100040, 1);
    PbPut(s, "Ancient Den", 100041, 1);
    // Fan a real idle base plan (the Harbinger dig test's route): MainPlansBase can omit the idle plan from an
    // empty-hand frame before AppendSubdecisionAxes is reached, which left EnumerateMainPlans with nothing to fan.
    const std::vector<TurnSolver::Plan> plans = TurnSolver::SubdecisionAxesForTest(s, true, { TurnSolver::Plan{} });
    std::set<int> ranks;
    for (const TurnSolver::Plan& p : plans) { ranks.insert(CombatDestroyRankAt(p.combat_dig_choice)); }
    CHECK(ranks.count(-1) == 1);                          // the base (the provider's front at resolution)
    CHECK(ranks.count(1) == 1);
    CHECK(ranks.count(2) == 1);                           // the decline (menu of 3)
    // No legal target: no fan.
    GameState n = PbBoard();
    PbPut(n, "Trygon Predator", 7);
    const std::vector<TurnSolver::Plan> none = TurnSolver::SubdecisionAxesForTest(n, true, { TurnSolver::Plan{} });
    for (const TurnSolver::Plan& p : none) { CHECK(CombatDestroyRankAt(p.combat_dig_choice) == -1); }
}

TEST_CASE("P1b no-greedy: a plan carrying a Harbinger dig pin is ALSO fanned over the destroy ranks (the product)")
{
    // Garruk's Harbinger and Trygon Predator both able to attack, three Harbinger matches in the library and two
    // opposing artifacts. Before the closure the destroy axis skipped every plan the dig axis had pinned, so a dig
    // variant always destroyed the provider's front. Now some variant pins BOTH a non-front dig rank and a non-front
    // destroy rank, and the dig half of every destroy variant is intact.
    GameState s = PbBoard();
    s.deck_has_combat_damage_dig = true;
    s.players[0].library = Library();
    const char* lib[] = { "Forest", "Thragtusk", "Forest", "Questing Beast", "Elder Gargaroth", "Forest" };
    int n = 0;
    for (const char* nm : lib) { s.players[0].library.push_back(PbCard(nm, 300 + n++)); }
    PbPut(s, "Garruk's Harbinger", 7);
    PbPut(s, "Trygon Predator", 8);
    PbPut(s, "Sol Ring", 100040, 1);
    PbPut(s, "Ancient Den", 100041, 1);
    TurnSolver::Plan base;
    base.land_decided = true;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    bool dig_and_destroy = false, dig_only = false;
    for (const TurnSolver::Plan& p : plans)
    {
        const int dig = CombatDigRankAt(p.combat_dig_choice, 0);
        const int des = CombatDestroyRankAt(p.combat_dig_choice);
        if (dig >= 1 && des >= 1) { dig_and_destroy = true; }
        if (dig >= 1 && des == -1) { dig_only = true; }
    }
    CHECK(dig_only);            // the dig variant itself (destroy at the front) is still a plan
    CHECK(dig_and_destroy);     // ... and so is each of its destroy siblings
    // Every destroy rank is reachable alongside a non-front dig rank (menu = Sol Ring, Ancient Den, decline).
    std::set<int> des_with_dig;
    for (const TurnSolver::Plan& p : plans)
    {
        if (CombatDigRankAt(p.combat_dig_choice, 0) == 1) { des_with_dig.insert(CombatDestroyRankAt(p.combat_dig_choice)); }
    }
    CHECK(des_with_dig == std::set<int>{ -1, 1, 2 });
}

TEST_CASE("P1b E4: Fulminator Mage's target is searched against the goldfish's nonbasic lands -- lockstep")
{
    GameState s = PbBoard();
    PbPut(s, "Fulminator Mage", 7);
    for (int k = 0; k < 3; ++k) { PbPut(s, "Mountain", 10 + k); }
    PbPut(s, "Stomping Ground", 100030, 1);
    PbPut(s, "Blood Crypt", 100031, 1);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::set<std::string> pins = PbPins(plans, "Fulminator Mage", Action::Kind::SacCreatureOutlet);
    CHECK(pins.count(OpposingEtbPin(100030)) == 1);
    CHECK(pins.count(OpposingEtbPin(100031)) == 1);
    const std::optional<TurnSolver::Plan> crypt
        = PbPlan(plans, "Fulminator Mage", Action::Kind::SacCreatureOutlet, OpposingEtbPin(100031));
    REQUIRE(crypt.has_value());
    PbWorlds w;
    w.Run(s, *crypt);
    w.Check([](const GameState& g) {
        CHECK(PbFind(g, 7) == nullptr);
        CHECK(PbFind(g, 100031) == nullptr);              // the searched target, not the provider's pick
        CHECK(PbFind(g, 100030) != nullptr);
    });
    // Only our own nonbasic land legal and no death payoff: the self-only outlet is not offered (dominated).
    GameState o = PbBoard();
    PbPut(o, "Fulminator Mage", 7);
    PbPut(o, "Gruul Turf", 10);
    CHECK(PbPins(TurnSolver::EnumerateMainPlans(o, true), "Fulminator Mage", Action::Kind::SacCreatureOutlet).empty());
}

TEST_CASE("P1b follow-up: the greedy (d0 runner / horizon playout) never sacrifices Fulminator for an unscored goldfish land")
{
    // Landfall Elementals d0 smoke gi201: with nothing else left to do, the activation's eval 0 beat the do-nothing
    // default (-1) and the re-solve sacrificed a 3-power attacker for the goldfish's Overgrown Tomb. The SEARCH keeps the
    // offer (the lockstep test above: a free-turn lock line can pay); the greedy chooser cannot score it.
    GameState s = PbBoard();
    PbPut(s, "Fulminator Mage", 7);
    for (int k = 0; k < 3; ++k) { PbPut(s, "Mountain", 10 + k); }
    PbPut(s, "Stomping Ground", 100030, 1);
    PbPut(s, "Blood Crypt", 100031, 1);
    REQUIRE_FALSE(PbPins(TurnSolver::EnumerateMainPlans(s, true), "Fulminator Mage",
                         Action::Kind::SacCreatureOutlet).empty());
    const TurnSolver::Plan g = TurnSolver::Solve(s, /*is_pre_combat=*/true,
                                                 TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    for (const Action& a : g.actions) { CHECK(a.kind != Action::Kind::SacCreatureOutlet); }
}

TEST_CASE("P1b E4: Curious Farm Animals and Foundation Breaker search the opposing artifact target outside the duel")
{
    GameState s = PbBoard();
    PbPut(s, "Curious Farm Animals", 7);
    for (int k = 0; k < 4; ++k) { PbPut(s, "Forest", 10 + k); }
    PbPut(s, "Sol Ring", 100040, 1);
    PbPut(s, "Ancient Den", 100041, 1);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::set<std::string> pins = PbPins(plans, "Curious Farm Animals", Action::Kind::SacCreatureOutlet);
    CHECK(pins.count(OpposingEtbPin(100040)) == 1);
    CHECK(pins.count(OpposingEtbPin(100041)) == 1);
    const std::optional<TurnSolver::Plan> den
        = PbPlan(plans, "Curious Farm Animals", Action::Kind::SacCreatureOutlet, OpposingEtbPin(100041));
    REQUIRE(den.has_value());
    PbWorlds w;
    w.Run(s, *den);
    w.Check([](const GameState& g) {
        CHECK(PbFind(g, 100041) == nullptr);
        CHECK(PbFind(g, 100040) != nullptr);
    });

    GameState b = PbBoard();
    for (int k = 0; k < 4; ++k) { PbPut(b, "Forest", 10 + k); }
    PbPut(b, "Sol Ring", 100040, 1);
    PbPut(b, "Ancient Den", 100041, 1);
    b.players[0].hand.push_back(PbCard("Foundation Breaker", 30));
    const std::set<std::string> fb
        = PbPins(TurnSolver::EnumerateMainPlans(b, true), "Foundation Breaker", Action::Kind::CastFromHand);
    CHECK(fb.count(OpposingEtbPin(100040)) == 1);
    CHECK(fb.count(OpposingEtbPin(100041)) == 1);
    CHECK(fb.count(std::string()) == 1);                  // the live-board base
}

TEST_CASE("P1b land ORDER: an opposing fetchland sorts last (order only; it stays offered)")
{
    GameState s = PbBoard();
    PbPut(s, "Wooded Foothills", 100050, 1);              // untapped, nonbasic -- but a fetchland
    PbPut(s, "Mountain", 100051, 1, /*tapped=*/true);
    PbPut(s, "Mountain", 100052, 1, /*tapped=*/true);
    const std::vector<int> reps = DestroyTargetSearchReps(s, 0, PbDef("Stone Rain"));
    std::vector<int> nums;
    for (int bi : reps) { nums.push_back(s.battlefield[static_cast<std::size_t>(bi)].card.m_number); }
    REQUIRE(nums.size() == 2u);
    CHECK(nums.back() == 100050);
}

// ---- P1b no-greedy closure (2026-12-25): the SECOND destroy trigger of one combat ----------------------------------
TEST_CASE("P1b no-greedy: the trigger-pin extension's halves round-trip independently; ordinal 0 stays on the combat pin")
{
    const int r[3] = { 2, 0, 13 };
    const int d = DestroyExtWith(-1, r, 3);
    CHECK(DestroyExtRankAt(d, 0) == 2);
    CHECK(DestroyExtRankAt(d, 1) == 0);
    CHECK(DestroyExtRankAt(d, 2) == 13);
    CHECK(DestroyExtRankAt(d, 3) == -1);
    CHECK(DestroyExtPinned(d));
    CHECK_FALSE(MonCleanupPinned(d));
    // The Monument half rides beside it untouched by every destroy-half operation, and vice versa.
    const int f[2] = { MonCleanupField(2, 1), MonCleanupField(0, 0) };
    const int both = MonCleanupWith(d, f, 2);
    CHECK(DestroyExtRankAt(both, 0) == 2);
    CHECK(MonCleanupFieldAt(both, 0) == 6);
    CHECK(MonCleanupFieldAt(both, 1) == 1);
    const int shifted = DestroyExtShift(both);
    CHECK(DestroyExtRankAt(shifted, 0) == 0);
    CHECK(DestroyExtRankAt(shifted, 1) == 13);
    CHECK(MonCleanupFieldAt(shifted, 0) == 6);
    const int combat_over = DestroyExtClear(both);
    CHECK_FALSE(DestroyExtPinned(combat_over));
    CHECK(MonCleanupFieldAt(combat_over, 1) == 1);
    CHECK(MonCleanupClear(MonCleanupClear(both)) == d);
    CHECK(DestroyExtClear(d) == -1);
    CHECK(MonCleanupClear(MonCleanupWith(-1, f, 2)) == -1);
    // Replacing the destroy half keeps the Monument half; an all-unpinned destroy half with no Monument half is -1.
    const int none[1] = { -1 };
    CHECK(DestroyExtWith(-1, none, 1) == -1);
    CHECK(MonCleanupFieldAt(DestroyExtWith(both, r, 1), 0) == 6);
}

TEST_CASE("P1b no-greedy: two Trygons connecting -- the SECOND trigger resolves by its own pin, not the provider's front")
{
    GameState s = PbBoard();
    const int t1 = PbPut(s, "Trygon Predator", 7);
    const int t2 = PbPut(s, "Trygon Predator", 9);
    PbPut(s, "Sol Ring", 100040, 1);
    PbPut(s, "Ancient Den", 100041, 1);
    const std::vector<CombatDestroyOption> menu
        = CombatDestroyMenu(s, 0, PbDef("Trygon Predator"), CombatDestroyKind::Trygon, 1);
    REQUIRE(menu.size() == 3u);
    const int front = menu[0].a, second = menu[1].a;
    // Ordinal 0 declines (rank 2), ordinal 1 takes rank 1 -- the non-front artifact. Before the closure the second
    // trigger read 0 and destroyed the front.
    GameState g = s;
    g.scripted_combat_dig = CombatDestroyPinWith(-1, 2);
    const int r1[1] = { 1 };
    g.scripted_trigger_ext = DestroyExtWith(-1, r1, 1);
    FireCombatDamageDestroy(g, 0, { t1, t2 }, { 2, 2 });
    CHECK(PbFind(g, front) != nullptr);
    CHECK(PbFind(g, second) == nullptr);
    CHECK(CombatDestroyRankAt(g.scripted_combat_dig) == -1);   // ordinal 0 spent
    CHECK(g.scripted_trigger_ext == -1);                        // ordinal 1 spent
    // Both destroy: ordinal 0 takes the front, ordinal 1 rank 0 of the SHRUNK menu (the other artifact).
    GameState b = s;
    b.scripted_combat_dig = CombatDestroyPinWith(-1, 0);
    const int r0[1] = { 0 };
    b.scripted_trigger_ext = DestroyExtWith(-1, r0, 1);
    FireCombatDamageDestroy(b, 0, { t1, t2 }, { 2, 2 });
    CHECK(PbFind(b, front) == nullptr);
    CHECK(PbFind(b, second) == nullptr);
    // A Monument half on the same int is left for the cleanup.
    GameState m = s;
    m.scripted_combat_dig = CombatDestroyPinWith(-1, 2);
    const int f[1] = { MonCleanupField(1, 0) };
    m.scripted_trigger_ext = MonCleanupWith(DestroyExtWith(-1, r1, 1), f, 1);
    FireCombatDamageDestroy(m, 0, { t1, t2 }, { 2, 2 });
    CHECK(PbFind(m, second) == nullptr);
    CHECK_FALSE(DestroyExtPinned(m.scripted_trigger_ext));
    CHECK(MonCleanupFieldAt(m.scripted_trigger_ext, 0) == MonCleanupField(1, 0));
}

TEST_CASE("P1b no-greedy: a plan that brings two destroy triggers fans ordinal 0 x ordinal 1 (every tuple but the base's)")
{
    GameState s = PbBoard();
    PbPut(s, "Trygon Predator", 7);
    PbPut(s, "Trygon Predator", 9);
    PbPut(s, "Sol Ring", 100040, 1);
    PbPut(s, "Ancient Den", 100041, 1);
    TurnSolver::Plan base;
    base.land_decided = true;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    std::set<std::pair<int, int>> tuples;
    int ext_plans = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!DestroyExtPinned(p.trigger_ext_choice)) { continue; }
        ++ext_plans;
        CHECK(CombatDestroyRankAt(p.combat_dig_choice) >= 0);   // ordinal 0 always explicit beside an extension
        tuples.insert({ CombatDestroyRankAt(p.combat_dig_choice), DestroyExtRankAt(p.trigger_ext_choice, 0) });
    }
    CHECK(ext_plans == 8);                                       // 3 x 3 menu ranks, less the base's (0, 0)
    CHECK(tuples.size() == 8u);
    CHECK(tuples.count({ 0, 0 }) == 0);
    CHECK(tuples.count({ 2, 1 }) == 1);                          // decline, then the non-front artifact
    CHECK(tuples.count({ 0, 2 }) == 1);
    // One Trygon: the old one-ordinal fan exactly (no extension).
    GameState one = PbBoard();
    PbPut(one, "Trygon Predator", 7);
    PbPut(one, "Sol Ring", 100040, 1);
    PbPut(one, "Ancient Den", 100041, 1);
    for (const TurnSolver::Plan& p : TurnSolver::SubdecisionAxesForTest(one, true, { base }))
    { CHECK_FALSE(DestroyExtPinned(p.trigger_ext_choice)); }
}

TEST_CASE("P1b no-greedy: the extension is written by the shared post-apply writer in both worlds")
{
    GameState s = PbBoard();
    TurnSolver::Plan p;
    p.land_decided = true;
    const int f[1] = { MonCleanupField(2, 0) };   // a Monument half: survives main phase and combat alike
    p.trigger_ext_choice = MonCleanupWith(-1, f, 1);
    GameState a = s, b = s;
    TurnSolver::WritePostApplyStatePins(a, p);
    CHECK(a.scripted_trigger_ext == p.trigger_ext_choice);
    // An unpinned plan leaves an outer value alone (write-when-set).
    b.scripted_trigger_ext = 12345;
    TurnSolver::WritePostApplyStatePins(b, TurnSolver::Plan{});
    CHECK(b.scripted_trigger_ext == 12345);
}

TEST_CASE("P1b no-greedy: the Harbinger dig product is the full width^ordinals (the old 27 cap is a price now)")
{
    // Three Garruk's Harbingers that can attack and exactly five creature cards in the library: width 5, three
    // ordinals, 125 tuples. Before the closure the product stopped at 25 (the largest power of 5 within 27): the
    // third ordinal always took the provider's front. Now every tuple but the base's is a plan (no decision budget in
    // a unit test, so the price is never read), and the first 25 codes keep their old values (third ordinal unpinned).
    GameState s = PbBoard();
    s.deck_has_combat_damage_dig = true;
    s.players[0].library = Library();
    const char* lib[] = { "Forest", "Thragtusk", "Questing Beast", "Forest", "Elder Gargaroth", "Trygon Predator",
                          "Forest", "Garruk's Harbinger", "Forest" };
    int n = 0;
    for (const char* nm : lib) { s.players[0].library.push_back(PbCard(nm, 300 + n++)); }
    PbPut(s, "Garruk's Harbinger", 7);
    PbPut(s, "Garruk's Harbinger", 8);
    PbPut(s, "Garruk's Harbinger", 9);
    TurnSolver::Plan base;
    base.land_decided = true;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    std::set<int> codes;
    bool third_deep = false, third_only = false;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.combat_dig_choice < 0) { continue; }
        codes.insert(p.combat_dig_choice);
        const int d0 = CombatDigRankAt(p.combat_dig_choice, 0);
        const int d1 = CombatDigRankAt(p.combat_dig_choice, 1);
        const int d2 = CombatDigRankAt(p.combat_dig_choice, 2);
        if (d0 == 4 && d1 == 4 && d2 == 4) { third_deep = true; }
        if (d0 == 0 && d1 == 0 && d2 == 3) { third_only = true; }
        CHECK(d2 != 0);                                     // a third-ordinal 0 is left unpinned (the old codes)
    }
    CHECK(codes.size() == 124u);                            // 5^3, less the base's (0, 0, 0)
    CHECK(third_deep);
    CHECK(third_only);
}
