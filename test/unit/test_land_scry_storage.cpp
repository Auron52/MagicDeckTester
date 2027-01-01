#include <doctest/doctest.h>
#include "ai/TurnSolver.h"
#include "ai/HeuristicArm.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include <algorithm>

namespace
{
using Plan = TurnSolver::Plan;
const CardDefinition& ScryDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card ScryCard(const char* name, int n)
{ Card c = ScryDef(name).card; c.m_number = n; return c; }
void ScryPut(GameState& s, const char* name)
{
    Permanent p; p.card = ScryCard(name, 1000 + static_cast<int>(s.battlefield.size()));
    p.controller_index = p.owner_index = 0; s.battlefield.push_back(std::move(p));
}
void ScryCast(GameState& s, Plan& p, const char* name)
{
    Action a; a.kind = Action::Kind::CastFromHand; a.card_name = name; a.def = &ScryDef(name);
    a.hand_index = static_cast<int>(s.ActivePlayer().hand.size());
    s.ActivePlayer().hand.push_back(ScryCard(name, 300 + a.hand_index));
    p.actions.push_back(std::move(a));
}
struct ScryStorageScope
{
    heurarm::Arm arm = heurarm::t_arm;
    bool searched = g_searched_play;
    ScryStorageScope()
    {
        heurarm::t_arm[heurarm::SCRY_SEARCH_TRIGGERED] = 1;
        heurarm::t_arm[heurarm::PB_LAZY_LAND_SCRY] = 1;
        TurnSolver::SetSearchedPlay(true);
    }
    ~ScryStorageScope() { heurarm::t_arm = arm; TurnSolver::SetSearchedPlay(searched); }
};
GameState ScryBoard(const DecisionProvider& provider)
{
    GameState s; s.m_provider = &provider; s.triad_rules_observable = true;
    s.phase = Phase::PreCombatMain; s.turn_number = 7; s.game_seed = 23261666;
    s.players[0].life = s.players[1].life = 20;
    s.floating_mana.white = s.floating_mana.blue = s.floating_mana.black = 30;
    s.floating_mana.red = s.floating_mana.green = 30;
    s.deck_has_dredge = s.deck_has_land_search = s.deck_has_echo = false;
    s.deck_has_turn_gods = s.deck_has_ondemand_sac = false;
    s.deck_has_demon_triggers = s.deck_has_landfall = false;
    s.deck_has_endstep_reanimate = s.deck_has_upkeep_reanimate = false;
    s.deck_has_soulbond = s.deck_has_draw_ping = false;
    s.deck_has_wild_pair = s.deck_has_sac_power_etb = s.deck_has_enter_dies_choice = false;
    for (int i = 0; i < 8; ++i)
    { s.ActivePlayer().library.push_back(ScryCard(i % 2 ? "Forest" : "Lightning Bolt", 200 + i)); }
    return s;
}
}

TEST_CASE("Land scry storage: live scry surveil and watcher choices match eager sequence and capacities")
{
    ScryStorageScope flags; HumanPlaySuppress autonomous; GenericProvider provider;
    GameState s = ScryBoard(provider);
    Plan p; p.land_decided = true; p.land_to_play = "Temple of Mystery"; p.bp_wave0 = true;
    ScryCast(s, p, "Lightning Bolt");
    bool expect_scry = true, expect_chain = false;
    SUBCASE("scry") {}
    SUBCASE("surveil") { p.land_to_play = "Thundering Falls"; }
    SUBCASE("snow enter trigger")
    { p.land_to_play = "Snow-Covered Island"; ScryPut(s, "Marit Lage's Slumber"); }
    SUBCASE("watcher chain")
    { ScryPut(s, "Galadriel of Lothlórien"); s.deck_has_scry_watcher = true; expect_chain = true; }
    SUBCASE("ordinary land") { p.land_to_play = "Island"; expect_scry = false; }
    SUBCASE("empty library") { s.ActivePlayer().library = Library{}; expect_scry = false; }
    SUBCASE("existing pin") { p.scry_choice = 3; expect_scry = false; }
    SUBCASE("breakpoint sibling") { p.bp_choice = 1; expect_scry = false; }
    const std::vector<Plan> input{p};
    std::size_t lazy = 0;
    const auto got = TurnSolver::LazySubdecisionAxesViewForTest(s, true, input, lazy);
    const bool has_new = std::any_of(got.begin(), got.end(), [](const Plan& q)
    { return q.scry_choice == 1; });
    CHECK(has_new == expect_scry);
    if (expect_chain)
    {
        CHECK(std::any_of(got.begin(), got.end(), [](const Plan& q) { return q.scry_choice >= 2; }));
    }
    bool scry_control_copy = false;
    CHECK(TurnSolver::LazySubdecisionStorageMatchesForTest(s, true, input, nullptr, nullptr, &scry_control_copy));
#if defined(__GLIBCXX__)
    // Positive witness only: a copied std::string sheds its spare capacity exactly in libstdc++; MSVC rounds it up, so
    // the witness cannot arise there. The equality checks above run on every platform.
    if (p.land_to_play == "Temple of Mystery" && expect_scry) { CHECK(scry_control_copy); }
#else
    (void)scry_control_copy;
#endif
    heurarm::t_arm[heurarm::PB_LAZY_LAND_SCRY] = 0;
    std::size_t old_lazy = 0;
    const auto old = TurnSolver::LazySubdecisionAxesViewForTest(s, true, input, old_lazy);
    CHECK(old == got);
    CHECK(old_lazy == 0);
    if (expect_scry) { CHECK(lazy > 0); }
}

TEST_CASE("Land scry storage: width two shares exact Actions across distinct source rows")
{
    ScryStorageScope flags; HumanPlaySuppress autonomous; GenericProvider provider;
    GameState s = ScryBoard(provider);
    Plan p; p.land_decided = true; p.land_to_play = "Temple of Mystery"; p.bp_wave0 = true;
    ScryCast(s, p, "Lightning Bolt");
    // Nested spare storage and a long string distinguish exact immutable records.
    p.actions.front().trick_hand_target = "long recorded target with spare storage";
    p.actions.front().trick_hand_target.reserve(128);
    const Action child = p.actions.front();
    p.actions.front().breakpoint_casts.push_back(child);
    p.actions.front().breakpoint_casts.reserve(5);
    std::vector<Plan> input;
    for (int i = 0; i < 48; ++i)
    {
        Plan row = p; row.value = i;
        for (int j = 0; j < 12; ++j) { row.actions.push_back(p.actions.front()); }
        input.push_back(std::move(row));
    }
    std::size_t pooled = 0, logical = 0;
    CHECK(TurnSolver::LazyLandScryActionCountsForTest(s, input, pooled, logical) == input.size());
    CHECK(logical == 48 * 13);
    CHECK(pooled < logical / 8);
    CHECK(TurnSolver::LazySubdecisionStorageMatchesForTest(s, true, input));
}

TEST_CASE("Land scry storage: mixed initial legend and later whole-list consumers keep every sibling")
{
    ScryStorageScope flags; HumanPlaySuppress autonomous; GenericProvider provider;
    GameState s = ScryBoard(provider);
    Plan initial; initial.land_decided = true; initial.bp_wave0 = true;
    ScryCast(s, initial, "Melira, Sylvok Outcast"); ScryCast(s, initial, "Melira, Sylvok Outcast");
    Plan sc; sc.land_decided = true; sc.land_to_play = "Temple of Mystery"; sc.bp_wave0 = true;
    ScryCast(s, sc, "Silvergill Adept");
    bool expect_legacy_copy_growth = false;
    bool is_pre_combat = true;
    SUBCASE("payment fan forces both initial and scry families through the barrier")
    { ScryPut(s, "Emperor Mihail II"); }
    SUBCASE("all-only Visionary payment fan tests initial-family-first barrier regression")
    {
        expect_legacy_copy_growth = true;
        ScryPut(s, "Leaf-Crowned Visionary");
        ScryCast(s, initial, "Llanowar Elves"); ScryCast(s, sc, "Llanowar Elves");
    }
    SUBCASE("precombat champion barrier sees the scry row's Actions")
    { s.deck_has_prophets = true; ScryCast(s, sc, "Wanderwine Prophets"); }
    SUBCASE("postcombat champion fan retains its scalar copy-growth witness")
    {
        // Precombat intentionally materializes this fan for the later combat axis.
        // Postcombat preserves it, so the final-layout positive witness is reachable.
        is_pre_combat = false; s.phase = Phase::PostCombatMain;
        expect_legacy_copy_growth = true; s.deck_has_prophets = true;
        ScryCast(s, sc, "Wanderwine Prophets");
    }
    SUBCASE("soulbond consumer sees every scry row")
    { s.deck_has_soulbond = s.deck_has_draw_ping = true; ScryPut(s, "Tandem Lookout"); }
    SUBCASE("unrelated lazy putback block keeps its old visibility")
    { ScryCast(s, initial, "Brainstorm"); }
    bool legacy_copy_growth = false;
    CHECK(TurnSolver::LazySubdecisionStorageMatchesForTest(s, is_pre_combat, {initial, sc}, nullptr, &legacy_copy_growth));
#if defined(__GLIBCXX__)
    // Positive witness only: a copied std::string sheds its spare capacity exactly in libstdc++; MSVC rounds it up, so
    // the witness cannot arise there. The equality checks above run on every platform.
    if (expect_legacy_copy_growth) { CHECK(legacy_copy_growth); }
#else
    (void)legacy_copy_growth; (void)expect_legacy_copy_growth;
#endif
}
