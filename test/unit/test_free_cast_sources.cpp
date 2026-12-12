#include <doctest/doctest.h>
#include "ai/ManaPayment.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "mtg_test_seam.h"
#include "core/UpkeepPriority.h"
#include "core/SpellEffects.h"
#include "core/CastAnnouncement.h"
#include "core/HeuristicDefaults.h"
#include "runner/GoldFishRunner.h"

namespace
{
const CardDefinition& FreeCastDef(const char* name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    return *def;
}
Permanent FreeCastPermanent(const char* name, int number)
{
    Permanent p;
    p.card = FreeCastDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    return p;
}
}

TEST_CASE("free cast source: additional mana precedes taxes and reductions")
{
    GameState s;
    const auto& tooth = FreeCastDef("Tooth and Nail");
    FreeCastAdditionalMana selected;
    CHECK(EffectiveFreeCastSpellCost(tooth, s, selected).ManaValue() == 0);
    selected.entwine = true;
    CHECK(EffectiveFreeCastSpellCost(tooth, s, selected).generic == 2);
    s.battlefield.push_back(FreeCastPermanent("Thalia, Guardian of Thraben", 51));
    CHECK(EffectiveFreeCastSpellCost(tooth, s, selected).generic == 3);
    s.battlefield.push_back(FreeCastPermanent("Ruby Medallion", 52));
    CHECK(EffectiveFreeCastSpellCost(tooth, s, selected).generic == 3); // green spell: Ruby does not reduce it
    selected.entwine = false;
    selected.splice_count = 1;
    const auto& ritual = FreeCastDef("Desperate Ritual");
    const ManaCost spliced = EffectiveFreeCastSpellCost(ritual, s, selected);
    CHECK(spliced.generic == 1); // splice {1}{R} + Thalia {1} - Ruby {1}
    CHECK(spliced.red == 1);
    selected.splice_count = 0;
    CHECK(EffectiveFreeCastSpellCost(ritual, s, selected).ManaValue() == 0);

    GameState kicked_state;
    const auto& migration = FreeCastDef("Saproling Migration");
    const auto* kicked = KickedFaceFor(migration, true, 0);
    REQUIRE(kicked != nullptr);
    CHECK(EffectiveFreeCastSpellCost(*kicked, kicked_state).generic == 4);
    const auto& zenith = FreeCastDef("Green Sun's Zenith");
    CHECK(EffectiveFreeCastSpellCost(zenith, kicked_state).ManaValue() == 0);
    CHECK_FALSE(EffectiveFreeCastSpellCost(zenith, kicked_state).has_x);
}

TEST_CASE("free cast source: reveal cost excludes only the exact physical self")
{
    GameState s;
    const auto& adept = FreeCastDef("Daring Buccaneer");
    Card self = adept.card;
    self.m_number = 7;
    s.players[0].hand.push_back(self);
    FreeCastAdditionalMana selected;
    selected.announced_number = 7;
    CHECK(EffectiveFreeCastSpellCost(adept, s, selected).generic == 2);
    Card other = self;
    other.m_number = 8;
    s.players[0].hand.push_back(other);
    CHECK(EffectiveFreeCastSpellCost(adept, s, selected).ManaValue() == 0);
    s.players[0].hand.erase(s.players[0].hand.begin()); // self is announced from top/exile
    CHECK(EffectiveFreeCastSpellCost(adept, s, selected).ManaValue() == 0);
}

TEST_CASE("free cast source: once use belongs to the original object through costs")
{
    GameState s;
    CardDefinition source = FreeCastDef("Platinum Emperion");
    source.params.free_hand_or_top_cast_once_own_turn = true;
    Permanent permanent;
    permanent.card = source.card;
    permanent.card.m_number = 51;
    permanent.card.m_def = &source;
    permanent.controller_index = permanent.owner_index = 0;
    s.battlefield.push_back(permanent);
    REQUIRE(FreeHandOrTopCastSourceIndex(s, 51) == 0);
    {
        FreeHandOrTopCastClaim failed(s, 51);
        CHECK(static_cast<bool>(s.battlefield.front().multiverse_free_cast_used));
        CHECK(FreeHandOrTopCastSourceIndex(s, 51) < 0);
    }
    CHECK_FALSE(static_cast<bool>(s.battlefield.front().multiverse_free_cast_used));
    {
        FreeHandOrTopCastClaim failed(s, 51);
        s.phased_out_permanents.push_back(s.battlefield.front());
        s.battlefield.clear();
    }
    REQUIRE(s.phased_out_permanents.size() == 1);
    CHECK_FALSE(static_cast<bool>(s.phased_out_permanents.front().multiverse_free_cast_used));
    s.battlefield.push_back(s.phased_out_permanents.front());
    s.phased_out_permanents.clear();
    {
        FreeHandOrTopCastClaim cast(s, 51);
        s.battlefield.clear(); // old object leaves while paying
        s.battlefield.push_back(permanent); // blink creates a fresh unused object
        cast.Commit();
    }
    CHECK_FALSE(static_cast<bool>(s.battlefield.front().multiverse_free_cast_used));
    {
        FreeHandOrTopCastClaim cast(s, 51);
        cast.Commit();
    }
    CHECK(static_cast<bool>(s.battlefield.front().multiverse_free_cast_used));
    {
        FreeHandOrTopCastClaim invalid(s, 51); // cannot release somebody else's use
    }
    CHECK(static_cast<bool>(s.battlefield.front().multiverse_free_cast_used));
}

TEST_CASE("free cast source: exact source and current native exile grant are required")
{
    GameState s;
    CardDefinition source = FreeCastDef("Platinum Emperion");
    source.params.free_hand_or_top_cast_once_own_turn = true;
    Permanent permanent = FreeCastPermanent("Platinum Emperion", 51);
    permanent.card.m_def = &source;
    s.battlefield.push_back(permanent);
    Card card = FreeCastDef("Terastodon").card;
    card.m_number = 7;
    s.players[0].hand.push_back(card);
    CHECK(ExactFreeCastPermissionLegal(s, card, false, 51, 0));
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, false, 52, 0));
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, true, 51, 0));
    s.players[0].hand.clear();
    s.players[0].library.push_back(card);
    CHECK(ExactFreeCastPermissionLegal(s, card, true, 51, 0));
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, false, 51, 0));
    Card staged = card;
    staged.m_is_staged = true;
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, staged, true, 51, 0));

    card.m_number = 100007;
    card.m_origin_head = Card::OriginHead::Player1;
    s.exile.push_back(card);
    s.exile_play_permissions.push_back({card.m_number, 0, s.TurnSeq(), true});
    CHECK(ExactFreeCastPermissionLegal(s, card, false, 0, card.m_number));
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, true, 0, card.m_number));
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, false, 51, card.m_number));
    s.exile_play_permissions.front().mana_cost_waived = false;
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, false, 0, card.m_number));
    s.exile_play_permissions.front().mana_cost_waived = true;
    ++s.turn_number;
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, false, 0, card.m_number));
    s.exile_play_permissions.front().expiry_turn_seq = s.TurnSeq();
    s.exile.clear();
    CHECK_FALSE(ExactFreeCastPermissionLegal(s, card, false, 0, card.m_number));
}


TEST_CASE("free cast source: complete emitter branches physical sources before affordability")
{
    GameState state;
    state.phase = Phase::PreCombatMain;
    CardDefinition permission = FreeCastDef("Platinum Emperion");
    permission.params.free_hand_or_top_cast_once_own_turn = true;
    for (int number : {51, 52})
    {
        Permanent p = FreeCastPermanent("Platinum Emperion", number);
        p.card.m_def = &permission;
        state.battlefield.push_back(p);
    }
    Card card = FreeCastDef("Lightning Bolt").card;
    card.m_number = 7;
    state.players[0].hand.push_back(card);
    bool first = false, second = false, paid = false;
    for (const Action& action : TurnSolver::CollectActionsForTest(state, true))
    {
        if (action.kind != Action::Kind::CastFromHand || action.card_name != "Lightning Bolt") { continue; }
        first |= action.free_mana_source_number == 51;
        second |= action.free_mana_source_number == 52;
        paid |= action.free_mana_source_number == 0;
        if (action.free_mana_source_number > 0)
        {
            CHECK(action.cast_card_number == 7);
            CHECK(action.exile_cast_source_number == 0);
            CHECK(action.cost.ManaValue() == 0);
        }
        else { CHECK(action.cost.red == 1); }
    }
    CHECK(first);
    CHECK(second);
    // The default unpruned emitter retains the ordinary paid option for plan
    // composition. The separate prune-on run proves free sources survive it.
    CHECK(paid == !EnvOn("MTG_EMIT_PRUNE"));
}

TEST_CASE("free cast source: both hosts consume native exile and file foreign spell with its owner")
{
    GameState state;
    state.phase = Phase::PreCombatMain;
    state.triad_rules_observable = true;
    Card card = FreeCastDef("Lightning Bolt").card;
    card.m_number = 110007;
    card.m_origin_head = Card::OriginHead::Opponent2;
    state.exile.push_back(card);
    state.exile_play_permissions.push_back({card.m_number, 0, state.TurnSeq(), true});
    std::vector<Action> actions;
    for (const Action& action : TurnSolver::CollectActionsForTest(state, true))
    {
        if (action.kind == Action::Kind::CastFromHand && action.card_name == "Lightning Bolt"
            && action.exile_cast_source_number == card.m_number) { actions.push_back(action); }
    }
    REQUIRE_FALSE(actions.empty());
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions.push_back(actions.front());
    GameState rollout = state;
    TurnSolver::ApplyPlan(rollout, plan, true);
    GameState executor = state;
    AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(engine, plan, true);
    engine.TakeTurn(executor, true, [](GameState& s)
    {
        while (!s.stack.empty())
        {
            const StackEntry entry = s.stack.back();
            s.stack.pop_back();
            const auto* def = CardDatabase::Instance().LookupCached(entry.source);
            REQUIRE(def != nullptr);
            EffectHandler::Resolve(s, entry, *def);
        }
    });
    for (const GameState* result : {static_cast<const GameState*>(&rollout), static_cast<const GameState*>(&executor)})
    {
        CHECK(result->exile.empty());
        CHECK(result->exile_play_permissions.empty());
        CHECK(result->players[0].graveyard.empty());
        REQUIRE(result->opponent2_graveyard.size() == 1);
        CHECK(result->opponent2_graveyard[0].m_number == card.m_number);
        CHECK(CardOwnerHead(result->opponent2_graveyard[0], 0) == 2);
        CHECK(result->spells_cast_this_turn == state.spells_cast_this_turn + 1);
    }
}

TEST_CASE("free cast source: announcement owns physical zone and stack entry before costs")
{
    GameState state;
    Card bolt = FreeCastDef("Lightning Bolt").card;
    bolt.m_number = 7;
    state.players[0].hand.push_back(bolt);
    StackEntry earlier;
    earlier.type = StackEntry::EntryType::Triggered;
    earlier.source = FreeCastDef("Platinum Emperion").card;
    earlier.source.m_number = 51;
    state.stack.push_back(earlier);
    StackEntry spell;
    spell.type = StackEntry::EntryType::Spell;
    spell.source = bolt;
    spell.chosen_x = 0;
    {
        CastAnnouncement cast(state, bolt, CastAnnouncement::Zone::Hand, spell);
        REQUIRE(cast.Active());
        CHECK(state.players[0].hand.empty());
        REQUIRE(state.stack.size() == 2);
        CHECK(state.stack.back().casting_announcement);
        state.stack.erase(state.stack.begin()); // owned entry shifts, but remains exact
        for (int n = 20; n != 60; ++n)
        { Card drawn = bolt; drawn.m_number = n; state.players[0].hand.push_back(drawn); }
        spell.chosen_x = 3;
        REQUIRE(cast.SetEntry(spell));
        CHECK(state.stack.front().chosen_x == 3);
        CHECK(cast.Physical().m_number == 7);
        REQUIRE(cast.Commit());
    }
    REQUIRE(state.stack.size() == 1);
    CHECK_FALSE(state.stack.front().casting_announcement);
    CHECK(state.players[0].hand.size() == 40);
    CHECK(state.casting_library_mask == 0);
}

TEST_CASE("free cast source: top visibility latches across changes and copied payment states")
{
    GameState state;
    CardDefinition multiverse = FreeCastDef("Platinum Emperion");
    multiverse.params.library_top_look = true;
    Permanent source;
    source.card = multiverse.card;
    source.card.m_def = &multiverse;
    source.card.m_number = 51;
    state.battlefield.push_back(source);
    Card bolt = FreeCastDef("Lightning Bolt").card;
    bolt.m_number = 7;
    Card forest = FreeCastDef("Forest").card;
    forest.m_number = 8;
    state.players[0].hand.push_back(bolt);
    state.players[0].library.push_back(forest);
    StackEntry entry;
    entry.type = StackEntry::EntryType::Spell;
    entry.source = bolt;
    REQUIRE(LibraryTopLookable(state));
    {
        CastAnnouncement cast(state, bolt, CastAnnouncement::Zone::Hand, entry);
        REQUIRE(cast.Active());
        CHECK(LibraryTopLookable(state)); // unchanged old top is still visible
        state.players[0].library.Shuffle(1); // same sole card, but reveal continuity broke
        CHECK_FALSE(LibraryTopLookable(state));
        GameState copied = state;
        CHECK_FALSE(LibraryTopLookable(copied));
        GameState assigned;
        assigned = copied;
        CHECK_FALSE(LibraryTopLookable(assigned));
        GameState moved = std::move(assigned);
        CHECK_FALSE(LibraryTopLookable(moved));
        REQUIRE(cast.Commit());
        CHECK(LibraryTopLookable(state));
    }
    state.stack.clear();
    entry.source = forest;
    const Library original = state.players[0].library;
    {
        CastAnnouncement cast(state, forest, CastAnnouncement::Zone::LibraryTop, entry);
        REQUIRE(cast.Active());
        CHECK(state.players[0].library.empty());
        CHECK_FALSE(LibraryTopLookable(state));
    }
    CHECK(state.players[0].library == original);
    CHECK(state.stack.empty());
}

TEST_CASE("free cast source: failed native announcement restores exact object and grant only")
{
    GameState state;
    Card bolt = FreeCastDef("Lightning Bolt").card;
    bolt.m_number = 110007;
    bolt.m_origin_head = Card::OriginHead::Opponent2;
    state.exile.push_back(bolt);
    state.exile_play_permissions.push_back({bolt.m_number, 0, state.TurnSeq(), true});
    const auto original_grants = state.exile_play_permissions;
    StackEntry spell;
    spell.type = StackEntry::EntryType::Spell;
    spell.source = bolt;
    {
        CastAnnouncement failed(state, bolt, CastAnnouncement::Zone::Exile, spell);
        REQUIRE(failed.Active());
        CHECK(state.exile.empty());
        CHECK(state.exile_play_permissions.empty());
        state.players[0].life = 13; // other real effects are outside a source receipt
        Card other = FreeCastDef("Forest").card;
        other.m_number = 91;
        state.players[0].hand.push_back(other);
    }
    REQUIRE(state.exile.size() == 1);
    CHECK(state.exile.front() == bolt);
    CHECK(state.exile_play_permissions == original_grants);
    CHECK(state.players[0].life == 13);
    CHECK(state.players[0].hand.size() == 1);
    CHECK(state.stack.empty());
    {
        CastAnnouncement cast(state, bolt, CastAnnouncement::Zone::Exile, spell);
        REQUIRE(cast.Active());
        StackEntry other;
        other.type = StackEntry::EntryType::Triggered;
        other.source = FreeCastDef("Platinum Emperion").card;
        other.source.m_number = 52;
        state.stack.push_back(other);
        REQUIRE(cast.CommitForInlineResolution());
    }
    CHECK(state.exile.empty());
    CHECK(state.exile_play_permissions.empty());
    REQUIRE(state.stack.size() == 1);
    CHECK(state.stack.front().source.m_number == 52);
}

TEST_CASE("free cast source: reachable foreign rules arm both actual heads without changing own policy")
{
    Decklist own;
    own.mainboard.push_back(FreeCastDef("Forest").card);
    GameState state;
    GoldFishRunner::StampDeckTraits(state, own);
    REQUIRE_FALSE(state.deck_has_annihilator);
    REQUIRE_FALSE(state.reflect_armed);
    state.triad_rules_observable = true;
    state.players[1].library.push_back(FreeCastDef("Emrakul, the Aeons Torn").card);
    state.opponent2_hand.push_back(FreeCastDef("Stuffy Doll").card);
    state.opponent2_library.push_back(FreeCastDef("Kitchen Finks").card);
    state.players[1].hand.push_back(FreeCastDef("Phyrexian Arena").card);
    state.opponent2_hand.push_back(FreeCastDef("Accomplished Alchemist").card);
    state.players[0].life = 13;
    state.spells_cast_this_turn = 4;
    state.deck_spell_major_color = 3;
    state.uses_second_main = true;
    state.dep_enabler_main1 = true;
    const Library first = state.players[1].library;
    const Library second = state.opponent2_library;
    const auto first_hand = state.players[1].hand;
    const auto second_hand = state.opponent2_hand;
    struct PreserveQueues
    {
        decltype(g_pending_zero_toughness) zero = g_pending_zero_toughness;
        int depth = g_own_etb_depth;
        bool draining = g_look_top_draining;
        ~PreserveQueues()
        {
            g_pending_zero_toughness = std::move(zero);
            g_own_etb_depth = depth;
            g_look_top_draining = draining;
        }
    } preserve;
    g_pending_zero_toughness = {71, 72};
    g_own_etb_depth = 2;
    g_look_top_draining = true;
    GoldFishRunner::StampReachableOpponentRules(state, own);
    CHECK(state.deck_has_annihilator);
    CHECK(state.deck_has_gy_shuffle);
    CHECK(state.reflect_armed);
    CHECK(state.inf_life_possible);
    CHECK(state.own_death_live);
    CHECK_FALSE(state.deck_life_inert);
    CHECK(state.deck_reads_lifegain_in_play);
    CHECK(state.players[0].life == 13);
    CHECK(state.spells_cast_this_turn == 4);
    CHECK(state.deck_spell_major_color == 3);
    CHECK(state.uses_second_main);
    CHECK(state.dep_enabler_main1);
    CHECK(state.players[1].library == first);
    CHECK(state.opponent2_library == second);
    CHECK(state.players[1].hand == first_hand);
    CHECK(state.opponent2_hand == second_hand);
    CHECK(g_pending_zero_toughness == std::vector<int>{71, 72});
    CHECK(g_own_etb_depth == 2);
    CHECK(g_look_top_draining);
}

TEST_CASE("free cast source: foreign setup is untouched without Triad and sees a scenario enabler")
{
    Decklist own;
    own.mainboard.push_back(FreeCastDef("Temple Garden").card);
    GameState state;
    GoldFishRunner::StampDeckTraits(state, own);
    state.opponent2_library.push_back(FreeCastDef("Emrakul, the Aeons Torn").card);
    state.opponent2_hand.push_back(FreeCastDef("Worldfire").card);
    GoldFishRunner::StampReachableOpponentRules(state, own);
    CHECK_FALSE(state.triad_rules_observable);
    CHECK_FALSE(state.deck_has_annihilator);
    CardDefinition triad = FreeCastDef("Platinum Emperion");
    triad.params.upkeep_triad_exile_free_play = true;
    Permanent enabler = FreeCastPermanent("Platinum Emperion", 51);
    enabler.card.m_def = &triad;
    state.battlefield.push_back(enabler);
    state.deck_free_turn_hand_intact = true;
    state.deck_float_wild_exact = true;
    GoldFishRunner::StampReachableOpponentRules(state, own);
    CHECK(state.triad_rules_observable);
    CHECK(state.deck_has_annihilator);
    CHECK_FALSE(state.deck_free_turn_hand_intact);
    CHECK_FALSE(state.deck_float_wild_exact);
}

TEST_CASE("free cast source: native free Emrakul is cast in both worlds and a put is not a cast")
{
    GameState state;
    state.phase = Phase::PreCombatMain;
    state.triad_rules_observable = true;
    state.deck_has_extra_turn = true;
    state.deck_has_annihilator = true;
    state.deck_has_gy_shuffle = true;
    Card card = FreeCastDef("Emrakul, the Aeons Torn").card;
    card.m_number = 110007;
    card.m_origin_head = Card::OriginHead::Opponent2;
    state.exile.push_back(card);
    state.exile_play_permissions.push_back({card.m_number, 0, state.TurnSeq(), true});
    const auto actions = TurnSolver::CollectActionsForTest(state, true);
    const auto cast = std::find_if(actions.begin(), actions.end(), [&](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.exile_cast_source_number == card.m_number; });
    REQUIRE(cast != actions.end());
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions.push_back(*cast);
    GameState rollout = state;
    TurnSolver::ApplyPlan(rollout, plan, true);
    GameState executor = state;
    AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(engine, plan, true);
    engine.TakeTurn(executor, true, [](GameState& board)
    {
        while (!board.stack.empty())
        {
            const auto entry = board.stack.back();
            board.stack.pop_back();
            const auto* definition = CardDatabase::Instance().LookupCached(entry.source);
            REQUIRE(definition != nullptr);
            EffectHandler::Resolve(board, entry, *definition);
        }
    });
    for (GameState* result : {&rollout, &executor})
    {
        CHECK(result->pending_extra_turns == 1);
        CHECK(result->spells_cast_this_turn == 1);
        CHECK(result->exile.empty());
        CHECK(result->exile_play_permissions.empty());
        const auto permanent = std::find_if(result->battlefield.begin(), result->battlefield.end(),
            [&](const Permanent& object) { return object.card.m_number == card.m_number; });
        REQUIRE(permanent != result->battlefield.end());
        CHECK(permanent->owner_index == 1);
        CHECK_FALSE(permanent->is_token);
        CHECK(CardOwnerHead(permanent->card, 0) == 2);
        const int position = static_cast<int>(permanent - result->battlefield.begin());
        REQUIRE(ReturnPermanentToOwnersHand(*result, position, "test bounce"));
        CHECK(result->players[0].hand.empty());
        REQUIRE(result->opponent2_hand.size() == 1);
        CHECK(result->opponent2_hand.front().m_number == card.m_number);
    }
    GameState put = state;
    put.exile.clear();
    put.exile_play_permissions.clear();
    StackEntry enters;
    enters.type = StackEntry::EntryType::Spell;
    enters.source = card;
    enters.controller_index = 0;
    REQUIRE(EffectHandler::Resolve(put, enters, FreeCastDef("Emrakul, the Aeons Torn")));
    CHECK(put.pending_extra_turns == 0);
    CHECK(put.spells_cast_this_turn == 0);
}

TEST_CASE("free cast source: native waiver excludes encoded alternative costs and keeps taxes")
{
    for (const char* name : {"Fireblast", "Archive Trap"})
    {
        GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
        state.opponent_searched_library_this_turn = true;
        Card card = FreeCastDef(name).card; card.m_number = 100071; card.m_origin_head = Card::OriginHead::Player1;
        state.exile.push_back(card);
        state.exile_play_permissions.push_back({card.m_number, 0, state.TurnSeq(), true});
        state.battlefield.push_back(FreeCastPermanent("Mountain", 21));
        state.battlefield.push_back(FreeCastPermanent("Mountain", 22));
        auto thalia = FreeCastPermanent("Thalia, Guardian of Thraben", 31);
        thalia.controller_index = thalia.owner_index = 1;
        state.battlefield.push_back(thalia);
        std::vector<Action> offered;
        for (const Action& action : TurnSolver::CollectActionsForTest(state, true))
        {
            if (action.kind != Action::Kind::CastFromHand || action.exile_cast_source_number != card.m_number) { continue; }
            CHECK(WaivedCastAlternativePinLegal(FreeCastDef(name), action.tutor_target.str()));
            CHECK(action.cost.generic == 1);
            offered.push_back(action);
        }
        REQUIRE_FALSE(offered.empty());
        for (bool forged : {false, true})
        {
            Action action = offered.front();
            if (forged) { action.tutor_target = std::string(name) == "Fireblast" ? "fireblast:21,22" : "archive_trap_zero"; }
            TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(action);
            GameState rollout = state; TurnSolver::ApplyPlan(rollout, plan, true);
            GameState executor = state; AIEngine engine(MulliganProfile::DefaultProfile(), 1, 20);
            MtgTestSeam::CommitPhasePlan(engine, plan, true);
            engine.TakeTurn(executor, true, [](GameState& board)
            {
                while (!board.stack.empty())
                {
                    const auto entry = board.stack.back(); board.stack.pop_back();
                    const auto* def = CardDatabase::Instance().LookupCached(entry.source);
                    REQUIRE(def != nullptr); EffectHandler::Resolve(board, entry, *def);
                }
            });
            for (const GameState* result : {static_cast<const GameState*>(&rollout), static_cast<const GameState*>(&executor)})
            {
                INFO("card=" << name << " forged=" << forged << " host=" << (result == &rollout ? "rollout" : "executor"));
                CHECK(result->battlefield.size() == state.battlefield.size());
                CHECK(result->spells_cast_this_turn == (forged ? 0 : 1));
                CHECK(result->exile.size() == (forged ? 1 : 0));
                CHECK(result->exile_play_permissions.size() == (forged ? 1 : 0));
                const auto tapped = std::count_if(result->battlefield.begin(), result->battlefield.end(), [](const auto& p)
                { return p.controller_index == 0 && p.tapped; });
                CHECK(tapped == (forged ? 0 : 1));
            }
        }
    }
}

TEST_CASE("free cast source: Walk buyback validates three distinct current physical Islands")
{
    GameState state;
    for (int id : {11, 12, 13}) { state.battlefield.push_back(FreeCastPermanent("Island", id)); }
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,13") == (std::vector<int>{11,12,13}));
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,11,12").empty());
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,13suffix").empty());
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,99").empty());
    CHECK(WalkBuybackVictimNumbers(state, 1, "buyback:11,12,13").empty());
    const auto before = state.battlefield;
    CHECK_FALSE(PayWalkBuyback(state, 0, "buyback:11,11,12"));
    CHECK(state.battlefield == before);
    state.battlefield.back().controller_index = 1;
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,13").empty());
    state.battlefield.back() = FreeCastPermanent("Forest", 13);
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,13").empty());
}

TEST_CASE("free cast source: stale mandatory victims reject before tax consumes Lotus Bloom")
{
    for (const char* name : {"Walk the Aeons", "Crop Rotation", "Natural Order"})
    {
        GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
        Card card = FreeCastDef(name).card; card.m_number = 100071; card.m_origin_head = Card::OriginHead::Player1;
        state.exile.push_back(card);
        state.exile_play_permissions.push_back({card.m_number, 0, state.TurnSeq(), true});
        const bool walk = std::string(name) == "Walk the Aeons";
        const bool crop = std::string(name) == "Crop Rotation";
        if (walk)
        { for (int id : {11,12,13}) { state.battlefield.push_back(FreeCastPermanent("Island", id)); } }
        else { state.battlefield.push_back(FreeCastPermanent(crop ? "Forest" : "Llanowar Elves",11)); }
        for (auto& victim : state.battlefield) { victim.tapped = true; } // Bloom is the only available tax source
        state.battlefield.push_back(FreeCastPermanent("Lotus Bloom",31));
        auto tax = FreeCastPermanent("Thalia, Guardian of Thraben",41);
        tax.controller_index = tax.owner_index = 1; state.battlefield.push_back(tax);
        Card target = FreeCastDef(crop ? "Forest" : "Craterhoof Behemoth").card;
        target.m_number = 61; state.players[0].library.push_back(target);
        std::vector<Action> offered;
        for (const auto& action : TurnSolver::CollectActionsForTest(state,true))
        {
            if (action.kind != Action::Kind::CastFromHand || action.exile_cast_source_number != card.m_number) { continue; }
            if (walk && !IsWalkBuyback(FreeCastDef(name), action.tutor_target.str())) { continue; }
            offered.push_back(action);
        }
        REQUIRE_FALSE(offered.empty());
        const Action action = offered.front();
        REQUIRE(CastMandatoryVictimsPresent(state,0,FreeCastDef(name),action.tutor_target.str()));
        std::erase_if(state.battlefield,[&](const auto& permanent)
        { return permanent.card.m_number == (walk ? 13 : 11); }); // an earlier action spent the named victim
        REQUIRE_FALSE(CastMandatoryVictimsPresent(state,0,FreeCastDef(name),action.tutor_target.str()));
        TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(action);
        GameState rollout = state; TurnSolver::ApplyPlan(rollout,plan,true);
        GameState executor = state; AIEngine engine(MulliganProfile::DefaultProfile(),1);
        MtgTestSeam::CommitPhasePlan(engine,plan,true);
        engine.TakeTurn(executor,true,[](GameState& board)
        {
            while (!board.stack.empty())
            {
                const auto entry = board.stack.back(); board.stack.pop_back();
                const auto* def = CardDatabase::Instance().LookupCached(entry.source);
                REQUIRE(def != nullptr); EffectHandler::Resolve(board,entry,*def);
            }
        });
        for (const GameState* result : {static_cast<const GameState*>(&rollout),static_cast<const GameState*>(&executor)})
        {
            CHECK(result->spells_cast_this_turn == 0);
            CHECK(result->exile == state.exile);
            CHECK(result->exile_play_permissions == state.exile_play_permissions);
            CHECK(result->battlefield == state.battlefield);
            CHECK(result->floating_mana.Total() == 0);
            CHECK(result->players[0].graveyard.empty());
        }
    }
}

TEST_CASE("free cast source: legacy Natural Order copy pins retain name remapping")
{
    GameState state; state.phase = Phase::PreCombatMain; state.triad_rules_observable = true;
    Card card = FreeCastDef("Natural Order").card; card.m_number = 100071; card.m_origin_head = Card::OriginHead::Player1;
    state.exile.push_back(card); state.exile_play_permissions.push_back({card.m_number,0,state.TurnSeq(),true});
    state.battlefield.push_back(FreeCastPermanent("Llanowar Elves",11));
    state.battlefield.push_back(FreeCastPermanent("Llanowar Elves",12));
    Card target = FreeCastDef("Craterhoof Behemoth").card; target.m_number = 61;
    state.players[0].library.push_back(target);
    auto actions = TurnSolver::CollectActionsForTest(state,true);
    const auto selected = std::find_if(actions.begin(),actions.end(),[&](const auto& a)
    { return a.kind == Action::Kind::CastFromHand && a.exile_cast_source_number == card.m_number; });
    REQUIRE(selected != actions.end());
    Action action = *selected; action.soulfire_own_targets = 11;
    state.players[0].graveyard.push_back(state.battlefield.front().card);
    state.battlefield.erase(state.battlefield.begin());
    REQUIRE(CastMandatoryVictimsPresent(state,0,FreeCastDef("Natural Order"),action.tutor_target.str()));
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(action);
    GameState rollout = state; TurnSolver::ApplyPlan(rollout,plan,true);
    GameState executor = state; AIEngine engine(MulliganProfile::DefaultProfile(),1);
    MtgTestSeam::CommitPhasePlan(engine,plan,true);
    engine.TakeTurn(executor,true,[](GameState& board)
    {
        while (!board.stack.empty())
        {
            const auto entry = board.stack.back(); board.stack.pop_back();
            const auto* def = CardDatabase::Instance().LookupCached(entry.source);
            REQUIRE(def != nullptr); EffectHandler::Resolve(board,entry,*def);
        }
    });
    for (const GameState* result : {static_cast<const GameState*>(&rollout),static_cast<const GameState*>(&executor)})
    {
        CHECK(result->spells_cast_this_turn == 1);
        CHECK(result->exile.empty());
        CHECK(std::none_of(result->battlefield.begin(),result->battlefield.end(),[](const auto& p)
        { return p.card.m_number == 12; }));
        CHECK(std::any_of(result->players[0].graveyard.begin(),result->players[0].graveyard.end(),[](const auto& c)
        { return c.m_number == 12; }));
    }
}

TEST_CASE("free cast source: actual Triple Triad upkeep grants legal main phase Emrakul in both worlds")
{
    const auto& triad = FreeCastDef("Triple Triad");
    REQUIRE(triad.card.IsEnchantment()); CHECK(triad.card.m_mana_cost.ManaValue() == 6);
    REQUIRE(triad.params.upkeep_triad_exile_free_play);
    Decklist own;
    own.mainboard = {triad.card, FreeCastDef("Emrakul, the Aeons Torn").card};
    GameState state; GoldFishRunner::StampDeckTraits(state,own);
    state.phase = Phase::Beginning; state.step = Step::Upkeep; state.turn_number = 3;
    state.opponent2_slot = 0;
    state.battlefield.push_back(FreeCastPermanent("Triple Triad",41));
    Card emrakul = FreeCastDef("Emrakul, the Aeons Torn").card; emrakul.m_number = 7;
    state.players[0].library.push_back(emrakul);
    state.players[0].library.push_back(FreeCastDef("Forest").card);
    Card foreign = FreeCastDef("Forest").card; foreign.m_number = 100007;
    state.players[1].library.push_back(foreign);
    Card other = FreeCastDef("Terastodon").card; other.m_number = 110007;
    state.opponent2_library.push_back(other);
    AIEngine upkeep_ai(MulliganProfile::DefaultProfile(),0); GameEngine game(upkeep_ai);
    int priority_prompts = 0;
    UpkeepResponseChooser pass = [&](const GameState& current,
                                     const std::vector<UpkeepResponseChoice>& menu)
    {
        ++priority_prompts;
        if (priority_prompts == 1)
        {
            REQUIRE(current.stack.size() == 1);
            CHECK(current.stack.back().source.m_number == 41);
            CHECK(current.stack.back().trigger_kind == StackEntry::TriggerKind::UpkeepTriad);
            CHECK(current.exile.empty()); // the first choice precedes trigger resolution
        }
        else { CHECK(current.stack.empty()); }
        const auto found = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
        { return choice.kind == UpkeepResponseChoice::Kind::Pass; });
        REQUIRE(found != menu.end());
        return static_cast<int>(found-menu.begin());
    };
    {
        struct PriorityScope
        {
            UpkeepResponseChooser* previous = g_play_upkeep_response_chooser;
            ~PriorityScope() { g_play_upkeep_response_chooser = previous; }
        } priority;
        g_play_upkeep_response_chooser = &pass;
        MtgTestSeam::GeUpkeepStep(game,state);
    }
    CHECK(priority_prompts == 2); // resolve the trigger, then explicitly close priority
    REQUIRE(state.exile.size() == 3);
    CHECK(ExilePermissionFor(state,0,7) != nullptr);
    CHECK(ExilePermissionFor(state,0,100007) != nullptr);
    CHECK(ExilePermissionFor(state,0,110007) != nullptr);
    for (const auto& action : GameEngine::UpkeepSpellOptions(state))
    { CHECK(action.exile_cast_source_number != 7); } // normal sorcery timing still applies
    state.phase = Phase::PreCombatMain;
    const auto actions = TurnSolver::CollectActionsForTest(state,true);
    const auto cast = std::find_if(actions.begin(),actions.end(),[](const auto& a)
    { return a.kind == Action::Kind::CastFromHand && a.exile_cast_source_number == 7; });
    REQUIRE(cast != actions.end());
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(*cast);
    GameState rollout = state; TurnSolver::ApplyPlan(rollout,plan,true);
    GameState executor = state; AIEngine ai(MulliganProfile::DefaultProfile(),1);
    MtgTestSeam::CommitPhasePlan(ai,plan,true);
    ai.TakeTurn(executor,true,[](GameState& board)
    {
        while (!board.stack.empty())
        {
            auto entry = board.stack.back(); board.stack.pop_back();
            const auto* def = CardDatabase::Instance().LookupCached(entry.source);
            REQUIRE(def != nullptr); EffectHandler::Resolve(board,entry,*def);
        }
    });
    for (const GameState* result : {static_cast<const GameState*>(&rollout),static_cast<const GameState*>(&executor)})
    {
        CHECK(result->pending_extra_turns == 1);
        CHECK(result->spells_cast_this_turn == 1);
        CHECK(ExilePermissionFor(*result,0,7) == nullptr);
        CHECK(std::any_of(result->battlefield.begin(),result->battlefield.end(),[](const auto& permanent)
        { return permanent.card.m_number == 7 && permanent.card.m_name == "Emrakul, the Aeons Torn"; }));
    }
}

TEST_CASE("free cast source: actual Multiverse copies expose independent hand top and land permissions")
{
    const auto& def = FreeCastDef("One with the Multiverse");
    CHECK(def.card.m_mana_cost.ManaValue() == 8);
    REQUIRE(def.params.library_top_look); REQUIRE_FALSE(def.params.library_top_revealed);
    REQUIRE(def.params.play_lands_from_library_top); REQUIRE(def.params.cast_spells_from_library_top);
    REQUIRE(def.params.free_hand_or_top_cast_once_own_turn);
    GameState state; state.phase = Phase::PreCombatMain; state.deck_has_extra_turn = true;
    state.battlefield.push_back(FreeCastPermanent("One with the Multiverse",51));
    state.battlefield.push_back(FreeCastPermanent("One with the Multiverse",52));
    Card emrakul = FreeCastDef("Emrakul, the Aeons Torn").card; emrakul.m_number = 7;
    state.players[0].hand.push_back(emrakul);
    Card top = FreeCastDef("Emrakul, the Aeons Torn").card; top.m_number = 40;
    state.players[0].library.push_back(top);
    const auto actions = TurnSolver::CollectActionsForTest(state,true);
    for (const int source : {51,52})
    {
        CHECK(std::any_of(actions.begin(),actions.end(),[&](const auto& a)
        { return a.free_mana_source_number == source && !a.cast_from_top && a.cast_card_number == 7; }));
        CHECK(std::any_of(actions.begin(),actions.end(),[&](const auto& a)
        { return a.free_mana_source_number == source && a.cast_from_top && a.cast_card_number == 40; }));
    }
    const auto selected = std::find_if(actions.begin(),actions.end(),[](const auto& a)
    { return a.free_mana_source_number == 51 && !a.cast_from_top && a.cast_card_number == 7; });
    REQUIRE(selected != actions.end());
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(*selected);
    TurnSolver::ApplyPlan(state,plan,true);
    REQUIRE(state.pending_extra_turns == 1);
    CHECK_FALSE(FreeHandOrTopCastSourceLive(state,state.battlefield[0]));
    CHECK(FreeHandOrTopCastSourceLive(state,state.battlefield[1]));
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    MtgTestSeam::GeUntapStep(game,state);
    CHECK(FreeHandOrTopCastSourceLive(state,state.battlefield[0]));
    CHECK(FreeHandOrTopCastSourceLive(state,state.battlefield[1]));
    state.phase = Phase::PreCombatMain; // proceed to the legal land-play window of the new turn
    state.players[0].library = Library{};
    Card forest = FreeCastDef("Forest").card; forest.m_number = 41;
    state.players[0].library.push_back(forest);
    CHECK(PlayableTopLandNumber(state) == 41);
    LandPlayOptions options;
    REQUIRE(PlayLandFromLibraryTop(state,FreeCastDef("Forest"),options));
    CHECK(state.players[0].lands_played_this_turn == 1);
    CHECK(FreeHandOrTopCastSourceLive(state,state.battlefield[0])); // land play spends no free spell use
}


TEST_CASE("free cast source: Emrakul forbids colored Aura spells while colorless casts and nonspell attachments remain legal")
{
    GameState state; state.phase = Phase::PreCombatMain;
    state.battlefield.push_back(FreeCastPermanent("Emrakul, the Aeons Torn",71));
    const auto& colored = FreeCastDef("Colossification");
    const auto& colorless = FreeCastDef("Eldrazi Conscription");
    CHECK(LegalEnchantTargets(state,0,colored.params,&colored).empty());
    CHECK(LegalEnchantTargets(state,0,colorless.params,&colorless) == std::vector<int>{71});
    CHECK_FALSE(AuraSpellCastLegal(state,0,colored,71));
    CHECK_FALSE(AuraSpellCastLegal(state,0,colored,0));
    CHECK_FALSE(FreeCastHasLegalTargets(state,0,colored));
    CHECK(AuraSpellCastLegal(state,0,colorless,71));
    CHECK(AuraCouldEnchant(state,colored.params,state.battlefield.front())); // PUT does not target
    state.battlefield.push_back(FreeCastPermanent("Voyaging Satyr",72));
    CHECK(LegalEnchantTargets(state,0,colored.params,&colored) == std::vector<int>{72});
    CHECK(ResolveEnchantTarget(state,0,71,false,-1,&colored.params,&colored) == 0);
}

TEST_CASE("free cast source: a pending Aura with illegal sole target never enters or retargets")
{
    GameState state; state.phase = Phase::PreCombatMain;
    state.battlefield.push_back(FreeCastPermanent("Emrakul, the Aeons Torn",71));
    state.battlefield.push_back(FreeCastPermanent("Voyaging Satyr",72));
    state.battlefield.push_back(FreeCastPermanent("Light-Paws, Emperor's Voice",73));
    Card fetched = FreeCastDef("Rancor").card; fetched.m_number = 80;
    state.players[0].library.push_back(fetched);
    const auto& aura = FreeCastDef("Colossification");
    StackEntry pending; pending.source = aura.card; pending.source.m_number = 7;
    pending.source.m_origin_head = Card::OriginHead::Opponent2;
    pending.controller_index = 0; pending.enchant_target = 71;
    REQUIRE(EffectHandler::Resolve(state,pending,aura));
    CHECK(state.battlefield.size() == 3);
    CHECK(state.players[0].graveyard.empty());
    REQUIRE(state.opponent2_graveyard.size() == 1);
    CHECK(state.opponent2_graveyard.front().m_number == 7);
    CHECK(state.opponent2_graveyard.front().m_origin_head == Card::OriginHead::Opponent2);
    CHECK(state.players[0].library.size() == 1); // no Light-Paws ETB search
    CHECK_FALSE(state.battlefield[1].tapped); // no Colossification ETB on substitute target
}

TEST_CASE("free cast source: both cast hosts refuse a colored native Aura before spending permission")
{
    GameState initial; initial.phase = Phase::PreCombatMain;
    initial.battlefield.push_back(FreeCastPermanent("Emrakul, the Aeons Torn",71));
    Card aura = FreeCastDef("Colossification").card; aura.m_number = 7;
    initial.exile.push_back(aura);
    initial.exile_play_permissions.push_back({7,0,initial.TurnSeq(),true});
    Action forged; forged.kind = Action::Kind::CastFromHand; forged.card_name = aura.m_name;
    forged.def = &FreeCastDef("Colossification"); forged.hand_index = -1;
    forged.exile_cast_source_number = forged.cast_card_number = 7;
    forged.enchant_target = 71;
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(forged);
    GameState rollout = initial; TurnSolver::ApplyPlan(rollout,plan,true);
    GameState executor = initial; AIEngine ai(MulliganProfile::DefaultProfile(),1);
    MtgTestSeam::CommitPhasePlan(ai,plan,true);
    ai.TakeTurn(executor,true,[](GameState&) {});
    for (const GameState* result : {static_cast<const GameState*>(&rollout),static_cast<const GameState*>(&executor)})
    {
        CHECK(result->spells_cast_this_turn == 0);
        CHECK(result->battlefield.size() == 1);
        REQUIRE(result->exile.size() == 1);
        CHECK(ExilePermissionFor(*result,0,7) != nullptr);
    }
}

TEST_CASE("free cast source: Aura protection injection preserves a Human Greaves release and restricted enabler")
{
    GameState state; state.phase = Phase::PreCombatMain;
    state.players[0].lands_played_this_turn = 1;
    state.floating_mana.Add(Color::White,8);
    state.battlefield.push_back(FreeCastPermanent("Emrakul, the Aeons Torn",71));
    state.battlefield.push_back(FreeCastPermanent("Mother of Runes",72));
    state.battlefield.push_back(FreeCastPermanent("Lightning Greaves",73));
    state.battlefield.back().equipped_to = 71;
    Card plain = FreeCastDef("Ethereal Armor").card; plain.m_number = 7;
    Card restricted = FreeCastDef("Daybreak Coronet").card; restricted.m_number = 8;
    state.players[0].hand = {plain,restricted};
    const auto offered = TurnSolver::CollectActionsForTest(state,true);
    for (const Action& a : offered)
    {
        if (a.kind == Action::Kind::CastFromHand) { CHECK(a.enchant_target != 71); }
    }
    const auto protected_plans = TurnSolver::EnumerateMainPlans(state,true);
    for (const auto& plan : protected_plans)
    {
        for (const Action& a : plan.actions)
        {
            if (a.kind == Action::Kind::CastFromHand) { CHECK(a.enchant_target != 71); }
        }
    }
    if (!HumanPlayActive()) { return; }
    // Shroud is removable by the plan's equip; the plain Aura then enables Coronet.
    state.battlefield.front().card = FreeCastDef("Voyaging Satyr").card;
    state.battlefield.front().card.m_number = 71;
    const auto plans = TurnSolver::EnumerateMainPlans(state,true);
    const TurnSolver::Plan* selected = nullptr;
    for (const auto& plan : plans)
    {
        bool move = false, armor = false, coronet = false;
        for (const Action& a : plan.actions)
        {
            move |= a.kind == Action::Kind::Equip && a.sac_source_id == 73 && a.sac_victim_id == 72;
            armor |= a.kind == Action::Kind::CastFromHand && a.card_name == "Ethereal Armor" && a.enchant_target == 71;
            coronet |= a.kind == Action::Kind::CastFromHand && a.card_name == "Daybreak Coronet" && a.enchant_target == 71;
        }
        if (move && armor && coronet) { selected = &plan; break; }
    }
    REQUIRE(selected != nullptr);
    GameState after = state;
    TurnSolver::ApplyPlan(after,*selected,true);
    for (const char* name : {"Ethereal Armor","Daybreak Coronet"})
    {
        const auto aura = std::find_if(after.battlefield.begin(),after.battlefield.end(),[&](const Permanent& p)
        { return p.card.m_name == name; });
        REQUIRE(aura != after.battlefield.end());
        CHECK(aura->aura_attached_to == 71);
    }
}

TEST_CASE("free cast source: native paid hand copies keep exact physical identity before the cost boundary")
{
    HumanPlaySuppress autonomous;
    GameState initial; initial.phase = Phase::PreCombatMain;
    initial.triad_rules_observable = true;
    Card first = FreeCastDef("Arbor Elf").card; first.m_number = 15;
    Card second = first; second.m_number = 110011; second.m_origin_head = Card::OriginHead::Opponent2;
    initial.players[0].hand = {first,second};
    initial.floating_mana.green = 1;
    const auto menu = TurnSolver::CollectActionsForTest(initial,true);
    for (const int number : {15,110011})
    {
        REQUIRE(std::any_of(menu.begin(),menu.end(),[&](const Action& action)
        { return action.kind == Action::Kind::CastFromHand && action.card_name == "Arbor Elf"
            && action.cast_card_number == number && action.free_mana_source_number == 0
            && action.exile_cast_source_number == 0 && !action.cast_from_top; }));
    }
    const auto selected = std::find_if(menu.begin(),menu.end(),[](const Action& action)
    { return action.kind == Action::Kind::CastFromHand && action.cast_card_number == 110011; });
    REQUIRE(selected != menu.end());
    TurnSolver::Plan plan; plan.land_decided = true; plan.actions.push_back(*selected);
    GameState forecast = initial;
    TurnSolver::ApplyPlan(forecast,plan,true);
    GameState actual = initial;
    AIEngine engine(MulliganProfile::DefaultProfile(),1,20); GameEngine game(engine);
    MtgTestSeam::CommitPhasePlan(engine,plan,true);
    engine.TakeTurn(actual,true,[&](GameState& state) { MtgTestSeam::GeResolveStack(game,state); });
    for (const GameState* state : {static_cast<const GameState*>(&forecast),static_cast<const GameState*>(&actual)})
    {
        REQUIRE(state->players[0].hand.size() == 1);
        CHECK(state->players[0].hand.front().m_number == 15);
        REQUIRE(state->battlefield.size() == 1);
        CHECK(state->battlefield.front().card.m_number == 110011);
        CHECK(state->battlefield.front().card.m_origin_head == Card::OriginHead::Opponent2);
        CHECK(state->battlefield.front().controller_index == 0);
        CHECK(state->battlefield.front().owner_index == 1);
        CHECK(state->floating_mana.green == 0);
        CHECK(state->spells_cast_this_turn == 1);
    }
    GameState legacy = initial; legacy.triad_rules_observable = false;
    legacy.players[0].hand.back().m_number = 11;
    legacy.players[0].hand.back().m_origin_head = Card::OriginHead::Legacy;
    for (const Action& action : TurnSolver::CollectActionsForTest(legacy,true))
    {
        if (action.kind == Action::Kind::CastFromHand) { CHECK(action.cast_card_number == 0); }
    }
}

TEST_CASE("free cast source: a Human live sacrifice override opens priority before the parent effect")
{
    if (!HumanPlayActive()) { return; }
    GameState state; state.phase = Phase::PreCombatMain;
    state.triad_rules_observable = true; state.deck_has_gy_shuffle = true;
    state.battlefield.push_back(FreeCastPermanent("Emrakul, the Aeons Torn",10));
    state.battlefield.push_back(FreeCastPermanent("Arbor Elf",12));
    Card ritual = FreeCastDef("Culling the Weak").card; ritual.m_number = 11;
    Card bolt = FreeCastDef("Lightning Bolt").card; bolt.m_number = 13;
    Card forest = FreeCastDef("Forest").card; forest.m_number = 14;
    state.players[0].hand = {ritual,bolt}; state.players[0].library.push_back(forest);
    state.floating_mana.black = 1; state.floating_mana.red = 1; state.players[1].life = 3;
    int sacrifice_prompts = 0, priority_prompts = 0, main_prompts = 0;
    BounceChooser sacrifice = [&](const GameState& current,int,const std::string&,
                                  const std::vector<int>& candidates,int)
    {
        ++sacrifice_prompts;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            if (current.battlefield[static_cast<std::size_t>(candidates[i])].card.m_number == 10)
            { return static_cast<int>(i); }
        }
        FAIL("the live Eldrazi sacrifice was omitted"); return -1;
    };
    bool responded = false;
    UpkeepResponseChooser priority = [&](const GameState& current,const std::vector<UpkeepResponseChoice>& menu)
    {
        if (++priority_prompts == 1)
        {
            REQUIRE(current.stack.size() == 2);
            CHECK(current.stack.front().source.m_number == 11);
            CHECK(current.stack.back().source.m_number == 10);
            CHECK(current.floating_mana.black == 0);
            CHECK(std::any_of(current.battlefield.begin(),current.battlefield.end(),[](const Permanent& p)
            { return p.card.m_number == 12; })); // preselected Arbor survived
        }
        const auto chosen = std::find_if(menu.begin(),menu.end(),[&](const auto& choice)
        { return !responded ? choice.kind == UpkeepResponseChoice::Kind::Spell
              && choice.action.card_name == "Lightning Bolt"
            : choice.kind == UpkeepResponseChoice::Kind::Pass; });
        REQUIRE(chosen != menu.end()); responded = true;
        return static_cast<int>(chosen-menu.begin());
    };
    CastOrderChooser order = [](int) { return std::vector<std::string>{"**","cast=Culling the Weak#11"}; };
    struct Hooks
    {
        BounceChooser* sacrifice = g_play_sacrifice_chooser;
        UpkeepResponseChooser* priority = g_play_upkeep_response_chooser;
        CastOrderChooser* order = g_play_cast_order_chooser;
        ~Hooks()
        { g_play_sacrifice_chooser = sacrifice; g_play_upkeep_response_chooser = priority;
          g_play_cast_order_chooser = order; }
    } hooks;
    g_play_hooks_installed = true; g_play_sacrifice_chooser = &sacrifice;
    g_play_upkeep_response_chooser = &priority; g_play_cast_order_chooser = &order;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    ai.SetExternalChooser([&](const GameState&,std::vector<TurnSolver::Plan>& plans,bool)
    {
        ++main_prompts;
        const auto selected = std::find_if(plans.begin(),plans.end(),[](const auto& plan)
        { return plan.actions.size() == 1 && plan.land_to_play.empty()
            && plan.actions.front().kind == Action::Kind::CastFromHand
            && plan.actions.front().card_name == "Culling the Weak"
            && plan.actions.front().soulfire_own_targets == 12; });
        REQUIRE(selected != plans.end()); return static_cast<int>(selected-plans.begin());
    });
    ai.TakeTurn(state,true,[&](GameState& current) { MtgTestSeam::GeResolveStack(game,current); });
    CHECK(OpponentHasLost(state)); CHECK_FALSE(SelfHasLost(state));
    CHECK(main_prompts == 1); CHECK(sacrifice_prompts == 1); CHECK(priority_prompts == 2);
    CHECK(state.floating_mana.black == 0); CHECK(state.stack.size() == 2);
}
