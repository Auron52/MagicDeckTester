#include <doctest/doctest.h>
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "core/EffectHandler.h"
#include "mtg_test_seam.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"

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
