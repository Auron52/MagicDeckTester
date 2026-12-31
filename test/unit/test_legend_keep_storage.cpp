#include <doctest/doctest.h>
#include "ai/TurnSolver.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <functional>
TEST_CASE("Legend keep storage: direct families match eager order, capacities and prices")
{
    for (int variant = 0; variant < 64; ++variant)
    {
        CAPTURE(variant);
        CHECK(TurnSolver::LegendKeepStorageMatchesForTest(variant));
    }
}

TEST_CASE("Legend keep storage: initial action rows match eager values, order, capacities and prices")
{
    for (int variant = 0; variant < 64; ++variant)
    {
        CAPTURE(variant);
        CHECK(TurnSolver::LegendKeepStorageMatchesForTest(variant | 64));
    }
}

TEST_CASE("Legend keep storage: mixed blocks preserve projection, copies, appends and selective maps")
{
    for (int variant = 0; variant < 64; ++variant)
    {
        for (int flags : {0, 256, 512, 768})
        {
            CAPTURE(variant); CAPTURE(flags);
            CHECK(TurnSolver::LegendKeepStorageMatchesForTest(variant | 64 | 128 | flags));
        }
    }
}

namespace
{
using Plan = TurnSolver::Plan;
const CardDefinition& LegendDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "missing fixture card: ", name);
    return *d;
}
Card LegendCard(const char* name, int number)
{ Card c = LegendDef(name).card; c.m_number = number; return c; }
void LegendPut(GameState& s, const char* name, int controller = 0)
{
    Permanent p;
    p.card = LegendCard(name, 1000 + static_cast<int>(s.battlefield.size()));
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(std::move(p));
}
void LegendCast(GameState& s, Plan& p, const char* name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = &LegendDef(name);
    a.hand_index = static_cast<int>(s.ActivePlayer().hand.size());
    s.ActivePlayer().hand.push_back(LegendCard(name, 100 + a.hand_index));
    p.actions.push_back(std::move(a));
}
struct LegendProvider : GenericProvider
{
    DigOffer offer;
    bool named_tutor = false;
    mutable std::vector<std::string> tutor_calls;
    std::string TutorTag(const CardParams& p) const
    {
        std::string tag = std::to_string(p.tutor_optional) + ":" + std::to_string(p.tutor_top_count);
        for (const auto& type : p.tutor_types) { tag += ":" + type; }
        return tag;
    }
    std::vector<std::string> TutorCandidates(const GameState& s, int c, const CardParams& p) const override
    { tutor_calls.push_back("size:" + TutorTag(p)); return GenericProvider::TutorCandidates(s, c, p); }
    DigOffer DigOfferAt(const GameState&) const override { return offer; }
    bool LazyCastTriggerTargetFan() const override { return true; }
    bool TutorCastTimeAxis(const CardParams& p) const override
    { tutor_calls.push_back("named:" + TutorTag(p)); return named_tutor; }
};
struct LegendSearched
{
    bool saved = g_searched_play;
    LegendSearched() { TurnSolver::SetSearchedPlay(true); }
    ~LegendSearched() { TurnSolver::SetSearchedPlay(saved); }
};
}

TEST_CASE("Legend keep storage: live axes preserve eager choices, capacities, folds and cache copies")
{
    LegendSearched searched;
    HumanPlaySuppress autonomous;
    LegendProvider provider;
    GameState s;
    s.m_provider = &provider;
    s.triad_rules_observable = true;
    s.deck_has_demon_triggers = s.deck_has_landfall = false;
    s.deck_has_endstep_reanimate = s.deck_has_upkeep_reanimate = false;
    s.deck_has_soulbond = s.deck_has_draw_ping = false;
    s.deck_has_land_search = s.deck_has_dredge = false;
    s.deck_has_turn_gods = s.deck_has_ondemand_sac = false;
    s.deck_has_echo = false;
    s.deck_has_wild_pair = s.deck_has_sac_power_etb = s.deck_has_enter_dies_choice = false;
    s.phase = Phase::PreCombatMain;
    s.turn_number = 7;
    s.game_seed = 732104;
    s.players[0].life = s.players[1].life = 20;
    s.floating_mana.white = s.floating_mana.blue = s.floating_mana.black = 40;
    s.floating_mana.red = s.floating_mana.green = 40;
    for (int i = 0; i < 6; ++i)
    {
        s.ActivePlayer().library.push_back(LegendCard(i % 2 ? "Forest" : "Llanowar Elves", 200 + i));
    }
    Plan p;
    p.land_decided = true;
    p.bp_wave0 = true;
    LegendCast(s, p, "Melira, Sylvok Outcast");
    LegendCast(s, p, "Melira, Sylvok Outcast");
    std::function<bool(const Plan&)> axis;
    bool expect_lazy = false;
    bool expect_tutor_lazy = false;
    bool expect_no_tutor_pin = false;
    bool expect_soulbond = false;
    std::unique_ptr<TurnSolver::BpContinuationScope> continuation;

    SUBCASE("silent axes retain the initial row and original wave marker")
    { expect_lazy = true; axis = [](const Plan& q) { return q.bp_wave0; }; }
    SUBCASE("land scry")
    { p.land_to_play = "Temple of Mystery"; axis = [](const Plan& q) { return q.scry_choice >= 0; }; }
    SUBCASE("optional rad land")
    { p.land_to_play = "Mariposa Military Base"; axis = [](const Plan& q) { return q.rad_mode == 1; }; }
    SUBCASE("resolution tutor")
    {
        LegendCast(s, p, "Demonic Tutor");
        expect_tutor_lazy = true;
        axis = [](const Plan& q) { return q.tutor_choice >= 0; };
    }
    SUBCASE("two resolution tutors consume the first pin across multiple legend names")
    {
        LegendCast(s, p, "Omnath, Locus of Mana"); LegendCast(s, p, "Omnath, Locus of Mana");
        LegendCast(s, p, "Demonic Tutor"); LegendCast(s, p, "Enlightened Tutor");
        s.ActivePlayer().library.push_back(LegendCard("Sol Ring", 410));
        s.ActivePlayer().library.push_back(LegendCard("Aether Vial", 411));
        expect_tutor_lazy = true;
        axis = [](const Plan& q) { return q.tutor_choice >= 0; };
    }
    SUBCASE("optional ETB tutor through Vial")
    {
        LegendCast(s, p, "Flamekin Harbinger"); p.actions.back().kind = Action::Kind::ActivateVial;
        s.ActivePlayer().library.push_back(LegendCard("Shriekmaw", 410));
        s.ActivePlayer().library.push_back(LegendCard("Reveillark", 411));
        expect_tutor_lazy = true;
        axis = [](const Plan& q) { return q.tutor_choice >= 0; };
    }
    SUBCASE("resolution tutor with later applicable soulbond barrier")
    {
        LegendCast(s, p, "Demonic Tutor");
        expect_soulbond = true;
        s.deck_has_soulbond = s.deck_has_draw_ping = true;
        LegendPut(s, "Tandem Lookout");
        axis = [](const Plan& q) { return q.tutor_choice >= 0; };
    }
    SUBCASE("resolution tutor with later applicable final legend barrier")
    {
        LegendCast(s, p, "Demonic Tutor");
        LegendPut(s, "Melira, Sylvok Outcast");
        LegendPut(s, "Aether Vial"); s.battlefield.back().charge_counters = 2;
        Action put = p.actions.front(); put.kind = Action::Kind::ActivateVial; p.actions.push_back(put);
        axis = [](const Plan& q) { return q.legend_keep_turn == 2 && q.tutor_choice >= 0; };
    }
    SUBCASE("multi-card tutor package stays outside the resolution pin")
    {
        LegendCast(s, p, "Diabolic Revelation"); p.actions.back().chosen_x = 2;
        expect_no_tutor_pin = true;
        axis = [](const Plan& q) { return !q.actions.empty(); };
    }
    SUBCASE("multi-card ETB put stays outside the resolution pin")
    {
        LegendCast(s, p, "Ranger of Eos"); p.actions.back().kind = Action::Kind::PutFromHandAbility;
        expect_no_tutor_pin = true;
        axis = [](const Plan& q) { return !q.actions.empty(); };
    }
    SUBCASE("per-cast named tutor")
    {
        provider.named_tutor = true;
        LegendCast(s, p, "Demonic Tutor");
        p.actions.back().tutor_target = "Forest";
        axis = [](const Plan& q) {
            return std::any_of(q.actions.begin(), q.actions.end(), [](const Action& a) {
                return a.card_name == "Demonic Tutor" && !a.tutor_target.empty() && a.tutor_target != "Forest";
            });
        };
    }
    SUBCASE("ETB optional counter watcher")
    {
        LegendPut(s, "Emiel the Blessed");
        axis = [](const Plan& q) { return q.etbcounter_choice >= 0; };
    }
    SUBCASE("targeted cast trigger")
    {
        s.deck_has_cast_target_trigger = true;
        LegendPut(s, "Forest", 1); LegendPut(s, "Island", 1); LegendPut(s, "Mountain", 1);
        LegendCast(s, p, "Ulamog, the Ceaseless Hunger");
        axis = [](const Plan& q) { return q.cast_trigger_target_choice > 0; };
    }
    SUBCASE("Raggadragga target inside a breakpoint continuation")
    {
        s.deck_has_cast_target_trigger = true;
        continuation = std::make_unique<TurnSolver::BpContinuationScope>();
        LegendPut(s, "Raggadragga, Goreguts Boss");
        LegendPut(s, "Llanowar Elves"); LegendPut(s, "Arbor Elf");
        LegendCast(s, p, "Ulamog, the Ceaseless Hunger");
        axis = [](const Plan& q) { return q.cast_trigger_target_choice > 0; };
    }
    SUBCASE("Saga chapter one globally copies unrelated legend bases")
    {
        LegendCast(s, p, "World War Hulk");
        axis = [](const Plan& q) { return q.saga_ch1_choice != -1; };
    }
    SUBCASE("Saga future target globally copies unrelated legend bases")
    {
        LegendPut(s, "World War Hulk");
        s.battlefield.back().lore_counters = 1;
        LegendPut(s, "Llanowar Elves"); LegendPut(s, "Arbor Elf");
        axis = [](const Plan& q) { return q.saga_target_choice >= 0; };
    }
    SUBCASE("Grace per-plan ordinal array")
    {
        s.deck_has_endstep_reanimate = true;
        LegendPut(s, "Abiding Grace");
        s.ActivePlayer().graveyard = {LegendCard("Llanowar Elves", 300), LegendCard("Arbor Elf", 301)};
        axis = [](const Plan& q) { return q.grace_choice >= 0; };
    }
    SUBCASE("Demon per-plan ordinal array")
    {
        s.deck_has_demon_triggers = true;
        s.creature_died_this_turn = true;
        LegendPut(s, "Reaper from the Abyss");
        LegendPut(s, "Llanowar Elves"); LegendPut(s, "Arbor Elf");
        LegendPut(s, "Llanowar Elves", 1); LegendPut(s, "Arbor Elf", 1);
        axis = [](const Plan& q) { return q.demon_trigger_choice >= 0; };
    }
    SUBCASE("Emeria per-plan ordinal array")
    {
        s.deck_has_upkeep_reanimate = true;
        LegendPut(s, "Emeria, the Sky Ruin");
        for (int i = 0; i < 7; ++i) { LegendPut(s, "Plains"); }
        s.ActivePlayer().graveyard = {LegendCard("Llanowar Elves", 300), LegendCard("Arbor Elf", 301)};
        axis = [](const Plan& q) { return q.upkeep_gy_reanimate_choice >= 0; };
    }
    SUBCASE("Karoo original-prefix loop")
    {
        p.land_to_play = "Gruul Turf";
        LegendPut(s, "Forest"); LegendPut(s, "Island");
        axis = [](const Plan& q) { return q.bounce_choice >= 0; };
    }
    SUBCASE("Wave original-prefix loop")
    {
        LegendCast(s, p, "Genesis Wave"); p.actions.back().chosen_x = 3;
        s.ActivePlayer().library[0] = LegendCard("Gruul Turf", 400);
        LegendPut(s, "Forest"); LegendPut(s, "Island");
        axis = [](const Plan& q) { return q.bounce_choice >= 0; };
    }
    SUBCASE("dig rows and final base marks")
    {
        provider.offer = {true, true, DigOffer::Plans::All};
        axis = [](const Plan& q) { return q.dig_choice == 0 || q.dig_choice == 1; };
    }
    SUBCASE("land search pin rows")
    {
        s.deck_has_land_search = true;
        LegendCast(s, p, "Rampant Growth");
        s.ActivePlayer().library.push_back(LegendCard("Mountain", 400));
        axis = [](const Plan& q) { return !q.land_search_pins.empty(); };
    }
    SUBCASE("Ponder scalar fan after initial siblings")
    {
        LegendCast(s, p, "Ponder");
        axis = [](const Plan& q) { return q.ponder_choice >= 0; };
    }
    SUBCASE("Mihail timing copies the projected initial rows")
    {
        LegendCast(s, p, "Emperor Mihail II");
        Action put = p.actions.back(); p.actions.pop_back();
        put.kind = Action::Kind::ActivateVial;
        p.actions.insert(p.actions.begin(), std::move(put));
        axis = [](const Plan& q) { return q.searched_order; };
    }
    SUBCASE("final legend turn fan")
    {
        LegendPut(s, "Melira, Sylvok Outcast");
        LegendPut(s, "Aether Vial"); s.battlefield.back().charge_counters = 2;
        Action put = p.actions.front(); put.kind = Action::Kind::ActivateVial;
        p.actions.push_back(put);
        axis = [](const Plan& q) { return q.legend_keep_turn == 2; };
    }
    SUBCASE("soulbond decline reads initial actions after the axes")
    {
        expect_soulbond = true;
        s.deck_has_soulbond = s.deck_has_draw_ping = true;
        LegendPut(s, "Tandem Lookout");
        // A free Lookout without a Niv offers a decline for each creature plan.
        // The storage oracle includes the post-axis soulbond consumer on both arms.
        axis = [](const Plan& q) { return !q.actions.empty(); };
    }

    REQUIRE(static_cast<bool>(axis));
    // Include a separate ordinary base, so barriers must preserve both its
    // position and the initial family's position before later appended blocks.
    Plan idle; idle.land_decided = true; idle.bp_wave0 = true;
    const std::vector<Plan> input{p, idle};
    const auto eager = TurnSolver::SubdecisionAxesForTest(s, true, input);
    REQUIRE(std::any_of(eager.begin(), eager.end(), axis));
    REQUIRE(std::any_of(eager.begin(), eager.end(), [](const Plan& q) {
        return std::any_of(q.actions.begin(), q.actions.end(), [](const Action& a) { return a.legend_keep == 2; });
    }));
    if (expect_lazy)
    {
        std::size_t lazy_n = 0;
        const auto view = TurnSolver::LazySubdecisionAxesViewForTest(s, true, input, lazy_n);
        REQUIRE(lazy_n > 0);
        CHECK(view.size() == 3);
        for (const auto& q : view) { CHECK(q.bp_wave0); }
    }
    if (expect_tutor_lazy || expect_no_tutor_pin)
    {
        provider.tutor_calls.clear();
        std::size_t old_lazy = 0;
        const auto reference = TurnSolver::LazySubdecisionAxesViewForTest(s, true, input, old_lazy, false);
        const auto calls = provider.tutor_calls;
        provider.tutor_calls.clear();
        std::size_t compact_lazy = 0;
        const auto compact = TurnSolver::LazySubdecisionAxesViewForTest(s, true, input, compact_lazy);
        CHECK(provider.tutor_calls == calls);
        if (expect_tutor_lazy) { REQUIRE(compact_lazy > old_lazy); }
        CHECK(compact == reference);
        if (expect_no_tutor_pin)
        { CHECK(std::none_of(compact.begin(), compact.end(), [](const Plan& q) { return q.tutor_choice >= 0; })); }
        if (expect_tutor_lazy)
        CHECK(std::any_of(compact.begin(), compact.end(), [](const Plan& q) {
            return q.tutor_choice >= 0 && !q.bp_wave0 && std::any_of(q.actions.begin(), q.actions.end(),
                [](const Action& a) { return a.legend_keep == 2; });
        }));
    }
    bool soulbond_seen = false;
    CHECK(TurnSolver::LazySubdecisionStorageMatchesForTest(s, true, input, &soulbond_seen));
    if (expect_soulbond) { CHECK(soulbond_seen); }
}


TEST_CASE("Legend keep storage: equal immutable payloads retain each row's allocation price")
{
    for (int payload : {1024, 2048, 4096})
    {
        for (int variant = 0; variant < 64; ++variant)
        {
            CAPTURE(payload); CAPTURE(variant);
            CHECK(TurnSolver::LegendKeepStorageMatchesForTest(variant | 64 | payload));
        }
    }
}

TEST_CASE("Legend keep storage: prepared tutor headers survive copies, appends and initial-only expansion")
{
    for (int variant = 0; variant < 64; ++variant)
    {
        for (int flags : {0, 256, 512, 768, 1024, 2048, 4096})
        {
            CAPTURE(variant); CAPTURE(flags);
            CHECK(TurnSolver::LegendKeepStorageMatchesForTest(variant | 64 | 128 | 8192 | flags));
        }
    }
}
