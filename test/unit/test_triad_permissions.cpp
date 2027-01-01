#include "core/WorkCounters.h"
#include "core/UpkeepPriority.h"
#include "ai/BoardIdentity.h"
#include <unordered_map>
#include "mtg_test_seam.h"
#include "core/SpellEffects.h"
#include <doctest/doctest.h>
#include <stdexcept>
#include <set>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "core/TriadPermissions.h"
#include "core/CardOrigins.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"
#include "core/GameEngine.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "runner/GoldFishRunner.h"

namespace
{
Card TriadCard(const char* name, int number)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    // Deliberately use the production placeholder shape: characteristics must come
    // from the definition, not the empty mana cost of a library placeholder.
    Card card;
    card.Rename(name);
    card.m_number = number;
    return card;
}
StackEntry TriadTrigger()
{
    StackEntry trigger;
    trigger.type = StackEntry::EntryType::Triggered;
    trigger.trigger_kind = StackEntry::TriggerKind::UpkeepTriad;
    trigger.controller_index = 0;
    trigger.source = TriadCard("Platinum Emperion", 41);
    return trigger;
}
void ResolveTriad(GameState& s, const StackEntry& trigger)
{
    const auto* def = CardDatabase::Instance().LookupCached(trigger.source);
    REQUIRE(def != nullptr);
    EffectHandler handler;
    REQUIRE(handler.Resolve(s, trigger, *def));
}
}

TEST_CASE("Triad permission: strict mana value comparison and independent opponent heads")
{
    GameState s;
    s.turn_number = 4;
    s.opponent2_slot = 0;
    s.players[0].library.push_back(TriadCard("Platinum Emperion", 7)); // MV8
    s.players[1].library.push_back(TriadCard("Terastodon", 100007));  // equal MV8
    s.opponent2_library.push_back(TriadCard("Forest", 110007));     // MV0
    ResolveTriad(s, TriadTrigger());
    REQUIRE(s.exile.size() == 3);
    CHECK(s.players[0].library.empty());
    CHECK(s.players[1].library.empty());
    CHECK(s.opponent2_library.empty());
    CHECK_FALSE(s.opponent_decked);
    CHECK_FALSE(s.player_lost_on_draw);
    CHECK(ExilePermissionFor(s, 0, 7) != nullptr);
    CHECK(ExilePermissionFor(s, 0, 100007) == nullptr);
    CHECK(ExilePermissionFor(s, 0, 110007) != nullptr);
    CHECK(ExilePermissionFor(s, 1, 110007) == nullptr);
    CHECK(s.exile[0].m_origin_head == Card::OriginHead::Player0);
    CHECK(s.exile[1].m_origin_head == Card::OriginHead::Player1);
    CHECK(s.exile[2].m_origin_head == Card::OriginHead::Opponent2);
    for (const Card& c : s.exile) { CHECK_FALSE(c.IsTokenCard()); }
}

TEST_CASE("Triad permission: own land is playable and foreign land is not strictly lower")
{
    GameState s;
    s.players[0].library.push_back(TriadCard("Forest", 4));
    s.players[1].library.push_back(TriadCard("Forest", 100004));
    ResolveTriad(s, TriadTrigger());
    CHECK(ExilePermissionFor(s, 0, 4) != nullptr);
    CHECK(ExilePermissionFor(s, 0, 100004) == nullptr);
}

TEST_CASE("Triad permission: a foreign spectacle draw enumerates without a hand slot")
{
    HumanPlaySuppress autonomous;
    for (const bool pre : {true, false})
    for (const bool spectacle_active : {false, true})
    {
        INFO("pre=", pre, " spectacle=", spectacle_active);
        GameState initial;
        initial.turn_number = 2;
        initial.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        initial.triad_rules_observable = true;
        initial.opponent_lost_life_this_turn = spectacle_active;
        Card granted = TriadCard("Light Up the Stage", 100007);
        granted.m_origin_head = Card::OriginHead::Player1;
        initial.exile.push_back(granted);
        initial.exile_play_permissions.push_back({100007, 0, initial.TurnSeq(), true});
        initial.players[0].library.push_back(TriadCard("Forest", 11));
        initial.players[0].library.push_back(TriadCard("Forest", 12));
        REQUIRE(initial.players[0].hand.empty());
        REQUIRE(initial.floating_mana.Total() == 0);
        const auto actions = TurnSolver::CollectActionsForTest(initial, pre);
        const auto cast = std::find_if(actions.begin(), actions.end(), [](const Action& a)
        { return a.exile_cast_source_number == 100007; });
        REQUIRE(cast != actions.end());
        CHECK(cast->hand_index == -1);
        CHECK(cast->is_draw); CHECK(cast->has_spectacle);
        // Exile permissions waive mana through their physical source; free_cast
        // names the separate banked-free-cast mechanism and stays false here.
        CHECK(cast->cost.ManaValue() == 0);
        REQUIRE(cast->def != nullptr);

        const auto plans = TurnSolver::EnumerateMainPlans(initial, pre);
        const auto selected = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& plan)
        { return std::any_of(plan.actions.begin(), plan.actions.end(), [](const Action& a)
            { return a.card_name == "Light Up the Stage" && a.exile_cast_source_number == 100007
                && a.hand_index == -1 && a.cost.ManaValue() == 0; }); });
        REQUIRE(selected != plans.end());
        GameState actual = initial;
        AIEngine ai(MulliganProfile::DefaultProfile(), 0);
        // A committed fixture plan does not enable the autonomous second main.
        // Open that executor phase explicitly, as the production runner does.
        if (!pre) { ai.SetSearchPostCombat(true); actual.uses_second_main = true; }
        GameEngine game(ai);
        MtgTestSeam::CommitPhasePlan(ai, *selected, pre);
        ai.TakeTurn(actual, pre, [&](GameState& state) { MtgTestSeam::GeResolveStack(game, state); });
        CHECK_FALSE(SelfHasLost(actual));
        CHECK(actual.spells_cast_this_turn >= 1);
        CHECK(ExilePermissionFor(actual, 0, 100007) == nullptr);
        CHECK(std::any_of(actual.players[1].graveyard.begin(), actual.players[1].graveyard.end(),
            [](const Card& card) { return card.m_number == 100007; }));
    }
}

TEST_CASE("Triad permission: empty own library still exiles both opponents without permissions")
{
    GameState s;
    s.opponent2_slot = 0;
    s.players[1].library.push_back(TriadCard("Arbor Elf", 100009));
    s.opponent2_library.push_back(TriadCard("Forest", 110009));
    ResolveTriad(s, TriadTrigger());
    CHECK(s.exile.size() == 2);
    CHECK(s.exile_play_permissions.empty());
    CHECK_FALSE(s.player_lost_on_draw);
    CHECK_FALSE(s.opponent_decked);
    ResolveTriad(s, TriadTrigger()); // all empty is still not a draw loss
    CHECK(s.exile.size() == 2);
    CHECK_FALSE(s.opponent_decked);
}

TEST_CASE("Triad permission: queued physical sources survive departure and use current tops")
{
    GameState s;
    CardDefinition draft = *CardDatabase::Instance().LookupCached(TriadCard("Platinum Emperion", 1));
    draft.params.upkeep_triad_exile_free_play = true;
    for (int number : {51, 52})
    {
        Permanent p;
        p.card = draft.card;
        p.card.m_def = &draft;
        p.card.m_number = number;
        p.controller_index = 0;
        s.battlefield.push_back(p);
    }
    QueueTriadUpkeepTriggers(s);
    REQUIRE(s.stack.size() == 2);
    CHECK(s.stack[0].source.m_number == 51);
    CHECK(s.stack[1].source.m_number == 52);
    s.battlefield.clear(); // neither trigger needs its source to remain
    s.players[0].library.push_back(TriadCard("Forest", 11));
    s.players[0].library.push_back(TriadCard("Arbor Elf", 12));
    auto first = s.stack.back(); s.stack.pop_back();
    ResolveTriad(s, first);
    // A response between pending triggers changes the next current top. This
    // transition is independent of the future human/search priority host.
    s.players[0].library.insert(s.players[0].library.begin(), TriadCard("Terastodon", 13));
    auto second = s.stack.back(); s.stack.pop_back();
    ResolveTriad(s, second);
    REQUIRE(s.exile.size() == 2);
    CHECK(s.exile[0].m_number == 11);
    CHECK(s.exile[1].m_number == 13);
    CHECK(s.players[0].library.front().m_number == 12);
}

TEST_CASE("Triad permission: expiry keeps exile cards and absent objects have no permission")
{
    GameState s;
    s.players[0].library.push_back(TriadCard("Arbor Elf", 17));
    ResolveTriad(s, TriadTrigger());
    REQUIRE(ExilePermissionFor(s, 0, 17) != nullptr);
    GameState later = s;
    ++later.turn_number;
    CHECK(ExilePermissionFor(later, 0, 17) == nullptr);
    GameState extra = s;
    ++extra.extra_turns_taken;
    CHECK(ExilePermissionFor(extra, 0, 17) == nullptr);
    const auto taken = TakePermittedExileCard(s, 0, 17);
    REQUIRE(taken.has_value());
    CHECK(s.exile.empty());
    CHECK(s.exile_play_permissions.empty());
    s.exile.push_back(*taken); // same physical ID, new exile object, no old permission
    CHECK(ExilePermissionFor(s, 0, 17) == nullptr);
    ExpireExilePlayPermissions(later);
    CHECK(later.exile_play_permissions.empty());
    REQUIRE(later.exile.size() == 1);
    CHECK(later.exile.front().m_number == 17);
}

TEST_CASE("Triad identity: ownership and permission lifetime cannot share a future state")
{
    auto key = [](const GameState& state)
    {
        std::vector<std::uint64_t> fields;
        FoldTriadRulesState(state, [&](std::uint64_t v) { fields.push_back(v); });
        return fields;
    };
    GameState s;
    CHECK(key(s).empty()); // untouched decks return before any zone walk
    s.players[0].library.push_back(TriadCard("Arbor Elf", 27));
    ResolveTriad(s, TriadTrigger());
    GameState other = s;
    other.exile.front().m_origin_head = Card::OriginHead::Opponent2;
    CHECK(key(s) != key(other));
    other = s;
    ++other.exile_play_permissions.front().expiry_turn_seq;
    CHECK(key(s) != key(other));
    other = s;
    other.exile_play_permissions.front().caster_index = 1;
    CHECK(key(s) != key(other));
    other = s;
    other.exile_play_permissions.front().mana_cost_waived = false;
    CHECK(key(s) != key(other));
    s.opponent2_slot = 0;
    s.opponent2_library.push_back(TriadCard("Forest", 110027));
    s.opponent2_library.push_back(TriadCard("Terastodon", 110028));
    other = s;
    std::swap(other.opponent2_library[0], other.opponent2_library[1]);
    CHECK(key(s) != key(other));
    // The sticky gate makes the same order observable before the first trigger,
    // while a future Triad is still in its deck (setup is responsible for arming it).
    s.exile.clear(); s.exile_play_permissions.clear();
    other = s;
    std::swap(other.opponent2_library[0], other.opponent2_library[1]);
    CHECK(key(s) != key(other));
    other = s;
    other.opponent2_graveyard.push_back(TriadCard("Arbor Elf", 110029));
    CHECK(key(s) != key(other));
}

TEST_CASE("Triad permission: repeated tutor responses preserve pending copies and upkeep mana")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.players[0].hand.push_back(TriadCard("Worldly Tutor", 1));
    state.players[0].hand.push_back(TriadCard("Worldly Tutor", 2));
    state.players[0].library.push_back(TriadCard("Forest", 3));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 4));
    state.players[0].library.push_back(TriadCard("Platinum Emperion", 5));
    state.floating_mana.green = 3;
    auto first = TriadTrigger();
    first.source.m_number = 41;
    auto second = TriadTrigger();
    second.source.m_number = 42;
    state.stack.push_back(first);
    state.stack.push_back(second);
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    REQUIRE(game.CastUpkeepTutorResponse(state, 1, "Emrakul, the Aeons Torn"));
    REQUIRE(state.stack.size() == 2);
    CHECK(state.stack.back().source.m_number == 42);
    CHECK(state.exile.empty());
    CHECK(state.players[0].library.front().m_number == 4);
    CHECK(state.floating_mana.green == 2);
    REQUIRE(game.PassUpkeepPriority(state));
    REQUIRE(state.stack.size() == 1);
    CHECK(ExilePermissionFor(state, 0, 4) != nullptr);
    REQUIRE(game.CastUpkeepTutorResponse(state, 2, "Platinum Emperion"));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].library.front().m_number == 5);
    CHECK(state.floating_mana.green == 1);
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.stack.empty());
    CHECK(ExilePermissionFor(state, 0, 5) != nullptr);
    CHECK(state.floating_mana.green == 1);
    CHECK_FALSE(game.PassUpkeepPriority(state));
}

TEST_CASE("Triad permission: passing stops for a miracle without draining the lower trigger")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.deck_has_miracle = true;
    state.players[0].library.push_back(TriadCard("Temporal Mastery", 7));
    state.players[0].library.push_back(TriadCard("Forest", 8));
    state.stack.push_back(TriadTrigger());
    StackEntry draw;
    draw.type = StackEntry::EntryType::Spell;
    draw.source = TriadCard("Gitaxian Probe", 9);
    state.stack.push_back(draw);
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    REQUIRE(game.PassUpkeepPriority(state));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].pending_miracle_card_number == 7);
    CHECK(state.exile.empty());
    CHECK_FALSE(game.PassUpkeepPriority(state));
    state.players[0].pending_miracle_card_number = 0; // explicit decline by next decision host
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.stack.empty());
    CHECK(ExilePermissionFor(state, 0, 8) != nullptr);
}

TEST_CASE("Triad permission: inline cast draw pauses before the response tutor resolves")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.deck_has_miracle = true;
    state.players[0].hand.push_back(TriadCard("Worldly Tutor", 1));
    state.players[0].library.push_back(TriadCard("Temporal Mastery", 7));
    state.players[0].library.push_back(TriadCard("Forest", 8));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 9));
    state.floating_mana.green = 1;
    Permanent niv;
    const auto* definition = CardDatabase::Instance().Lookup("Niv-Mizzet, Parun");
    REQUIRE(definition != nullptr);
    niv.card = definition->card;
    niv.card.m_number = 51;
    niv.controller_index = niv.owner_index = 0;
    state.battlefield.push_back(niv);
    state.stack.push_back(TriadTrigger());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    REQUIRE(game.CastUpkeepTutorResponse(state, 1, "Emrakul, the Aeons Torn"));
    REQUIRE(state.stack.size() == 2);
    CHECK(state.players[0].pending_miracle_card_number == 7);
    CHECK(state.players[0].library.front().m_number == 8);
    CHECK(state.exile.empty());
    state.players[0].pending_miracle_card_number = 0; // explicit decline
    REQUIRE(game.ResolveUpkeepTutor(state,1,"Emrakul, the Aeons Torn"));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].library.front().m_number == 9);
}

TEST_CASE("Triad permission: native exile instant responds while sorcery waits even with an empty stack")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.triad_rules_observable = true;
    Card bolt = TriadCard("Lightning Bolt", 110007);
    bolt.m_origin_head = Card::OriginHead::Opponent2;
    Card wave = TriadCard("Genesis Wave", 110008);
    wave.m_origin_head = Card::OriginHead::Opponent2;
    state.exile = {bolt, wave};
    state.exile_play_permissions.push_back({bolt.m_number, 0, state.TurnSeq(), true});
    state.exile_play_permissions.push_back({wave.m_number, 0, state.TurnSeq(), true});
    state.players[0].library.push_back(TriadCard("Forest", 10));
    struct MainOnlyPolicy final : GenericProvider
    {
        bool ClassifiesMainPhases() const override { return true; }
        std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override
        { return MainPhase::Main2; }
        bool RestrictsCollectedActions() const override { return true; }
        bool CollectedActionAllowed(const GameState&, const Action&, bool) const override { return false; }
    } policy;
    state.m_provider = &policy;
    state.uses_second_main = true;
    struct SearchedScope
    {
        bool before = g_searched_play;
        SearchedScope() { TurnSolver::SetSearchedPlay(true); }
        ~SearchedScope() { TurnSolver::SetSearchedPlay(before); }
    } searched;
    if (!HumanPlayActive()) { CHECK(TurnSolver::CollectActionsForRoute(state, true).empty()); }
    const auto options = GameEngine::UpkeepSpellOptions(state);
    const auto instant = std::find_if(options.begin(), options.end(), [&](const Action& action)
    { return action.exile_cast_source_number == bolt.m_number; });
    REQUIRE(instant != options.end());
    for (const Action& action : options)
    { CHECK(action.exile_cast_source_number != wave.m_number); }
    state.stack.push_back(TriadTrigger());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    Action stale = *instant;
    stale.cast_card_number = 110099;
    CHECK_FALSE(game.CastUpkeepSpellResponse(state, stale));
    REQUIRE(game.CastUpkeepSpellResponse(state, *instant));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.stack.back().trigger_kind == StackEntry::TriggerKind::UpkeepTriad);
    CHECK(state.players[1].life == 17);
    CHECK(ExilePermissionFor(state, 0, bolt.m_number) == nullptr);
    CHECK(ExilePermissionFor(state, 0, wave.m_number) != nullptr);
    REQUIRE(state.opponent2_graveyard.size() == 1);
    CHECK(state.opponent2_graveyard.front().m_number == bolt.m_number);
    CHECK_FALSE(game.CastUpkeepSpellResponse(state, *instant));
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(ExilePermissionFor(state, 0, 10) != nullptr);
}

TEST_CASE("Triad permission: explicit miracle acceptance and decline preserve lower upkeep objects")
{
    for (const bool accept : {false, true})
    {
        GameState state;
        state.phase = Phase::Beginning;
        state.step = Step::Upkeep;
        state.deck_has_miracle = true;
        state.players[0].hand.push_back(TriadCard("Temporal Mastery", 7));
        state.players[0].library.push_back(TriadCard("Forest", 8));
        state.players[0].pending_miracle_card_number = 7;
        state.scripted_miracle_choice = accept ? 1 : 0;
        state.floating_mana.blue = 1;
        state.floating_mana.colorless = 1;
        state.stack.push_back(TriadTrigger());
        AIEngine ai(MulliganProfile::DefaultProfile(), 0);
        GameEngine game(ai);
        CHECK_FALSE(game.ChooseUpkeepMiracle(state, 99, accept));
        CHECK(state.players[0].pending_miracle_card_number == 7);
        REQUIRE(game.ChooseUpkeepMiracle(state, 7, accept));
        CHECK(state.players[0].pending_miracle_card_number == 0);
        CHECK(state.scripted_miracle_choice == -1);
        REQUIRE(state.stack.size() == 1);
        CHECK(state.stack.back().trigger_kind == StackEntry::TriggerKind::UpkeepTriad);
        CHECK(state.exile_play_permissions.empty());
        CHECK(state.pending_extra_turns == (accept ? 1 : 0));
        CHECK(state.spells_cast_this_turn == (accept ? 1 : 0));
        CHECK(state.floating_mana.blue == (accept ? 0 : 1));
        CHECK(state.floating_mana.colorless == (accept ? 0 : 1));
        CHECK(state.players[0].hand.size() == (accept ? 0 : 1));
        CHECK_FALSE(game.ChooseUpkeepMiracle(state, 7, accept));
        REQUIRE(game.PassUpkeepPriority(state));
        CHECK(ExilePermissionFor(state, 0, 8) != nullptr);
    }
}

namespace
{
// Autonomous Triad play gives an untapper's mana to the payer (UntapperPaymentOwned); human play keeps the literal
// targeted activation. These tests exercise that literal machinery without MTG_HUMAN_PLAY.
struct LiteralUntapModel
{
    LiteralUntapModel() { t_literal_untap_model_for_test = 1; }
    ~LiteralUntapModel() { t_literal_untap_model_for_test = -1; }
    LiteralUntapModel(const LiteralUntapModel&) = delete;
    LiteralUntapModel& operator=(const LiteralUntapModel&) = delete;
};
Permanent UpkeepPermanent(const char* name, int number, bool tapped = false)
{
    const Card physical = TriadCard(name, number);
    Permanent result;
    result.card = CardDatabase::Instance().LookupCached(physical)->card;
    result.card.m_number = number;
    result.controller_index = result.owner_index = 0;
    result.tapped = tapped;
    return result;
}
}

TEST_CASE("Triad permission: literal untap uses the stack and survives source departure")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.battlefield.push_back(UpkeepPermanent("Arbor Elf", 21));
    state.battlefield.push_back(UpkeepPermanent("Forest", 22, true));
    state.battlefield.push_back(UpkeepPermanent("Sacred Foundry", 23, true));
    state.players[0].library.push_back(TriadCard("Forest", 8));
    state.stack.push_back(TriadTrigger());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    const auto options = GameEngine::UpkeepActivationOptions(state);
    const auto untap = std::find_if(options.begin(), options.end(), [](const Action& a)
    { return a.sac_source_id == 21 && a.sac_victim_id == 22; });
    REQUIRE(untap != options.end());
    CHECK(std::none_of(options.begin(), options.end(), [](const Action& a)
    { return a.sac_source_id == 21 && a.sac_victim_id == 23; }));
    Action stale = *untap;
    stale.sac_victim_id = 23;
    CHECK_FALSE(game.ActivateUpkeepResponse(state, stale));
    CHECK_FALSE(state.battlefield[0].tapped);
    REQUIRE(game.ActivateUpkeepResponse(state, *untap));
    CHECK(state.battlefield[0].tapped);
    CHECK(state.battlefield[1].tapped);
    REQUIRE(state.stack.size() == 2);
    CHECK(state.stack.back().type == StackEntry::EntryType::Activated);
    REQUIRE(ReturnPermanentToOwnersHand(state, 0, "test source departure"));
    REQUIRE(game.PassUpkeepPriority(state));
    REQUIRE(state.stack.size() == 1);
    CHECK_FALSE(state.battlefield[0].tapped);
    CHECK(state.battlefield[1].tapped);
    CHECK(state.players[0].hand.front().m_number == 21);
    CHECK(state.exile.empty());
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(ExilePermissionFor(state, 0, 8) != nullptr);
}

TEST_CASE("Triad permission: held foreign fetch pays once and chooses from its resolution state")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.triad_rules_observable = true;
    Permanent fetch = UpkeepPermanent("Misty Rainforest", 110021);
    fetch.card.m_origin_head = Card::OriginHead::Opponent2;
    fetch.owner_index = 1;
    state.battlefield.push_back(fetch);
    state.players[0].library.push_back(TriadCard("Forest", 22));
    state.players[0].library.push_back(TriadCard("Island", 23));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 24));
    state.stack.push_back(TriadTrigger());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    const auto options = GameEngine::UpkeepActivationOptions(state);
    const auto crack = std::find_if(options.begin(), options.end(), [](const Action& a)
    { return a.sac_source_id == 110021; });
    REQUIRE(crack != options.end());
    REQUIRE(game.ActivateUpkeepResponse(state, *crack));
    REQUIRE(state.stack.size() == 2);
    CHECK(state.battlefield.empty());
    CHECK(state.players[0].life == 19);
    CHECK(state.search_count == 0);
    REQUIRE(state.opponent2_graveyard.size() == 1);
    CHECK(state.opponent2_graveyard.front().m_number == 110021);
    CHECK(state.players[1].graveyard.empty());
    CHECK_FALSE(game.PassUpkeepPriority(state)); // resolution requires an explicit pick
    // A newly pending trigger resolves above the fetch, removing a formerly legal target.
    state.stack.push_back(TriadTrigger());
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(ExilePermissionFor(state, 0, 22) != nullptr);
    const auto picks = GameEngine::UpkeepLandSearchOptions(state);
    const auto island = std::find_if(picks.begin(), picks.end(), [](const auto& p)
    { return p.second == std::vector<std::string>{"Island"}; });
    REQUIRE(island != picks.end());
    CHECK(std::none_of(picks.begin(), picks.end(), [](const auto& p)
    { return std::find(p.second.begin(), p.second.end(), "Forest") != p.second.end(); }));
    CHECK_FALSE(game.ResolveUpkeepLandSearch(state, 9999));
    REQUIRE(game.ResolveUpkeepLandSearch(state, island->first));
    REQUIRE(state.stack.size() == 1);
    REQUIRE(state.battlefield.size() == 1);
    CHECK(state.battlefield.front().card.m_number == 23);
    CHECK_FALSE(state.battlefield.front().tapped);
    CHECK(state.players[0].life == 19);
    CHECK(state.search_count == 1);
    CHECK(state.opponent2_graveyard.size() == 1);
}

TEST_CASE("Triad permission: held fetch can fail to find and still shuffles once")
{
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.battlefield.push_back(UpkeepPermanent("Misty Rainforest", 21));
    state.players[0].library.push_back(TriadCard("Forest", 22));
    state.players[0].library.push_back(TriadCard("Island", 23));
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    const auto options = GameEngine::UpkeepActivationOptions(state);
    REQUIRE(options.size() == 1);
    GameState cannot_pay = state;
    cannot_pay.players[0].life = 0;
    CHECK_FALSE(game.ActivateUpkeepResponse(cannot_pay, options.front()));
    CHECK(cannot_pay.stack.empty());
    CHECK_FALSE(cannot_pay.battlefield.front().tapped);
    REQUIRE(game.ActivateUpkeepResponse(state, options.front()));
    REQUIRE(game.ResolveUpkeepLandSearch(state, -2));
    CHECK(state.stack.empty());
    CHECK(state.battlefield.empty());
    CHECK(state.players[0].library.size() == 2);
    CHECK(state.players[0].graveyard.size() == 1);
    CHECK(state.players[0].life == 19);
    CHECK(state.search_count == 1);
}

TEST_CASE("Triad permission: activated kind target and resolution choices join shared identity")
{
    GameState state;
    CHECK_FALSE(state.triad_rules_observable);
    StackEntry entry;
    entry.type = StackEntry::EntryType::Activated;
    entry.source = TriadCard("Voyaging Satyr", 21);
    entry.activation_kind = StackEntry::ActivationKind::UntapLand;
    entry.activation_target_number = 22;
    state.stack.push_back(entry);
    auto key = [](const GameState& s)
    {
        std::vector<std::uint64_t> fields;
        FoldTriadRulesState(s, [&](std::uint64_t v) { fields.push_back(v); });
        return fields;
    };
    CHECK_FALSE(key(state).empty());
    GameState other = state;
    other.stack.back().activation_target_number = 23;
    CHECK(key(state) != key(other));
    other = state;
    other.stack.back().activation_kind = StackEntry::ActivationKind::LandSearch;
    CHECK(key(state) != key(other));
    other = state;
    other.stack.back().activation_search_pin = -2;
    CHECK(key(state) != key(other));
    other = state;
    other.stack.back().activation_entry_pin = 1;
    CHECK(key(state) != key(other));
}

namespace
{
template<class Predicate>
void AppendUpkeepChoice(GameState& state, GameEngine& game, UpkeepResponseScript& script,
                         Predicate matches, bool finishing = false)
{
    const auto menu = CollectUpkeepResponses(state);
    const auto choice = std::find_if(menu.begin(), menu.end(), matches);
    REQUIRE(choice != menu.end());
    const UpkeepResponseChoice owned = *choice;
    script.choices.push_back(owned);
    const UpkeepResponseScript one{{owned}};
    CHECK(ApplyUpkeepResponsePrefix(state, game, one)
          == (finishing ? UpkeepResponseResult::Complete : UpkeepResponseResult::NeedChoice));
}
}

TEST_CASE("Triad permission: owned repeated script banks untaps and interleaves tutors between triggers")
{
    using Kind = UpkeepResponseChoice::Kind;
    GameState initial;
    initial.phase = Phase::Beginning;
    initial.step = Step::Upkeep;
    initial.battlefield.push_back(UpkeepPermanent("Forest", 30));
    initial.battlefield.push_back(UpkeepPermanent("Arbor Elf", 31));
    initial.players[0].hand.push_back(TriadCard("Worldly Tutor", 1));
    initial.players[0].hand.push_back(TriadCard("Worldly Tutor", 2));
    initial.players[0].library.push_back(TriadCard("Forest", 3));
    initial.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 4));
    initial.players[0].library.push_back(TriadCard("Platinum Emperion", 5));
    initial.stack.push_back(TriadTrigger());
    initial.stack.push_back(TriadTrigger());
    GameState planned = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    UpkeepResponseScript owned;
    const auto pass = [](const auto& c) { return c.kind == Kind::Pass; };
    const auto bank = [](const auto& c)
    { return c.kind == Kind::Mana && c.mana.num == 30 && c.mana.color == static_cast<int>(Color::Green); };
    AppendUpkeepChoice(planned, game, owned, bank);
    AppendUpkeepChoice(planned, game, owned, [](const auto& c)
    { return c.kind == Kind::Activation && c.action.sac_source_id == 31 && c.action.sac_victim_id == 30; });
    CHECK(planned.battlefield.front().tapped);
    AppendUpkeepChoice(planned, game, owned, pass);
    CHECK_FALSE(planned.battlefield.front().tapped);
    AppendUpkeepChoice(planned, game, owned, bank);
    CHECK(planned.floating_mana.green == 2);
    AppendUpkeepChoice(planned, game, owned, [](const auto& c)
    { return c.kind == Kind::Spell && c.action.cast_card_number == 1 && c.action.tutor_target.empty(); });
    CHECK(planned.exile.empty());
    REQUIRE(planned.stack.size() == 3);
    AppendUpkeepChoice(planned, game, owned, [](const auto& c)
    { return c.kind == Kind::TutorResolve && c.action.tutor_target == "Emrakul, the Aeons Torn"; }); // first Worldly
    REQUIRE(planned.stack.size() == 2);
    AppendUpkeepChoice(planned, game, owned, pass); // first Triad
    CHECK(ExilePermissionFor(planned, 0, 4) != nullptr);
    AppendUpkeepChoice(planned, game, owned, [](const auto& c)
    { return c.kind == Kind::Spell && c.action.cast_card_number == 2 && c.action.tutor_target.empty(); });
    AppendUpkeepChoice(planned, game, owned, [](const auto& c)
    { return c.kind == Kind::TutorResolve && c.action.tutor_target == "Platinum Emperion"; }); // second Worldly
    AppendUpkeepChoice(planned, game, owned, pass); // remaining Triad
    AppendUpkeepChoice(planned, game, owned, pass, true); // explicit finish
    GameState replay = initial;
    AIEngine replay_ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine replay_game(replay_ai);
    REQUIRE(ApplyUpkeepResponsePrefix(replay, replay_game, owned) == UpkeepResponseResult::Complete);
    CHECK(replay.stack.empty());
    CHECK(replay.players[0].hand.empty());
    CHECK(replay.floating_mana.Total() == 0);
    CHECK(replay.exile_play_permissions == planned.exile_play_permissions);
    CHECK(replay.exile == planned.exile);
    CHECK(replay.players[0].library == planned.players[0].library);
    CHECK(replay.battlefield.front().tapped);
    CHECK(replay.battlefield.back().tapped);
}

// ApplyDrawnUpkeepResponse (the searchers' per-child apply, which skips the prefix runner's per-child menu
// re-collection) must equal the one-choice prefix runner for EVERY choice of the menu it was drawn from, at
// the root and one level down, under both controls: the same result and the same board.
TEST_CASE("Triad permission: a drawn response applies exactly as its one-choice prefix")
{
    GameState initial;
    initial.phase = Phase::Beginning;
    initial.step = Step::Upkeep;
    initial.battlefield.push_back(UpkeepPermanent("Forest", 30));
    initial.battlefield.push_back(UpkeepPermanent("Arbor Elf", 31));
    initial.players[0].hand.push_back(TriadCard("Worldly Tutor", 1));
    initial.players[0].hand.push_back(TriadCard("Lightning Bolt", 2));
    initial.players[0].library.push_back(TriadCard("Forest", 3));
    initial.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 4));
    initial.players[0].library.push_back(TriadCard("Platinum Emperion", 5));
    initial.floating_mana.red = 1;
    initial.stack.push_back(TriadTrigger());
    initial.stack.push_back(TriadTrigger());
    int compared = 0, deeper = 0;
    for (const auto control : {UpkeepResponseScript::Control::Explicit, UpkeepResponseScript::Control::PaymentOwned})
    {
        std::vector<GameState> frontier{initial};
        for (int level = 0; level != 2; ++level)
        {
            std::vector<GameState> next;
            for (const GameState& board : frontier)
            {
                const auto menu = CollectUpkeepResponses(board, control);
                for (const auto& choice : menu)
                {
                    GameState drawn = board, prefixed = board;
                    AIEngine ai_a(MulliganProfile::DefaultProfile(), 0), ai_b(MulliganProfile::DefaultProfile(), 0);
                    GameEngine game_a(ai_a), game_b(ai_b);
                    UpkeepResponseScript one{{choice}}; one.control = control;
                    const auto a = ApplyDrawnUpkeepResponse(drawn, game_a, choice, control);
                    const auto b = ApplyUpkeepResponsePrefix(prefixed, game_b, one);
                    CHECK(a == b);
                    CHECK(TurnSolver::PriorityStateKeyForTest(drawn, true)
                        == TurnSolver::PriorityStateKeyForTest(prefixed, true));
                    CHECK(TurnSolver::PriorityStateKeyForTest(drawn, false)
                        == TurnSolver::PriorityStateKeyForTest(prefixed, false));
                    ++compared;
                    if (level == 1) { ++deeper; }
                    if (a == UpkeepResponseResult::NeedChoice) { next.push_back(std::move(drawn)); }
                }
            }
            frontier = std::move(next);
        }
    }
    CHECK(compared > 8);
    CHECK(deeper > 0);
}

TEST_CASE("Triad permission: response announcement allows another spell before either resolves")
{
    using Kind = UpkeepResponseChoice::Kind;
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.players[0].hand.push_back(TriadCard("Lightning Bolt", 1));
    state.players[0].hand.push_back(TriadCard("Worldly Tutor", 2));
    state.players[0].library.push_back(TriadCard("Forest", 3));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 4));
    state.floating_mana.red = state.floating_mana.green = 1;
    state.stack.push_back(TriadTrigger());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    UpkeepResponseScript script;
    std::vector<UpkeepResponseChoice> uncovered;
    CHECK(ApplyUpkeepResponsePrefix(state, game, {}, &uncovered) == UpkeepResponseResult::NeedChoice);
    CHECK_FALSE(uncovered.empty());
    CHECK(state.stack.size() == 1);
    AppendUpkeepChoice(state, game, script, [](const auto& c)
    { return c.kind == Kind::Spell && c.action.cast_card_number == 1; });
    CHECK(state.players[1].life == 20);
    CHECK(state.stack.size() == 2);
    AppendUpkeepChoice(state, game, script, [](const auto& c)
    { return c.kind == Kind::Spell && c.action.cast_card_number == 2; });
    CHECK(state.stack.size() == 3);
    const auto pass = [](const auto& c) { return c.kind == Kind::Pass; };
    AppendUpkeepChoice(state, game, script, [](const auto& c)
    { return c.kind == Kind::TutorResolve && c.action.tutor_target == "Emrakul, the Aeons Torn"; });
    CHECK(state.players[0].library.front().m_number == 4);
    CHECK(state.players[1].life == 20);
    AppendUpkeepChoice(state, game, script, pass);
    CHECK(state.players[1].life == 17);
    CHECK(state.stack.size() == 1);
    AppendUpkeepChoice(state, game, script, pass);
    CHECK(ExilePermissionFor(state, 0, 4) != nullptr);
    AppendUpkeepChoice(state, game, script, pass, true);
}

TEST_CASE("Triad permission: miracle announcement requires a later priority pass to resolve")
{
    using Kind = UpkeepResponseChoice::Kind;
    GameState state;
    state.phase = Phase::Beginning;
    state.step = Step::Upkeep;
    state.deck_has_miracle = true;
    state.players[0].hand.push_back(TriadCard("Temporal Mastery", 7));
    state.players[0].pending_miracle_card_number = 7;
    state.floating_mana.blue = state.floating_mana.colorless = 1;
    state.stack.push_back(TriadTrigger());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    UpkeepResponseScript script;
    const auto menu = CollectUpkeepResponses(state);
    CHECK(menu.size() == 2);
    AppendUpkeepChoice(state, game, script, [](const auto& c) { return c.kind == Kind::MiracleAccept; });
    CHECK(state.players[0].pending_miracle_card_number == 0);
    CHECK(state.pending_extra_turns == 0);
    CHECK(state.stack.size() == 2);
    const auto pass = [](const auto& c) { return c.kind == Kind::Pass; };
    AppendUpkeepChoice(state, game, script, pass);
    CHECK(state.pending_extra_turns == 1);
    CHECK(state.stack.size() == 1);
    AppendUpkeepChoice(state, game, script, pass);
    AppendUpkeepChoice(state, game, script, pass, true);
}

namespace
{
GameState PendingShockFetch(GameEngine& game)
{
    GameState state;
    state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.battlefield.push_back(UpkeepPermanent("Misty Rainforest", 21));
    state.players[0].library.push_back(TriadCard("Breeding Pool", 22));
    state.players[0].library.push_back(TriadCard("Forest", 23));
    const auto activations = GameEngine::UpkeepActivationOptions(state);
    REQUIRE(activations.size() == 1);
    REQUIRE(game.ActivateUpkeepResponse(state, activations.front()));
    REQUIRE(state.players[0].life == 19);
    return state;
}
int BreedingSearchPin(const GameState& state)
{
    const auto picks = GameEngine::UpkeepLandSearchOptions(state);
    const auto found = std::find_if(picks.begin(), picks.end(), [](const auto& p)
    { return p.second == std::vector<std::string>{"Breeding Pool"}; });
    REQUIRE(found != picks.end());
    return found->first;
}
}

TEST_CASE("Triad permission: fetched shock has distinct validated pay and tapped choices")
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    const GameState pending = PendingShockFetch(game);
    const int pin = BreedingSearchPin(pending);
    const auto choices = GameEngine::UpkeepLandSearchChoices(pending);
    CHECK(std::find(choices.begin(), choices.end(), UpkeepLandSearchChoice{pin,-1,0}) != choices.end());
    CHECK(std::find(choices.begin(), choices.end(), UpkeepLandSearchChoice{pin,-1,1}) != choices.end());
    GameState invalid = pending;
    CHECK_FALSE(game.ResolveUpkeepLandSearch(invalid, pin)); // no implicit shock default
    CHECK_FALSE(game.ResolveUpkeepLandSearch(invalid, pin, -1, 2));
    CHECK_FALSE(game.ResolveUpkeepLandSearch(invalid, pin, 77, 1));
    CHECK(invalid.players[0].life == 19);
    CHECK(invalid.battlefield.empty());
    CHECK(invalid.search_count == 0);
    REQUIRE(invalid.stack.size() == 1);
    for (const int pay : {0,1})
    {
        GameState state = pending;
        REQUIRE(game.ResolveUpkeepLandSearch(state, pin, -1, pay));
        REQUIRE(state.battlefield.size() == 1);
        CHECK(state.battlefield.front().card.m_number == 22);
        CHECK(state.battlefield.front().tapped == (pay == 0));
        CHECK(state.players[0].life == (pay == 0 ? 19 : 17));
        CHECK(state.players[0].graveyard.size() == 1);
        CHECK(state.search_count == 1);
        CHECK_FALSE(game.ResolveUpkeepLandSearch(state, pin, -1, pay));
    }
    // The owned response menu retains the same sub-choice, including one-step replay.
    const auto menu = CollectUpkeepResponses(pending);
    CHECK(std::count_if(menu.begin(), menu.end(), [&](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::LandSearch && c.search_pin == pin; }) == 2);
}

TEST_CASE("Triad permission: fetched shock obeys current life lock and allows exact life payment")
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    GameState pending = PendingShockFetch(game);
    const int pin = BreedingSearchPin(pending);
    GameState locked = pending;
    locked.battlefield.push_back(UpkeepPermanent("Platinum Emperion", 31));
    const auto locked_choices = GameEngine::UpkeepLandSearchChoices(locked);
    CHECK(std::find(locked_choices.begin(), locked_choices.end(), UpkeepLandSearchChoice{pin,-1,1}) == locked_choices.end());
    CHECK_FALSE(game.ResolveUpkeepLandSearch(locked, pin, -1, 1));
    REQUIRE(game.ResolveUpkeepLandSearch(locked, pin, -1, 0));
    CHECK(locked.players[0].life == 19);
    CHECK(locked.battlefield.back().tapped);
    GameState exact = pending;
    exact.players[0].life = 2;
    exact.own_death_live = true;
    const auto exact_choices = GameEngine::UpkeepLandSearchChoices(exact);
    CHECK(std::find(exact_choices.begin(), exact_choices.end(), UpkeepLandSearchChoice{pin,-1,1}) != exact_choices.end());
    REQUIRE(game.ResolveUpkeepLandSearch(exact, pin, -1, 1));
    CHECK(exact.players[0].life == 0); // legal payment; the ordinary SBA handles losing
    CHECK(SelfHasLost(exact));
    CHECK_FALSE(exact.battlefield.front().tapped);
    GameState suppressed = pending;
    suppressed.battlefield.push_back(UpkeepPermanent("Blood Sun", 32));
    suppressed.deck_has_land_ability_loss = true;
    REQUIRE(LandNonManaAbilitiesSuppressed(suppressed));
    const auto suppressed_choices = GameEngine::UpkeepLandSearchChoices(suppressed);
    CHECK(std::find(suppressed_choices.begin(), suppressed_choices.end(), UpkeepLandSearchChoice{pin,-1,-1}) != suppressed_choices.end());
    REQUIRE(game.ResolveUpkeepLandSearch(suppressed, pin));
    CHECK(suppressed.players[0].life == 19);
    CHECK_FALSE(suppressed.battlefield.back().tapped);
}

TEST_CASE("Triad permission: fetched shock does not auto float off-main Amulet mana")
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    GameState state = PendingShockFetch(game);
    state.battlefield.push_back(UpkeepPermanent("Amulet of Vigor", 31));
    state.battlefield.push_back(UpkeepPermanent("Amulet of Vigor", 32));
    REQUIRE(game.ResolveUpkeepLandSearch(state, BreedingSearchPin(state), -1, 0));
    CHECK(state.players[0].life == 19);
    CHECK_FALSE(state.battlefield.back().tapped);
    CHECK(state.floating_mana.Total() == 0);
    GameState different = state;
    StackEntry entry; entry.type = StackEntry::EntryType::Activated;
    entry.activation_kind = StackEntry::ActivationKind::LandSearch;
    entry.source = TriadCard("Misty Rainforest", 41);
    state.stack.push_back(entry); different.stack.push_back(entry);
    different.stack.back().activation_shock_choice = 1;
    auto key = [](const GameState& s)
    { std::vector<std::uint64_t> out; FoldTriadRulesState(s,[&](std::uint64_t v){out.push_back(v);}); return out; };
    CHECK(key(state) != key(different));
}

TEST_CASE("Triad permission: hand destination search never pays a fetched shock cost")
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.players[0].library.push_back(TriadCard("Breeding Pool", 22));
    StackEntry entry; entry.type = StackEntry::EntryType::Activated;
    entry.activation_kind = StackEntry::ActivationKind::LandSearch;
    // Existing shared destination vocabulary, independent of a new database entry.
    const Card misty = TriadCard("Misty Rainforest", 21);
    CardDefinition to_hand = *CardDatabase::Instance().LookupCached(misty);
    to_hand.params.land_search_to_hand = 1;
    entry.source = misty; entry.source.m_def = &to_hand;
    state.stack.push_back(entry);
    const auto options = GameEngine::UpkeepLandSearchChoices(state);
    const int pin = BreedingSearchPin(state);
    CHECK(std::find(options.begin(), options.end(), UpkeepLandSearchChoice{pin,-1,-1}) != options.end());
    CHECK(std::none_of(options.begin(), options.end(), [](const auto& c){ return c.shock_choice >= 0; }));
    REQUIRE(game.ResolveUpkeepLandSearch(state, pin));
    CHECK(state.battlefield.empty());
    REQUIRE(state.players[0].hand.size() == 1);
    CHECK(state.players[0].hand.front().m_number == 22);
    CHECK(state.players[0].life == 20);
    CHECK(state.search_count == 1);
    CHECK(g_land_search_shock_choice == -1);
}

TEST_CASE("Triad permission: pending spell choices distinguish real simulation and breakpoint keys")
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 4));
    state.players[0].library.push_back(TriadCard("Platinum Emperion", 5));
    StackEntry tutor; tutor.type = StackEntry::EntryType::Spell;
    tutor.source = TriadCard("Worldly Tutor", 1); tutor.tutor_target = "Emrakul, the Aeons Torn";
    state.stack.push_back(tutor);
    GameState other = state; other.stack.back().tutor_target = "Platinum Emperion";
    for (const bool breakpoint : {false,true})
    { CHECK(TurnSolver::PriorityStateKeyForTest(state,breakpoint) != TurnSolver::PriorityStateKeyForTest(other,breakpoint)); }
    REQUIRE(game.ResolveUpkeepTutor(state,1,"Emrakul, the Aeons Torn"));
    REQUIRE(game.ResolveUpkeepTutor(other,1,"Platinum Emperion"));
    CHECK(state.players[0].library.front().m_number == 4);
    CHECK(other.players[0].library.front().m_number == 5);

    state = GameState{}; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    StackEntry bolt; bolt.type = StackEntry::EntryType::Spell;
    bolt.source = TriadCard("Lightning Bolt", 2);
    Target target; target.type = Target::Type::Player; target.player_index = 1;
    bolt.targets.push_back(target); state.stack.push_back(bolt);
    other = state; other.stack.back().targets.front().player_index = 0;
    for (const bool breakpoint : {false,true})
    { CHECK(TurnSolver::PriorityStateKeyForTest(state,breakpoint) != TurnSolver::PriorityStateKeyForTest(other,breakpoint)); }
    REQUIRE(game.PassUpkeepPriority(state)); REQUIRE(game.PassUpkeepPriority(other));
    CHECK(state.players[1].life == 17); CHECK(state.players[0].life == 20);
    CHECK(other.players[1].life == 20); CHECK(other.players[0].life == 17);
}

TEST_CASE("Triad permission: pending miracle offer distinguishes empty-stack priority keys")
{
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.deck_has_miracle = true;
    state.players[0].hand.push_back(TriadCard("Temporal Mastery", 71));
    state.players[0].first_draw_card_number_this_turn = 71;
    state.players[0].pending_miracle_card_number = 71;
    GameState declined = state; declined.players[0].pending_miracle_card_number = 0;
    GameState later = state; later.players[0].first_draw_card_number_this_turn = 72;
    for (const bool breakpoint : {false, true})
    {
        CHECK(TurnSolver::PriorityStateKeyForTest(state, breakpoint) != TurnSolver::PriorityStateKeyForTest(declined, breakpoint));
        CHECK(TurnSolver::PriorityStateKeyForTest(state, breakpoint) != TurnSolver::PriorityStateKeyForTest(later, breakpoint));
    }
}

namespace
{
struct PrioritySearchScope
{
    bool old = g_searched_play;
    PrioritySearchScope() { TurnSolver::SetSearchedPlay(true); }
    ~PrioritySearchScope() { TurnSolver::SetSearchedPlay(old); }
};
}

TEST_CASE("Triad permission: owned priority script equality and cursor keys use content")
{
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    const auto menu = CollectUpkeepResponses(state);
    REQUIRE_FALSE(menu.empty());
    UpkeepResponseScript script{{menu.front()}};
    TurnSolver::Plan first, second;
    first.upkeep_responses = std::make_shared<const UpkeepResponseScript>(script);
    second.upkeep_responses = std::make_shared<const UpkeepResponseScript>(script);
    CHECK(first == second);
    CHECK_FALSE(first.upkeep_responses == UpkeepResponseScriptRef{});
    state.scripted_upkeep_responses = first.upkeep_responses;
    GameState other = state; other.upkeep_response_cursor = 1;
    for (const bool breakpoint : {false,true})
    { CHECK(TurnSolver::PriorityStateKeyForTest(state, breakpoint) != TurnSolver::PriorityStateKeyForTest(other, breakpoint)); }
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    UpkeepResponseScript stale = script;
    stale.choices.front().card_number = 991; // same ordinal, different payload
    CHECK(ApplyUpkeepResponsePrefix(state,game,stale) == UpkeepResponseResult::Invalid);
    CHECK(state.upkeep_response_cursor == 0);
    CHECK(ApplyUpkeepResponsePrefix(state,game,script) == UpkeepResponseResult::Complete);
}

TEST_CASE("Triad permission: invalid advertised miracle prefix is separate from terminal loss")
{
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.deck_has_miracle = true;
    state.players[0].hand.push_back(TriadCard("Temporal Mastery", 71));
    state.players[0].first_draw_card_number_this_turn = 71;
    state.players[0].pending_miracle_card_number = 71;
    const auto menu = CollectUpkeepResponses(state);
    const auto accept = std::find_if(menu.begin(),menu.end(),[](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::MiracleAccept; });
    CHECK(accept == menu.end());
    REQUIRE(menu.size() == 1);
    CHECK(menu.front().kind == UpkeepResponseChoice::Kind::MiracleDecline);
    CHECK_FALSE(GameEngine::CanAnnounceUpkeepMiracle(state, 71));
    UpkeepResponseChoice forged;
    forged.kind = UpkeepResponseChoice::Kind::MiracleAccept;
    forged.card_number = 71;
    forged.menu_rank = 1;
    state.scripted_upkeep_responses = std::make_shared<const UpkeepResponseScript>(UpkeepResponseScript{{forged}});
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    bool invalid = false; std::vector<UpkeepResponseChoice> offer;
    const auto before = g_upkeep_response_probe;
    g_upkeep_response_probe = {&state,&offer,&invalid};
    const bool completed = RunUpkeepResponses(state,game,false);
    g_upkeep_response_probe = before;
    CHECK_FALSE(completed);
    CHECK(invalid);
    CHECK(offer.empty());
    CHECK_FALSE(SelfHasLost(state));
    CHECK(state.players[0].pending_miracle_card_number == 71);
}

TEST_CASE("Triad permission: finite priority frontier never adopts an uncovered boundary")
{
    if (HumanPlayActive()) { return; } // autonomous boundary transport; human exact replay is tested separately
    PrioritySearchScope searched;
    CardDefinition def = *CardDatabase::Instance().LookupCached(TriadCard("Platinum Emperion", 1));
    def.params.upkeep_triad_exile_free_play = true;
    GameState state; state.turn_number = 1; state.phase = Phase::PostCombatMain;
    state.triad_rules_observable = true;
    auto source = UpkeepPermanent("Platinum Emperion", 41); source.card.m_def = &def;
    state.battlefield.push_back(source);
    state.players[0].library.push_back(TriadCard("Forest",11));
    state.players[0].library.push_back(TriadCard("Forest",12));
    state.players[0].library.push_back(TriadCard("Forest",13));
    SearchBudget tiny(1);
    const auto binds = budgetbind::t_binds;
    GameState cut = state;
    const auto incomplete = TurnSolver::UpkeepBoundaryForTest(cut,&tiny);
    CHECK_FALSE(incomplete.first);
    CHECK(incomplete.second);
    CHECK_FALSE(cut.scripted_upkeep_responses);
    CHECK(budgetbind::t_binds > binds);
    CHECK(cut.turn_number == 1);
    GameState complete = state;
    const auto result = TurnSolver::UpkeepBoundaryForTest(complete,nullptr);
    REQUIRE(result.first); CHECK_FALSE(result.second);
    REQUIRE(complete.scripted_upkeep_responses);
    REQUIRE(complete.scripted_upkeep_responses->choices.size() == 2);
    CHECK(TurnSolver::SimulateEndAndStartNextTurnForTest(complete));
    CHECK(complete.stack.empty());
    CHECK(complete.exile.size() == 1);
    CHECK_FALSE(complete.scripted_upkeep_responses);
    CHECK(complete.phase == Phase::PreCombatMain);
}

TEST_CASE("Triad permission: real current priority search replays through the actual upkeep host")
{
    if (HumanPlayActive()) { return; }
    PrioritySearchScope searched;
    CardDefinition def = *CardDatabase::Instance().LookupCached(TriadCard("Platinum Emperion", 1));
    def.params.upkeep_triad_exile_free_play = true;
    GameState state; state.turn_number = 1; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.triad_rules_observable = true;
    auto source = UpkeepPermanent("Platinum Emperion", 41); source.card.m_def = &def;
    state.battlefield.push_back(source);
    state.players[0].library.push_back(TriadCard("Forest",11));
    state.players[0].library.push_back(TriadCard("Forest",12));
    state.players[0].library.push_back(TriadCard("Forest",13));
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 1); GameEngine game(ai);
    MtgTestSeam::UpkeepStep(game, state); // snapshot, actual-node backfill, replay, then priority closes
    REQUIRE(state.exile.size() == 1);
    CHECK(state.exile.front().m_number == 11);
    CHECK(state.stack.empty());
    CHECK_FALSE(state.scripted_upkeep_responses);
    CHECK(state.players[0].library.front().m_number == 12); // real draw step has NOT run twice
    CHECK(state.floating_mana.Total() == 0);
}

TEST_CASE("Triad permission: final priority leaf budget bind retains the shallower node pass")
{
    if (HumanPlayActive()) { return; }
    PrioritySearchScope searched;
    GameState state; state.turn_number = 1; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.stack.push_back(TriadTrigger());
    state.players[0].library.push_back(TriadCard("Forest",11));
    state.players[0].library.push_back(TriadCard("Forest",12));
    // Three prefixes per pass: empty, resolve the trigger, close empty stack.
    // There are no alternative actions. At this already-reached horizon the
    // second pass binds on its FINAL complete leaf with an empty frontier.
    SearchBudget budget(6);
    int selected = -1; bool truncated = false;
    const auto script = TurnSolver::ChooseRealUpkeepResponses(state, 2, 0, &budget, false,
                                                             &selected, &truncated);
    REQUIRE(script);
    CHECK(script->choices.size() == 2);
    CHECK(budget.Used() >= 6);
    CHECK(truncated);
    CHECK(selected == 0);
    AIEngine ai(MulliganProfile::DefaultProfile(), 0); GameEngine game(ai);
    CHECK(ApplyUpkeepResponsePrefix(state,game,*script) == UpkeepResponseResult::Complete);
    CHECK(state.exile.size() == 1);
}

TEST_CASE("Triad permission: miracle menu offers only an executable cast")
{
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.deck_has_miracle = true;
    state.players[0].hand.push_back(TriadCard("Temporal Mastery", 71));
    state.players[0].pending_miracle_card_number = 71;
    state.floating_mana.blue = state.floating_mana.colorless = 1;
    REQUIRE(GameEngine::CanAnnounceUpkeepMiracle(state, 71));
    CHECK(CollectUpkeepResponses(state).size() == 2);
    CHECK(state.floating_mana.blue == 1);
    CHECK(state.floating_mana.colorless == 1);
    CHECK(state.players[0].hand.size() == 1);
    CHECK(state.stack.empty());
    state.casts_remaining_this_turn = 0;
    CHECK_FALSE(GameEngine::CanAnnounceUpkeepMiracle(state, 71));
    const auto capped = CollectUpkeepResponses(state);
    REQUIRE(capped.size() == 1);
    CHECK(capped.front().kind == UpkeepResponseChoice::Kind::MiracleDecline);
    state.casts_remaining_this_turn = -1;
    state.players[0].pending_miracle_card_number = 0;
    CHECK_FALSE(GameEngine::CanAnnounceUpkeepMiracle(state, 71));
}

TEST_CASE("Triad permission: tutor resolution reselects after an intervening instant removes its old card")
{
    using Kind = UpkeepResponseChoice::Kind;
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn", 11));
    state.players[0].library.push_back(TriadCard("Platinum Emperion", 12));
    state.players[0].library.push_back(TriadCard("Forest", 13));
    state.players[0].hand.push_back(TriadCard("Eladamri's Call", 2));
    state.floating_mana.green = state.floating_mana.white = 1;
    state.stack.push_back(TriadTrigger());
    StackEntry worldly; worldly.source = TriadCard("Worldly Tutor", 1);
    worldly.tutor_target = "Emrakul, the Aeons Torn"; state.stack.push_back(worldly);
    const auto before = CollectUpkeepResponses(state);
    const auto old = std::find_if(before.begin(), before.end(), [](const auto& c)
    { return c.kind == Kind::TutorResolve && c.action.tutor_target == "Emrakul, the Aeons Torn"; });
    REQUIRE(old != before.end()); const UpkeepResponseChoice stale = *old;
    const auto response = std::find_if(before.begin(), before.end(), [](const auto& c)
    { return c.kind == Kind::Spell && c.action.cast_card_number == 2
        && c.action.tutor_target == "Emrakul, the Aeons Torn"; });
    REQUIRE(response != before.end());
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    REQUIRE(game.AnnounceUpkeepSpell(state,response->action));
    REQUIRE(game.PassUpkeepPriority(state)); // Call resolves above Worldly and takes the old candidate
    REQUIRE(state.players[0].hand.size() == 1);
    CHECK(state.players[0].hand.front().m_number == 11);
    const auto menu = CollectUpkeepResponses(state);
    CHECK(std::none_of(menu.begin(),menu.end(),[](const auto& c)
    { return c.kind == Kind::Pass || (c.kind == Kind::TutorResolve
        && c.action.tutor_target == "Emrakul, the Aeons Torn"); }));
    const auto stack_before = state.stack;
    CHECK_FALSE(game.PassUpkeepPriority(state));
    CHECK(ApplyUpkeepResponsePrefix(state,game,UpkeepResponseScript{{stale}}) == UpkeepResponseResult::Invalid);
    CHECK(state.stack.size() == stack_before.size());
    CHECK_FALSE(game.ResolveUpkeepTutor(state,99,"Platinum Emperion"));
    REQUIRE(game.ResolveUpkeepTutor(state,1,"Platinum Emperion"));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].library.front().m_number == 12);
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(ExilePermissionFor(state,0,12) != nullptr);
}

TEST_CASE("Triad permission: ordered resolution owns the complete package and does not ask twice")
{
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",11));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",12));
    state.players[0].library.push_back(TriadCard("Platinum Emperion",13));
    StackEntry tutor; tutor.source = TriadCard("Congregation at Dawn",1); state.stack.push_back(tutor);
    const auto pin = orderedtutor::Encode({"Emrakul, the Aeons Torn","Platinum Emperion","Emrakul, the Aeons Torn"});
    const auto choices = GameEngine::UpkeepTutorResolutionOptions(state);
    REQUIRE(std::find(choices.begin(),choices.end(),pin) != choices.end());
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    CHECK_FALSE(game.ResolveUpkeepTutor(state,1,orderedtutor::Encode({"Platinum Emperion","Platinum Emperion"})));
    int second_prompts = 0;
    SacTutorChooser chooser = [&](const auto&,int,const auto&,const auto&,int,const auto&)
    { ++second_prompts; return std::vector<int>{}; };
    TopChooser order = [&](const auto&,const auto&,const auto&,LookKind)
    { ++second_prompts; return TopDisposition{}; };
    struct Restore
    {
        SacTutorChooser* sac = g_play_sac_tutor_chooser; TopChooser* top = g_play_top_chooser;
        ~Restore() { g_play_sac_tutor_chooser = sac; g_play_top_chooser = top; }
    } restore;
    g_play_sac_tutor_chooser = &chooser; g_play_top_chooser = &order;
    REQUIRE(game.ResolveUpkeepTutor(state,1,pin));
    CHECK(second_prompts == 0);
    REQUIRE(state.players[0].library.size() == 3);
    CHECK(state.players[0].library[0].m_number == 11);
    CHECK(state.players[0].library[1].m_number == 13);
    CHECK(state.players[0].library[2].m_number == 12);
    CHECK(state.stack.empty());
}

TEST_CASE("Triad permission: explicit fail to find resolves and shuffles without a default tutor pick")
{
    GameState state; state.phase = Phase::Beginning; state.step = Step::Upkeep;
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",11));
    state.players[0].library.push_back(TriadCard("Forest",12));
    StackEntry tutor; tutor.source = TriadCard("Worldly Tutor",1); state.stack.push_back(tutor);
    const auto menu = GameEngine::UpkeepTutorResolutionOptions(state);
    REQUIRE(std::find(menu.begin(),menu.end(),kTutorDeclineTarget) != menu.end());
    const auto before = state.search_count;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    REQUIRE(game.ResolveUpkeepTutor(state,1,kTutorDeclineTarget));
    CHECK(state.stack.empty());
    CHECK(state.players[0].library.size() == 2);
    CHECK(state.search_count == before + 1);
    CHECK(state.players[0].hand.empty());
}

TEST_CASE("main priority preparation: bank untap on stack and retap remain distinct owned choices")
{
    using Kind = UpkeepResponseChoice::Kind;
    for (const Phase phase : {Phase::PreCombatMain,Phase::PostCombatMain})
    {
        GameState initial; initial.phase = phase;
        initial.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
        initial.battlefield.push_back(UpkeepPermanent("Forest",2));
        GameState state = initial;
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        UpkeepResponseScript script;
        const auto tap_forest = [](const auto& c)
        { return c.kind == Kind::Mana && c.mana.num == 2 && c.mana.color == static_cast<int>(Color::Green); };
        const auto pass = [](const auto& c) { return c.kind == Kind::Pass; };
        AppendUpkeepChoice(state,game,script,tap_forest);
        CHECK(state.floating_mana.green == 1);
        CHECK(state.battlefield[1].tapped);
        AppendUpkeepChoice(state,game,script,[](const auto& c)
        { return c.kind == Kind::Activation && c.action.ability_mode == Action::AbilityMode::UntapLand
            && c.action.sac_source_id == 1 && c.action.sac_victim_id == 2; });
        REQUIRE(state.stack.size() == 1);
        CHECK(state.stack.back().type == StackEntry::EntryType::Activated);
        CHECK(state.battlefield[0].tapped);
        CHECK(state.battlefield[1].tapped); // announcement is not resolution
        CHECK(state.floating_mana.green == 1);
        AppendUpkeepChoice(state,game,script,pass);
        CHECK(state.stack.empty());
        CHECK_FALSE(state.battlefield[1].tapped);
        CHECK(state.floating_mana.green == 1);
        AppendUpkeepChoice(state,game,script,tap_forest);
        AppendUpkeepChoice(state,game,script,pass,true);
        CHECK(state.floating_mana.green == 2);
        CHECK(state.phase == phase);
        GameState replay = initial;
        AIEngine replay_ai(MulliganProfile::DefaultProfile(),0); GameEngine replay_game(replay_ai);
        REQUIRE(ApplyUpkeepResponsePrefix(replay,replay_game,script) == UpkeepResponseResult::Complete);
        CHECK(replay.floating_mana == state.floating_mana);
        CHECK(replay.battlefield[0].tapped);
        CHECK(replay.battlefield[1].tapped);
        CHECK(replay.stack.empty());
        CHECK(replay.phase == phase);
    }
}

TEST_CASE("main priority preparation: a tutor response resolves above the pending physical untap")
{
    using Kind = UpkeepResponseChoice::Kind;
    GameState state; state.phase = Phase::PreCombatMain;
    state.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
    state.battlefield.push_back(UpkeepPermanent("Forest",2));
    state.players[0].hand.push_back(TriadCard("Worldly Tutor",3));
    state.players[0].library.push_back(TriadCard("Forest",4));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",5));
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    UpkeepResponseScript script;
    AppendUpkeepChoice(state,game,script,[](const auto& c)
    { return c.kind == Kind::Mana && c.mana.num == 2 && c.mana.color == static_cast<int>(Color::Green); });
    AppendUpkeepChoice(state,game,script,[](const auto& c)
    { return c.kind == Kind::Activation && c.action.ability_mode == Action::AbilityMode::UntapLand
        && c.action.sac_source_id == 1 && c.action.sac_victim_id == 2; });
    AppendUpkeepChoice(state,game,script,[](const auto& c)
    { return c.kind == Kind::Spell && c.action.cast_card_number == 3; });
    REQUIRE(state.stack.size() == 2);
    CHECK(state.floating_mana.Total() == 0);
    CHECK_FALSE(game.PassUpkeepPriority(state)); // actual current tutor choice is still required
    AppendUpkeepChoice(state,game,script,[](const auto& c)
    { return c.kind == Kind::TutorResolve && c.action.tutor_target == "Emrakul, the Aeons Torn"; });
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].library.front().m_number == 5);
    CHECK(state.battlefield[1].tapped);
    const auto pass = [](const auto& c) { return c.kind == Kind::Pass; };
    AppendUpkeepChoice(state,game,script,pass);
    CHECK_FALSE(state.battlefield[1].tapped);
    AppendUpkeepChoice(state,game,script,pass,true);
    CHECK(state.phase == Phase::PreCombatMain);
}

TEST_CASE("main priority preparation: explicit finish retains float and rejects unsupported timing windows")
{
    GameState state; state.phase = Phase::PostCombatMain;
    state.floating_mana.red = 2;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto menu = CollectUpkeepResponses(state);
    REQUIRE(menu.size() == 1);
    REQUIRE(menu.front().kind == UpkeepResponseChoice::Kind::Pass);
    const UpkeepResponseScript script{{menu.front()}};
    CHECK(ApplyUpkeepResponsePrefix(state,game,script) == UpkeepResponseResult::Complete);
    CHECK(state.floating_mana.red == 2);
    state.phase = Phase::Combat;
    CHECK(CollectUpkeepResponses(state).empty());
    CHECK(ApplyUpkeepResponsePrefix(state,game,script) == UpkeepResponseResult::Invalid);
    CHECK(state.floating_mana.red == 2);
}


namespace
{
GameState NativePreparationBoard(Phase phase)
{
    GameState state; state.phase = phase; state.turn_number = 2;
    state.triad_rules_observable = true;
    state.battlefield.push_back(UpkeepPermanent("Voyaging Satyr",1));
    state.battlefield.push_back(UpkeepPermanent("Sacred Foundry",2));
    auto thalia = UpkeepPermanent("Thalia, Guardian of Thraben",31);
    thalia.controller_index = thalia.owner_index = 1;
    state.battlefield.push_back(thalia);
    state.players[0].hand.push_back(TriadCard("Lightning Bolt",3));
    state.players[1].life = 3;
    state.players[0].library.push_back(TriadCard("Forest",4));
    state.players[0].library.push_back(TriadCard("Forest",5));
    return state;
}
void ResolvePreparationStack(GameState& state)
{
    while (!state.stack.empty())
    {
        const StackEntry entry = state.stack.back(); state.stack.pop_back();
        const auto* def = CardDatabase::Instance().LookupCached(entry.source);
        REQUIRE(def != nullptr);
        REQUIRE(EffectHandler::Resolve(state,entry,*def));
    }
}
}

TEST_CASE("native main preparation: legacy untapper output is disabled before a literal activation")
{
    HumanPlaySuppress autonomous;
    for (const char* name : {"Arbor Elf","Voyaging Satyr"})
    {
        GameState state; state.phase = Phase::PreCombatMain;
        state.battlefield.push_back(UpkeepPermanent(name,1));
        state.battlefield.push_back(UpkeepPermanent("Forest",2,true));
        const auto* def = CardDatabase::Instance().LookupCached(state.battlefield[0].card);
        REQUIRE(def != nullptr);
        CHECK(ManaSubtypeGateLive(state,0,*def)); // preserved legacy context
        state.triad_rules_observable = true;
        // Autonomous Triad play: the payer owns the untapper's mana -- one more tap of the tapped Forest.
        CHECK(UntapperPaymentOwned(state,*def));
        CHECK(ManaSubtypeGateLive(state,0,*def));
        CHECK(EffectiveProducesFor(state,0,*def,&state.battlefield[0]).size() == 1);
        CHECK(UntapLandSourceDef(state,state.battlefield[0]) != nullptr);
        CHECK(AvailableManaPool(state).Total() == 1);
        LiteralUntapModel literal; // human play: the literal activation, no payer projection
        CHECK_FALSE(ManaSubtypeGateLive(state,0,*def));
        CHECK(EffectiveProducesFor(state,0,*def,&state.battlefield[0]).empty());
        CHECK(UntapLandSourceDef(state,state.battlefield[0]) == nullptr);
        CHECK(AvailableManaPool(state).Total() == 0);
        CHECK(HumanPreTapOfferFor(state,state.battlefield[0]).route == HumanPreTapOffer::Route::None);
        CHECK_FALSE(LiteralUntapLandTargetLegal(state,state.battlefield[0],0,*def));
        CHECK(LiteralUntapLandTargetLegal(state,state.battlefield[1],0,*def));
    }
}

TEST_CASE("native main preparation: complete physical prefixes retain the unchanged baseline in both mains")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    {
        const GameState initial = NativePreparationBoard(pre ? Phase::PreCombatMain : Phase::PostCombatMain);
        const auto plans = TurnSolver::EnumerateMainPreparationForTest(initial,pre,nullptr);
        REQUIRE_FALSE(plans.empty());
        CHECK(std::any_of(plans.begin(),plans.end(),[](const auto& p) { return !p.main_preparation; }));
        bool physical_win = false;
        for (const auto& plan : plans)
        {
            if (!plan.main_preparation) { continue; }
            GameState replay = initial;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,pre));
            CHECK((SelfHasLost(replay) || OpponentHasLost(replay) || replay.stack.empty()));
            if (!OpponentHasLost(replay)) { continue; }
            const auto& choices = plan.main_preparation->choices;
            CHECK(std::any_of(choices.begin(),choices.end(),[](const auto& c) {
                return c.kind == UpkeepResponseChoice::Kind::Activation
                    && c.action.sac_source_id == 1 && c.action.sac_victim_id == 2; }));
            CHECK(replay.battlefield[0].tapped);
            CHECK(replay.spells_cast_this_turn == 1);
            physical_win = true;
        }
        CHECK(physical_win);
    }
}

TEST_CASE("native main preparation: real depth zero and searched hosts re-solve after each actual choice")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    for (const int depth : {0,1})
    {
        for (const bool pre : {true,false})
        {
            INFO("depth=" << depth << " pre=" << pre);
            GameState state = NativePreparationBoard(pre ? Phase::PreCombatMain : Phase::PostCombatMain);
            state.uses_second_main = true;
            AIEngine engine(MulliganProfile::DefaultProfile(),depth,20);
            engine.SetSearchPostCombat(true);
            if (depth > 0)
            {
                const auto plans = TurnSolver::EnumerateMainPreparationForTest(state,pre,nullptr);
                const auto winning = std::find_if(plans.begin(),plans.end(),[&](const auto& plan) {
                    if (!plan.main_preparation) { return false; }
                    GameState replay = state;
                    return TurnSolver::ApplyMainPreparation(replay,plan,pre) && OpponentHasLost(replay);
                });
                REQUIRE(winning != plans.end());
                MtgTestSeam::CommitPhasePlan(engine,*winning,pre);
            }
            engine.TakeTurn(state,pre,ResolvePreparationStack);
            CHECK(OpponentHasLost(state));
            CHECK_FALSE(SelfHasLost(state));
            CHECK(state.battlefield[0].tapped);
            CHECK(state.spells_cast_this_turn == 1);
            CHECK(state.players[0].hand.empty());
            CHECK(state.phase == (pre ? Phase::PreCombatMain : Phase::PostCombatMain));
        }
    }
}

TEST_CASE("native main preparation: a lethal response above a pending untap is a complete terminal candidate")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState state = NativePreparationBoard(Phase::PreCombatMain);
    state.floating_mana.red = 2;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto activations = GameEngine::UpkeepActivationOptions(state);
    const auto untap = std::find_if(activations.begin(),activations.end(),[](const Action& a) {
        return a.sac_source_id == 1 && a.sac_victim_id == 2; });
    REQUIRE(untap != activations.end());
    REQUIRE(game.ActivateUpkeepResponse(state,*untap));
    REQUIRE(state.stack.size() == 1);
    const auto plans = TurnSolver::EnumerateMainPreparationForTest(state,true,nullptr);
    bool found = false;
    for (const auto& plan : plans)
    {
        if (!plan.main_preparation || !plan.wins_this_turn) { continue; }
        GameState replay = state;
        REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,true));
        if (OpponentHasLost(replay) && !replay.stack.empty())
        { found = true; CHECK(plan.value > 0); CHECK(plan.actions.empty()); }
    }
    CHECK(found);
}

void SetMainPreparationFoldsForTest(int unspent, int run); // TurnSolver.cpp test seam

namespace
{
// Every distinct completed preparation board an enumeration offers (the root's own board for a plan
// with no preparation), keyed exactly as the search keys them.
std::set<std::pair<std::uint64_t, std::uint64_t>> PreparationEndpoints(const GameState& state, bool pre,
                                                                       int unspent, int run)
{
    SetMainPreparationFoldsForTest(unspent, run);
    const auto plans = TurnSolver::EnumerateMainPreparationForTest(state, pre, nullptr);
    SetMainPreparationFoldsForTest(-1, -1);
    std::set<std::pair<std::uint64_t, std::uint64_t>> out;
    for (const auto& plan : plans)
    {
        GameState replay = state;
        if (plan.main_preparation) { REQUIRE(TurnSolver::ApplyMainPreparation(replay, plan, pre)); }
        out.insert(TurnSolver::MainPreparationStateKey(replay, pre));
    }
    return out;
}
}

TEST_CASE("native main preparation: the mana-run fold keeps every completed board it does not dominate")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    for (const bool pre : {true, false})
    {
        INFO("pre=" << pre);
        GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        state.turn_number = 3; state.triad_rules_observable = true;
        state.battlefield.push_back(UpkeepPermanent("Arbor Elf", 1));
        state.battlefield.push_back(UpkeepPermanent("Voyaging Satyr", 2));
        // Snow sources stay explicit: these fixtures exercise the legacy tap
        // folds after ordinary native land taps move into the payer.
        state.battlefield.push_back(UpkeepPermanent("Snow-Covered Forest", 3));
        state.battlefield.push_back(UpkeepPermanent("Snow-Covered Forest", 4));
        state.battlefield.push_back(UpkeepPermanent("Temple Garden", 5));
        state.players[0].hand.push_back(TriadCard("Worldly Tutor", 10));
        state.players[0].library.push_back(TriadCard("Terastodon", 20));
        state.players[0].library.push_back(TriadCard("Arbor Elf", 21));
        state.players[0].library.push_back(TriadCard("Forest", 22));
        // Without the unspent-tap dominance the run fold is a pure reordering: the same boards.
        const auto all = PreparationEndpoints(state, pre, 0, 0);
        CHECK(all.size() > 1);
        CHECK(PreparationEndpoints(state, pre, 0, 1) == all);
        // With it, both folds only remove boards (dominated ones); neither invents one, and the
        // run fold removes nothing the unspent fold alone keeps except a postponed tap's twin.
        const auto unspent = PreparationEndpoints(state, pre, 1, 0);
        const auto both = PreparationEndpoints(state, pre, 1, 1);
        CHECK(unspent.size() < all.size());
        CHECK(std::includes(all.begin(), all.end(), unspent.begin(), unspent.end()));
        CHECK(std::includes(unspent.begin(), unspent.end(), both.begin(), both.end()));
        CHECK(both.count(TurnSolver::MainPreparationStateKey(state, pre)) == 1);
    }
}

TEST_CASE("native main preparation: finite cuts return only completed replayable prefixes and bind the budget")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
    state.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
    state.battlefield.push_back(UpkeepPermanent("Forest",2,true));
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto activations = GameEngine::UpkeepActivationOptions(state);
    REQUIRE_FALSE(activations.empty());
    REQUIRE(game.ActivateUpkeepResponse(state,activations.front()));
    SearchBudget budget(1);
    const auto binds = budgetbind::t_binds;
    const auto plans = TurnSolver::EnumerateMainPreparationForTest(state,true,&budget);
    REQUIRE_FALSE(plans.empty());
    CHECK(budgetbind::t_binds > binds);
    for (const auto& plan : plans)
    {
        REQUIRE(plan.main_preparation);
        GameState replay = state;
        REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,true));
        CHECK(replay.stack.empty());
    }
}

TEST_CASE("native main preparation: owned content and current payload validation survive independent copies")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
    state.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
    state.battlefield.push_back(UpkeepPermanent("Forest",2,true));
    const auto menu = CollectUpkeepResponses(state);
    const auto activation = std::find_if(menu.begin(),menu.end(),[](const auto& c) {
        return c.kind == UpkeepResponseChoice::Kind::Activation; });
    REQUIRE(activation != menu.end());
    auto script = std::make_shared<UpkeepResponseScript>(); script->choices.push_back(*activation);
    TurnSolver::Plan first; first.main_preparation = std::shared_ptr<const UpkeepResponseScript>(script);
    TurnSolver::Plan copy = first;
    copy.main_preparation = std::make_shared<const UpkeepResponseScript>(*script);
    CHECK(first == copy);
    CHECK(first.main_preparation != UpkeepResponseScriptRef{});
    GameState actual = state;
    REQUIRE(TurnSolver::ApplyMainPreparation(actual,first,true,true));
    REQUIRE(actual.stack.size() == 1);
    CHECK(actual.battlefield[0].tapped);
    auto stale = std::make_shared<UpkeepResponseScript>(*script);
    stale->choices.front().action.sac_victim_id = 999;
    copy.main_preparation = std::shared_ptr<const UpkeepResponseScript>(stale);
    CHECK_FALSE(first == copy);
    actual = state;
    CHECK_FALSE(TurnSolver::ApplyMainPreparation(actual,copy,true,true));
    CHECK(actual.stack.empty()); CHECK_FALSE(actual.battlefield[0].tapped);
    const auto key = TurnSolver::MainPreparationStateKey(state,true);
    state.players[0].hand.push_back(TriadCard("Forest",9));
    CHECK(TurnSolver::MainPreparationStateKey(state,true) != key);
}

TEST_CASE("native main preparation: a new land aura re-arms a same-main literal preparation continuation")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    PrioritySearchScope searched;
    GameState state = NativePreparationBoard(Phase::PreCombatMain);
    state.players[1].life = 5;
    state.players[0].hand.clear();
    state.players[0].hand.push_back(TriadCard("Overgrowth",6));
    state.players[0].hand.push_back(TriadCard("Crackle with Power",7));
    state.floating_mana.green = 4; // pays Overgrowth+Thalia; host remains untapped
    state.deck_has_land_aura = true;
    const auto actions = TurnSolver::CollectActionsForTest(state,true);
    const auto aura = std::find_if(actions.begin(),actions.end(),[](const Action& action) {
        return action.kind == Action::Kind::CastFromHand && action.card_name == "Overgrowth"
            && action.enchant_target == 2; });
    REQUIRE(aura != actions.end());
    TurnSolver::Plan base; base.land_decided = true; base.actions.push_back(*aura);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(state,base) & (1 << 9)) != 0);
    const auto before = TurnSolver::SnapshotActivatableAbilities(state);
    GameState reached = state;
    TurnSolver::ApplyPlan(reached,base,true);
    REQUIRE_FALSE(OpponentHasLost(reached));
    CHECK(TurnSolver::PostEntryActivationPending(reached,before));
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(reached,
        TurnSolver::SnapshotActivatableAbilities(reached)));
    const auto tails = TurnSolver::EnumerateBreakpointPlans(reached,true);
    const auto winner = std::find_if(tails.begin(),tails.end(),[&](const auto& tail) {
        if (!tail.main_preparation) { return false; }
        GameState copy = reached;
        TurnSolver::ApplyPlan(copy,tail,true);
        return OpponentHasLost(copy) && !SelfHasLost(copy);
    });
    REQUIRE(winner != tails.end());
    TurnSolver::Plan selected = base;
    selected.bp_at = 0;
    selected.bp_choice = static_cast<int>(winner - tails.begin());
    GameState forecast = state;
    TurnSolver::ApplyPlanWithRecordsForTest(forecast,selected,true);
    CHECK(OpponentHasLost(forecast));
    GameState actual = state;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,20);
    MtgTestSeam::CommitPhasePlan(ai,selected,true);
    ai.TakeTurn(actual,true,ResolvePreparationStack);
    CHECK(OpponentHasLost(actual));
    CHECK_FALSE(SelfHasLost(actual));
    CHECK(actual.battlefield[0].tapped);
    CHECK(actual.spells_cast_this_turn == 2);
    CHECK(actual.players[0].hand.empty());
}

TEST_CASE("native held fetch: a Triple fetch cracks on play unless it would shuffle away a stacked top")
{
    HumanPlaySuppress autonomous;
    TripleTriadProvider provider;
    for (const char* name : {"Windswept Heath","Wooded Foothills","Misty Rainforest"})
    {
        GameState state; state.phase = Phase::PreCombatMain; state.turn_number = 2;
        state.triad_rules_observable = true; state.m_provider = &provider;
        state.players[0].hand.push_back(TriadCard(name,1));
        state.players[0].library.push_back(TriadCard("Forest",2));
        state.players[0].library.push_back(TriadCard("Temple Garden",3));
        const auto* def = CardDatabase::Instance().Lookup(name); REQUIRE(def != nullptr);
        // USER 2026-12-18 (MTG_TRIPLE_FETCH_HOLD_TOP): crack fetches unless there is a topdeck setup.
        const bool unpruned = DecisionUnpruned(UnprunedGate::Fetch);
        CHECK(FetchResolvesOnPlay(state,*def) == !unpruned);
        CHECK(FetchCrackOnPlayOffered(state,*def) == unpruned);
        // A deliberately stacked top (tutor-to-top) keeps the hold beside the crack.
        state.top_stacked_card_number = 2;
        CHECK_FALSE(FetchResolvesOnPlay(state,*def));
        CHECK(FetchCrackOnPlayOffered(state,*def));
        const auto plans = TurnSolver::EnumerateMainPlans(state,true);
        bool held = false, cracked = false;
        for (const auto& plan : plans)
        {
            if (plan.land_to_play != name) { continue; }
            held |= plan.fetch_target.empty();
            cracked |= !plan.fetch_target.empty();
        }
        CHECK(held); CHECK(cracked);
        state.players[0].life = 1; // held drop remains legal; losing activation is not collapsed
        CHECK_FALSE(FetchResolvesOnPlay(state,*def));
        CHECK_FALSE(FetchCrackOnPlayOffered(state,*def));
        state.players[0].life = 20; state.triad_rules_observable = false;
        if (std::string(name) == "Misty Rainforest")
        { CHECK(FetchResolvesOnPlay(state,*def)); CHECK_FALSE(FetchCrackOnPlayOffered(state,*def)); }
    }
}

TEST_CASE("native held fetch: fetch-only main roots search both tutor and fetch orderings without an untapper")
{
    HumanPlaySuppress autonomous;
    TripleTriadProvider provider;
    using Kind = UpkeepResponseChoice::Kind;
    for (const bool pre : {true,false})
    {
        GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        state.turn_number = 2; state.triad_rules_observable = true; state.m_provider = &provider;
        state.battlefield.push_back(UpkeepPermanent("Misty Rainforest",21));
        state.players[0].hand.push_back(TriadCard("Worldly Tutor",1));
        state.players[0].library.push_back(TriadCard("Forest",22));
        state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",23));
        state.players[0].library.push_back(TriadCard("Platinum Emperion",24));
        state.floating_mana.green = 1;
        const auto plans = TurnSolver::EnumerateMainPreparationForTest(state,pre,nullptr);
        std::vector<std::pair<std::uint64_t,std::uint64_t>> outcomes;
        // Histories that reach the same exact decision state may fold. Check
        // coverage of both serial orders by their actual resulting states.
        for (const bool tutor_first : {true,false})
        {
            GameState expected = state;
            AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
            UpkeepResponseScript script;
            const auto tutor = [&]
            {
                AppendUpkeepChoice(expected,game,script,[](const auto& c)
                { return c.kind == Kind::Spell && c.action.cast_card_number == 1; });
                AppendUpkeepChoice(expected,game,script,[](const auto& c)
                { return c.kind == Kind::TutorResolve && c.action.tutor_target == "Emrakul, the Aeons Torn"; });
            };
            const auto fetch = [&]
            {
                AppendUpkeepChoice(expected,game,script,[](const auto& c)
                { return c.kind == Kind::Activation && c.action.sac_source_id == 21; });
                AppendUpkeepChoice(expected,game,script,[](const auto& c)
                { return c.kind == Kind::LandSearch && c.search_pin >= 0; });
            };
            if (tutor_first) { tutor(); fetch(); } else { fetch(); tutor(); }
            AppendUpkeepChoice(expected,game,script,[](const auto& c) { return c.kind == Kind::Pass; },true);
            CHECK(expected.stack.empty()); CHECK(expected.search_count == 2);
            CHECK(expected.players[0].life == 19); CHECK(expected.players[0].hand.empty());
            outcomes.push_back(TurnSolver::MainPreparationStateKey(expected,pre));
        }
        std::vector<std::pair<std::uint64_t,std::uint64_t>> reached;
        for (const auto& plan : plans)
        {
            if (!plan.main_preparation) { continue; }
            const auto& choices = plan.main_preparation->choices;
            auto spell = std::find_if(choices.begin(),choices.end(),[](const auto& c) {
                return c.kind == Kind::Spell && c.action.cast_card_number == 1; });
            auto fetch = std::find_if(choices.begin(),choices.end(),[](const auto& c) {
                return c.kind == Kind::Activation && c.action.sac_source_id == 21; });
            if (spell == choices.end() || fetch == choices.end()) { continue; }
            GameState replay = state;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,pre));
            CHECK(replay.stack.empty());
            CHECK(replay.players[0].life == 19);
            CHECK(replay.players[0].hand.empty());
            CHECK(replay.search_count == 2);
            CHECK(std::count_if(replay.players[0].graveyard.begin(),replay.players[0].graveyard.end(),
                [](const Card& c) { return c.m_number == 21; }) == 1);
            reached.push_back(TurnSolver::MainPreparationStateKey(replay,pre));
        }
        for (const auto& outcome : outcomes)
        { CHECK(std::find(reached.begin(),reached.end(),outcome) != reached.end()); }
    }
}

namespace
{
// MTG_PREP_PLY forced for one scope (the env default is read once; the seam overrides it per thread).
struct PrepPlyForce
{
    explicit PrepPlyForce(int v) { TurnSolver::SetPrepPlyForTest(v); }
    ~PrepPlyForce() { TurnSolver::SetPrepPlyForTest(-1); }
};
GameState FetchTutorPreparationBoard(bool pre, TripleTriadProvider& provider)
{
    GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
    state.turn_number = 2; state.triad_rules_observable = true; state.m_provider = &provider;
    state.battlefield.push_back(UpkeepPermanent("Misty Rainforest",21));
    state.players[0].hand.push_back(TriadCard("Worldly Tutor",1));
    state.players[0].library.push_back(TriadCard("Forest",22));
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",23));
    state.players[0].library.push_back(TriadCard("Platinum Emperion",24));
    state.floating_mana.green = 1;
    return state;
}
using EndpointKey = std::pair<std::uint64_t,std::uint64_t>;
std::set<EndpointKey> PreparedEndpoints(const GameState& state, const std::vector<TurnSolver::Plan>& plans, bool pre)
{
    std::set<EndpointKey> out;
    for (const auto& plan : plans)
    {
        if (!plan.main_preparation) { continue; }
        GameState replay = state;
        REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,pre));
        out.insert(TurnSolver::MainPreparationStateKey(replay,pre));
    }
    return out;
}
}

TEST_CASE("prep ply: a searched host lists one stub per endpoint beside the unchanged no-preparation list")
{
    HumanPlaySuppress autonomous;
    TripleTriadProvider provider;
    for (const bool pre : {true,false})
    {
        INFO("pre=" << pre);
        const GameState state = FetchTutorPreparationBoard(pre,provider);
        std::vector<TurnSolver::Plan> off, on;
        { PrepPlyForce f(0); off = TurnSolver::EnumerateMainPreparationPlyForTest(state,pre,2); }
        { PrepPlyForce f(1); on = TurnSolver::EnumerateMainPreparationPlyForTest(state,pre,2); }
        // Flag off: no stub anywhere (the old union list).
        CHECK(std::none_of(off.begin(),off.end(),[](const auto& p) { return p.prep_ply_depth != 0; }));
        // The no-preparation branch (doing nothing more included) is listed first and unchanged.
        std::vector<TurnSolver::Plan> off_root, on_root;
        for (const auto& p : off) { if (!p.main_preparation) { off_root.push_back(p); } }
        for (const auto& p : on) { if (!p.main_preparation) { on_root.push_back(p); } }
        REQUIRE_FALSE(on_root.empty());
        CHECK(on_root == off_root);
        CHECK_FALSE(on.front().main_preparation);
        // Every prepared entry is a stub (or a decided game's terminal plan), and the endpoints are the same set.
        std::size_t stubs = 0;
        for (const auto& p : on)
        {
            if (!p.main_preparation) { continue; }
            if (p.prep_ply_depth == 0)
            {
                GameState replay = state;
                REQUIRE(TurnSolver::ApplyMainPreparation(replay,p,pre));
                CHECK((SelfHasLost(replay) || OpponentHasLost(replay)));
                continue;
            }
            ++stubs;
            CHECK(p.prep_ply_depth == 2);
            CHECK(p.actions.empty());
            CHECK(p.land_decided);
        }
        CHECK(stubs > 0);
        CHECK(PreparedEndpoints(state,on,pre) == PreparedEndpoints(state,off,pre));
        CHECK(on.size() < off.size());
        // Outside a searched host (no frame) the list is the old one even with the flag on.
        { PrepPlyForce f(1); CHECK(TurnSolver::EnumerateMainPreparationForTest(state,pre,nullptr) == off); }
    }
}

TEST_CASE("prep ply: a stub's order keys read from the decision's memo equal a fresh enumeration's")
{
    HumanPlaySuppress autonomous;
    TripleTriadProvider provider;
    PrepPlyForce f(1);
    for (const bool pre : {true,false})
    {
        INFO("pre=" << pre);
        const GameState state = FetchTutorPreparationBoard(pre,provider);
        const auto fresh = TurnSolver::EnumerateMainPreparationPlyForTest(state,pre,2,1);
        const auto again = TurnSolver::EnumerateMainPreparationPlyForTest(state,pre,2,2);
        REQUIRE(std::any_of(fresh.begin(),fresh.end(),[](const auto& p) { return p.prep_ply_depth != 0; }));
        REQUIRE(fresh.size() == again.size());
        for (std::size_t i = 0; i != fresh.size(); ++i)
        {
            INFO("i=" << i);
            CHECK(fresh[i].prep_ply_depth == again[i].prep_ply_depth);
            CHECK(fresh[i].wins_this_turn == again[i].wins_this_turn);
            CHECK(fresh[i].value == again[i].value);
            CHECK(!fresh[i].main_preparation == !again[i].main_preparation);
            if (fresh[i].main_preparation && again[i].main_preparation)
            { CHECK(fresh[i].main_preparation->choices.size() == again[i].main_preparation->choices.size()); }
        }
    }
}

TEST_CASE("prep ply: applying a stub searches its endpoint board and plays script then the chosen plan")
{
    HumanPlaySuppress autonomous;
    TripleTriadProvider provider;
    PrepPlyForce f(1);
    for (const bool pre : {true,false})
    {
        INFO("pre=" << pre);
        const GameState state = FetchTutorPreparationBoard(pre,provider);
        const auto plans = TurnSolver::EnumerateMainPreparationPlyForTest(state,pre,1);
        std::size_t applied = 0;
        for (const auto& stub : plans)
        {
            if (stub.prep_ply_depth == 0) { continue; }
            GameState endpoint = state;
            REQUIRE(TurnSolver::ApplyMainPreparation(endpoint,stub,pre));
            GameState played = state;
            TurnSolver::ApplyPlanInSearchForTest(played,stub,pre,1);
            // The script ran in full (its endpoint's spent resources are spent) and the window is closed.
            CHECK(played.stack.empty());
            CHECK(played.search_count >= endpoint.search_count);
            CHECK(played.players[0].hand.size() <= endpoint.players[0].hand.size() + 1);
            ++applied;
        }
        CHECK(applied > 0);
    }
}

TEST_CASE("prep ply: an unlimited-budget search finds the same win turn with endpoints as a ply")
{
    LiteralUntapModel literal; // the literal untap makes the Satyr a preparation (as in the boards above)
    HumanPlaySuppress autonomous;
    for (const bool pending : {false,true})
    {
        for (const int depth : {1,2})
        {
            for (const bool pre : {true,false})
            {
                if (pending && !pre) { continue; }
                INFO("pending=" << pending << " depth=" << depth << " pre=" << pre);
                GameState state = NativePreparationBoard(pre ? Phase::PreCombatMain : Phase::PostCombatMain);
                if (pending)
                {
                    // A physical untap already on the stack: no no-preparation list, endpoints only.
                    state.floating_mana.red = 2;
                    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
                    const auto activations = GameEngine::UpkeepActivationOptions(state);
                    const auto untap = std::find_if(activations.begin(),activations.end(),[](const Action& a) {
                        return a.sac_source_id == 1 && a.sac_victim_id == 2; });
                    REQUIRE(untap != activations.end());
                    REQUIRE(game.ActivateUpkeepResponse(state,*untap));
                    REQUIRE(state.stack.size() == 1);
                }
                int win_off = -1, win_on = -1;
                TurnSolver::Plan best_on;
                const int max_turns = state.turn_number + 2;
                {
                    PrepPlyForce f(0);
                    (void)TurnSolver::SolveWithLookahead(state,pre,depth,max_turns,nullptr,false,true,nullptr,&win_off);
                }
                {
                    PrepPlyForce f(1);
                    best_on = TurnSolver::SolveWithLookahead(state,pre,depth,max_turns,nullptr,false,true,nullptr,&win_on);
                    GameState played = state;
                    TurnSolver::ApplyPlanInSearchForTest(played,best_on,pre,depth);
                    if (win_on == state.turn_number) { CHECK(OpponentHasLost(played)); }
                }
                // The fixture's only kill this turn needs the preparation (Thalia taxes the Bolt to two mana:
                // the Foundry, untapped by the Satyr, taps twice), so the old path finds it and the stub path
                // must find the same line through a stub, not through the unchanged no-preparation list.
                CHECK(win_off == state.turn_number);
                CHECK(win_on == win_off);
                // The FullSearchLine host scores a stub as its own node at the endpoint (PrepPlyNestedFs): the
                // same kill, found through the stub. Main 1 only (main 2 is FSLineTail's, reached from a main 1).
                if (pre && !pending)
                {
                    int fs_off = -1, fs_on = -1;
                    { PrepPlyForce f(0); fs_off = TurnSolver::FullSearchLine(state,depth,max_turns,true).win_turn; }
                    { PrepPlyForce f(1); fs_on = TurnSolver::FullSearchLine(state,depth,max_turns,true).win_turn; }
                    CHECK(fs_off == state.turn_number);
                    CHECK(fs_on == fs_off);
                }
            }
        }
    }
}

TEST_CASE("native priority admission: actual current payload rebinds after old plan scopes unwind")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState state;
    state.phase = Phase::PreCombatMain;
    state.triad_rules_observable = true;
    state.turn_number = 2;
    state.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
    state.battlefield.push_back(UpkeepPermanent("Forest",2,true));
    const auto menu = CollectUpkeepResponses(state);
    const auto activation = std::find_if(menu.begin(),menu.end(),[](const auto& choice) {
        return choice.kind == UpkeepResponseChoice::Kind::Activation
            && choice.action.sac_source_id == 1 && choice.action.sac_victim_id == 2;
    });
    REQUIRE(activation != menu.end());
    auto forecast = std::make_shared<UpkeepResponseScript>();
    forecast->choices.push_back(*activation);
    // Model a different forecast enumeration context without changing payload.
    forecast->choices.front().menu_rank += 100;
    TurnSolver::Plan plan; plan.land_decided = true;
    plan.main_preparation = std::shared_ptr<const UpkeepResponseScript>(forecast);
    GameState strict = state;
    CHECK_FALSE(TurnSolver::ApplyMainPreparation(strict,plan,true,true));
    CHECK(strict.stack.empty()); CHECK_FALSE(strict.battlefield[0].tapped);
    CHECK(strict.battlefield[1].tapped);
    AIEngine ai(MulliganProfile::DefaultProfile(),1,2);
    MtgTestSeam::CommitPhasePlan(ai,plan,true);
    ai.TakeTurn(state,true,ResolvePreparationStack);
    CHECK(state.battlefield[0].tapped);
    CHECK_FALSE(state.battlefield[1].tapped);
    CHECK(state.stack.empty());
    CHECK(state.phase == Phase::PreCombatMain);
}

TEST_CASE("native main continuation: recorded preparation precedes continuation land and replays one actual choice")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    PrioritySearchScope searched;
    GameState initial = NativePreparationBoard(Phase::PreCombatMain);
    initial.battlefield.erase(initial.battlefield.begin()+2); // no tax in this ordering fixture
    initial.battlefield[1].tapped = true;
    initial.players[0].hand.clear();
    initial.players[0].hand.push_back(TriadCard("Gitaxian Probe",6));
    initial.players[0].hand.push_back(TriadCard("Forest",10));
    initial.players[0].library = Library{};
    initial.players[0].library.push_back(TriadCard("Lightning Bolt",7));
    initial.players[0].library.push_back(TriadCard("Forest",8));
    initial.players[0].library.push_back(TriadCard("Forest",9));
    initial.floating_mana.blue = 1;
    const auto actions = TurnSolver::CollectActionsForTest(initial,true);
    const auto probe = std::find_if(actions.begin(),actions.end(),[](const Action& action) {
        return action.kind == Action::Kind::CastFromHand && action.card_name == "Gitaxian Probe";
    });
    REQUIRE(probe != actions.end());
    TurnSolver::Plan base; base.land_decided = true; base.actions.push_back(*probe);
    REQUIRE(TurnSolver::PlanOpensBreakpointForTest(initial,base) != 0);
    // Reach precisely the post-Probe state through the existing actual single-
    // spell host. Applying an entire Plan may legally follow later breakpoints.
    GameState reached = initial;
    AIEngine setup_ai(MulliganProfile::DefaultProfile(),0);
    ManaPool setup_mana = AvailableManaPool(reached);
    MtgTestSeam::CastSpellFromHand(setup_ai,reached,reached.players[0].hand.front(),setup_mana,0);
    ResolvePreparationStack(reached);
    REQUIRE_FALSE(OpponentHasLost(reached));
    REQUIRE(std::any_of(reached.players[0].graveyard.begin(),reached.players[0].graveyard.end(),
        [](const Card& card) { return card.m_number == 6; }));
    REQUIRE(std::any_of(reached.players[0].hand.begin(),reached.players[0].hand.end(),
        [](const Card& card) { return card.m_number == 7; }));
    const auto continuations = TurnSolver::EnumerateBreakpointPlans(reached,true);
    const auto winner = std::find_if(continuations.begin(),continuations.end(),[&](const auto& tail) {
        if (!tail.main_preparation || tail.land_to_play != "Forest") { return false; }
        GameState copy = reached; TurnSolver::ApplyPlan(copy,tail,true);
        return OpponentHasLost(copy) && !SelfHasLost(copy);
    });
    REQUIRE(winner != continuations.end());
    // The new post-draw resource opens site 9 first. That continuation is
    // deliberately re-derived without records. Leave it untargeted and select
    // the following deferred draw site, whose owned tail is actually recorded.
    // That site ranks ITS OWN list -- the continuations that use the drawn Bolt
    // (MTG_BP_NEW_ONLY) -- so a rank into `continuations` names a different
    // entry there. Select the rank whose recorded tail IS the winner: its exact
    // preparation script, then its Forest.
    const auto flatten = [](const std::vector<Action>& records)
    {
        std::vector<const Action*> out;
        std::function<void(const std::vector<Action>&)> walk = [&](const std::vector<Action>& rs)
        { for (const Action& r : rs) { out.push_back(&r); walk(r.breakpoint_casts); } };
        walk(records);
        return out;
    };
    int chosen = -1;
    for (int k = 0; k < static_cast<int>(continuations.size()) && chosen < 0; ++k)
    {
        TurnSolver::Plan trial = base; trial.bp_at = 1; trial.bp_choice = k;
        GameState probe_state = initial;
        TurnSolver::ApplyPlanWithRecordsForTest(probe_state,trial,true);
        bool prep_match = false;
        for (const Action* record : flatten(trial.breakpoint_actions))
        {
            if (record->kind == Action::Kind::MainPreparation && record->rec_main_preparation
                && record->rec_main_preparation->choices == winner->main_preparation->choices)
            { prep_match = true; }
            else if (prep_match && record->kind == Action::Kind::PlayLand && record->card_name == "Forest")
            { chosen = k; break; }
        }
    }
    REQUIRE(chosen >= 0);
    base.bp_at = 1; base.bp_choice = chosen;
    GameState forecast = initial;
    TurnSolver::ApplyPlanWithRecordsForTest(forecast,base,true);
    REQUIRE(OpponentHasLost(forecast));
    std::function<bool(const std::vector<Action>&)> contains = [&](const auto& records) {
        for (const Action& record : records)
        {
            if (record.kind == Action::Kind::MainPreparation)
            { REQUIRE(record.rec_main_preparation); return true; }
            if (contains(record.breakpoint_casts)) { return true; }
        }
        return false;
    };
    REQUIRE(contains(base.breakpoint_actions));
    GameState actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,20);
    MtgTestSeam::CommitPhasePlan(ai,base,true);
    ai.TakeTurn(actual,true,ResolvePreparationStack);
    CHECK(OpponentHasLost(actual));
    CHECK_FALSE(SelfHasLost(actual));
    CHECK(actual.phase == Phase::PreCombatMain);
    CHECK(actual.battlefield[0].tapped);
}

TEST_CASE("native pending priority: every non-clairvoyant main candidate completes a physical pending untap")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    {
        GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        state.turn_number = 2; state.triad_rules_observable = true; state.uses_second_main = true;
        state.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
        state.battlefield.push_back(UpkeepPermanent("Forest",2,true));
        state.players[0].library.push_back(TriadCard("Forest",3));
        state.players[0].library.push_back(TriadCard("Forest",4));
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        const auto activations = GameEngine::UpkeepActivationOptions(state);
        REQUIRE_FALSE(activations.empty());
        REQUIRE(game.ActivateUpkeepResponse(state,activations.front()));
        REQUIRE(state.stack.size() == 1);
        const auto candidates = TurnSolver::NcRootPlansForTest(state,pre);
        REQUIRE_FALSE(candidates.empty());
        for (const auto& plan : candidates)
        {
            REQUIRE(plan.main_preparation);
            GameState replay = state;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,pre));
            CHECK(replay.stack.empty());
            CHECK(replay.battlefield[0].tapped);
            CHECK(replay.floating_mana.green + (replay.battlefield[1].tapped ? 0 : 1) == 1);
        }
        for (const int depth : {0,1})
        {
            const auto selected = TurnSolver::SolveWithLookahead(state,pre,depth,2,nullptr,false,true);
            REQUIRE(selected.main_preparation);
            GameState replay = state;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,selected,pre));
            CHECK(replay.stack.empty());
            CHECK(replay.battlefield[0].tapped);
            CHECK(replay.floating_mana.green + (replay.battlefield[1].tapped ? 0 : 1) == 1);
        }
    }
}

TEST_CASE("native pending priority: an empty-stack miracle offer cannot become an ordinary idle")
{
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    {
        GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        state.turn_number = 2; state.triad_rules_observable = true; state.uses_second_main = true;
        state.deck_has_miracle = true;
        state.players[0].hand.push_back(TriadCard("Temporal Mastery",71));
        state.players[0].first_draw_card_number_this_turn = 71;
        state.players[0].pending_miracle_card_number = 71;
        state.players[0].library.push_back(TriadCard("Forest",72));
        state.players[0].library.push_back(TriadCard("Forest",73));
        REQUIRE_FALSE(GameEngine::CanAnnounceUpkeepMiracle(state,71));
        const auto candidates = TurnSolver::NcRootPlansForTest(state,pre);
        REQUIRE_FALSE(candidates.empty());
        for (const auto& plan : candidates)
        {
            REQUIRE(plan.main_preparation);
            GameState replay = state;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,pre));
            CHECK(replay.players[0].pending_miracle_card_number == 0);
            CHECK(replay.stack.empty());
            CHECK(replay.players[0].hand.size() == 1);
        }
        for (const int depth : {0,1})
        {
            const auto selected = TurnSolver::SolveWithLookahead(state,pre,depth,2,nullptr,false,true);
            REQUIRE(selected.main_preparation);
            GameState replay = state;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,selected,pre));
            CHECK(replay.players[0].pending_miracle_card_number == 0);
            CHECK(replay.stack.empty());
        }
    }
}

TEST_CASE("priority viewer hook: forecasts suppress prompts and nested unwinding restores the real chooser")
{
    int calls = 0;
    UpkeepResponseChooser choose = [&](const GameState&,const std::vector<UpkeepResponseChoice>& menu)
    {
        ++calls;
        REQUIRE_FALSE(menu.empty());
        return 0;
    };
    struct HookScope
    {
        UpkeepResponseChooser* saved = g_play_upkeep_response_chooser;
        explicit HookScope(UpkeepResponseChooser* hook)
        { g_play_hooks_installed = true; g_play_upkeep_response_chooser = hook; }
        ~HookScope() { g_play_upkeep_response_chooser = saved; }
    } installed(&choose);
    CHECK_FALSE(AllPlayHooksNull());
    GameState state; state.phase = Phase::PreCombatMain;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    try
    {
        RevealLogPause outer;
        CHECK(g_play_upkeep_response_chooser == nullptr);
        {
            RevealLogPause nested;
            CHECK(g_play_upkeep_response_chooser == nullptr);
            GameState forecast = state;
            CHECK_FALSE(RunUpkeepResponses(forecast,game,false));
            CHECK(calls == 0);
        }
        CHECK(g_play_upkeep_response_chooser == nullptr);
        throw std::runtime_error("exercise chooser restoration on unwind");
    }
    catch (const std::runtime_error&) {}
    CHECK(g_play_upkeep_response_chooser == &choose);
    CHECK(RunUpkeepResponses(state,game,false));
    CHECK(calls == 1);
}

TEST_CASE("native graveyard trigger: discard keeps physical owner and shuffle waits behind a response")
{
    HumanPlaySuppress autonomous;
    GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
    state.deck_has_gy_shuffle = true;
    Card emrakul = TriadCard("Emrakul, the Aeons Torn",110007);
    emrakul.m_origin_head = Card::OriginHead::Opponent2;
    state.players[0].hand.push_back(emrakul);
    state.players[0].hand.push_back(TriadCard("Lightning Bolt",8));
    state.opponent2_library.push_back(TriadCard("Forest",110008));
    state.floating_mana.red = 1;
    CHECK(DiscardCardFromHand(state,0,0,nullptr,"fixture") == DiscardDest::Graveyard);
    CHECK(state.players[0].graveyard.empty());
    REQUIRE(state.opponent2_graveyard.size() == 1);
    CHECK(state.opponent2_graveyard[0].m_number == 110007);
    REQUIRE(state.stack.size() == 1);
    CHECK(state.stack[0].controller_index == 1);
    CHECK(state.stack[0].player_target == 2);
    CHECK(state.opponent2_library.size() == 1);
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto spells = GameEngine::UpkeepSpellOptions(state);
    const auto bolt = std::find_if(spells.begin(),spells.end(),[](const Action& action) {
        return action.card_name == "Lightning Bolt";
    });
    REQUIRE(bolt != spells.end());
    REQUIRE(game.AnnounceUpkeepSpell(state,*bolt));
    REQUIRE(state.stack.size() == 2);
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.players[1].life == 17);
    CHECK(state.opponent2_graveyard.size() == 1);
    CHECK(state.opponent2_library.size() == 1);
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.stack.empty());
    CHECK(state.opponent2_graveyard.empty());
    CHECK(state.opponent2_library.size() == 2);
}

TEST_CASE("native graveyard trigger: owned entry primitive and mill surveil routes retain each physical trigger")
{
    HumanPlaySuppress autonomous;
    GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
    state.deck_has_gy_shuffle = true;
    EnterCardOwnersGraveyard(state,0,TriadCard("Ulamog, the Infinite Gyre",7));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].graveyard.size() == 1);
    state.players[0].library.push_back(TriadCard("Emrakul, the Aeons Torn",8));
    CHECK(MillPlayerLibrary(state,0,1) == 1);
    REQUIRE(state.stack.size() == 2);
    std::vector<Card> looked{TriadCard("Emrakul, the Aeons Torn",9)};
    TopDisposition bin;
    ApplyTopDisposition(state,looked,bin,LookKind::Surveil);
    REQUIRE(state.stack.size() == 3);
    CHECK(state.players[0].graveyard.size() == 3);
    CHECK(state.stack[0].source.m_number == 7);
    CHECK(state.stack[1].source.m_number == 8);
    CHECK(state.stack[2].source.m_number == 9);
    // Removing a source after triggering does not remove its owned trigger.
    state.players[0].graveyard.erase(state.players[0].graveyard.begin()+2);
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.players[0].graveyard.empty());
    CHECK(state.players[0].library.size() == 2);
    CHECK(state.stack.size() == 2);
    REQUIRE(game.PassUpkeepPriority(state));
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.stack.empty());
    CHECK(state.search_count == 3);
}

TEST_CASE("native graveyard main: ordinary resolution leaves the shuffle available for an actual response")
{
    HumanPlaySuppress autonomous;
    GameState state; state.phase = Phase::PreCombatMain; state.turn_number = 2;
    state.triad_rules_observable = true; state.deck_has_gy_shuffle = true;
    state.battlefield.push_back(UpkeepPermanent("Emrakul, the Aeons Torn",10));
    state.players[0].library.push_back(TriadCard("Forest",12));
    state.players[0].hand.push_back(TriadCard("Lightning Bolt",13));
    state.floating_mana.red = 1; state.players[1].life = 3;
    StackEntry arriving; arriving.source = TriadCard("Emrakul, the Aeons Torn",11);
    state.stack.push_back(arriving);
    AIEngine ai(MulliganProfile::DefaultProfile(),1,20); GameEngine game(ai);
    MtgTestSeam::GeResolveStack(game,state);
    REQUIRE(NativeGraveyardPriorityPending(state));
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].library.size() == 1);
    CHECK(state.players[0].graveyard.size() == 1);
    const auto menu = CollectUpkeepResponses(state);
    const auto bolt = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
    { return choice.kind == UpkeepResponseChoice::Kind::Spell && choice.action.cast_card_number == 13; });
    REQUIRE(bolt != menu.end());
    auto script = std::make_shared<UpkeepResponseScript>(); script->choices.push_back(*bolt);
    TurnSolver::Plan response; response.land_decided = true;
    response.main_preparation = std::shared_ptr<const UpkeepResponseScript>(script);
    MtgTestSeam::CommitPhasePlan(ai,response,true);
    ai.TakeTurn(state,true,[&](GameState& s) { MtgTestSeam::GeResolveStack(game,s); });
    CHECK(OpponentHasLost(state));
    CHECK(NativeGraveyardPriorityPending(state));
    CHECK(state.players[0].library.size() == 1);
    CHECK(state.players[0].graveyard.size() == 2); // shuffled source plus resolved Bolt
}

TEST_CASE("native graveyard main: pending priority cannot receive an ordinary idle from either chooser depth")
{
    HumanPlaySuppress autonomous;
    for (const int depth : {0,1})
    {
        GameState initial; initial.phase = Phase::PreCombatMain; initial.turn_number = 2;
        initial.triad_rules_observable = true; initial.deck_has_gy_shuffle = true;
        initial.players[0].library.push_back(TriadCard("Forest",12));
        EnterCardOwnersGraveyard(initial,0,TriadCard("Emrakul, the Aeons Torn",10));
        REQUIRE(NativeGraveyardPriorityPending(initial));
        const auto plan = TurnSolver::SolveWithLookahead(initial,true,depth,2,nullptr,false);
        REQUIRE(plan.main_preparation);
        GameState replay = initial;
        REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,true));
        CHECK(replay.stack.empty()); CHECK(replay.players[0].graveyard.empty());
        CHECK(replay.players[0].library.size() == 2);
    }
}

TEST_CASE("native graveyard main: post-cast legend SBA enters a complete same-horizon continuation")
{
    HumanPlaySuppress autonomous;
    PrioritySearchScope searched;
    const greedywindow::Frame window(1);
    TurnSolver::MainContinuationScope context(2,false,nullptr);
    GameState initial; initial.phase = Phase::PreCombatMain; initial.turn_number = 2;
    initial.triad_rules_observable = true; initial.deck_has_gy_shuffle = true;
    initial.battlefield.push_back(UpkeepPermanent("Emrakul, the Aeons Torn",10));
    const Card incoming = TriadCard("Emrakul, the Aeons Torn",11);
    initial.exile.push_back(incoming);
    initial.exile_play_permissions.push_back({11,0,initial.TurnSeq(),true});
    initial.players[0].library.push_back(TriadCard("Forest",12));
    initial.players[0].library.push_back(TriadCard("Forest",14));
    initial.players[0].hand.push_back(TriadCard("Lightning Bolt",13));
    initial.floating_mana.red = 1; initial.players[1].life = 3;
    const auto menu = TurnSolver::CollectActionsForTest(initial,true);
    const auto cast = std::find_if(menu.begin(),menu.end(),[](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.exile_cast_source_number == 11; });
    REQUIRE(cast != menu.end());
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(*cast);
    GameState forecast = initial;
    TurnSolver::ApplyPlanWithRecordsForTest(forecast,plan,true);
    CHECK(OpponentHasLost(forecast)); CHECK_FALSE(SelfHasLost(forecast));
    CHECK(forecast.spells_cast_this_turn == 2);
    REQUIRE(std::any_of(plan.breakpoint_actions.begin(),plan.breakpoint_actions.end(),[](const Action& action)
    { return action.kind == Action::Kind::MainPreparation && action.rec_main_preparation; }));
    GameState actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,20); GameEngine game(ai);
    MtgTestSeam::CommitPhasePlan(ai,plan,true);
    ai.TakeTurn(actual,true,[&](GameState& s) { MtgTestSeam::GeResolveStack(game,s); });
    CHECK(OpponentHasLost(actual)); CHECK_FALSE(SelfHasLost(actual));
    CHECK(actual.spells_cast_this_turn == 2);
}

TEST_CASE("native graveyard cost: an ordinary paid hand announcement remains below its sacrificed Eldrazi trigger")
{
    HumanPlaySuppress autonomous;
    for (const char* name : {"Emrakul, the Aeons Torn","Kozilek, Butcher of Truth"})
    {
        GameState state; state.phase = Phase::PreCombatMain; state.turn_number = 2;
        state.triad_rules_observable = true; state.deck_has_gy_shuffle = true;
        state.battlefield.push_back(UpkeepPermanent(name,10));
        state.players[0].hand.push_back(TriadCard("Culling the Weak",11));
        state.players[0].hand.push_back(TriadCard("Lightning Bolt",13));
        state.players[0].library.push_back(TriadCard("Forest",12));
        state.floating_mana.black = 1; state.floating_mana.red = 1;
        state.players[1].life = 3;
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        ManaPool available = AvailableManaPool(state);
        MtgTestSeam::CastSpellFromHand(ai,state,state.players[0].hand.front(),available,0);
        REQUIRE(state.stack.size() == 2);
        CHECK(state.stack.front().type == StackEntry::EntryType::Spell);
        CHECK(state.stack.front().source.m_number == 11);
        CHECK(state.stack.back().type == StackEntry::EntryType::Triggered);
        CHECK(state.stack.back().trigger_kind == StackEntry::TriggerKind::GraveyardShuffle);
        CHECK(state.stack.back().source.m_number == 10);
        CHECK_FALSE(state.stack.front().casting_announcement);
        CHECK(state.casting_library_mask == 0);
        CHECK(state.floating_mana.black == 0); // the parent ritual has not resolved
        CHECK(state.players[0].graveyard.size() == 1);
        CHECK(state.players[0].library.size() == 1);
        const auto menu = GameEngine::UpkeepSpellOptions(state);
        const auto bolt = std::find_if(menu.begin(),menu.end(),[](const Action& action)
        { return action.cast_card_number == 13; });
        REQUIRE(bolt != menu.end());
        REQUIRE(game.AnnounceUpkeepSpell(state,*bolt));
        REQUIRE(game.PassUpkeepPriority(state));
        CHECK(OpponentHasLost(state));
        CHECK(state.floating_mana.black == 0);
        CHECK(state.stack.size() == 2); // both the shuffle and ritual remain pending
        CHECK(state.players[0].library.size() == 1);
    }
}

TEST_CASE("native owned main cast: the ordinary spell host preserves physical choice and both-main timing")
{
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    {
        GameState initial; initial.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        initial.triad_rules_observable = true;
        initial.players[0].hand.push_back(TriadCard("Arbor Elf",7));
        initial.floating_mana.green = 1;
        const auto menu = TurnSolver::CollectActionsForTest(initial,pre);
        const auto cast = std::find_if(menu.begin(),menu.end(),[](const Action& action)
        { return action.kind == Action::Kind::CastFromHand && action.card_name == "Arbor Elf"; });
        REQUIRE(cast != menu.end());
        Action selected = *cast; selected.cast_card_number = 7;
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        GameState wrong_phase = initial;
        CHECK_FALSE(ai.CastMainSpell(wrong_phase,selected,!pre));
        CHECK(wrong_phase.players[0].hand.size() == 1);
        CHECK(wrong_phase.floating_mana.green == 1);
        Action missing = selected; missing.cast_card_number = 99;
        GameState stale = initial;
        CHECK_FALSE(ai.CastMainSpell(stale,missing,pre));
        CHECK(stale.players[0].hand.size() == 1);
        CHECK(stale.floating_mana.green == 1);
        GameState state = initial;
        CHECK_FALSE(ai.CastPrioritySpell(state,selected)); // creature has no instant timing
        REQUIRE(ai.CastMainSpell(state,selected,pre));
        REQUIRE(state.stack.size() == 1);
        CHECK(state.stack.back().source.m_number == 7);
        CHECK(state.players[0].hand.empty());
        CHECK(state.floating_mana.green == 0);
        CHECK(state.battlefield.empty()); // announcement, not immediate resolution
        CHECK_FALSE(ai.CastMainSpell(state,selected,pre)); // pending stack forbids ordinary main cast
        REQUIRE(game.PassUpkeepPriority(state));
        REQUIRE(state.battlefield.size() == 1);
        CHECK(state.battlefield[0].card.m_number == 7);
        CHECK(state.stack.empty());
        CHECK(state.phase == initial.phase);
    }
}

TEST_CASE("native graveyard cost: forecast and committed casts answer the sacrifice before the parent effect")
{
    HumanPlaySuppress autonomous;
    PrioritySearchScope searched;
    const greedywindow::Frame window(1);
    TurnSolver::MainContinuationScope context(2,false,nullptr);
    for (const char* victim : {"Emrakul, the Aeons Torn","Kozilek, Butcher of Truth"})
    for (const bool from_exile : {false,true})
    for (const bool taxed : {false,true})
    {
        INFO(victim, " exile=", from_exile, " taxed=", taxed);
        GameState initial; initial.phase = Phase::PreCombatMain; initial.turn_number = 2;
        initial.triad_rules_observable = true; initial.deck_has_gy_shuffle = true;
        initial.battlefield.push_back(UpkeepPermanent(victim,10));
        if (taxed)
        {
            auto thalia = UpkeepPermanent("Thalia, Guardian of Thraben",21);
            thalia.controller_index = thalia.owner_index = 1;
            initial.battlefield.push_back(thalia);
            auto skerry = UpkeepPermanent("Saprazzan Skerry",20);
            skerry.counters.Add(Counter::Type::Depletion,1);
            initial.battlefield.push_back(skerry);
        }
        Card ritual = TriadCard("Culling the Weak",11);
        initial.players[0].hand.push_back(TriadCard("Culling the Weak",15));
        if (from_exile)
        {
            ritual.m_origin_head = Card::OriginHead::Player1;
            initial.exile.push_back(ritual);
            initial.exile_play_permissions.push_back({11,0,initial.TurnSeq(),true});
        }
        else { initial.players[0].hand.push_back(ritual); initial.floating_mana.black = 1; }
        initial.players[0].hand.push_back(TriadCard("Lightning Bolt",13));
        initial.players[0].library.push_back(TriadCard("Forest",12));
        initial.players[0].library.push_back(TriadCard("Forest",14));
        // Fund both the parent's generic tax and Bolt's red pip without
        // requiring the payer to reserve the only floating red unit.
        initial.floating_mana.red = taxed ? 2 : 1; initial.players[1].life = 3;
        const auto actions = TurnSolver::CollectActionsForTest(initial,true);
        const auto cast = std::find_if(actions.begin(),actions.end(),[&](const Action& action)
        { return action.kind == Action::Kind::CastFromHand && action.card_name == "Culling the Weak"
            && action.soulfire_own_targets == 10 && action.cast_card_number == 11
            && (action.exile_cast_source_number > 0) == from_exile; });
        REQUIRE(cast != actions.end());
        Action selected = *cast;
        TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(selected);
        GameState forecast = initial;
        TurnSolver::ApplyPlanWithRecordsForTest(forecast,plan,true);
        REQUIRE(OpponentHasLost(forecast));
        REQUIRE(std::any_of(plan.breakpoint_actions.begin(),plan.breakpoint_actions.end(),[](const Action& action)
        { return action.kind == Action::Kind::MainPreparation && action.rec_main_preparation; }));
        GameState actual = initial;
        AIEngine ai(MulliganProfile::DefaultProfile(),1,20); GameEngine game(ai);
        MtgTestSeam::CommitPhasePlan(ai,plan,true);
        ai.TakeTurn(actual,true,[&](GameState& state) { MtgTestSeam::GeResolveStack(game,state); });
        // An unforced searched winner may legally pass both objects before
        // Bolt. Check its cast/source contract independently of that preference.
        for (const GameState* state : {static_cast<const GameState*>(&forecast),static_cast<const GameState*>(&actual)})
        {
            CHECK(OpponentHasLost(*state)); CHECK_FALSE(SelfHasLost(*state));
            CHECK(state->spells_cast_this_turn == 2);
            CHECK((std::any_of(state->stack.begin(),state->stack.end(),[](const StackEntry& entry)
                { return entry.type == StackEntry::EntryType::Spell && entry.source.m_number == 11; })
                || std::any_of(state->players[from_exile ? 1 : 0].graveyard.begin(),state->players[from_exile ? 1 : 0].graveyard.end(),
                    [](const Card& card) { return card.m_number == 11; })));
            CHECK(std::any_of(state->players[0].graveyard.begin(),state->players[0].graveyard.end(),
                [](const Card& card) { return card.m_number == 13; }));
            CHECK(state->exile_play_permissions.empty());
            if (taxed)
            {
                // Passing to Culling can fund Bolt's generic pip with black,
                // preserving Skerry. An early response instead spends Skerry.
                CHECK((std::any_of(state->battlefield.begin(),state->battlefield.end(),
                    [](const Permanent& permanent) { return permanent.card.m_number == 20; })
                    || std::any_of(state->players[0].graveyard.begin(),state->players[0].graveyard.end(),
                    [](const Card& card) { return card.m_number == 20; })
                    || [&] { for (std::size_t i = 0; i < state->players[0].library.size(); ++i)
                        { if (state->players[0].library[i].m_number == 20) { return true; } }
                        return false; }()));
            }
            CHECK(std::any_of(state->players[0].hand.begin(),state->players[0].hand.end(),
                [](const Card& card) { return card.m_number == 15; }));
        }
        // Explicitly select the early response from the full owned frontier.
        // This is the path whose final state must retain parent and shuffle.
        GameState pending = initial;
        AIEngine announce(MulliganProfile::DefaultProfile(),0);
        REQUIRE(announce.CastMainSpell(pending,selected,true));
        REQUIRE(pending.stack.size() == 2);
        REQUIRE(pending.stack.front().source.m_number == 11);
        REQUIRE(pending.stack.back().source.m_number == 10);
        CHECK(pending.floating_mana.black == 0);
        if (taxed)
        {
            CHECK(std::any_of(pending.battlefield.begin(),pending.battlefield.end(),
                [](const Permanent& permanent) { return permanent.card.m_number == 20 && !permanent.tapped; }));
        }
        const auto frontier = TurnSolver::EnumerateMainPreparationForTest(pending,true,nullptr);
        const auto early = std::find_if(frontier.begin(),frontier.end(),[&](const auto& candidate)
        {
            if (!candidate.main_preparation || candidate.main_preparation->choices.empty()) { return false; }
            const auto& first = candidate.main_preparation->choices.front();
            if (first.kind != UpkeepResponseChoice::Kind::Spell || first.action.cast_card_number != 13)
            { return false; }
            GameState replay = pending;
            return TurnSolver::ApplyMainPreparation(replay,candidate,true) && OpponentHasLost(replay)
                && replay.stack.size() == 2 && replay.floating_mana.black == 0;
        });
        REQUIRE(early != frontier.end());
        GameState early_forecast = pending;
        TurnSolver::ApplyPlan(early_forecast,*early,true);
        GameState early_actual = pending;
        AIEngine responding(MulliganProfile::DefaultProfile(),1,20); GameEngine response_game(responding);
        MtgTestSeam::CommitPhasePlan(responding,*early,true);
        responding.TakeTurn(early_actual,true,[&](GameState& state)
        { MtgTestSeam::GeResolveStack(response_game,state); });
        for (const GameState* state : {static_cast<const GameState*>(&early_forecast),static_cast<const GameState*>(&early_actual)})
        {
            CHECK(OpponentHasLost(*state)); CHECK_FALSE(SelfHasLost(*state));
            CHECK(state->spells_cast_this_turn == 2);
            CHECK(state->floating_mana.black == 0);
            REQUIRE(state->stack.size() == 2);
            CHECK(state->stack.front().source.m_number == 11);
            CHECK(state->stack.front().type == StackEntry::EntryType::Spell);
            CHECK(state->stack.back().source.m_number == 10);
            CHECK(state->stack.back().trigger_kind == StackEntry::TriggerKind::GraveyardShuffle);
            CHECK(state->players[0].library.size() == 2);
            if (taxed)
            {
                CHECK(std::any_of(state->players[0].graveyard.begin(),state->players[0].graveyard.end(),
                    [](const Card& card) { return card.m_number == 20; }));
            }
        }
    }
}

TEST_CASE("native graveyard cost: a nested continuation records its parent before the owned response")
{
    HumanPlaySuppress autonomous;
    PrioritySearchScope searched;
    const greedywindow::Frame window(1);
    TurnSolver::MainContinuationScope context(2,false,nullptr);
    GameState initial; initial.phase = Phase::PreCombatMain; initial.turn_number = 2;
    initial.triad_rules_observable = true; initial.deck_has_gy_shuffle = true;
    initial.battlefield.push_back(UpkeepPermanent("Emrakul, the Aeons Torn",10));
    initial.players[0].hand.push_back(TriadCard("Gitaxian Probe",6));
    initial.players[0].hand.push_back(TriadCard("Lightning Bolt",13));
    initial.players[0].library.push_back(TriadCard("Culling the Weak",11));
    initial.players[0].library.push_back(TriadCard("Forest",12));
    initial.players[0].library.push_back(TriadCard("Forest",14));
    initial.floating_mana.blue = 1; initial.floating_mana.black = 1; initial.floating_mana.red = 1;
    initial.players[1].life = 3;
    const auto actions = TurnSolver::CollectActionsForTest(initial,true);
    const auto probe = std::find_if(actions.begin(),actions.end(),[](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.card_name == "Gitaxian Probe"
        && action.phyrexian_life == 0; });
    REQUIRE(probe != actions.end());
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(*probe);
    const auto before_hand = TurnSolver::HandCardNumbers(initial);
    const auto pre_acts = TurnSolver::PrePlanAvailabilityKeys(initial);
    const std::vector<std::uint64_t> cast_names{std::hash<std::string>{}(std::string("Gitaxian Probe"))};
    GameState reached = initial;
    TurnSolver::StampM1Hand(reached,&plan.actions);
    AIEngine setup(MulliganProfile::DefaultProfile(),0);
    ManaPool mana = AvailableManaPool(reached);
    MtgTestSeam::CastSpellFromHand(setup,reached,reached.players[0].hand.front(),mana,0);
    ResolvePreparationStack(reached);
    REQUIRE_FALSE(OpponentHasLost(reached));
    // A continuation rank belongs to the caller's exact pre-draw snapshot and
    // classification context. Reproduce the real deferred Probe site here.
    const auto continuations = [&]
    {
        const auto* def = CardDatabase::Instance().Lookup("Gitaxian Probe");
        REQUIRE(def != nullptr);
        TurnSolver::CantripOrderScope order(def,&before_hand,&cast_names,
            ResolveProvider(reached).CondemnsConsideredAtBreakpoint(),false,
            TurnSolver::ManaSourceCount(reached),false,reached.TurnSeq(),
            TurnSolver::NewOnlyBreakpointContinuationsActive(reached),&pre_acts);
        TurnSolver::BpContinuationScope continuation;
        return TurnSolver::EnumerateBreakpointPlans(reached,true);
    }();
    const auto selected = std::find_if(continuations.begin(),continuations.end(),[](const auto& candidate)
    {
        return !candidate.main_preparation && candidate.actions.size() == 1
            && candidate.actions.front().kind == Action::Kind::CastFromHand
            && candidate.actions.front().card_name == "Culling the Weak"
            && candidate.actions.front().soulfire_own_targets == 10;
    });
    REQUIRE(selected != continuations.end());
    plan.bp_at = 0; plan.bp_choice = static_cast<int>(selected-continuations.begin());
    GameState forecast = initial;
    TurnSolver::ApplyPlanWithRecordsForTest(forecast,plan,true);
    REQUIRE(OpponentHasLost(forecast));
    const auto parent = std::find_if(plan.breakpoint_actions.begin(),plan.breakpoint_actions.end(),[](const Action& record)
    { return record.kind == Action::Kind::CastFromHand && record.card_name == "Culling the Weak"; });
    REQUIRE(parent != plan.breakpoint_actions.end());
    CHECK(parent->cast_card_number == 11);
    CHECK(std::any_of(parent->breakpoint_casts.begin(),parent->breakpoint_casts.end(),[](const Action& record)
    { return record.kind == Action::Kind::MainPreparation && record.rec_main_preparation; }));
    GameState actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,20); GameEngine game(ai);
    MtgTestSeam::CommitPhasePlan(ai,plan,true);
    ai.TakeTurn(actual,true,[&](GameState& state) { MtgTestSeam::GeResolveStack(game,state); });
    for (const GameState* state : {static_cast<const GameState*>(&forecast),static_cast<const GameState*>(&actual)})
    {
        CHECK(OpponentHasLost(*state)); CHECK_FALSE(SelfHasLost(*state));
        CHECK(state->spells_cast_this_turn == 3);
        CHECK((std::any_of(state->stack.begin(),state->stack.end(),[](const StackEntry& entry)
            { return entry.type == StackEntry::EntryType::Spell && entry.source.m_number == 11; })
            || std::any_of(state->players[0].graveyard.begin(),state->players[0].graveyard.end(),
                [](const Card& card) { return card.m_number == 11; })));
    }
}

namespace
{
GameState HumanGraveyardCostBoard(bool pre)
{
    GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
    state.turn_number = 2; state.triad_rules_observable = true; state.deck_has_gy_shuffle = true;
    state.uses_second_main = !pre;
    state.battlefield.push_back(UpkeepPermanent("Emrakul, the Aeons Torn",10));
    state.players[0].hand.push_back(TriadCard("Culling the Weak",11));
    state.players[0].hand.push_back(TriadCard("Lightning Bolt",13));
    state.players[0].library.push_back(TriadCard("Forest",12));
    state.floating_mana.black = 1; state.floating_mana.red = 1;
    return state;
}
Action HumanGraveyardCostAction(const GameState& state, bool pre)
{
    const auto menu = TurnSolver::CollectActionsForTest(state,pre);
    const auto found = std::find_if(menu.begin(),menu.end(),[](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.card_name == "Culling the Weak"
        && action.soulfire_own_targets == 10; });
    REQUIRE(found != menu.end());
    Action action = *found; action.cast_card_number = 11;
    return action;
}
struct HumanGraveyardHookScope
{
    UpkeepResponseChooser* priority = g_play_upkeep_response_chooser;
    CastOrderChooser* order = g_play_cast_order_chooser;
    ~HumanGraveyardHookScope()
    { g_play_upkeep_response_chooser = priority; g_play_cast_order_chooser = order; }
};
}

TEST_CASE("native human priority: quiet preview certifies an announced prefix and restores capture sinks")
{
    if (!HumanPlayActive()) { return; }
    for (const bool pre : {true,false})
    {
        auto state = HumanGraveyardCostBoard(pre);
        TurnSolver::Plan plan; plan.land_decided = true;
        plan.actions.push_back(HumanGraveyardCostAction(state,pre));
        int prompts = 0;
        UpkeepResponseChooser choose = [&](const GameState&,const auto&) { ++prompts; return 0; };
        HumanGraveyardHookScope hooks;
        g_play_hooks_installed = true; g_play_upkeep_response_chooser = &choose;
        std::vector<std::string> old_order, old_failed;
        struct CaptureRestore
        {
            std::vector<std::string>* order = g_line_order_capture;
            std::vector<std::string>* failed = g_human_step_fail_sink;
            ~CaptureRestore() { g_line_order_capture = order; g_human_step_fail_sink = failed; }
        } restore;
        g_line_order_capture = &old_order; g_human_step_fail_sink = &old_failed;
        const auto preview = PrepareHumanCommit(state,plan,{"**","cast=Culling the Weak#11"},pre,true);
        CHECK(preview.priority_pending); CHECK_FALSE(preview.unpayable);
        CHECK(preview.errors.empty()); CHECK(preview.failed.empty()); CHECK(preview.dropped.empty());
        CHECK(prompts == 0);
        CHECK(g_line_order_capture == &old_order); CHECK(g_human_step_fail_sink == &old_failed);
        CHECK(g_play_upkeep_response_chooser == &choose);
        CHECK(state.spells_cast_this_turn == 0); CHECK(state.stack.empty());
        CHECK(state.floating_mana.black == 1); CHECK(state.battlefield.size() == 1);
        state.battlefield.push_back(UpkeepPermanent("Generator Servant",20));
        const auto implicit_menu = TurnSolver::CollectActionsForTest(state,pre);
        const auto implicit = std::find_if(implicit_menu.begin(),implicit_menu.end(),[](const Action& action)
        { return action.kind == Action::Kind::SacForMana && action.sac_source_id == 20; });
        REQUIRE(implicit != implicit_menu.end());
        plan.actions.push_back(*implicit); // legal unrequested payment, not a queued suffix
        const auto with_implicit = PrepareHumanCommit(state,plan,{"**","cast=Culling the Weak#11"},pre,true);
        CHECK(with_implicit.priority_pending); CHECK_FALSE(with_implicit.unpayable);
        CHECK(with_implicit.errors.empty()); CHECK(with_implicit.failed.empty());
    }
}

TEST_CASE("native human priority: preview refuses to certify queued steps beyond the pending trigger")
{
    if (!HumanPlayActive()) { return; }
    auto state = HumanGraveyardCostBoard(true);
    TurnSolver::Plan plan; plan.land_decided = true;
    plan.actions.push_back(HumanGraveyardCostAction(state,true));
    const auto menu = TurnSolver::CollectActionsForTest(state,true);
    const auto bolt = std::find_if(menu.begin(),menu.end(),[](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.card_name == "Lightning Bolt"; });
    REQUIRE(bolt != menu.end()); plan.actions.push_back(*bolt);
    const auto preview = PrepareHumanCommit(state,plan,
        {"**","cast=Culling the Weak#11","cast=Lightning Bolt#13"},true,true);
    CHECK(preview.priority_pending); CHECK(preview.unpayable); CHECK_FALSE(preview.failed.empty());
    CHECK(state.spells_cast_this_turn == 0); CHECK(state.stack.empty());
    CHECK(state.players[0].hand.size() == 2);
    const auto legacy = PrepareHumanCommit(state,plan,{},true,false);
    CHECK(legacy.priority_pending); CHECK_FALSE(legacy.unpayable); CHECK(legacy.errors.empty());
    CHECK(state.spells_cast_this_turn == 0);
}

TEST_CASE("native human priority: actual viewer host answers a cost trigger and returns to a fresh main")
{
    if (!HumanPlayActive()) { return; }
    for (const bool pre : {true,false})
    for (const bool lethal_response : {false,true})
    {
        INFO("pre=",pre," lethal=",lethal_response);
        auto state = HumanGraveyardCostBoard(pre);
        if (lethal_response) { state.players[1].life = 3; }
        int main_prompts = 0, priority_prompts = 0;
        bool saw_parent_pending = false, responded = false;
        UpkeepResponseChooser choose = [&](const GameState& current,const std::vector<UpkeepResponseChoice>& menu)
        {
            ++priority_prompts;
            if (!saw_parent_pending)
            {
                REQUIRE(current.stack.size() == 2);
                CHECK(current.stack.front().source.m_number == 11);
                CHECK(current.stack.back().trigger_kind == StackEntry::TriggerKind::GraveyardShuffle);
                CHECK(current.floating_mana.black == 0);
                saw_parent_pending = true;
            }
            if (lethal_response && !responded)
            {
                const auto bolt = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
                { return choice.kind == UpkeepResponseChoice::Kind::Spell
                    && choice.action.card_name == "Lightning Bolt"; });
                REQUIRE(bolt != menu.end()); responded = true;
                return static_cast<int>(bolt-menu.begin());
            }
            const auto pass = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
            { return choice.kind == UpkeepResponseChoice::Kind::Pass; });
            REQUIRE(pass != menu.end()); return static_cast<int>(pass-menu.begin());
        };
        HumanGraveyardHookScope hooks;
        g_play_hooks_installed = true; g_play_upkeep_response_chooser = &choose;
        CastOrderChooser order = [](int) { return std::vector<std::string>{"**","cast=Culling the Weak#11"}; };
        g_play_cast_order_chooser = &order;
        AIEngine ai(MulliganProfile::DefaultProfile(),0); ai.SetSearchPostCombat(true);
        ai.SetExternalChooser([&](const GameState&,std::vector<TurnSolver::Plan>& plans,bool)
        {
            if (++main_prompts > 1) { return -1; }
            const auto found = std::find_if(plans.begin(),plans.end(),[](const auto& plan)
            { return plan.land_to_play.empty() && plan.actions.size() == 1
                && plan.actions.front().kind == Action::Kind::CastFromHand
                && plan.actions.front().card_name == "Culling the Weak"
                && plan.actions.front().soulfire_own_targets == 10; });
            REQUIRE(found != plans.end());
            found->actions.front().cast_card_number = 11;
            return static_cast<int>(found-plans.begin());
        });
        GameEngine game(ai);
        ai.TakeTurn(state,pre,[&](GameState& current) { MtgTestSeam::GeResolveStack(game,current); });
        CHECK(saw_parent_pending); CHECK(priority_prompts > 0); CHECK_FALSE(SelfHasLost(state));
        CHECK(state.phase == (pre ? Phase::PreCombatMain : Phase::PostCombatMain));
        if (lethal_response)
        {
            CHECK(OpponentHasLost(state)); CHECK(main_prompts == 1);
            CHECK(state.floating_mana.black == 0); CHECK(state.stack.size() == 2);
            CHECK(state.spells_cast_this_turn == 2);
        }
        else
        {
            CHECK_FALSE(OpponentHasLost(state)); CHECK(main_prompts == 2);
            CHECK(state.stack.empty()); CHECK(state.spells_cast_this_turn == 1);
            CHECK(state.floating_mana.black == 4);
            CHECK(state.players[0].library.size() == 2);
        }
    }
}

namespace
{
GameState NativeIntentBoard(bool pre, const char* victim, bool exile)
{
    GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
    state.turn_number = 2; state.triad_rules_observable = true;
    state.deck_has_gy_shuffle = true; state.uses_second_main = !pre;
    state.casts_remaining_this_turn = 1; // isolate this announcement and its resolution
    state.battlefield.push_back(UpkeepPermanent(victim,10));
    Card intent = TriadCard("Diabolic Intent",11);
    if (exile)
    {
        intent.m_origin_head = Card::OriginHead::Player1;
        state.exile.push_back(intent);
        state.exile_play_permissions.push_back({11,0,state.TurnSeq(),true});
    }
    else
    {
        state.players[0].hand.push_back(intent);
        state.floating_mana.black = state.floating_mana.colorless = 1;
    }
    state.players[0].library.push_back(TriadCard("Forest",12));
    state.players[0].library.push_back(TriadCard("Forest",14));
    return state;
}
Action NativeIntentAction(const GameState& state, bool pre)
{
    const auto menu = TurnSolver::CollectActionsForTest(state,pre);
    const auto selected = std::find_if(menu.begin(),menu.end(),[](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.cast_card_number == 11
        && action.soulfire_own_targets == 10; });
    REQUIRE(selected != menu.end());
    return *selected;
}
}

TEST_CASE("native tutor resolution: Intent chooses a newly shuffled sacrifice from the current library")
{
    using Kind = UpkeepResponseChoice::Kind;
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    for (const bool exile : {false,true})
    for (const bool old_suggestion : {false,true})
    for (const char* victim : {"Emrakul, the Aeons Torn","Kozilek, Butcher of Truth"})
    {
        INFO("pre=" << pre << " exile=" << exile << " old_suggestion=" << old_suggestion << " victim=" << victim);
        GameState state = NativeIntentBoard(pre,victim,exile);
        Action cast = NativeIntentAction(state,pre);
        // Resolve-axis casts are normally unbound. A legal old Forest hint
        // must also yield to the current owned resolution choice after shuffle.
        if (old_suggestion) { cast.tutor_target = "Forest"; }
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        REQUIRE(ai.CastMainSpell(state,cast,pre));
        REQUIRE(state.stack.size() == 2);
        CHECK(state.stack.front().source.m_number == 11);
        CHECK(state.stack.front().tutor_target == cast.tutor_target);
        CHECK(state.stack.back().source.m_number == 10);
        CHECK(state.players[0].hand.empty());
        CHECK(GameEngine::UpkeepTutorResolutionOptions(state).empty());
        REQUIRE(game.PassUpkeepPriority(state)); // only the Eldrazi shuffle
        REQUIRE(state.stack.size() == 1);
        CHECK(state.players[0].library.size() == 3);
        CHECK(state.search_count == 1); // the graveyard shuffle consumes an ordinal
        const auto menu = CollectUpkeepResponses(state);
        CHECK(std::none_of(menu.begin(),menu.end(),[](const auto& choice)
        { return choice.kind == Kind::Pass || (choice.kind == Kind::TutorResolve
            && choice.action.tutor_target == kTutorDeclineTarget); }));
        REQUIRE(std::any_of(menu.begin(),menu.end(),[&](const auto& choice)
        { return choice.kind == Kind::TutorResolve && choice.card_number == 11
            && choice.action.tutor_target == victim; }));
        const auto library_size = state.players[0].library.size();
        CHECK_FALSE(game.PassUpkeepPriority(state));
        CHECK_FALSE(game.ResolveUpkeepTutor(state,99,victim));
        CHECK_FALSE(game.ResolveUpkeepTutor(state,11,"Lightning Bolt"));
        CHECK(state.players[0].library.size() == library_size);
        int duplicate_prompts = 0;
        TutorChooser chooser = [&](const auto&,int,const auto&,const auto&,int,const auto&)
        { ++duplicate_prompts; return 0; };
        struct Restore
        {
            TutorChooser* saved = g_play_tutor_chooser;
            ~Restore() { g_play_tutor_chooser = saved; }
        } restore;
        g_play_tutor_chooser = &chooser;
        REQUIRE(game.ResolveUpkeepTutor(state,11,victim));
        CHECK(duplicate_prompts == 0);
        CHECK(state.stack.empty());
        REQUIRE(state.players[0].hand.size() == 1);
        CHECK(state.players[0].hand.front().m_number == 10);
        CHECK(state.players[0].library.size() == 2);
        CHECK(state.search_count == 2); // graveyard shuffle, then exactly one tutor shuffle
        CHECK(state.spells_cast_this_turn == 1);
        CHECK(state.casts_remaining_this_turn == 0);
        const auto& owner_graveyard = state.players[exile ? 1 : 0].graveyard;
        REQUIRE(owner_graveyard.size() == 1);
        CHECK(owner_graveyard.front().m_number == 11);
    }
    GameState empty; empty.phase = Phase::PreCombatMain; empty.triad_rules_observable = true;
    StackEntry intent; intent.source = TriadCard("Diabolic Intent",11); empty.stack.push_back(intent);
    const auto empty_menu = GameEngine::UpkeepTutorResolutionOptions(empty);
    REQUIRE(empty_menu.size() == 1); CHECK(empty_menu.front() == kTutorDeclineTarget);
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    CHECK_FALSE(game.PassUpkeepPriority(empty));
    REQUIRE(game.ResolveUpkeepTutor(empty,11,kTutorDeclineTarget));
    CHECK(empty.stack.empty()); CHECK(empty.search_count == 1);
    for (const char* excluded : {"Living Wish","Regrowth","Diabolic Revelation","Goblin Matron"})
    {
        GameState other; other.phase = Phase::PreCombatMain; other.triad_rules_observable = true;
        StackEntry entry; entry.source = TriadCard(excluded,20); other.stack.push_back(entry);
        CHECK(GameEngine::UpkeepTutorResolutionOptions(other).empty());
    }
    GameState legacy; legacy.phase = Phase::PreCombatMain; legacy.stack.push_back(intent);
    CHECK(GameEngine::UpkeepTutorResolutionOptions(legacy).empty());
}

TEST_CASE("native tutor resolution: an owned complete Intent frontier replays in forecast and both real mains")
{
    HumanPlaySuppress autonomous;
    PrioritySearchScope searched;
    for (const bool pre : {true,false})
    for (const char* victim : {"Emrakul, the Aeons Torn","Kozilek, Butcher of Truth"})
    {
        INFO("pre=" << pre << " victim=" << victim);
        GameState pending = NativeIntentBoard(pre,victim,true);
        AIEngine announce(MulliganProfile::DefaultProfile(),0); GameEngine game(announce);
        REQUIRE(announce.CastMainSpell(pending,NativeIntentAction(pending,pre),pre));
        const auto frontier = TurnSolver::EnumerateMainPreparationForTest(pending,pre,nullptr);
        const auto chosen = std::find_if(frontier.begin(),frontier.end(),[&](const auto& candidate)
        {
            if (!candidate.main_preparation) { return false; }
            const auto& choices = candidate.main_preparation->choices;
            if (choices.size() != 3 || choices[0].kind != UpkeepResponseChoice::Kind::Pass
                || choices[1].kind != UpkeepResponseChoice::Kind::TutorResolve
                || choices[1].action.tutor_target != victim
                || choices[2].kind != UpkeepResponseChoice::Kind::Pass) { return false; }
            GameState replay = pending;
            return TurnSolver::ApplyMainPreparation(replay,candidate,pre) && replay.stack.empty()
                && replay.players[0].hand.size() == 1 && replay.players[0].hand.front().m_number == 10;
        });
        REQUIRE(chosen != frontier.end());
        GameState forecast = pending;
        TurnSolver::ApplyPlan(forecast,*chosen,pre);
        // Real execution commits one current choice and searches subsequent
        // actual information. Bind the explicitly selected current tutor choice
        // only after the first real pass has exposed the returned Eldrazi.
        GameState actual = pending;
        REQUIRE(game.PassUpkeepPriority(actual));
        CHECK(actual.search_count == 1);
        const auto current = TurnSolver::EnumerateMainPreparationForTest(actual,pre,nullptr);
        const auto selected = std::find_if(current.begin(),current.end(),[&](const auto& candidate)
        { return candidate.main_preparation && !candidate.main_preparation->choices.empty()
            && candidate.main_preparation->choices.front().kind == UpkeepResponseChoice::Kind::TutorResolve
            && candidate.main_preparation->choices.front().action.tutor_target == victim; });
        REQUIRE(selected != current.end());
        AIEngine executing(MulliganProfile::DefaultProfile(),1,20); GameEngine real_game(executing);
        executing.SetSearchPostCombat(true);
        MtgTestSeam::CommitPhasePlan(executing,*selected,pre);
        executing.TakeTurn(actual,pre,[&](GameState& state) { MtgTestSeam::GeResolveStack(real_game,state); });
        for (const GameState* state : {static_cast<const GameState*>(&forecast),static_cast<const GameState*>(&actual)})
        {
            CHECK(state->stack.empty()); CHECK_FALSE(SelfHasLost(*state)); CHECK_FALSE(OpponentHasLost(*state));
            REQUIRE(state->players[0].hand.size() == 1);
            CHECK(state->players[0].hand.front().m_number == 10);
            CHECK(state->players[0].library.size() == 2);
            CHECK(state->search_count == 2); CHECK(state->spells_cast_this_turn == 1);
            CHECK(state->phase == pending.phase);
            REQUIRE(state->players[1].graveyard.size() == 1);
            CHECK(state->players[1].graveyard.front().m_number == 11);
        }
    }
}

// Existing enumeration diagnostic sink; a copied menu proof must preserve its
// caller's scope even when priority interrupts that proof.
extern thread_local std::vector<std::string>* g_enum_drop_names;

TEST_CASE("native human priority: incomplete menu proofs preserve proposals without escaping into real play")
{
    if (!HumanPlayActive()) { return; }
    // The CLI enables MTG_UNPRUNED as well as MTG_HUMAN_PLAY. Opt into the
    // ordering probe locally: human execution alone keeps the canonical order,
    // so without this precondition the two-order assertion never tests a proof.
    struct OrderProvider final : GenericProvider
    {
        bool WantsCastOrderingSearch() const override { return true; }
        bool CastOrderingCandidates(const GameState&, const std::vector<Action>&,
            const std::vector<Action>& reorder, std::vector<std::vector<int>>& out) const override
        {
            REQUIRE(reorder.size() == 2);
            out = {{0,1},{1,0}};
            return true;
        }
    } provider;
    for (const bool karoo : {false,true})
    {
        auto state = HumanGraveyardCostBoard(true);
        state.m_provider = &provider;
        if (karoo)
        {
            state.battlefield.push_back(UpkeepPermanent("Forest",20));
            state.players[0].hand.push_back(TriadCard("Simic Growth Chamber",21));
        }
        int prompts = 0;
        UpkeepResponseChooser priority = [&](const GameState&,const auto&) { ++prompts; return 0; };
        HumanGraveyardHookScope hooks;
        g_play_hooks_installed = true; g_play_upkeep_response_chooser = &priority;
        std::vector<std::string> outer_drops, outer_order{"existing order"}, outer_failed{"existing failure"};
        struct RestoreSink
        {
            std::vector<std::string>* drop = g_enum_drop_names;
            std::vector<std::string>* order = g_line_order_capture;
            std::vector<std::string>* failed = g_human_step_fail_sink;
            ~RestoreSink()
            {
                g_enum_drop_names = drop;
                g_line_order_capture = order;
                g_human_step_fail_sink = failed;
            }
        } restore;
        g_enum_drop_names = &outer_drops;
        g_line_order_capture = &outer_order;
        g_human_step_fail_sink = &outer_failed;
        const auto menu = TurnSolver::EnumerateMainPlans(state,true);
        CHECK(g_enum_drop_names == &outer_drops); CHECK(outer_drops.empty());
        CHECK(g_line_order_capture == &outer_order);
        CHECK(g_human_step_fail_sink == &outer_failed);
        CHECK(outer_order == std::vector<std::string>{"existing order"});
        CHECK(outer_failed == std::vector<std::string>{"existing failure"});
        CHECK(g_play_upkeep_response_chooser == &priority); CHECK(prompts == 0);
        CHECK(state.stack.empty()); CHECK(state.spells_cast_this_turn == 0);
        CHECK(state.floating_mana.black == 1); CHECK(state.floating_mana.red == 1);
        CHECK(state.players[0].library.size() == 1);
        CHECK(state.players[0].hand.size() == (karoo ? 3 : 2));
        CHECK(state.battlefield.size() == (karoo ? 2 : 1));
        bool single = false, culling_first = false, bolt_first = false, karoo_position = false;
        for (const auto& plan : menu)
        {
            if (plan.actions.size() == 1 && plan.actions.front().card_name == "Culling the Weak")
            { single = true; CHECK(plan.would_drop.empty()); }
            if (plan.actions.size() == 2)
            {
                CHECK(plan.searched_order); CHECK(plan.would_drop.empty());
                const auto& a = plan.actions[0]; const auto& b = plan.actions[1];
                culling_first |= a.card_name == "Culling the Weak" && b.card_name == "Lightning Bolt";
                bolt_first |= a.card_name == "Lightning Bolt" && b.card_name == "Culling the Weak";
            }
            karoo_position |= plan.land_to_play == "Simic Growth Chamber" && plan.land_slot < 0
                && std::any_of(plan.actions.begin(),plan.actions.end(),[](const Action& action)
                { return action.card_name == "Culling the Weak"; });
        }
        CHECK(single); CHECK(culling_first); CHECK(bolt_first);
        if (karoo) { CHECK(karoo_position); }
    }
}

TEST_CASE("native rollout horizon: returned plans keep this turn's depth through legend priority and combat on an extra turn")
{
    HumanPlaySuppress autonomous;
    for (const bool entry_extra : {false,true})
    {
        GameState initial; initial.phase = Phase::PreCombatMain; initial.turn_number = 2;
        initial.triad_rules_observable = true; initial.deck_has_gy_shuffle = true;
        initial.deck_has_extra_turn = true;
        initial.in_extra_turn = entry_extra; initial.extra_turns_taken = entry_extra ? 1 : 0;
        initial.battlefield.push_back(UpkeepPermanent("Emrakul, the Aeons Torn",10));
        initial.battlefield.front().tapped = true; // no immediate board-lethal shortcut
        initial.exile.push_back(TriadCard("Emrakul, the Aeons Torn",11));
        initial.exile_play_permissions.push_back({11,0,initial.TurnSeq(),true});
        initial.players[0].library.push_back(TriadCard("Forest",12));
        initial.players[0].library.push_back(TriadCard("Forest",14));
        initial.players[1].life = 15;
        initial.casts_remaining_this_turn = 1;
        {
            const greedywindow::Frame root(0);
            const auto plan = TurnSolver::SolveWithLookahead(initial,true,0,2,nullptr,false);
            REQUIRE(std::any_of(plan.actions.begin(),plan.actions.end(),[](const Action& action)
            { return action.kind == Action::Kind::CastFromHand && action.exile_cast_source_number == 11; }));
        }
        for (const int first_depth : {-1,0,1})
        for (const int outer_depth : {greedywindow::kNoSearch,2})
        {
            INFO("entry_extra=" << entry_extra << " first_depth=" << first_depth << " outer_depth=" << outer_depth);
            TurnSolver::ClearPerGameCaches(); // each outer-frame case must execute the rollout body
            const greedywindow::Frame outer(outer_depth);
            TurnSolver::SearchLeafDepthScope leaf(0,first_depth);
            int win = -1;
            CHECK_NOTHROW(win = TurnSolver::SimulateToEndForTest(initial,0,2,2,false));
            CHECK(win == 2);
            CHECK(greedywindow::t_depth == outer_depth);
        }
        CHECK(initial.stack.empty()); CHECK(initial.spells_cast_this_turn == 0);
        CHECK(initial.battlefield.front().tapped); CHECK(initial.exile.size() == 1);
    }
}

TEST_CASE("native graveyard trigger: one opponent mill retains every physical entry before either shuffle")
{
    HumanPlaySuppress autonomous;
    GameState initial; initial.phase = Phase::PreCombatMain;
    initial.triad_rules_observable = true; initial.opponent_library_dealt = true;
    initial.opponent2_slot = 0;
    for (const auto& entry : std::vector<std::pair<const char*,int>>{
        {"Emrakul, the Aeons Torn",100010},{"Ulamog, the Infinite Gyre",100011},{"Forest",100012}})
    {
        Card card = TriadCard(entry.first,entry.second);
        card.m_origin_head = Card::OriginHead::Player1;
        initial.players[1].library.push_back(card);
    }
    Card other = TriadCard("Forest",110013); other.m_origin_head = Card::OriginHead::Opponent2;
    initial.opponent2_library.push_back(other);
    CHECK(opponentdeck::MillToGraveyard(initial,0) == 0);
    CHECK(opponentdeck::MillToGraveyard(initial,-1) == 0);
    CHECK(initial.players[1].library.size() == 3);
    REQUIRE(opponentdeck::MillToGraveyard(initial,13) == 3);
    REQUIRE(initial.stack.size() == 2);
    REQUIRE(initial.players[1].graveyard.size() == 3);
    CHECK(initial.players[1].library.empty());
    CHECK_FALSE(initial.opponent_decked); CHECK_FALSE(initial.creature_died_this_turn);
    CHECK(initial.stack[0].source.m_number == 100010);
    CHECK(initial.stack[1].source.m_number == 100011);
    for (const auto& trigger : initial.stack)
    {
        CHECK(trigger.trigger_kind == StackEntry::TriggerKind::GraveyardShuffle);
        CHECK(trigger.controller_index == 1); CHECK(trigger.player_target == 1);
        CHECK(trigger.source.m_origin_head == Card::OriginHead::Player1);
    }
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    REQUIRE(game.PassUpkeepPriority(initial));
    CHECK(initial.stack.size() == 1); CHECK(initial.players[1].graveyard.empty());
    CHECK(initial.players[1].library.size() == 3);
    REQUIRE(game.PassUpkeepPriority(initial));
    CHECK(initial.stack.empty()); CHECK(initial.players[1].library.size() == 3);
    CHECK(initial.opponent2_library.size() == 1); CHECK(initial.opponent2_graveyard.empty());
    CHECK(initial.opponent2_library.front().m_number == 110013);
    CHECK_FALSE(OpponentHasLost(initial));

    GameState undealt; undealt.triad_rules_observable = true;
    undealt.players[1].library.push_back(TriadCard("Forest",100020));
    CHECK(opponentdeck::MillToGraveyard(undealt,1) == 0);
    CHECK(undealt.players[1].library.size() == 1);
    GameState legacy; legacy.opponent_library_dealt = true;
    legacy.players[1].library.push_back(TriadCard("Forest",100021));
    CHECK(opponentdeck::MillToGraveyard(legacy,1) == 1);
    CHECK(legacy.players[1].graveyard.size() == 1); CHECK(legacy.opponent_decked);
    CHECK(legacy.stack.empty());
}

TEST_CASE("native graveyard main: a foreign mill spell leaves both opponent shuffle triggers answerable")
{
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    {
        GameState state; state.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        state.triad_rules_observable = true; state.opponent_library_dealt = true;
        state.opponent2_slot = 0; // the granted source physically belongs to the second opponent
        state.turn_number = 2; state.players[1].life = 3; state.floating_mana.red = 1;
        Card trap = TriadCard("Archive Trap",110040); trap.m_origin_head = Card::OriginHead::Opponent2;
        state.exile.push_back(trap);
        state.exile_play_permissions.push_back({110040,0,state.TurnSeq(),true});
        state.players[0].hand.push_back(TriadCard("Lightning Bolt",7));
        for (const auto& entry : std::vector<std::pair<const char*,int>>{
            {"Emrakul, the Aeons Torn",100010},{"Ulamog, the Infinite Gyre",100011},{"Forest",100012}})
        {
            Card card = TriadCard(entry.first,entry.second); card.m_origin_head = Card::OriginHead::Player1;
            state.players[1].library.push_back(card);
        }
        const auto casts = TurnSolver::CollectActionsForTest(state,pre);
        const auto cast = std::find_if(casts.begin(),casts.end(),[](const Action& action)
        { return action.kind == Action::Kind::CastFromHand && action.exile_cast_source_number == 110040
            && action.tutor_target.empty(); });
        REQUIRE(cast != casts.end());
        AIEngine ai(MulliganProfile::DefaultProfile(),1,20); GameEngine game(ai);
        REQUIRE(ai.CastMainSpell(state,*cast,pre));
        REQUIRE(state.stack.size() == 1);
        REQUIRE(game.PassUpkeepPriority(state));
        REQUIRE(state.stack.size() == 2);
        CHECK(state.players[1].graveyard.size() == 3); CHECK(state.players[1].library.empty());
        REQUIRE(state.opponent2_graveyard.size() == 1);
        CHECK(state.opponent2_graveyard.front().m_number == 110040);
        CHECK_FALSE(OpponentHasLost(state));
        auto script = std::make_shared<UpkeepResponseScript>();
        GameState chosen = state;
        AppendUpkeepChoice(chosen,game,*script,[](const auto& choice)
        { return choice.kind == UpkeepResponseChoice::Kind::Spell && choice.action.cast_card_number == 7; });
        AppendUpkeepChoice(chosen,game,*script,[](const auto& choice)
        { return choice.kind == UpkeepResponseChoice::Kind::Pass; },true);
        TurnSolver::Plan response; response.land_decided = true;
        response.main_preparation = std::shared_ptr<const UpkeepResponseScript>(script);
        GameState forecast = state;
        REQUIRE(TurnSolver::ApplyMainPreparation(forecast,response,pre));
        GameState actual = state;
        if (!pre) { ai.SetSearchPostCombat(true); actual.uses_second_main = true; }
        MtgTestSeam::CommitPhasePlan(ai,response,pre);
        ai.TakeTurn(actual,pre,[&](GameState& s) { MtgTestSeam::GeResolveStack(game,s); });
        for (const GameState* result : {static_cast<const GameState*>(&forecast),static_cast<const GameState*>(&actual)})
        {
            CHECK(OpponentHasLost(*result)); CHECK_FALSE(SelfHasLost(*result));
            CHECK(result->stack.size() == 2); CHECK(result->players[1].graveyard.size() == 3);
            CHECK(result->players[1].library.empty()); CHECK(result->spells_cast_this_turn == 2);
            CHECK(result->opponent2_graveyard.size() == 1);
        }
    }
}

namespace
{
Card CleanupPhysicalCard(const char* name, int number)
{
    const auto placeholder = TriadCard(name,number);
    Card card = CardDatabase::Instance().LookupCached(placeholder)->card;
    card.m_number = number; card.m_origin_head = Card::OriginHead::Player0;
    return card;
}
GameState NativeCleanupBoard(const char* response)
{
    GameState state; state.triad_rules_observable = true; state.deck_has_gy_shuffle = true;
    state.phase = Phase::Ending; state.step = Step::End; state.turn_number = 2;
    state.opponent_library_dealt = true;
    state.players[0].hand.push_back(CleanupPhysicalCard("Emrakul, the Aeons Torn",10));
    state.players[0].hand.push_back(CleanupPhysicalCard(response,11));
    for (int n = 20; n != 26; ++n) { state.players[0].hand.push_back(CleanupPhysicalCard("Forest",n)); }
    for (int n = 40; n != 52; ++n) { state.players[0].library.push_back(CleanupPhysicalCard("Forest",n)); }
    for (int n = 100040; n != 100060; ++n)
    {
        auto card = CleanupPhysicalCard("Forest",n); card.m_origin_head = Card::OriginHead::Player1;
        state.players[1].library.push_back(card);
    }
    state.battlefield.push_back(UpkeepPermanent(response == std::string("Lightning Bolt") ? "Mountain" : "Island",1));
    return state;
}
GameState PendingCleanupDiscard(GameState state)
{
    state.phase = Phase::Ending; state.step = Step::Cleanup;
    REQUIRE(state.players[0].hand.front().m_number == 10);
    DiscardCardFromHand(state,0,0,nullptr,"cleanup");
    REQUIRE(state.stack.size() == 1);
    CHECK(state.players[0].hand.size() == 7);
    return state;
}
}

TEST_CASE("native cleanup priority: one owned stream retains a later upkeep segment")
{
    using Kind = UpkeepResponseChoice::Kind;
    auto state = PendingCleanupDiscard(NativeCleanupBoard("Lightning Bolt"));
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    UpkeepResponseScript script;
    auto expected = state;
    AppendUpkeepChoice(expected,game,script,[](const auto& choice) { return choice.kind == Kind::Pass; });
    AppendUpkeepChoice(expected,game,script,[](const auto& choice) { return choice.kind == Kind::Pass; },true);
    expected.phase = Phase::Beginning; expected.step = Step::Upkeep;
    AppendUpkeepChoice(expected,game,script,[](const auto& choice) { return choice.kind == Kind::Pass; },true);
    auto strict = state;
    CHECK(ApplyUpkeepResponsePrefix(strict,game,script) == UpkeepResponseResult::Invalid);
    state.scripted_upkeep_responses = std::make_shared<const UpkeepResponseScript>(script);
    REQUIRE(RunUpkeepResponses(state,game,false,true));
    REQUIRE(state.scripted_upkeep_responses);
    CHECK(state.upkeep_response_cursor == 2);
    CHECK(state.stack.empty()); CHECK(state.search_count == 1);
    CHECK_FALSE(ResponseCrossingConsumed(state));
    state.phase = Phase::Beginning; state.step = Step::Upkeep;
    REQUIRE(RunUpkeepResponses(state,game,false));
    CHECK_FALSE(state.scripted_upkeep_responses); CHECK(state.upkeep_response_cursor == 0);
    CHECK(ResponseCrossingConsumed(state));
}

TEST_CASE("native cleanup priority: shallow allowance preserves billing and nested hard limits")
{
    SearchBudget budget(1); budget.SetOverrunLimit(9);
    budget.Consume(2);
    CHECK(budget.Exhausted());
    bool caught = false;
    try
    {
        SearchBudget::ShallowPassCompletionScope outer(&budget,true);
        CHECK(budget.SoftLimitSuspended()); CHECK_FALSE(budget.Unlimited());
        CHECK(budget.Limit() == 1); CHECK(budget.EffectiveLimit() == 1);
        CHECK_FALSE(budget.Exhausted()); CHECK_FALSE(budget.ExhaustedQuiet());
        CHECK(budget.Remaining() == LLONG_MAX); CHECK_FALSE(budget.Overrun());
        {
            SearchBudget::ShallowPassCompletionScope nested(&budget,true);
            CHECK(budget.SoftLimitSuspended());
        }
        CHECK(budget.SoftLimitSuspended());
        budget.SetOverrunLimit(2); CHECK(budget.Overrun());
        throw std::runtime_error("restore completion allowance");
    }
    catch (const std::runtime_error&) { caught = true; }
    CHECK(caught); CHECK_FALSE(budget.SoftLimitSuspended()); CHECK(budget.Exhausted());
    CHECK(budget.Limit() == 1); CHECK(budget.Used() == 2); CHECK(budget.OverrunLimit() == 2);
}

TEST_CASE("native cleanup priority: complete shallow ranking survives tiny soft budget and keeps hard cuts incomplete")
{
    HumanPlaySuppress autonomous;
    auto pending = PendingCleanupDiscard(NativeCleanupBoard("Lightning Bolt"));
    pending.players[0].hand.clear(); // no current kill; score the real next-turn suffix
    for (const int first_depth : {0,1})
    {
        TurnSolver::ClearPerGameCaches();
        TurnSolver::SearchLeafDepthScope leaf(0,first_depth);
        SearchBudget tiny(1); int selected = -1; bool truncated = false;
        const auto script = TurnSolver::ChooseRealCleanupResponses(pending,2,3,&tiny,false,&selected,&truncated);
        REQUIRE(script); CHECK_FALSE(script->choices.empty());
        CHECK(selected == 0); CHECK(truncated); CHECK(tiny.Used() > tiny.Limit());
        CHECK_FALSE(tiny.Unlimited()); CHECK_FALSE(tiny.SoftLimitSuspended()); CHECK(tiny.Limit() == 1);
    }
    TurnSolver::ClearPerGameCaches();
    SearchBudget hard(1); hard.SetOverrunLimit(1);
    int selected = 99; bool truncated = false;
    const auto rejected = TurnSolver::ChooseRealCleanupResponses(pending,2,3,&hard,false,&selected,&truncated);
    CHECK_FALSE(rejected); CHECK(selected == -1); CHECK(truncated);
    CHECK(hard.OverrunLimit() == 1); CHECK(hard.Limit() == 1); CHECK_FALSE(hard.SoftLimitSuspended());
    CHECK(pending.stack.size() == 1); CHECK(pending.players[0].hand.empty());
    // A real host has a fresh decision budget; its reachable hard cut is the
    // existing per-game meter. Preserve that explicit void result at cleanup.
    struct GameMeter { GameMeter() { gamework::Begin(1); } ~GameMeter() { gamework::End(); } } meter;
    TurnSolver::ClearPerGameCaches();
    auto voided = pending;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0); GameEngine game(ai);
    int outcome = 0;
    REQUIRE_NOTHROW(outcome = game.PlayOutFrom(voided,3,GameEngine::ResumeAt::Cleanup));
    CHECK(outcome == GameEngine::kAbandoned); CHECK(gamework::Abandoned());
    CHECK(voided.turn_number == pending.turn_number);
    CHECK(voided.players[1].library.size() == pending.players[1].library.size());
    CHECK(voided.stack.size() == 1);
}

TEST_CASE("native cleanup priority: a current-round response kill stops before opponent draw in forecast actual and trial")
{
    HumanPlaySuppress autonomous;
    auto initial = NativeCleanupBoard("Lightning Bolt"); initial.players[1].life = 3;
    const auto pending = PendingCleanupDiscard(initial);
    TurnSolver::ClearPerGameCaches();
    const auto selected = TurnSolver::ChooseRealCleanupResponses(pending,1,2,nullptr,false);
    REQUIRE(selected); REQUIRE_FALSE(selected->choices.empty());
    // Actual play commits one current choice, then re-solves. After resolving
    // the last trigger, the still-open empty-stack window must remain searched.
    auto empty_stack = pending;
    AIEngine empty_ai(MulliganProfile::DefaultProfile(),0); GameEngine empty_game(empty_ai);
    REQUIRE(empty_game.PassUpkeepPriority(empty_stack)); REQUIRE(empty_stack.stack.empty());
    TurnSolver::ClearPerGameCaches();
    const auto resumed = TurnSolver::ChooseRealCleanupResponses(empty_stack,1,2,nullptr,false);
    REQUIRE(resumed); REQUIRE_FALSE(resumed->choices.empty());
    REQUIRE(ApplyUpkeepResponsePrefix(empty_stack,empty_game,*resumed,nullptr,nullptr,true)
        == UpkeepResponseResult::Complete);
    CHECK(OpponentHasLost(empty_stack)); CHECK(empty_stack.turn_number == 2);
    auto forecast = initial; forecast.scripted_upkeep_responses = selected;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(forecast));
    CHECK(OpponentHasLost(forecast)); CHECK(forecast.turn_number == 2);
    CHECK(forecast.players[1].library.size() == 20);
    auto actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0); GameEngine game(ai);
    REQUIRE_NOTHROW(MtgTestSeam::GeRunTurnFromEnd(game,actual));
    CHECK(OpponentHasLost(actual)); CHECK(actual.turn_number == 2);
    CHECK(actual.players[1].library.size() == 20);
    CHECK(actual.spells_cast_this_turn == 1);
    TurnSolver::ClearPerGameCaches();
    AIEngine trial_ai(MulliganProfile::DefaultProfile(),1,0);
    CHECK(MtgTestSeam::AiRolloutFromCleanup(trial_ai,pending,2) == 2);
    // Cleanup re-anchors one current choice, so its next uncovered native
    // upkeep must still search when the same AI is labeling a whole trial.
    auto upkeep = pending; upkeep.phase = Phase::Beginning; upkeep.step = Step::Upkeep;
    TurnSolver::ClearPerGameCaches();
    REQUIRE(MtgTestSeam::AiDecideUpkeepInTrial(trial_ai,upkeep));
    REQUIRE(upkeep.scripted_upkeep_responses);
    CHECK(upkeep.scripted_upkeep_responses->choices.size() == 1);
    CHECK(upkeep.upkeep_response_cursor == 0);
}

TEST_CASE("native cleanup priority: a draw response repeats hand-size cleanup before untap and retains Triad upkeep")
{
    using Kind = UpkeepResponseChoice::Kind;
    for (const bool triad : {false,true})
    {
        auto initial = NativeCleanupBoard("Visions of Beyond");
        // The supported instant draws three while the Eldrazi trigger waits.
        // Its threshold is met before that trigger shuffles the graveyard.
        for (int n = 60; n != 80; ++n)
        { initial.players[0].graveyard.push_back(CleanupPhysicalCard("Forest",n)); }
        initial.battlefield.push_back(UpkeepPermanent("Mercadian Bazaar",2));
        if (triad) { initial.battlefield.push_back(UpkeepPermanent("Triple Triad",3)); }
        auto model = PendingCleanupDiscard(initial);
        AIEngine step_ai(MulliganProfile::DefaultProfile(),0); GameEngine step_game(step_ai);
        UpkeepResponseScript script;
        AppendUpkeepChoice(model,step_game,script,[](const auto& choice)
        { return choice.kind == Kind::Spell && choice.action.card_name == "Visions of Beyond"; });
        AppendUpkeepChoice(model,step_game,script,[](const auto& choice) { return choice.kind == Kind::Pass; });
        REQUIRE(model.players[0].hand.size() == 9);
        AppendUpkeepChoice(model,step_game,script,[](const auto& choice) { return choice.kind == Kind::Pass; });
        AppendUpkeepChoice(model,step_game,script,[](const auto& choice) { return choice.kind == Kind::Pass; },true);
        const std::size_t cleanup_end = script.choices.size();
        model.phase = Phase::Beginning; model.step = Step::Upkeep;
        for (auto& permanent : model.battlefield) { permanent.tapped = false; }
        QueueTriadUpkeepTriggers(model);
        if (triad)
        { AppendUpkeepChoice(model,step_game,script,[](const auto& choice) { return choice.kind == Kind::Pass; }); }
        AppendUpkeepChoice(model,step_game,script,[](const auto& choice) { return choice.kind == Kind::Pass; },true);
        auto owned = std::make_shared<const UpkeepResponseScript>(script);
        auto actual = initial; actual.scripted_upkeep_responses = owned;
        AIEngine ai(MulliganProfile::DefaultProfile(),1,0); GameEngine game(ai);
        REQUIRE_NOTHROW(MtgTestSeam::GeRunTurnFromEnd(game,actual));
        CHECK(actual.players[0].hand.size() == 7);
        REQUIRE(actual.scripted_upkeep_responses); CHECK(actual.upkeep_response_cursor == cleanup_end);
        CHECK(actual.battlefield.front().tapped); // response Island not untapped prematurely
        CHECK(actual.battlefield[1].storage_counters == 1); // not one award per repeated cleanup
        CHECK(actual.players[0].graveyard.size() == 2); // newly required second hand-size discard
        MtgTestSeam::GeUntapStep(game,actual); MtgTestSeam::GeUpkeepStep(game,actual);
        CHECK_FALSE(actual.scripted_upkeep_responses); CHECK(actual.stack.empty());
        auto forecast = initial; forecast.scripted_upkeep_responses = owned;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(forecast));
        CHECK(forecast.stack.empty()); CHECK_FALSE(forecast.scripted_upkeep_responses);
        CHECK(forecast.players[0].hand.size() == actual.players[0].hand.size() + 1);
        CHECK(forecast.battlefield[1].storage_counters == 1);
        CHECK(forecast.exile.size() == actual.exile.size());
    }
}

extern std::vector<GameState> NativePriorityBoundaryOutcomesForTest(const GameState&,bool,
    int*,int*,std::vector<UpkeepResponseScriptRef>*,int* = nullptr,bool = false);
extern bool LazyRunOrderingMatchesIndicesForTest(int,bool);
extern std::pair<int,bool> NativeCombatContinuationScoreForTest(const GameState&,SearchBudget*);

TEST_CASE("lazy plan run ordering preserves every index and stable tie")
{
    for (int variant = 0; variant != 64; ++variant)
    {
        CAPTURE(variant);
        CHECK(LazyRunOrderingMatchesIndicesForTest(variant,false));
        CHECK(LazyRunOrderingMatchesIndicesForTest(variant,true));
    }
}

namespace
{
GameState CommutingNativeBoundary()
{
    GameState state;
    static const TripleTriadProvider provider;
    state.m_provider = &provider;
    state.turn_number = 1; state.phase = Phase::PostCombatMain;
    state.triad_rules_observable = true;
    state.battlefield.push_back(UpkeepPermanent("Triple Triad",41));
    // Keep commuting explicit mana choices in this fold-specific fixture.
    // Plain native lands are now payment-owned and have no tap permutations.
    state.battlefield.push_back(UpkeepPermanent("Snow-Covered Forest",21));
    state.battlefield.push_back(UpkeepPermanent("Snow-Covered Forest",22));
    state.battlefield.push_back(UpkeepPermanent("Snow-Covered Island",23));
    state.players[0].hand.push_back(TriadCard("Worldly Tutor",31));
    for (const auto& item : std::vector<std::pair<const char*,int>>{
        // Two creature destinations the Triple provider keeps with Triad out and no Emrakul left
        // (MTG_TRIPLE_WORLDLY_ELDRAZI offers the other big threats).
        {"Forest",11},{"Kozilek, Butcher of Truth",12},{"Terastodon",13}})
    { state.players[0].library.push_back(TriadCard(item.first,item.second)); }
    state.players[1].library.push_back(TriadCard("Forest",100011));
    state.players[1].library.push_back(TriadCard("Forest",100012));
    // Use the production deck stamp: an unstamped state conservatively claims
    // dredge, which opens a legacy fan and correctly disables the native fold.
    Decklist deck;
    for (const auto* name : {"Triple Triad", "Snow-Covered Forest", "Snow-Covered Forest", "Snow-Covered Island",
                             "Worldly Tutor", "Forest", "Arbor Elf", "Terastodon"})
    { deck.mainboard.push_back(CardDatabase::Instance().Lookup(name)->card); }
    GoldFishRunner::StampDeckTraits(state,deck);
    REQUIRE_FALSE(static_cast<bool>(state.deck_has_dredge));
    REQUIRE(state.triad_rules_observable);
    return state;
}
using ExactBoundarySet = std::unordered_map<std::uint64_t,std::vector<const GameState*>>;
bool ContainsExactBoundary(const ExactBoundarySet& boards,const GameState& needle)
{
    const auto found = boards.find(boardid::BoardHash(needle));
    return found != boards.end() && std::any_of(found->second.begin(),found->second.end(),[&](const auto* board)
    { return boardid::BoardsEqual(*board,needle); });
}
ExactBoundarySet UniqueBoundaries(const std::vector<GameState>& boards)
{
    ExactBoundarySet out;
    for (const auto& board : boards)
    { if (!ContainsExactBoundary(out,board)) { out[boardid::BoardHash(board)].push_back(&board); } }
    return out;
}
void CheckSameBoundarySet(const std::vector<GameState>& a,const std::vector<GameState>& b)
{
    REQUIRE_FALSE(a.empty()); REQUIRE_FALSE(b.empty());
    const auto ua = UniqueBoundaries(a), ub = UniqueBoundaries(b);
    for (const auto& [hash,bucket] : ua)
    { for (const auto* board : bucket) { CHECK(ContainsExactBoundary(ub,*board)); } }
    for (const auto& [hash,bucket] : ub)
    { for (const auto* board : bucket) { CHECK(ContainsExactBoundary(ua,*board)); } }
}
}

TEST_CASE("native boundary priority: exact offers fold commuting prefixes without losing outcomes")
{
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    const auto initial = CommutingNativeBoundary();
    TurnSolver::ClearPerGameCaches();
    int old_crossings = 0, old_folds = 0, new_crossings = 0, new_folds = 0;
    const auto old = NativePriorityBoundaryOutcomesForTest(initial,false,&old_crossings,&old_folds,nullptr);
    std::vector<UpkeepResponseScriptRef> scripts;
    const auto folded = NativePriorityBoundaryOutcomesForTest(initial,true,&new_crossings,&new_folds,&scripts);
    CheckSameBoundarySet(old,folded);
    CHECK(old_folds == 0); CHECK(new_folds > 0); CHECK(new_crossings < old_crossings);
    REQUIRE(scripts.size() == folded.size());
    std::set<int> exiled;
    for (std::size_t i = 0; i != folded.size(); ++i)
    {
        for (const auto& card : folded[i].exile)
        { if (card.m_number < 100000) { exiled.insert(card.m_number); } }
        auto replay = initial;
        replay.scripted_upkeep_responses = scripts[i]; replay.upkeep_response_cursor = 0;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(replay));
        replay.scripted_upkeep_responses = {}; replay.upkeep_response_cursor = 0;
        CHECK(boardid::BoardsEqual(replay,folded[i]));
    }
    // A response tutor must retain both creature destinations, beside the
    // no-tutor route. No set comparison is allowed to collapse physical targets.
    CHECK(exiled.contains(11)); CHECK(exiled.contains(12)); CHECK(exiled.contains(13));
}

TEST_CASE("native boundary priority: the window fold walks boards, not orderings, inside a nested apply too")
{
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    auto initial = CommutingNativeBoundary();
    // Two more independent sources: every added source multiplies the orderings but only doubles the boards.
    initial.battlefield.push_back(UpkeepPermanent("Snow-Covered Forest",24));
    for (const bool nested : {false,true})
    {
        CAPTURE(nested);
        TurnSolver::ClearPerGameCaches();
        int old_crossings = 0, old_folds = 0, new_crossings = 0, new_folds = 0;
        const auto old = NativePriorityBoundaryOutcomesForTest(initial,false,&old_crossings,&old_folds,nullptr,nullptr,nested);
        const auto folded = NativePriorityBoundaryOutcomesForTest(initial,true,&new_crossings,&new_folds,nullptr,nullptr,nested);
        CheckSameBoundarySet(old,folded);
        CHECK(old_folds == 0); CHECK(new_folds > 0);
        // Each board is completed once: no outcome is produced twice.
        std::size_t distinct = 0;
        for (const auto& [hash,bucket] : UniqueBoundaries(folded)) { distinct += bucket.size(); }
        CHECK(distinct == folded.size()); CHECK(old.size() > folded.size());
        CHECK(new_crossings * 2 < old_crossings);
        MESSAGE("crossings ",old_crossings," -> ",new_crossings,", outcomes ",old.size()," -> ",folded.size());
    }
}

TEST_CASE("native combat continuation: incomplete boundary prefixes bill finite budgets and preserve unlimited search")
{
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    const auto initial = CommutingNativeBoundary();
    TurnSolver::ClearPerGameCaches();
    const auto unbudgeted = NativeCombatContinuationScoreForTest(initial,nullptr);
    CHECK(unbudgeted.first == initial.turn_number + 1); CHECK_FALSE(unbudgeted.second);
    TurnSolver::ClearPerGameCaches();
    SearchBudget unlimited(0);
    CHECK(NativeCombatContinuationScoreForTest(initial,&unlimited) == unbudgeted);
    CHECK(unlimited.Used() == 0);

    TurnSolver::ClearPerGameCaches();
    SearchBudget tiny(1);
    const auto binds = budgetbind::t_binds;
    const auto cut = NativeCombatContinuationScoreForTest(initial,&tiny);
    CHECK(cut.second); CHECK(tiny.Used() == 1); CHECK(budgetbind::t_binds > binds);
    CHECK(cut.first == initial.turn_number + 1);
    // The mandatory shallow comparison suspends the soft limit, while its
    // inherited hard ceiling must still unwind these otherwise unbilled nodes.
    TurnSolver::ClearPerGameCaches();
    SearchBudget hard(1); hard.SetOverrunLimit(2);
    {
        SearchBudget::ShallowPassCompletionScope shallow(&hard,true);
        const auto hard_cut = NativeCombatContinuationScoreForTest(initial,&hard);
        CHECK(hard_cut.second); CHECK(hard.Used() == 2); CHECK(hard.Overrun());
    }
    CHECK_FALSE(hard.SoftLimitSuspended()); CHECK(hard.OverrunLimit() == 2);
    // No hard ceiling armed: the spent budget stops the fan once it holds a completed crossing (its all-pass line), so
    // the candidate is scored; every prefix also reaches the priced meter. A budget that covers the walk does not stop it.
    {
        TurnSolver::ClearPerGameCaches();
        SearchBudget spent(1), ample(1'000'000);
        SearchBudget::ShallowPassCompletionScope first(&spent,true), second(&ample,true);
        const auto priced = workctr::t_n[workctr::kDeadCross];
        const auto stopped = NativeCombatContinuationScoreForTest(initial,&spent);
        CHECK(stopped.second); CHECK(stopped.first == unbudgeted.first);
        CHECK(workctr::t_n[workctr::kDeadCross] - priced >= spent.Used());
        TurnSolver::ClearPerGameCaches();
        CHECK(NativeCombatContinuationScoreForTest(initial,&ample) == unbudgeted);
        CHECK(ample.Used() > spent.Used());
    }
    CHECK(initial.phase == Phase::PostCombatMain); CHECK(initial.stack.empty());
    CHECK_FALSE(initial.scripted_upkeep_responses);
}

TEST_CASE("native boundary priority: an inherited legacy probe disables the identity fold")
{
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    const auto initial = CommutingNativeBoundary();
    int old_crossings = 0, old_folds = 0, new_crossings = 0, new_folds = 0;
    DothProbeScope outer;
    const auto old = NativePriorityBoundaryOutcomesForTest(initial,false,&old_crossings,&old_folds,nullptr);
    const auto folded = NativePriorityBoundaryOutcomesForTest(initial,true,&new_crossings,&new_folds,nullptr);
    CheckSameBoundarySet(old,folded);
    CHECK(old_crossings == new_crossings); CHECK(old_folds == 0); CHECK(new_folds == 0);
    CHECK(outer.Read().on); CHECK(outer.Read().n == 0);
}

TEST_CASE("native boundary priority: a live Horn axis retains its independent receipts")
{
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    auto initial = CommutingNativeBoundary();
    auto horn = UpkeepPermanent("Herald's Horn",42);
    horn.chosen_subtype_id = SubtypeRegistry::Instance().Id("Elf");
    initial.battlefield.push_back(std::move(horn));
    int old_crossings = 0, old_folds = 0, new_crossings = 0, new_folds = 0;
    int old_axes = 0, new_axes = 0;
    const auto old = NativePriorityBoundaryOutcomesForTest(initial,false,&old_crossings,&old_folds,nullptr,&old_axes);
    const auto folded = NativePriorityBoundaryOutcomesForTest(initial,true,&new_crossings,&new_folds,nullptr,&new_axes);
    CheckSameBoundarySet(old,folded);
    CHECK((old_axes & 2) != 0); CHECK(old_axes == new_axes);
    CHECK(old_crossings == new_crossings); CHECK(old_folds == 0); CHECK(new_folds == 0);
}

TEST_CASE("native boundary priority: an outer line hold disables the identity fold")
{
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    const auto initial = CommutingNativeBoundary();
    int old_crossings = 0, old_folds = 0, new_crossings = 0, new_folds = 0;
    const auto run = [&](bool fold, int* crossings, int* folds)
    {
        ManaCost reserve; reserve.blue = 1;
        LineUnpaidCostScope outer(reserve);
        return NativePriorityBoundaryOutcomesForTest(initial,fold,crossings,folds,nullptr);
    };
    const auto old = run(false,&old_crossings,&old_folds);
    const auto folded = run(true,&new_crossings,&new_folds);
    CheckSameBoundarySet(old,folded);
    CHECK(old_crossings == new_crossings); CHECK(old_folds == 0); CHECK(new_folds == 0);
}

TEST_CASE("native mana preparation: flexible base keeps fixed Sprawl and Overgrowth output")
{
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("Breeding Pool",1));
    auto sprawl = UpkeepPermanent("Utopia Sprawl",2);
    sprawl.aura_attached_to = 1; sprawl.chosen_color = static_cast<int>(Color::White);
    s.battlefield.push_back(sprawl);
    auto growth = UpkeepPermanent("Overgrowth",3); growth.aura_attached_to = 1;
    s.battlefield.push_back(growth);
    REQUIRE(CanBankNativePreparationLand(s,1));
    REQUIRE(BankNativePreparationLand(s,1));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.white == 1); CHECK(s.floating_mana.green == 2);
    CHECK(s.floating_mana.wild == 1); CHECK(s.floating_mana.Total() == 4);
    WildTrueRec units; REQUIRE(PrepayWildTrueLoad(s,0,units));
    REQUIRE(units.n == 1);
    CHECK(units.m[0] == ((1u << static_cast<unsigned>(Color::Blue)) | (1u << static_cast<unsigned>(Color::Green))));
    const auto before = s;
    ManaCost bad; bad.red = 1; bad.generic = 3;
    CHECK_FALSE(PayCostFromFloat(s,bad));
    CHECK(boardid::BoardsEqual(before,s));
    ManaCost good; good.blue = 1; good.white = 1; good.green = 2;
    CHECK(PayCostFromFloat(s,good)); CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("native mana preparation: generic reassignment cannot borrow a later activation")
{
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("Breeding Pool",1));
    s.battlefield.push_back(UpkeepPermanent("Temple Garden",2));
    REQUIRE(BankNativePreparationLand(s,1));
    ManaCost generic; generic.generic = 1;
    REQUIRE(PayCostFromFloat(s,generic));
    REQUIRE(BankNativePreparationLand(s,2));
    const auto before = s;
    ManaCost blue; blue.blue = 1;
    CHECK_FALSE(PayCostFromFloat(s,blue));
    CHECK(boardid::BoardsEqual(before,s));
    ManaCost white; white.white = 1;
    CHECK(PayCostFromFloat(s,white));
}

TEST_CASE("native mana preparation: automatic pass banks once while explicit pass and mana faces stay human")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState initial; initial.triad_rules_observable = true; initial.phase = Phase::PreCombatMain;
    initial.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
    initial.battlefield.push_back(UpkeepPermanent("Temple Garden",2));
    auto growth = UpkeepPermanent("Wild Growth",3); growth.aura_attached_to = 2;
    initial.battlefield.push_back(growth);
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto acts = GameEngine::UpkeepActivationOptions(initial);
    const auto untap = std::find_if(acts.begin(),acts.end(),[](const Action& a)
    { return a.sac_source_id == 1 && a.sac_victim_id == 2; });
    REQUIRE(untap != acts.end()); REQUIRE(game.ActivateUpkeepResponse(initial,*untap));
    const auto raw = CollectUpkeepResponses(initial);
    const auto automatic = CollectUpkeepResponses(initial,UpkeepResponseScript::Control::PaymentOwned);
    CHECK(std::count_if(raw.begin(),raw.end(),[](const auto& c)
        { return c.kind == UpkeepResponseChoice::Kind::Mana && c.mana.num == 2; }) == 2);
    CHECK(std::none_of(automatic.begin(),automatic.end(),[](const auto& c)
        { return c.kind == UpkeepResponseChoice::Kind::Mana; }));
    const auto pass = std::find_if(automatic.begin(),automatic.end(),[](const auto& c)
        { return c.kind == UpkeepResponseChoice::Kind::Pass; });
    REQUIRE(pass != automatic.end());
    UpkeepResponseScript explicit_script{{*pass}}, owned = explicit_script;
    owned.control = UpkeepResponseScript::Control::PaymentOwned;
    CHECK_FALSE(UpkeepResponseScriptsEqual(explicit_script,owned));
    CHECK(UpkeepResponseScriptKeyOf(explicit_script) != UpkeepResponseScriptKeyOf(owned));
    auto human = initial, engine = initial, replay = initial;
    REQUIRE(ApplyUpkeepResponsePrefix(human,game,explicit_script) == UpkeepResponseResult::NeedChoice);
    CHECK(human.floating_mana.Total() == 0); CHECK_FALSE(human.battlefield[1].tapped);
    REQUIRE(ApplyUpkeepResponsePrefix(engine,game,owned) == UpkeepResponseResult::NeedChoice);
    CHECK(engine.floating_mana.Total() == 2); CHECK_FALSE(engine.battlefield[1].tapped);
    REQUIRE(ApplyUpkeepResponsePrefix(replay,game,owned) == UpkeepResponseResult::NeedChoice);
    CHECK(boardid::BoardsEqual(engine,replay));
    REQUIRE(BankNativePreparationLand(engine,2));
    ManaCost bill; bill.white = 2; bill.green = 2;
    CHECK(PayCostFromFloat(engine,bill)); CHECK(engine.battlefield[0].tapped);
    CHECK(GameEngine::UpkeepActivationOptions(engine).empty());
}

TEST_CASE("native mana preparation: the executor preserves payment ownership for a current choice and full replay")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    for (const bool pre : {true,false})
    {
        GameState initial; initial.triad_rules_observable = true; initial.turn_number = 2;
        initial.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        initial.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
        initial.battlefield.push_back(UpkeepPermanent("Temple Garden",2));
        auto growth = UpkeepPermanent("Wild Growth",3); growth.aura_attached_to = 2;
        initial.battlefield.push_back(growth);
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        const auto acts = GameEngine::UpkeepActivationOptions(initial);
        const auto untap = std::find_if(acts.begin(),acts.end(),[](const Action& a)
        { return a.sac_source_id == 1 && a.sac_victim_id == 2; });
        REQUIRE(untap != acts.end()); REQUIRE(game.ActivateUpkeepResponse(initial,*untap));
        auto script = std::make_shared<UpkeepResponseScript>();
        script->control = UpkeepResponseScript::Control::PaymentOwned;
        const auto first = CollectUpkeepResponses(initial,script->control);
        REQUIRE_FALSE(first.empty()); REQUIRE(first[0].kind == UpkeepResponseChoice::Kind::Pass);
        script->choices.push_back(first[0]);
        auto expected = initial;
        REQUIRE(ApplyUpkeepResponsePrefix(expected,game,*script) == UpkeepResponseResult::NeedChoice);
        REQUIRE(expected.floating_mana.Total() == 2);
        const auto terminal = CollectUpkeepResponses(expected,script->control);
        REQUIRE_FALSE(terminal.empty()); REQUIRE(terminal[0].kind == UpkeepResponseChoice::Kind::Pass);
        script->choices.push_back(terminal[0]);
        TurnSolver::Plan plan; plan.main_preparation = std::shared_ptr<const UpkeepResponseScript>(script);
        auto current = initial, complete = initial;
        REQUIRE(TurnSolver::ApplyMainPreparation(current,plan,pre,true));
        REQUIRE(TurnSolver::ApplyMainPreparation(complete,plan,pre,false));
        CHECK(boardid::BoardsEqual(expected,current));
        CHECK(boardid::BoardsEqual(expected,complete));
        CHECK(current.battlefield[0].tapped); CHECK_FALSE(current.battlefield[1].tapped);
        for (const int depth : {0,1})
        {
            AIEngine real_ai(MulliganProfile::DefaultProfile(),depth,20);
            auto actual = initial;
            if (!pre) { real_ai.SetSearchPostCombat(true); actual.uses_second_main = true; }
            MtgTestSeam::CommitPhasePlan(real_ai,plan,pre);
            real_ai.TakeTurn(actual,pre,ResolvePreparationStack);
            CHECK(actual.floating_mana == expected.floating_mana);
            CHECK(actual.prepay_wild_true == expected.prepay_wild_true);
            CHECK(actual.battlefield[0].tapped); CHECK_FALSE(actual.battlefield[1].tapped);
            CHECK(actual.stack.empty());
        }
        auto human = initial;
        auto explicit_script = std::make_shared<UpkeepResponseScript>(*script);
        explicit_script->control = UpkeepResponseScript::Control::Explicit;
        plan.main_preparation = std::shared_ptr<const UpkeepResponseScript>(explicit_script);
        REQUIRE(TurnSolver::ApplyMainPreparation(human,plan,pre,true));
        CHECK(human.floating_mana.Total() == 0); CHECK_FALSE(human.battlefield[1].tapped);
    }
}

TEST_CASE("native mana preparation: an untap whose Forest target changed does not bank before fizzling")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
    s.battlefield.push_back(UpkeepPermanent("Temple Garden",2));
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto acts = GameEngine::UpkeepActivationOptions(s);
    const auto untap = std::find_if(acts.begin(),acts.end(),[](const Action& a)
    { return a.sac_source_id == 1 && a.sac_victim_id == 2; });
    REQUIRE(untap != acts.end()); REQUIRE(game.ActivateUpkeepResponse(s,*untap));
    s.battlefield[1] = UpkeepPermanent("Sacred Foundry",2);
    const auto menu = CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
    const auto pass = std::find_if(menu.begin(),menu.end(),[](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::Pass; });
    REQUIRE(pass != menu.end());
    UpkeepResponseScript script{{*pass}}; script.control = UpkeepResponseScript::Control::PaymentOwned;
    REQUIRE(ApplyUpkeepResponsePrefix(s,game,script) == UpkeepResponseResult::NeedChoice);
    CHECK(s.floating_mana.Total() == 0); CHECK_FALSE(s.battlefield[1].tapped); CHECK(s.stack.empty());
}

TEST_CASE("native mana preparation: all sixteen native flexible activations pack and pay exactly")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    const char* lands[] = {"Temple Garden","Breeding Pool","Breeding Pool","Stomping Ground",
        "Stomping Ground","Stomping Ground","Sacred Foundry","Jetmir's Garden"};
    for (int i = 0; i < 8; ++i) { s.battlefield.push_back(UpkeepPermanent(lands[i],10+i)); }
    for (int i = 0; i < 8; ++i)
    { s.battlefield.push_back(UpkeepPermanent(i < 4 ? "Arbor Elf" : "Voyaging Satyr",30+i)); }
    auto growth = UpkeepPermanent("Overgrowth",50); growth.aura_attached_to = 13;
    s.battlefield.push_back(growth);
    for (int i = 0; i < 8; ++i) { REQUIRE(BankNativePreparationLand(s,10+i)); }
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    for (int i = 0; i < 8; ++i)
    {
        const auto acts = GameEngine::UpkeepActivationOptions(s);
        const auto untap = std::find_if(acts.begin(),acts.end(),[&](const Action& a)
        { return a.sac_source_id == 30+i && a.sac_victim_id == 13; });
        REQUIRE(untap != acts.end()); REQUIRE(game.ActivateUpkeepResponse(s,*untap));
        const auto menu = CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
        const auto pass = std::find_if(menu.begin(),menu.end(),[](const auto& c)
        { return c.kind == UpkeepResponseChoice::Kind::Pass; });
        REQUIRE(pass != menu.end());
        UpkeepResponseScript script{{*pass}}; script.control = UpkeepResponseScript::Control::PaymentOwned;
        REQUIRE(ApplyUpkeepResponsePrefix(s,game,script) == UpkeepResponseResult::NeedChoice);
        REQUIRE(BankNativePreparationLand(s,13));
    }
    WildTrueRec units; REQUIRE(PrepayWildTrueLoad(s,0,units));
    CHECK(units.n == 16); CHECK(s.floating_mana.Total() == 34);
    const auto before = s;
    ManaCost bad; bad.black = 1; bad.generic = 33;
    CHECK_FALSE(PayCostFromFloat(s,bad)); CHECK(boardid::BoardsEqual(before,s));
    ManaCost bill; bill.white = 1; bill.green = 33;
    CHECK(PayCostFromFloat(s,bill)); CHECK(s.floating_mana.Total() == 0);
    CHECK(GameEngine::UpkeepActivationOptions(s).empty());
}

TEST_CASE("native mana preparation: a larger green bank cannot prune a smaller blue-capable endpoint")
{
    LiteralUntapModel literal; // the human-play literal untap machinery under test
    HumanPlaySuppress autonomous; PrioritySearchScope searched;
    for (const bool pre : {true,false})
    {
        GameState initial; initial.triad_rules_observable = true; initial.turn_number = 2;
        initial.phase = pre ? Phase::PreCombatMain : Phase::PostCombatMain;
        initial.battlefield.push_back(UpkeepPermanent("Arbor Elf",1));
        initial.battlefield.push_back(UpkeepPermanent("Temple Garden",2));
        initial.battlefield.push_back(UpkeepPermanent("Breeding Pool",3));
        auto growth = UpkeepPermanent("Overgrowth",4); growth.aura_attached_to = 2;
        initial.battlefield.push_back(growth);
        const auto plans = TurnSolver::EnumerateMainPreparationForTest(initial,pre,nullptr);
        bool blue_endpoint = false, green_endpoint = false;
        for (const auto& plan : plans)
        {
            if (!plan.main_preparation) { continue; }
            GameState replay = initial;
            REQUIRE(TurnSolver::ApplyMainPreparation(replay,plan,pre));
            if (!replay.battlefield[0].tapped || replay.battlefield[1].tapped
                || replay.battlefield[2].tapped || !replay.stack.empty()) { continue; }
            WildTrueRec units; PrepayWildTrueLoad(replay,0,units);
            if (units.n != 1) { continue; }
            const unsigned gu = (1u << static_cast<unsigned>(Color::Green))
                | (1u << static_cast<unsigned>(Color::Blue));
            const unsigned gw = (1u << static_cast<unsigned>(Color::Green))
                | (1u << static_cast<unsigned>(Color::White));
            if (units.m[0] == gu && replay.floating_mana.Total() == 1)
            { ManaCost blue; blue.blue = 1; CHECK(PayCostFromFloat(replay,blue)); blue_endpoint = true; }
            if (units.m[0] == gw && replay.floating_mana.Total() == 3)
            { ManaCost blue; blue.blue = 1; CHECK_FALSE(PayCostFromFloat(replay,blue)); green_endpoint = true; }
        }
        CHECK(blue_endpoint); CHECK(green_endpoint);
    }
}

TEST_CASE("native mana preparation: doomed duals retain their old fixed Aura output and victim order")
{
    HumanPlaySuppress autonomous;
    struct TwoVictims : GenericProvider
    { int EtbDestroyK(const GameState&,int,const CardDefinition&) const override { return 2; } } provider;
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::TERA_DRAIN_DOOMED] = 1;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain; s.m_provider = &provider;
    s.battlefield.push_back(UpkeepPermanent("Temple Garden",1));
    s.battlefield.push_back(UpkeepPermanent("Sacred Foundry",2));
    auto growth = UpkeepPermanent("Overgrowth",3); growth.aura_attached_to = 1;
    s.battlefield.push_back(growth);
    s.battlefield.push_back(UpkeepPermanent("Terastodon",4));
    FireOwnEtbTriggers(s,0,3,std::string(),kEtbKxHeuristic);
    REQUIRE(s.players[0].graveyard.size() >= 2);
    CHECK(s.players[0].graveyard[0].m_number == 1);
    CHECK(s.players[0].graveyard[1].m_number == 2);
    CHECK(std::none_of(s.battlefield.begin(),s.battlefield.end(),[](const Permanent& p)
    { return p.card.m_number == 1 || p.card.m_number == 2; }));
    CHECK(s.floating_mana.Total() == 4); CHECK(s.floating_mana.green == 2);
    ManaCost bill; bill.white = 1; bill.red = 1; bill.green = 2;
    CHECK(PayCostFromFloat(s,bill)); CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("native mana preparation: unsafe or coupled tap recipes remain explicit and refuse atomically")
{
    HumanPlaySuppress autonomous;
    for (const char* land : {"Ancient Tomb","Cascade Bluffs","Snow-Covered Forest"})
    {
        CAPTURE(land);
        GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
        s.battlefield.push_back(UpkeepPermanent(land,1));
        const auto before = s;
        CHECK_FALSE(CanBankNativePreparationLand(s,1));
        CHECK_FALSE(BankNativePreparationLand(s,1));
        CHECK(boardid::BoardsEqual(before,s));
    }
}

TEST_CASE("native mana preparation: an any-colour land Aura's extra unit banks as one more any-colour unit")
{
    // These pin MTG_TRIAD_PREP_LAND_PAYER's ON behaviour (the default); the =0 A/B arm keeps the old refusals.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    // Fertile Ground: "Whenever enchanted land is tapped for mana, its controller adds an additional one mana of
    // any color." The colour is chosen independently of the host's face, so it is mana allocation (a `wild` unit
    // the payer spends), not a searched branch. Measured: a Triad Jetmir's Garden under two Fertile Grounds was
    // the residual searched Mana rows of the Triple Triad smoke.
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain; s.deck_has_land_aura = true;
    s.battlefield.push_back(UpkeepPermanent("Temple Garden",1));
    auto aura = UpkeepPermanent("Fertile Ground",2); aura.aura_attached_to = 1;
    s.battlefield.push_back(aura);
    auto growth = UpkeepPermanent("Wild Growth",3); growth.aura_attached_to = 1;
    s.battlefield.push_back(growth);
    CHECK(CanBankNativePreparationLand(s,1));
    const auto menu = CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
    CHECK(std::none_of(menu.begin(),menu.end(),[](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::Mana && c.mana.num == 1; }));
    REQUIRE(BankNativePreparationLand(s,1));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.Total() == 3); CHECK(s.floating_mana.green == 1); CHECK(s.floating_mana.wild == 2);
    GameState blue_red = s;
    ManaCost ur; ur.blue = 1; ur.green = 1; ur.generic = 1;   // the Aura's unit pays {U}; the host's G/W unit pays {1}
    CHECK(PayCostFromFloat(blue_red,ur)); CHECK(blue_red.floating_mana.Total() == 0);
    ManaCost uu; uu.blue = 2; uu.green = 1;   // only ONE unit can be blue: the host's unit is G/W
    CHECK_FALSE(PayCostFromFloat(s,uu));
}

namespace
{
bool PreparationMenuTaps(const GameState& s, int number)
{
    const auto menu = CollectUpkeepResponses(s,UpkeepResponseScript::Control::PaymentOwned);
    return std::any_of(menu.begin(),menu.end(),[&](const auto& c)
    { return c.kind == UpkeepResponseChoice::Kind::Mana && c.mana.num == number; });
}
}

TEST_CASE("native mana preparation: an Aura'd Forest is payer-owned and pays the colour only its Aura makes")
{
    // Forest + Utopia Sprawl (red): {T}: {G}, plus the Aura's {R}. The preparation menu offers no tap of it (its
    // mana is the payer's), and the payer still reaches the Aura's red from the untapped land: {R}{G} pays, a
    // second {R} does not, and the host ends tapped with no mana left over.
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain; s.deck_has_land_aura = true;
    s.battlefield.push_back(UpkeepPermanent("Forest",1));
    auto sprawl = UpkeepPermanent("Utopia Sprawl",2);
    sprawl.aura_attached_to = 1; sprawl.chosen_color = static_cast<int>(Color::Red);
    s.battlefield.push_back(sprawl);
    CHECK(CanBankNativePreparationLand(s,1));
    CHECK(NativePreparationLandPayerOwned(s,1));
    CHECK_FALSE(PreparationMenuTaps(s,1));
    GameState red_green = s;
    ManaCost rg; rg.red = 1; rg.green = 1;
    CHECK(TapForCostShared(red_green, rg, /*for_creature=*/false, nullptr, true));
    CHECK(red_green.battlefield[0].tapped);
    CHECK(red_green.floating_mana.Total() == 0);
    GameState two_red = s;
    ManaCost rr; rr.red = 2;
    CHECK_FALSE(TapForCostShared(two_red, rr, false, nullptr, true));
    GameState just_red = s;
    ManaCost r; r.red = 1;
    CHECK(TapForCostShared(just_red, r, false, nullptr, true));
    CHECK(just_red.battlefield[0].tapped);
}

TEST_CASE("native mana preparation: an OPPOSING filter or Omnath does not make our lands searched taps")
{
    // These pin MTG_TRIAD_PREP_LAND_PAYER's ON behaviour (the default); the =0 A/B arm keeps the old refusals.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    // A Triad opponent's Ferrous Lake once kept every one of our lands on the searched Mana menu. A filter is
    // fed from its controller's pool and Omnath reads its controller's unspent green; neither reads ours.
    HumanPlaySuppress autonomous;
    for (const char* reader : {"Ferrous Lake","Omnath, Locus of Mana"})
    {
        CAPTURE(reader);
        GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
        s.battlefield.push_back(UpkeepPermanent("Stomping Ground",1));
        auto theirs = UpkeepPermanent(reader,2); theirs.controller_index = theirs.owner_index = 1;
        s.battlefield.push_back(theirs);
        CHECK(CanBankNativePreparationLand(s,1));
        CHECK_FALSE(PreparationMenuTaps(s,1));
        s.battlefield[1].controller_index = s.battlefield[1].owner_index = 0;   // our own reader still counts
        CHECK_FALSE(CanBankNativePreparationLand(s,1));
        CHECK(PreparationMenuTaps(s,1));
    }
    // Manabarbs damages whoever taps, whoever controls it.
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("Forest",1));
    auto barbs = UpkeepPermanent("Manabarbs",2); barbs.controller_index = barbs.owner_index = 1;
    s.battlefield.push_back(barbs);
    CHECK_FALSE(CanBankNativePreparationLand(s,1));
    CHECK(PreparationMenuTaps(s,1));
}

TEST_CASE("native mana preparation: single-face multi-unit and colourless lands bank literally")
{
    // These pin MTG_TRIAD_PREP_LAND_PAYER's ON behaviour (the default); the =0 A/B arm keeps the old refusals.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("Myriad Landscape",1));
    REQUIRE(CanBankNativePreparationLand(s,1));
    CHECK_FALSE(PreparationMenuTaps(s,1));
    REQUIRE(BankNativePreparationLand(s,1));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.colorless == 1); CHECK(s.floating_mana.Total() == 1);
}

namespace
{
int OpposingSpirits(const GameState& s)
{
    return static_cast<int>(std::count_if(s.battlefield.begin(),s.battlefield.end(),[](const Permanent& p)
    { return p.controller_index == 1 && p.card.IsCreature(); }));
}
}

TEST_CASE("native mana preparation: Forbidden Orchard is a payer-owned any-colour land in the goldfish")
{
    // These pin MTG_TRIAD_PREP_LAND_PAYER's ON behaviour (the default); the =0 A/B arm keeps the old refusals.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    // USER 2026-12-18: "Yes, orchard should definitely not be searched in goldfishing where it is pure upside."
    // The goldfish opponent's Spirit costs us nothing, so the Orchard leaves the searched Mana menu (five colour
    // branches at every preparation point) and banks like any any-colour land. Its bank is the literal tap, so
    // the trigger still makes exactly one Spirit per tap.
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("Forbidden Orchard",1));
    CHECK(CanBankNativePreparationLand(s,1));
    CHECK(NativePreparationLandPayerOwned(s,1));
    CHECK_FALSE(PreparationMenuTaps(s,1));
    REQUIRE(OpposingSpirits(s) == 0);
    REQUIRE(BankNativePreparationLand(s,1));   // the literal untap pass: tap before the untap resolves
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.wild == 1); CHECK(s.floating_mana.Total() == 1);
    CHECK(OpposingSpirits(s) == 1);
    CHECK_FALSE(BankNativePreparationLand(s,1));   // tapped: nothing more to bank, no second Spirit
    CHECK(OpposingSpirits(s) == 1);
    ManaCost blue; blue.blue = 1;
    CHECK(PayCostFromFloat(s,blue)); CHECK(s.floating_mana.Total() == 0);
    CHECK(OpposingSpirits(s) == 1);   // spending the banked unit does not trigger again
}

TEST_CASE("native mana preparation: Terastodon drains a doomed Forbidden Orchard with its one Spirit")
{
    // These pin MTG_TRIAD_PREP_LAND_PAYER's ON behaviour (the default); the =0 A/B arm keeps the old refusals.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    HumanPlaySuppress autonomous;
    struct TwoVictims : GenericProvider
    { int EtbDestroyK(const GameState&,int,const CardDefinition&) const override { return 2; } } provider;
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::TERA_DRAIN_DOOMED] = 1;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain; s.m_provider = &provider;
    s.battlefield.push_back(UpkeepPermanent("Forbidden Orchard",1));
    s.battlefield.push_back(UpkeepPermanent("Forest",2));
    s.battlefield.push_back(UpkeepPermanent("Terastodon",3));
    FireOwnEtbTriggers(s,0,2,std::string(),kEtbKxHeuristic);
    CHECK(std::none_of(s.battlefield.begin(),s.battlefield.end(),[](const Permanent& p)
    { return p.card.m_number == 1 || p.card.m_number == 2; }));
    CHECK(s.floating_mana.Total() == 2); CHECK(s.floating_mana.wild == 1); CHECK(s.floating_mana.green == 1);
    CHECK(OpposingSpirits(s) == 1);
    ManaCost bill; bill.red = 1; bill.green = 1;
    CHECK(PayCostFromFloat(s,bill)); CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("native mana preparation: City of Brass is payer-owned unless an own destroy is pending")
{
    // Every tap of City of Brass deals 1 damage to us. The payer taps it (and takes the damage) when it spends the
    // mana, so an autonomous preparation tap only loses life -- except before Terastodon destroys it, where one
    // more mana for one life is a real choice the drain does not make: there the tap stays searched.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    s.battlefield.push_back(UpkeepPermanent("City of Brass",1));
    CHECK_FALSE(CanBankNativePreparationLand(s,1));   // never banked: the damage would be paid for unspent mana
    CHECK(NativePreparationLandPayerOwned(s,1));
    CHECK_FALSE(PreparationMenuTaps(s,1));
    {
        LiteralUntapModel literal;   // human play keeps every literal tap
        CHECK(PreparationMenuTaps(s,1));
    }
    GameState pending = s;
    StackEntry tera; tera.type = StackEntry::EntryType::Spell; tera.source = UpkeepPermanent("Terastodon",9).card;
    pending.stack.push_back(tera);
    CHECK(NativePreparationOwnDestroyPending(pending));
    CHECK_FALSE(NativePreparationLandPayerOwned(pending,1));
    CHECK(PreparationMenuTaps(pending,1));
    // The payer reaches every colour from it and takes the ping.
    const int life = s.players[0].life;
    ManaCost blue; blue.blue = 1;
    CHECK(TapForCostShared(s, blue, /*for_creature=*/false, nullptr, true));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.players[0].life == life - 1);
}

TEST_CASE("native mana preparation: counter-cost lands are payer-owned and banked only when doomed")
{
    // These pin MTG_TRIAD_PREP_LAND_PAYER's ON behaviour (the default); the =0 A/B arm keeps the old refusals.
    if (!TriadPrepLandPayerEnabled()) { MESSAGE("MTG_TRIAD_PREP_LAND_PAYER=0: skipped"); return; }
    // Vivid Creek: {T}: {U}; {T}, remove a charge counter: any colour. The payer pays that counter at its own
    // tap, so the autonomous preparation offers no searched tap. A SURVIVING land cannot be banked (the flexible
    // unit would have to defer the counter); a doomed one can, since its counters die with it.
    HumanPlaySuppress autonomous;
    GameState s; s.triad_rules_observable = true; s.phase = Phase::PreCombatMain;
    auto creek = UpkeepPermanent("Vivid Creek",1); creek.charge_counters = 2;
    s.battlefield.push_back(creek);
    CHECK_FALSE(CanBankNativePreparationLand(s,1));
    CHECK(NativePreparationLandPayerOwned(s,1));
    CHECK_FALSE(PreparationMenuTaps(s,1));
    {
        LiteralUntapModel literal;   // human play keeps every literal tap
        CHECK_FALSE(NativePreparationLandPayerOwned(s,1));
        CHECK(PreparationMenuTaps(s,1));
    }
    GameState live = s;
    CHECK_FALSE(BankNativePreparationLand(live,1));
    CHECK(boardid::BoardsEqual(live,s));
    GameState doomed = s;
    REQUIRE(BankNativePreparationLand(doomed,1,/*doomed=*/true));
    CHECK(doomed.battlefield[0].tapped);
    CHECK(doomed.floating_mana.wild == 1); CHECK(doomed.floating_mana.Total() == 1);
    ManaCost red; red.red = 1;
    CHECK(PayCostFromFloat(doomed,red));
    // Remote Farm: {T}, remove a depletion counter: {W}{W}.
    GameState farm; farm.triad_rules_observable = true; farm.phase = Phase::PreCombatMain;
    auto remote = UpkeepPermanent("Remote Farm",1); remote.counters.Add(Counter::Type::Depletion, 2);
    farm.battlefield.push_back(remote);
    CHECK_FALSE(CanBankNativePreparationLand(farm,1));
    CHECK(NativePreparationLandPayerOwned(farm,1));
    CHECK_FALSE(PreparationMenuTaps(farm,1));
    REQUIRE(BankNativePreparationLand(farm,1,/*doomed=*/true));
    CHECK(farm.floating_mana.white == 2); CHECK(farm.floating_mana.Total() == 2);
    CHECK(DepletionCountersOn(farm.battlefield[0]) == 1);
}


namespace
{
GameState LazyLandSearchBoard()
{
    GameState s;
    s.turn_number = 7;
    s.deck_has_land_search = true;
    s.deck_has_dredge = false;
    s.deck_has_turn_gods = false;
    s.deck_has_ondemand_sac = false;
    for (int i = 0; i < 10; ++i)
    {
        s.players[0].library.push_back(TriadCard("Forest", 200 + 2 * i));
        s.players[0].library.push_back(TriadCard("Mountain", 201 + 2 * i));
    }
    return s;
}
Action LazySearchCast(const char* name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = CardDatabase::Instance().Lookup(name);
    REQUIRE(a.def != nullptr);
    return a;
}
void CheckLazyLandSearchList(const GameState& s, bool pre, const std::vector<TurnSolver::Plan>& plans,
                            bool expect_lazy)
{
    const auto eager = TurnSolver::SubdecisionAxesForTest(s, pre, plans);
    std::size_t lazy_n = 0;
    const auto lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, pre, plans, lazy_n);
    REQUIRE(lazy.size() == eager.size());
    for (std::size_t i = 0; i < eager.size(); ++i)
    {
        CHECK_MESSAGE(lazy[i] == eager[i], "position ", i);
        CHECK_MESSAGE(lazy[i].land_to_play.capacity() == eager[i].land_to_play.capacity(), "land capacity at position ", i);
        CHECK_MESSAGE(lazy[i].fetch_target.capacity() == eager[i].fetch_target.capacity(), "fetch capacity at position ", i);
        CHECK_MESSAGE(lazy[i].land_face.capacity() == eager[i].land_face.capacity(), "face capacity at position ", i);
    }
    if (expect_lazy && EnvOn("MTG_PB_LAZY_LANDSEARCH", true)) { CHECK(lazy_n > 0); }
    CHECK(TurnSolver::LazySubdecisionStorageMatchesForTest(s, pre, plans));
}
}
TEST_CASE("Triad lazy land search: exact product boundary, additive order and preparation append")
{
    const GameState s = LazyLandSearchBoard();
    for (int casts : {0, 1, 2, 6, 7})
    {
        INFO("casts ", casts);
        TurnSolver::Plan p;
        p.land_decided = true;
        // Non-SSO land fields exercise the priced difference between a copied clone and
        // copy-assignment into a default prototype (which may grow a string's capacity).
        p.land_to_play = "Misty Rainforest";
        p.fetch_target = "Snow-Covered Forest";
        p.actions.assign(static_cast<std::size_t>(casts), LazySearchCast("Rampant Growth"));
        const auto eager = TurnSolver::SubdecisionAxesForTest(s, false, {p});
        std::size_t pinned = 0;
        for (const auto& q : eager) { pinned += !q.land_search_pins.empty(); }
        CHECK(pinned == static_cast<std::size_t>(casts == 7 ? 7 : (1 << casts) - 1));
        TurnSolver::Plan singleton = p;
        singleton.actions.resize(std::min<std::size_t>(1, singleton.actions.size()));
        CheckLazyLandSearchList(s, false, {singleton, p, singleton, p}, casts > 0);
    }
}
TEST_CASE("Triad lazy land search: activation order and optional Karoo pins survive the view")
{
    GameState s = LazyLandSearchBoard();
    s.players[0].library.push_back(TriadCard("Gruul Turf", 300));
    s.players[0].hand.push_back(TriadCard("Forest", 10));
    auto forest = UpkeepPermanent("Forest", 1); forest.tapped = true;
    auto mountain = UpkeepPermanent("Mountain", 2); mountain.tapped = true;
    s.battlefield = {forest, mountain, UpkeepPermanent("Evolving Wilds", 3)};
    for (int slot : {-1, 0, 1, -2})
    {
        INFO("slot ", slot);
        TurnSolver::Plan p;
        p.land_decided = true;
        p.land_search_act_slot = static_cast<std::int8_t>(slot);
        p.actions = {LazySearchCast("Primeval Titan")};
        Action crack;
        crack.kind = Action::Kind::ActivatePermAbility;
        crack.card_name = "Evolving Wilds";
        crack.ability_mode = Action::AbilityMode::SacLandSearch;
        crack.def = CardDatabase::Instance().Lookup("Evolving Wilds");
        p.actions.push_back(crack);
        CheckLazyLandSearchList(s, false, {p}, true);
    }
}
TEST_CASE("Triad lazy land search: Prophets champion retains the pin cross product")
{
    GameState s = LazyLandSearchBoard();
    s.deck_has_prophets = true;
    s.battlefield = {UpkeepPermanent("Rishadan Dockhand", 1), UpkeepPermanent("Tidal Warrior", 2)};
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions = {LazySearchCast("Rampant Growth"), LazySearchCast("Wanderwine Prophets")};
    const auto eager = TurnSolver::SubdecisionAxesForTest(s, false, {p});
    bool cross = false;
    for (const auto& q : eager) { cross |= !q.land_search_pins.empty() && !q.champion_pins.empty(); }
    REQUIRE(cross);
    CheckLazyLandSearchList(s, false, {p}, false);
}

namespace
{
// A board where Worldly Tutor's index-pin axis fans: four distinct creature names in the library.
GameState LazyTutorBoard()
{
    GameState s = LazyLandSearchBoard();
    s.deck_has_land_search = false;
    auto& lib = s.players[0].library;
    lib.insert(lib.begin(), TriadCard("Emrakul, the Aeons Torn", 301));
    lib.insert(lib.begin(), TriadCard("Voyaging Satyr", 302));
    lib.insert(lib.begin(), TriadCard("Arbor Elf", 303));
    lib.insert(lib.begin(), TriadCard("Terastodon", 304));
    return s;
}
std::size_t TutorVariants(const std::vector<TurnSolver::Plan>& plans)
{
    std::size_t n = 0;
    for (const auto& q : plans) { n += q.tutor_choice != -1; }
    return n;
}
}
TEST_CASE("Lazy tutor fan: the tutor-pin clones are fans from the axis on, and the list is the eager one")
{
    // MTG_PB_LAZY_TUTOR_FAN: the clones are never materialised (lazy_n counts them), and the lazy view equals
    // the eager list entry for entry, with the clones interleaved among plans a later axis appends.
    const GameState s = LazyTutorBoard();
    TurnSolver::Plan plain;
    plain.land_decided = true;
    TurnSolver::Plan tut = plain;
    tut.actions = {LazySearchCast("Worldly Tutor")};
    TurnSolver::Plan tut2 = tut;
    tut2.land_to_play = "Misty Rainforest";
    const std::vector<TurnSolver::Plan> plans{plain, tut, plain, tut2};
    for (bool pre : {true, false})
    {
        CAPTURE(pre);
        const auto eager = TurnSolver::SubdecisionAxesForTest(s, pre, plans);
        REQUIRE(TutorVariants(eager) >= 6);   // >= 3 further picks per tutor plan
        std::size_t lazy_n = 0;
        const auto lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, pre, plans, lazy_n);
        if (EnvOn("MTG_PB_LAZY_TUTOR_FAN", true)) { CHECK(lazy_n >= TutorVariants(eager)); }
        CheckLazyLandSearchList(s, pre, plans, false);
    }
}
TEST_CASE("Lazy tutor fan: an axis that clones tutor variants (the Ponder order fan) sees the eager list")
{
    // The Ponder axis's base-only filter does not skip a tutor variant, so the eager list holds the Ponder
    // clones of every tutor clone. Its barrier materialises the fans first: the cross product survives.
    const GameState s = LazyTutorBoard();
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions = {LazySearchCast("Worldly Tutor"), LazySearchCast("Ponder")};
    TurnSolver::Plan plain;
    plain.land_decided = true;
    const auto eager = TurnSolver::SubdecisionAxesForTest(s, true, {plain, p});
    bool cross = false;
    for (const auto& q : eager) { cross |= q.tutor_choice != -1 && q.ponder_choice >= 1; }
    REQUIRE(cross);
    CheckLazyLandSearchList(s, true, {plain, p}, false);
}

TEST_CASE("Triad lazy land search: ordered continuation selections preserve remaps, idle and cache prices")
{
    const GameState s = LazyLandSearchBoard();
    for (const bool pre : {true, false})
    {
        for (const int base : {-1, 0, 1, 999})
        {
            INFO("pre ", pre, " base ", base);
            TurnSolver::Plan idle; idle.land_decided = true;
            TurnSolver::Plan first;
            first.land_decided = true;
            first.land_to_play = "Snow-Covered Forest";
            first.fetch_target = "Snow-Covered Mountain";
            first.land_face = "Snow-Covered Forest";
            first.actions.assign(2, LazySearchCast("Rampant Growth"));
            first.value = 3; first.move_tier = -1; first.bp_base = base;
            TurnSolver::Plan second = first;
            second.actions.resize(1); second.value = 7; second.move_tier = 1;
            CheckLazyLandSearchList(s, pre, {idle, first, second}, true);
        }
    }
}

TEST_CASE("Triad tutor runs: final storage preserves entries, row offsets, ordering and prices")
{
    for (int variant = 0; variant < 4; ++variant)
    {
        INFO("variant ", variant);
        REQUIRE(TurnSolver::LazyTutorRunStorageMatchesForTest(variant));
    }
}

TEST_CASE("Triad tutor runs: completed preparation with no ready untapper stays compact")
{
    HumanPlaySuppress autonomous;
    GameState s;
    s.triad_rules_observable = true;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    s.battlefield = {UpkeepPermanent("Plains", 1), UpkeepPermanent("Forest", 2),
                     UpkeepPermanent("Arbor Elf", 3, true)};
    s.players[0].hand.push_back(TriadCard("Enlightened Tutor", 4));
    int number = 10;
    for (const char* name : {"Triple Triad", "Wild Growth", "Utopia Sprawl",
                             "Overgrowth", "One with the Multiverse"})
    { s.players[0].library.push_back(TriadCard(name, number++)); }
    // No live untapper, fetch, stack or miracle remains. This is a completed
    // endpoint, whose ordinary tail can still hold many tutor-target clones.
    const auto eager = TurnSolver::EnumerateMainPlans(s, true);
    auto lazy = TurnSolver::EnumerateMainPlansSeq(s, true);
    REQUIRE(lazy.size() == eager.size());
    REQUIRE(lazy.RealSize() < lazy.size());
    TurnSolver::Plan storage;
    for (std::size_t i = 0; i < eager.size(); ++i)
    { CHECK_MESSAGE(lazy.At(i, storage) == eager[i], "position ", i); }
}

TEST_CASE("Prepared action rows preserve contents, capacity prices, joins and ordering")
{
    for (int variant = 0; variant < 8; ++variant)   // 6: ETB-counter twins (MTG_PB_LAZY_ETBC_TWINS); 7: ...compacted early
    {
        CAPTURE(variant);
        REQUIRE(TurnSolver::LazyPreparedActionStorageMatchesForTest(variant));
    }
}

TEST_CASE("Land-search fans re-housed as prepared action rows preserve contents, prices, joins and ordering")
{
    for (int variant = 0; variant < 6; ++variant)
    {
        CAPTURE(variant);
        REQUIRE(TurnSolver::LazyLandSearchActionStorageMatchesForTest(variant));
    }
}

extern bool LazyInitialPreparationStorageMatchesForTest(const GameState&,bool);
TEST_CASE("Initial main preparation list uses exact compact rows in both host contracts")
{
    (void)TriadCard("Forest",1); // load card data before collecting the native priority menu
    GameState state;
    state.turn_number = 8;
    state.phase = Phase::PreCombatMain;
    state.triad_rules_observable = true;
    HumanPlaySuppress autonomous;
    CHECK(LazyInitialPreparationStorageMatchesForTest(state,true));
    CHECK(LazyInitialPreparationStorageMatchesForTest(state,false));
}

extern bool LazyPrototypeStorageMatchesForTest();
TEST_CASE("Segmented lazy prototypes retain vector cache prices and exact plan payloads")
{ CHECK(LazyPrototypeStorageMatchesForTest()); }

extern bool LazySharedPrototypeStorageMatchesForTest();
TEST_CASE("Shared preparation prototypes retain every slot, price and independent mutation")
{ CHECK(LazySharedPrototypeStorageMatchesForTest()); }

// ---- THE ETB-COUNTER TWIN'S INERTNESS TEST (MTG_ETBC_TWIN_INERT, TurnSolver.cpp EtbcTwinInertCtx) ----------------
namespace
{
// Triple Triad's turn-6 shape: a Triad-stolen Emiel the Blessed on our battlefield, so the optional ETB counter axis
// twins every base plan with an action.
GameState EtbcTwinBoard()
{
    GameState s = LazyLandSearchBoard();
    s.deck_has_land_search = false;
    s.deck_has_etb_counter_payer = true;
    s.active_player_index = 0;
    Permanent emiel;
    emiel.card = TriadCard("Emiel the Blessed", 400);
    emiel.controller_index = 0;
    emiel.owner_index = 0;
    s.battlefield.push_back(emiel);
    Permanent forest;
    forest.card = TriadCard("Forest", 401);
    forest.controller_index = 0;
    forest.owner_index = 0;
    s.battlefield.push_back(forest);
    return s;
}
TurnSolver::Plan EtbcPlan(std::initializer_list<const char*> casts, const char* land = nullptr)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    if (land != nullptr) { p.land_to_play = land; }
    for (const char* c : casts) { p.actions.push_back(LazySearchCast(c)); }
    return p;
}
std::vector<TurnSolver::Plan> EtbcAxes(const GameState& s, const std::vector<TurnSolver::Plan>& plans, int mode)
{
    TurnSolver::SetEtbcTwinInertForTest(mode);
    auto out = TurnSolver::SubdecisionAxesForTest(s, true, plans);
    TurnSolver::SetEtbcTwinInertForTest(-1);
    return out;
}
std::size_t EtbcTwins(const std::vector<TurnSolver::Plan>& plans)
{
    std::size_t n = 0;
    for (const auto& q : plans) { n += q.etbcounter_choice >= 0; }
    return n;
}
// The inert list must be the eager list with exactly the twins of `inert_bases` taken out, in the eager order.
void CheckEtbcList(const GameState& s, const std::vector<TurnSolver::Plan>& plans,
                   const std::vector<TurnSolver::Plan>& inert_bases)
{
    const auto eager = EtbcAxes(s, plans, 0);
    const auto inert = EtbcAxes(s, plans, 1);
    std::vector<TurnSolver::Plan> expect;
    std::size_t dropped = 0;
    for (const auto& q : eager)
    {
        if (q.etbcounter_choice >= 0)
        {
            TurnSolver::Plan base = q;
            base.etbcounter_choice = -1;
            if (std::find(inert_bases.begin(), inert_bases.end(), base) != inert_bases.end()) { ++dropped; continue; }
        }
        expect.push_back(q);
    }
    CHECK(dropped == inert_bases.size());
    REQUIRE(inert.size() == expect.size());
    for (std::size_t i = 0; i < expect.size(); ++i) { CAPTURE(i); CHECK(inert[i] == expect[i]); }
}
}
TEST_CASE("ETB-counter twin: no twin for a plan inside which no creature can enter; the rest is the eager list")
{
    const GameState s = EtbcTwinBoard();
    const auto aura = EtbcPlan({"Overgrowth"});
    const auto land_aura = EtbcPlan({"Wild Growth"}, "Forest");
    const auto top_tutor = EtbcPlan({"Enlightened Tutor"});
    const auto creature = EtbcPlan({"Arbor Elf"});
    const auto aura_then_creature = EtbcPlan({"Utopia Sprawl", "Voyaging Satyr"});
    const auto draw = EtbcPlan({"Ponder"});
    const std::vector<TurnSolver::Plan> plans{aura, creature, land_aura, draw, top_tutor, aura_then_creature};
    const auto eager = EtbcAxes(s, plans, 0);
    REQUIRE(EtbcTwins(eager) >= plans.size());   // the axis twins every base plan with an action
    CheckEtbcList(s, plans, {aura, land_aura, top_tutor});
    // A fetch target and a land drop are lands from the library: a creature land among them keeps the twin.
    auto fetch = EtbcPlan({"Overgrowth"}, "Misty Rainforest");
    fetch.fetch_target = "Forest";
    CheckEtbcList(s, {fetch, creature}, {fetch});
}
TEST_CASE("Hedron Crab under a provider with no target policy: no target axis, no abort (Triad steal)")
{
    // A Triad steal can put the opponent's Hedron Crab under the Triple Triad provider, which has no Hedron period.
    // The registry's fallback for period 0 is no axis (the trigger mills the opponent); it used to throw and abort
    // the whole run (held-out seed 2216129, 2026-12-19).
    GameState s = EtbcTwinBoard();
    s.deck_has_landfall = true;
    Permanent crab;
    crab.card = TriadCard("Hedron Crab", 402);
    crab.controller_index = 0;
    crab.owner_index = 0;
    s.battlefield.push_back(crab);
    const std::vector<TurnSolver::Plan> plans{EtbcPlan({}, "Forest"), EtbcPlan({"Arbor Elf"}, "Forest")};
    std::vector<TurnSolver::Plan> out;
    REQUIRE_NOTHROW(out = TurnSolver::SubdecisionAxesForTest(s, true, plans));
    for (const auto& q : out) { CHECK(q.landfall_target_choice < 0); }
}
TEST_CASE("ETB-counter twin: twins copied in place are the side-vector insert's list, capacities included")
{
    const GameState s = EtbcTwinBoard();
    std::vector<TurnSolver::Plan> plans{EtbcPlan({"Overgrowth"}), EtbcPlan({"Arbor Elf"}), EtbcPlan({"Wild Growth"}, "Forest"),
                                        EtbcPlan({"Ponder"}), EtbcPlan({"Utopia Sprawl", "Voyaging Satyr"})};
    for (std::size_t extra_cap : {std::size_t{0}, std::size_t{3}, std::size_t{40}})
    {
        CAPTURE(extra_cap);
        const auto run = [&](int inplace_mode, int inert)
        {
            std::vector<TurnSolver::Plan> in = plans;
            in.reserve(in.size() + extra_cap);   // moved in below, so the spare capacity reaches the axis
            TurnSolver::SetEtbcTwinInertForTest(inert);
            TurnSolver::SetEtbcTwinInplaceForTest(inplace_mode);
            auto out = TurnSolver::SubdecisionAxesForTest(s, true, std::move(in));
            TurnSolver::SetEtbcTwinInplaceForTest(-1);
            TurnSolver::SetEtbcTwinInertForTest(-1);
            return out;
        };
        for (int inert : {0, 1})
        {
            const auto side = run(0, inert);
            const auto inplace = run(1, inert);
            REQUIRE(EtbcTwins(side) > 0);
            REQUIRE(side.size() == inplace.size());
#if defined(__GLIBCXX__)
            // The in-place reserve reproduces libstdc++'s range-insert growth (size + max(size, n)); other standard
            // libraries grow differently (MSVC: 1.5x), so the list capacity matches only there. Capacity is memory,
            // never the list's contents or order, which the checks below pin on every platform.
            CHECK(side.capacity() == inplace.capacity());
#endif
            for (std::size_t i = 0; i < side.size(); ++i)
            {
                CAPTURE(i);
                CHECK(side[i] == inplace[i]);
                CHECK(side[i].actions.capacity() == inplace[i].actions.capacity());
            }
        }
    }
}
TEST_CASE("ETB-counter twin: an unreviewed source on the board, in a graveyard or in the library keeps every twin")
{
    (void)TriadCard("Forest", 1);   // load the card data before building the plans
    const auto aura = EtbcPlan({"Overgrowth"});
    const auto creature = EtbcPlan({"Arbor Elf"});
    {
        GameState s = EtbcTwinBoard();   // Bloodghast returns itself from the graveyard on a landfall
        s.players[0].graveyard.push_back(TriadCard("Bloodghast", 410));
        CheckEtbcList(s, {aura, creature}, {});
    }
    {
        GameState s = EtbcTwinBoard();   // a fetch could put Dryad Arbor, a creature land
        s.players[0].library.push_back(TriadCard("Dryad Arbor", 411));
        CheckEtbcList(s, {aura, creature}, {});
    }
    {
        GameState s = EtbcTwinBoard();   // a permanent without a definition (a token) is not proven inert
        Permanent tok;
        tok.card = TriadCard("Forest", 412);
        tok.card.Rename("Elephant Token Without Definition");
        tok.controller_index = 0;
        tok.owner_index = 0;
        tok.is_token = true;
        tok.def_absent = true;
        s.battlefield.push_back(tok);
        CheckEtbcList(s, {aura, creature}, {});
    }
    {
        GameState s = EtbcTwinBoard();   // an inert board with the drop rule off (=0) keeps every twin
        const auto eager = EtbcAxes(s, {aura, creature}, 0);
        CHECK(EtbcTwins(eager) == 2);
    }
}
TEST_CASE("ETB-counter twin: beside One with the Multiverse only a plan that leaves the library top alone is inert")
{
    GameState s = EtbcTwinBoard();
    Permanent owm;
    owm.card = TriadCard("One with the Multiverse", 420);
    owm.controller_index = 0;
    owm.owner_index = 0;
    s.battlefield.push_back(owm);
    const auto aura = EtbcPlan({"Overgrowth"});
    const auto top_tutor = EtbcPlan({"Enlightened Tutor"});   // changes the top: a creature there becomes castable
    const auto fetch_drop = EtbcPlan({"Wild Growth"}, "Misty Rainforest");
    const auto creature = EtbcPlan({"Arbor Elf"});
    CheckEtbcList(s, {aura, top_tutor, fetch_drop, creature}, {aura});
    // ...and a fetch of ours on the battlefield (the payment may crack it) keeps every twin.
    Permanent fetch;
    fetch.card = TriadCard("Misty Rainforest", 421);
    fetch.controller_index = 0;
    fetch.owner_index = 0;
    s.battlefield.push_back(fetch);
    CheckEtbcList(s, {aura, creature}, {});
}
