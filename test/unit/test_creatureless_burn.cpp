// Creatureless Burn: copy timing and physical imprint identity across the shared
// stack resolver. These cases exercise outcomes that static card coverage cannot.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>

namespace
{
const CardDefinition& BurnDef(const char* name)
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
Card BurnCard(const char* name, int number)
{
    Card c = BurnDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& BurnPut(GameState& state, const char* name, int number)
{
    Permanent p;
    p.card = BurnCard(name, number);
    p.controller_index = p.owner_index = 0;
    p.entered_this_turn = false;
    state.battlefield.push_back(p);
    return state.battlefield.back();
}
struct BurnHeads
{
    int saved = gamesetup::t_setup.opponent_heads;
    BurnHeads() { gamesetup::t_setup.opponent_heads = 1; }
    ~BurnHeads() { gamesetup::t_setup.opponent_heads = saved; }
};
struct BurnFreeCastHook
{
    FreeCastChooser* saved = g_play_free_cast_chooser;
    ~BurnFreeCastHook() { g_play_free_cast_chooser = saved; }
};
struct BurnTargetHook
{
    TargetChooser* saved = g_play_target_chooser;
    ~BurnTargetHook() { g_play_target_chooser = saved; }
};
GameState BurnState()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.game_seed = 7017;
    return s;
}
void ResolveStack(GameState& state)
{
    while (!state.stack.empty())
    {
        StackEntry e = state.stack.back();
        state.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        REQUIRE(d != nullptr);
        EffectHandler::Resolve(state, e, *d);
    }
}
int CountGraveyard(const GameState& state, const char* name)
{
    return static_cast<int>(std::count_if(state.players[0].graveyard.begin(),
        state.players[0].graveyard.end(), [name](const Card& c) { return c.m_name == name; }));
}
} // namespace

TEST_CASE("Pyromancer Ascension checks two counters before its matching-name trigger adds one")
{
    BurnHeads heads;
    GameState s = BurnState();
    BurnPut(s, "Pyromancer Ascension", 100).quest_counters = 1;
    s.players[0].graveyard.push_back(BurnCard("Lightning Bolt", 101));
    int copies = -1;
    FireOnCastTriggers(s, BurnDef("Lightning Bolt"), 1, &copies);
    CHECK(copies == 0);
    CHECK(s.battlefield[0].quest_counters == 2);
    FireOnCastTriggers(s, BurnDef("Lightning Bolt"), 1, &copies);
    CHECK(copies == 1);
    CHECK(s.battlefield[0].quest_counters == 3);
}

TEST_CASE("Rift Bolt cast off suspend uses Ascension counters from before its matching trigger")
{
    BurnHeads heads;
    for (int initial_counters : {1, 2})
    {
        GameState s = BurnState();
        BurnPut(s, "Pyromancer Ascension", 110).quest_counters = initial_counters;
        s.players[0].graveyard.push_back(BurnCard("Rift Bolt", 111));
        s.players[0].suspended_cards.push_back({BurnCard("Rift Bolt", 112), s.TurnSeq()});

        ProcessSuspendArrivals(s, 0);

        CHECK(s.players[0].suspended_cards.empty());
        CHECK(s.battlefield[0].quest_counters == initial_counters + 1);
        CHECK(s.players[1].life == (initial_counters == 1 ? 17 : 14));
        CHECK(s.spells_cast_this_turn == 1); // Ascension's copy is not cast
        CHECK(CountGraveyard(s, "Rift Bolt") == 2); // only the original changes zones
    }
}

TEST_CASE("Ascension copy can choose a new target without changing the original")
{
    BurnHeads heads;
    BurnTargetHook restore;
    GameState s = BurnState();
    const CardDefinition& def = BurnDef("Lightning Bolt");
    StackEntry original;
    original.type = StackEntry::EntryType::Spell;
    original.source = BurnCard("Lightning Bolt", 115);
    original.controller_index = 0;
    original.tutor_target = EncodeFixedBurnPin({0, -2, -1}); // opponent

    int prompts = 0;
    std::vector<ChosenTarget> offered;
    TargetChooser retarget = [&](const GameState&, const CardDefinition&, int, int, int,
                                 const std::vector<ChosenTarget>& defaults)
    {
        ++prompts;
        offered = defaults;
        return std::vector<ChosenTarget>{ChosenTarget{0, 0, 0}}; // ourselves
    };
    g_play_target_chooser = &retarget;
    const auto copy = EffectHandler::MakeAscensionCopy(s, original, def);
    REQUIRE(copy.has_value());
    CHECK(prompts == 1);
    REQUIRE(offered.size() == 1);
    CHECK(offered[0].kind == 0);
    CHECK(offered[0].index == 1);
    CHECK(copy->is_copy);
    CHECK(copy->tutor_target != original.tutor_target);

    EffectHandler::Resolve(s, *copy, def);
    CHECK(s.players[0].life == 17);
    CHECK(s.players[1].life == 20);
    EffectHandler::Resolve(s, original, def);
    CHECK(s.players[0].life == 17);
    CHECK(s.players[1].life == 17);
    CHECK(CountGraveyard(s, "Lightning Bolt") == 1);
}

TEST_CASE("Ascension's Wheel copy discards the first seven before the original draws the next seven")
{
    BurnHeads heads;
    GameState s = BurnState();
    BurnPut(s, "Pyromancer Ascension", 200).quest_counters = 2;
    s.players[0].hand.push_back(BurnCard("Lightning Bolt", 201));
    for (int i = 0; i < 14; ++i)
    { s.players[0].library.push_back(BurnCard("Mountain", 300 + i)); }

    StackEntry wheel;
    wheel.type = StackEntry::EntryType::Spell;
    wheel.source = BurnCard("Wheel of Fortune", 202);
    wheel.controller_index = 0;
    s.stack.push_back(wheel);
    int copies = 0;
    FireOnCastTriggers(s, BurnDef("Wheel of Fortune"), 3, &copies);
    REQUIRE(copies == 1);
    EffectHandler::PushCastTriggers(s, BurnDef("Wheel of Fortune"), 0, 202, copies);
    ResolveStack(s);

    CHECK(s.players[0].hand.size() == 7);
    CHECK(s.players[0].library.empty());
    CHECK(CountGraveyard(s, "Lightning Bolt") == 1);
    CHECK(CountGraveyard(s, "Mountain") == 7);
    CHECK(CountGraveyard(s, "Wheel of Fortune") == 1); // copied spell is not a card
}

TEST_CASE("Ascension's original Wheel resolves after its copy empties the opponent library")
{
    BurnHeads heads;
    for (int own_library_size : {13, 14})
    {
        GameState s = BurnState();
        s.opponent_library_dealt = true;
        BurnPut(s, "Pyromancer Ascension", 320).quest_counters = 2;
        for (int i = 0; i < own_library_size; ++i)
        { s.players[0].library.push_back(BurnCard("Mountain", 330 + i)); }
        for (int i = 0; i < 7; ++i)
        { s.players[1].library.push_back(BurnCard("Mountain", 350 + i)); }

        StackEntry wheel;
        wheel.type = StackEntry::EntryType::Spell;
        wheel.source = BurnCard("Wheel of Fortune", 321);
        wheel.controller_index = 0;
        s.stack.push_back(wheel);
        int copies = 0;
        FireOnCastTriggers(s, BurnDef("Wheel of Fortune"), 3, &copies);
        REQUIRE(copies == 1);
        EffectHandler::PushCastTriggers(s, BurnDef("Wheel of Fortune"), 0, 321, copies);
        ResolveStack(s);

        CHECK(CountGraveyard(s, "Wheel of Fortune") == 1);
        CHECK(s.players[1].hand.empty()); // the original discarded the copy's seven
        CHECK(s.players[0].hand.size() == static_cast<std::size_t>(own_library_size - 7));
        CHECK(s.player_lost_on_draw == (own_library_size == 13));
        CHECK(s.opponent_decked);
        CHECK(OpponentHasLost(s) == (own_library_size == 14));
    }
}

TEST_CASE("Wheel discards and refills both opposing heads in 2HG")
{
    for (int second_library_size : {8, 7})
    {
        GameState s = BurnState();
        s.opponent_library_dealt = true;
        s.opponent2_slot = 0;
        s.players[0].hand.push_back(BurnCard("Lightning Bolt", 350));
        s.players[1].hand.push_back(BurnCard("Mountain", 351));
        s.opponent2_hand.push_back(BurnCard("Mountain", 352));
        for (int i = 0; i < 8; ++i)
        {
            s.players[0].library.push_back(BurnCard("Mountain", 360 + i));
            s.players[1].library.push_back(BurnCard("Mountain", 370 + i));
            if (i < second_library_size)
            { s.opponent2_library.push_back(BurnCard("Mountain", 380 + i)); }
        }
        StackEntry wheel;
        wheel.type = StackEntry::EntryType::Spell;
        wheel.source = BurnCard("Wheel of Fortune", 353);
        wheel.controller_index = 0;
        EffectHandler::Resolve(s, wheel, BurnDef("Wheel of Fortune"));

        CHECK(s.players[0].hand.size() == 7);
        CHECK(s.players[1].hand.size() == 7);
        CHECK(s.opponent2_hand.size() == 7);
        CHECK(s.players[1].graveyard.size() == 1); // head 2 has no modelled graveyard
        CHECK(s.opponent2_library.size() == second_library_size - 7);
        CHECK(s.opponent_decked == (second_library_size == 7));
    }
}

TEST_CASE("Wheel cannot turn our draw loss into a win")
{
    BurnHeads heads;
    for (int own_library_size : {6, 7})
    {
        for (int opponent_library_size : {6, 7})
        {
            GameState s = BurnState();
            s.opponent_library_dealt = true;
            for (int i = 0; i < 7; ++i)
            {
                if (i < own_library_size)
                { s.players[0].library.push_back(BurnCard("Mountain", 390 + i)); }
                if (i < opponent_library_size)
                { s.players[1].library.push_back(BurnCard("Mountain", 400 + i)); }
            }
            StackEntry wheel;
            wheel.type = StackEntry::EntryType::Spell;
            wheel.source = BurnCard("Wheel of Fortune", 389);
            wheel.controller_index = 0;
            EffectHandler::Resolve(s, wheel, BurnDef("Wheel of Fortune"));

            CHECK(s.player_lost_on_draw == (own_library_size == 6));
            CHECK(s.opponent_decked);
            CHECK(OpponentHasLost(s) == (own_library_size == 7));
        }
    }
}

TEST_CASE("Scepter keeps its imprinted card in exile and its cast copy fires Ascension")
{
    BurnHeads heads;
    GameState s = BurnState();
    BurnPut(s, "Pyromancer Ascension", 400).quest_counters = 2;
    const int scepter_number = BurnPut(s, "Isochron Scepter", 401).card.m_number;
    s.players[0].hand.push_back(BurnCard("Lightning Bolt", 402));
    FireOwnEtbTriggers(s, 0, 1, "", 402);
    REQUIRE(s.players[0].hand.empty());
    REQUIRE(s.exile.size() == 1);
    CHECK(s.exile[0].m_number == 402);
    REQUIRE(s.battlefield[1].scepter_imprinted_card_number == 402);

    ApplyPermAbility(s, 0, scepter_number, PermAbilityMode::ScepterCast);
    CHECK(s.players[1].life == 14); // Scepter cast + Ascension's uncast copy
    CHECK(s.spells_cast_this_turn == 1);
    CHECK(s.exile.size() == 1);
    CHECK(s.exile[0].m_number == 402);
    CHECK(CountGraveyard(s, "Lightning Bolt") == 0);
}

TEST_CASE("Two Scepters keep separate physical imprint links")
{
    BurnHeads heads;
    GameState s = BurnState();
    BurnPut(s, "Isochron Scepter", 425);
    BurnPut(s, "Isochron Scepter", 426);
    s.players[0].hand.push_back(BurnCard("Lightning Bolt", 427));
    s.players[0].hand.push_back(BurnCard("Incinerate", 428));
    FireOwnEtbTriggers(s, 0, 0, "", 427);
    FireOwnEtbTriggers(s, 0, 1, "", 428);
    REQUIRE(s.exile.size() == 2);
    CHECK(s.battlefield[0].scepter_imprinted_card_number == 427);
    CHECK(s.battlefield[1].scepter_imprinted_card_number == 428);

    ApplyPermAbility(s, 0, 425, PermAbilityMode::ScepterCast);
    CHECK(s.players[1].life == 17);
    ApplyPermAbility(s, 0, 426, PermAbilityMode::ScepterCast);
    CHECK(s.players[1].life == 14);
    CHECK(s.spells_cast_this_turn == 2);
    CHECK(s.exile.size() == 2);
    CHECK(CountGraveyard(s, "Lightning Bolt") == 0);
    CHECK(CountGraveyard(s, "Incinerate") == 0);
}

TEST_CASE("Scepter cast cannot gain Ascension's copy trigger from its own quest counter")
{
    BurnHeads heads;
    GameState s = BurnState();
    BurnPut(s, "Pyromancer Ascension", 450).quest_counters = 1;
    BurnPut(s, "Isochron Scepter", 451).scepter_imprinted_card_number = 452;
    s.exile.push_back(BurnCard("Lightning Bolt", 452));
    s.players[0].graveyard.push_back(BurnCard("Lightning Bolt", 453));

    ApplyPermAbility(s, 0, 451, PermAbilityMode::ScepterCast);
    CHECK(s.battlefield[0].quest_counters == 2);
    CHECK(s.players[1].life == 17); // cast at one counter: no Ascension copy
    CHECK(s.spells_cast_this_turn == 1);

    ApplyPermAbility(s, 0, 451, PermAbilityMode::ScepterCast);
    CHECK(s.battlefield[0].quest_counters == 3);
    CHECK(s.players[1].life == 11); // cast at two counters: one Ascension copy
    CHECK(s.spells_cast_this_turn == 2); // uncast copies do not increment this count
    CHECK(s.exile.size() == 1);
}

TEST_CASE("Ascension offers both copy and decline for a harmful Wheel")
{
    BurnHeads heads;
    GameState s = BurnState();
    BurnPut(s, "Pyromancer Ascension", 500).quest_counters = 2;
    for (int i = 0; i < 3; ++i) { BurnPut(s, "Mountain", 510 + i); }
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand.push_back(BurnCard("Wheel of Fortune", 520));
    bool take = false, decline = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Wheel of Fortune") { continue; }
        take |= a.ascension_copy_count == -1;
        decline |= a.ascension_copy_count == 0;
    }
    CHECK(take);
    CHECK(decline);
}

TEST_CASE("Flamebreak damages both players in one resolution")
{
    BurnHeads heads;
    StackEntry flamebreak;
    flamebreak.type = StackEntry::EntryType::Spell;
    flamebreak.source = BurnCard("Flamebreak", 550);
    flamebreak.controller_index = 0;
    const CardDefinition& def = BurnDef("Flamebreak");

    GameState mutual = BurnState();
    mutual.players[0].life = 3;
    mutual.players[1].life = 3;
    EffectHandler::Resolve(mutual, flamebreak, def);
    CHECK(mutual.players[0].life == 0);
    CHECK(mutual.players[1].life == 0);

    GameState surviving = BurnState();
    surviving.players[0].life = 4;
    surviving.players[1].life = 3;
    EffectHandler::Resolve(surviving, flamebreak, def);
    CHECK(surviving.players[0].life == 1);
    CHECK(surviving.players[1].life == 0);

    gamesetup::t_setup.opponent_heads = 2;
    GameState two_heads = BurnState();
    two_heads.players[1].life = 30;
    EffectHandler::Resolve(two_heads, flamebreak, def);
    CHECK(two_heads.players[0].life == 17);
    CHECK(two_heads.players[1].life == 24);
}

TEST_CASE("Scepter cannot cast an imprinted Searing Blaze without a legal creature target")
{
    BurnHeads heads;
    BurnFreeCastHook restore;
    GameState s = BurnState();
    const int scepter_number = BurnPut(s, "Isochron Scepter", 600).card.m_number;
    s.players[0].hand.push_back(BurnCard("Searing Blaze", 601));
    FireOwnEtbTriggers(s, 0, 0, "", 601);
    REQUIRE(s.exile.size() == 1);
    int prompts = 0;
    FreeCastChooser chooser = [&](const GameState&, int, const std::string&,
                                  const std::vector<Card>&, int,
                                  const std::vector<std::string>&) { ++prompts; return 0; };
    g_play_free_cast_chooser = &chooser;
    ApplyPermAbility(s, 0, scepter_number, PermAbilityMode::ScepterCast);
    CHECK(prompts == 0);
    CHECK(s.spells_cast_this_turn == 0);
    CHECK(s.players[1].life == 20);
    CHECK(s.exile.size() == 1);
}

TEST_CASE("Scepter's copy cast and Ascension's quest counter are always taken, never prompted")
{
    // USER 2026-12-13: neither optional is offered to a human; even a chooser that would decline
    // everything is never asked, and both effects happen.
    BurnHeads heads;
    BurnFreeCastHook restore;
    GameState s = BurnState();
    BurnPut(s, "Pyromancer Ascension", 610);
    const int scepter_number = BurnPut(s, "Isochron Scepter", 611).card.m_number;
    s.players[0].hand.push_back(BurnCard("Lightning Bolt", 612));
    s.players[0].graveyard.push_back(BurnCard("Lightning Bolt", 613));
    FireOwnEtbTriggers(s, 0, 1, "", 612);
    REQUIRE(s.battlefield[1].scepter_imprinted_card_number == 612);
    int asked = 0;
    FreeCastChooser chooser = [&](const GameState&, int, const std::string& src,
                                  const std::vector<Card>&, int,
                                  const std::vector<std::string>&)
    {
        if (src == "Isochron Scepter (cast copy)" || src == "Pyromancer Ascension (add quest counter)") { ++asked; }
        return -1;
    };
    g_play_free_cast_chooser = &chooser;
    ApplyPermAbility(s, 0, scepter_number, PermAbilityMode::ScepterCast);
    CHECK(asked == 0);
    CHECK(s.spells_cast_this_turn == 1);
    CHECK(s.players[1].life == 17);
    CHECK(s.battlefield[0].quest_counters == 1);
}

TEST_CASE("Scepter with no eligible instant resolves imprint without an empty viewer prompt")
{
    BurnHeads heads;
    BurnFreeCastHook restore;
    GameState s = BurnState();
    BurnPut(s, "Isochron Scepter", 625);
    s.players[0].hand.push_back(BurnCard("Wheel of Fortune", 626));
    int prompts = 0;
    FreeCastChooser chooser = [&](const GameState&, int, const std::string&,
                                  const std::vector<Card>&, int,
                                  const std::vector<std::string>&) { ++prompts; return -1; };
    g_play_free_cast_chooser = &chooser;
    FireOwnEtbTriggers(s, 0, 0, "", 0);
    CHECK(prompts == 0);
    CHECK(s.battlefield[0].scepter_imprinted_card_number == 0);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.exile.empty());
}

TEST_CASE("Scepter activation requires two mana and an untapped source")
{
    BurnHeads heads;
    GameState base = BurnState();
    BurnPut(base, "Isochron Scepter", 650).scepter_imprinted_card_number = 651;
    base.exile.push_back(BurnCard("Lightning Bolt", 651));
    BurnPut(base, "Mountain", 652);
    Action activation;
    activation.kind = Action::Kind::ActivatePermAbility;
    activation.card_name = "Isochron Scepter";
    activation.def = &BurnDef("Isochron Scepter");
    activation.sac_source_id = 650;
    activation.ability_mode = Action::AbilityMode::ScepterCast;
    activation.chosen_x = 1;
    activation.cost = *activation.def->params.scepter_cast_cost;
    TurnSolver::Plan plan;
    plan.actions.push_back(activation);

    GameState short_mana = base;
    TurnSolver::ApplyPlan(short_mana, plan, true);
    CHECK(short_mana.players[1].life == 20);
    CHECK_FALSE(short_mana.battlefield[0].tapped);

    GameState funded = base;
    BurnPut(funded, "Mountain", 653);
    TurnSolver::ApplyPlan(funded, plan, true);
    CHECK(funded.players[1].life == 17);
    CHECK(funded.battlefield[0].tapped);

    GameState tapped = funded;
    tapped.players[1].life = 20;
    for (Permanent& p : tapped.battlefield)
    { if (p.card.IsLand()) { p.tapped = false; } }
    TurnSolver::ApplyPlan(tapped, plan, true);
    CHECK(tapped.players[1].life == 20);
}

TEST_CASE("Scepter hand cast carries its chosen imprint in rollout and executor")
{
    BurnHeads heads;
    GameState base = BurnState();
    BurnPut(base, "Mountain", 700);
    BurnPut(base, "Mountain", 701);
    base.players[0].lands_played_this_turn = 1;
    base.players[0].hand.push_back(BurnCard("Isochron Scepter", 702));
    base.players[0].hand.push_back(BurnCard("Lightning Bolt", 703));

    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.card_name = "Isochron Scepter";
    cast.def = &BurnDef("Isochron Scepter");
    cast.hand_index = 0;
    cast.cost = cast.def->card.m_mana_cost;
    cast.is_noncreature = true;
    cast.chosen_x = 703;
    TurnSolver::Plan plan;
    plan.actions.push_back(cast);
    GameState rollout = base;
    TurnSolver::ApplyPlan(rollout, plan, true);

    GameState executor = base;
    AIEngine engine;
    ManaPool available = AvailableManaPool(executor);
    MtgTestSeam::CastSpellFromHand(engine, executor, executor.players[0].hand.front(), available, 703);
    ResolveStack(executor);

    for (const GameState* state : { &rollout, &executor })
    {
        INFO(std::string(state == &rollout ? "rollout" : "executor"));
        REQUIRE(state->players[0].hand.empty());
        REQUIRE(state->exile.size() == 1);
        CHECK(state->exile[0].m_number == 703);
        const auto it = std::find_if(state->battlefield.begin(), state->battlefield.end(),
            [](const Permanent& p) { return p.card.m_name == "Isochron Scepter"; });
        REQUIRE(it != state->battlefield.end());
        CHECK(it->scepter_imprinted_card_number == 703);
    }
}
