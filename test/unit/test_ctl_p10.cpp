// Control-deck package P10 (grandeur, CR 702.103): Oriss, Samite Guardian (P11's cast lock through grandeur), Linessa,
// Zephyr Mage (grandeur bounce-each-type + the {X}{U}{U},{T} X-bounce) and Korlash, Heir to Blackblade (grandeur land
// search, Swamp-count CDA). Each test drives the SHARED helpers both worlds call: PayGrandeurCost / ApplyPermAbility /
// SpendGrandeurActivations / PermAbilitySourceLive (SpellEffects.h), CollectActions (TurnSolver::CollectActionsForTest),
// TurnSolver::ApplyPlan vs the executor realising the same plan (AIEngine::TakeTurn), and the duel menu (opresp::Menu).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/CastLock.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const char* const kOriss   = "Oriss, Samite Guardian";
const char* const kLinessa = "Linessa, Zephyr Mage";
const char* const kKorlash = "Korlash, Heir to Blackblade";

const CardDefinition& GDef(const std::string& name)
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

// A zone card is a NAME-ONLY placeholder in real play (DeckLoader::MakePlaceholder).
Card GZone(const std::string& name, int number)
{
    GDef(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

int GAdd(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false, bool tapped = false)
{
    Permanent p;
    p.card = GDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState GState()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(GZone("Forest", 200 + k)); }
    return s;
}

void GResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

int HandCount(const GameState& s, int pl, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[static_cast<std::size_t>(pl)].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

int GraveCount(const GameState& s, int pl, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[static_cast<std::size_t>(pl)].graveyard) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

bool OnBattlefield(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [number](const Permanent& p) { return p.card.m_number == number; });
}

int CountLands(const GameState& s, int pl, const std::string& name, bool tapped_only)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == pl && p.card.m_name.str() == name && (!tapped_only || p.tapped)) { ++n; }
    }
    return n;
}

std::vector<const Action*> ModeActs(const std::vector<Action>& acts, const std::string& src, PermAbilityMode mode)
{
    std::vector<const Action*> out;
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.card_name == src && a.ability_mode == mode)
        { out.push_back(&a); }
    }
    return out;
}

const Action* PlanAct(const TurnSolver::Plan& plan, PermAbilityMode mode)
{
    for (const Action& a : plan.actions)
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == mode) { return &a; } }
    return nullptr;
}

// A duel responder state / active state pair (the WP10c shape): each side's own state has itself as player 0.
GameState GDuelFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of ours (the responder: player 0 of `own`) and its projection in X's state (controller 1).
void GOurs(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = GDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == duel::kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

std::vector<duelresp::Option> GMenuAt(const GameState& X, const GameState& own, duelhook::Window w)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    c.site = &site;
    std::vector<duelresp::Option> out;
    opresp::Menu(c, out);
    return out;
}

int CountLabelPrefix(const std::vector<duelresp::Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const duelresp::Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}
}   // namespace

// ---- card data ------------------------------------------------------------------------------------------------------

TEST_CASE("P10 card data: the three grandeur cards carry their params; an unrelated card carries none")
{
    const CardDefinition& oriss = GDef(kOriss);
    const CardDefinition& lin = GDef(kLinessa);
    const CardDefinition& kor = GDef(kKorlash);
    CHECK(CardHasGrandeur(oriss.params));
    CHECK(GrandeurModeOf(oriss.params) == PermAbilityMode::Grandeur);
    CHECK(CardHasGrandeur(lin.params));
    CHECK(lin.params.grandeur_bounce_each_type);
    CHECK(GrandeurModeOf(lin.params) == PermAbilityMode::Grandeur);
    REQUIRE(lin.params.tap_bounce_creature_mv_x_cost.has_value());
    CHECK(lin.params.tap_bounce_creature_mv_x_cost->blue == 2);
    CHECK(CardHasGrandeur(kor.params));
    CHECK(kor.params.grandeur_land_search_count == 2);
    CHECK(kor.params.grandeur_land_search_subtype == "Swamp");
    CHECK(GrandeurModeOf(kor.params) == PermAbilityMode::GrandeurLandSearch);
    CHECK(kor.params.pt_equals_lands_you_control_subtype == "Swamp");
    CHECK(kor.params.regenerate_self_cost.has_value());
    // Byte-identity guard: a card without the params never reads as grandeur / X-bounce / Swamp-CDA.
    const CardDefinition& elves = GDef("Llanowar Elves");
    CHECK_FALSE(CardHasGrandeur(elves.params));
    CHECK_FALSE(elves.params.tap_bounce_creature_mv_x_cost.has_value());
    CHECK(elves.params.pt_equals_lands_you_control_subtype.empty());
    CHECK(elves.params.grandeur_land_search_count == 0);
}

// ---- the cost -------------------------------------------------------------------------------------------------------

TEST_CASE("P10 grandeur cost: needs ANOTHER copy in hand (a staged one does not count); paid through the discard path")
{
    GameState s = GState();
    GAdd(s, kOriss, 10, 0, /*sick=*/true);
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 10, PermAbilityMode::Grandeur, nullptr));
    s.players[0].hand.push_back(GZone(kOriss, 11));
    s.players[0].hand.back().m_is_staged = true;
    CHECK(GrandeurHandCopies(s, 0, s.battlefield[0].card.m_name) == 0);
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 10, PermAbilityMode::Grandeur, nullptr));
    s.players[0].hand.back().m_is_staged = false;
    CHECK(GrandeurHandCopies(s, 0, s.battlefield[0].card.m_name) == 1);
    CHECK(PermAbilitySourceLive(s, 0, 10, PermAbilityMode::Grandeur, nullptr));   // summoning sick: no {T}
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 10, PermAbilityMode::GrandeurLandSearch, nullptr));   // wrong mode
    const int before = s.players[0].cards_cycled_or_discarded_this_turn;
    CHECK(PayGrandeurCost(s, 0, s.battlefield[0].card.m_name, kOriss));
    CHECK(HandCount(s, 0, kOriss) == 0);
    CHECK(GraveCount(s, 0, kOriss) == 1);
    CHECK(s.players[0].cards_cycled_or_discarded_this_turn == before + 1);
    CHECK_FALSE(PayGrandeurCost(s, 0, s.battlefield[0].card.m_name, kOriss));   // nothing left: a clean no-op
    CHECK(GraveCount(s, 0, kOriss) == 1);
}

// ---- Oriss ----------------------------------------------------------------------------------------------------------

TEST_CASE("P10 Oriss grandeur: locks the pinned target player -- the opponent (1) or ourselves (0)")
{
    for (int tgt = 0; tgt < 2; ++tgt)
    {
        CAPTURE(tgt);
        GameState s = GState();
        GAdd(s, kOriss, 10);
        s.players[0].hand.push_back(GZone(kOriss, 11));
        {
            ThresholdLootTargetScope pin(tgt);
            ApplyPermAbility(s, 0, 10, PermAbilityMode::Grandeur);
        }
        const int who = tgt != 0 ? 1 : 0;
        CHECK(AllSpellsCastLocked(s, who));
        CHECK_FALSE(AllSpellsCastLocked(s, 1 - who));
        CHECK(CantAttackThisTurn(s, who));
        CHECK_FALSE(CantAttackThisTurn(s, 1 - who));
        CHECK(GraveCount(s, 0, kOriss) == 1);
        CHECK(OnBattlefield(s, 10));
    }
}

TEST_CASE("P10 Oriss variants: K = 1..copies x {opponent, self}; the opponent ordered first; offered while sick")
{
    GameState s = GState();
    GAdd(s, kOriss, 10, 0, /*sick=*/true);
    CHECK(ModeActs(TurnSolver::CollectActionsForTest(s, true), kOriss, PermAbilityMode::Grandeur).empty());
    s.players[0].hand.push_back(GZone(kOriss, 11));
    s.players[0].hand.push_back(GZone(kOriss, 12));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const std::vector<const Action*> g = ModeActs(acts, kOriss, PermAbilityMode::Grandeur);
    CHECK(g.size() == 4u);
    int opp = 0, self = 0, max_self_eval = -1000, min_opp_eval = 1000;
    for (const Action* a : g)
    {
        CHECK(a->chosen_x >= 1);
        CHECK(a->chosen_x <= 2);
        CHECK(a->cost.ManaValue() == 0);
        if (a->draw_target != 0) { ++opp; min_opp_eval = std::min(min_opp_eval, a->eval); }
        else { ++self; max_self_eval = std::max(max_self_eval, a->eval); }
    }
    CHECK(opp == 2);
    CHECK(self == 2);
    CHECK(min_opp_eval > max_self_eval);
}

TEST_CASE("P10 Oriss: the rollout's apply and the executor lock the same player and discard K copies (lockstep)")
{
    for (int k = 1; k <= 2; ++k)
    {
        CAPTURE(k);
        GameState s = GState();
        GAdd(s, "Plains", 50);
        GAdd(s, kOriss, 10);
        s.players[0].hand.push_back(GZone(kOriss, 11));
        s.players[0].hand.push_back(GZone(kOriss, 12));
        bool seen = false;
        for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(s, true))
        {
            const Action* a = PlanAct(plan, PermAbilityMode::Grandeur);
            if (a == nullptr || a->draw_target != 1 || a->chosen_x != k || plan.actions.size() != 1u) { continue; }
            seen = true;
            GameState t = s;
            TurnSolver::ApplyPlan(t, plan, true);
            CHECK(t.all_cast_lock_mask == 0x2);
            CHECK(t.cant_attack_mask == 0x2);
            CHECK(GraveCount(t, 0, kOriss) == k);
            CHECK(HandCount(t, 0, kOriss) == 2 - k);
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            MtgTestSeam::CommitPhasePlan(eng, plan, true);
            GameState x = s;
            eng.TakeTurn(x, true, GResolveStack);
            CHECK(x.all_cast_lock_mask == t.all_cast_lock_mask);
            CHECK(x.cant_attack_mask == t.cant_attack_mask);
            CHECK(GraveCount(x, 0, kOriss) == k);
            break;
        }
        CHECK(seen);
    }
}

TEST_CASE("P10 SpendGrandeurActivations: fires while a copy remains, then stops")
{
    GameState s = GState();
    GAdd(s, kOriss, 10);
    s.players[0].hand.push_back(GZone(kOriss, 11));
    s.players[0].hand.push_back(GZone(kOriss, 12));
    ThresholdLootTargetScope pin(1);
    ApplyPermAbility(s, 0, 10, PermAbilityMode::Grandeur);
    CHECK(SpendGrandeurActivations(s, 0, 10, PermAbilityMode::Grandeur, 3) == 1);
    CHECK(HandCount(s, 0, kOriss) == 0);
    CHECK(GraveCount(s, 0, kOriss) == 2);
    CHECK(SpendGrandeurActivations(s, 0, 10, PermAbilityMode::Grandeur, 1) == 0);
    CHECK(AllSpellsCastLocked(s, 1));
}

// ---- Linessa --------------------------------------------------------------------------------------------------------

TEST_CASE("P10 Linessa grandeur: the target returns a creature, an artifact, an enchantment and a land (prediction rule)")
{
    GameState s = GState();
    GAdd(s, kLinessa, 10);
    s.players[0].hand.push_back(GZone(kLinessa, 11));
    GAdd(s, "Flinthoof Boar", 30, 1);                       // MV 2
    GAdd(s, "Llanowar Elves", 31, 1);                       // MV 1: the cheaper creature
    GAdd(s, "Sol Ring", 32, 1);
    GAdd(s, "Mind Stone", 33, 1, false, /*tapped=*/true);   // tapped beats untapped
    GAdd(s, "Cryptolith Rite", 34, 1);
    GAdd(s, "Forest", 35, 1);
    GAdd(s, "Forest", 36, 1, false, /*tapped=*/true);
    GAdd(s, "Island", 37, 0);                               // ours: untouched
    {
        ThresholdLootTargetScope pin(1);
        ApplyPermAbility(s, 0, 10, PermAbilityMode::Grandeur);
    }
    CHECK(GraveCount(s, 0, kLinessa) == 1);
    CHECK(OnBattlefield(s, 30));
    CHECK_FALSE(OnBattlefield(s, 31));
    CHECK(OnBattlefield(s, 32));
    CHECK_FALSE(OnBattlefield(s, 33));
    CHECK_FALSE(OnBattlefield(s, 34));
    CHECK(OnBattlefield(s, 35));
    CHECK_FALSE(OnBattlefield(s, 36));
    CHECK(OnBattlefield(s, 37));
    CHECK(OnBattlefield(s, 10));
    CHECK(s.players[1].hand.size() == 4u);
}

TEST_CASE("P10 Linessa grandeur: each step reads the board as it is then; a nontoken goes before a token")
{
    // Courser of Kruphix is the only creature AND the only enchantment: returned as the creature, the enchantment step
    // finds nothing.
    GameState s = GState();
    GAdd(s, kLinessa, 10);
    s.players[0].hand.push_back(GZone(kLinessa, 11));
    GAdd(s, "Courser of Kruphix", 30, 1);
    {
        ThresholdLootTargetScope pin(1);
        ApplyPermAbility(s, 0, 10, PermAbilityMode::Grandeur);
    }
    CHECK_FALSE(OnBattlefield(s, 30));
    CHECK(s.players[1].hand.size() == 1u);
    // A token Elves (MV 1) and a nontoken Boar (MV 2): the prediction rule returns the NONTOKEN first, whatever its
    // mana value (a token returned to hand ceases to exist; a card comes back).
    GameState t = GState();
    GAdd(t, kLinessa, 10);
    t.players[0].hand.push_back(GZone(kLinessa, 11));
    const int tok = GAdd(t, "Llanowar Elves", 40, 1);
    t.battlefield[static_cast<std::size_t>(tok)].is_token = true;
    GAdd(t, "Flinthoof Boar", 41, 1);
    CHECK(GrandeurReturnPick(t, std::vector<int>{ 1, 2 }) == 2);
    {
        ThresholdLootTargetScope pin(1);
        ApplyPermAbility(t, 0, 10, PermAbilityMode::Grandeur);
    }
    CHECK(OnBattlefield(t, 40));
    CHECK_FALSE(OnBattlefield(t, 41));
}

TEST_CASE("P10 Linessa variants: grandeur targets the opponent only (self deferred); X-bounce one variant per target")
{
    GameState s = GState();
    GAdd(s, kLinessa, 10);
    for (int k = 0; k < 5; ++k) { GAdd(s, "Island", 50 + k); }
    GAdd(s, "Llanowar Elves", 30, 1);   // MV 1
    GAdd(s, "Flinthoof Boar", 31, 1);   // MV 2
    s.players[0].hand.push_back(GZone(kLinessa, 11));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const std::vector<const Action*> g = ModeActs(acts, kLinessa, PermAbilityMode::Grandeur);
    REQUIRE(g.size() == 1u);
    CHECK(g[0]->draw_target == 1);
    CHECK(g[0]->chosen_x == 1);
    const std::vector<const Action*> xb = ModeActs(acts, kLinessa, PermAbilityMode::TapBounceMvX);
    bool elves = false, boar = false;
    for (const Action* a : xb)
    {
        if (a->sac_victim_id == 30) { elves = true; CHECK(a->chosen_x == 1); CHECK(a->cost.generic == 1); }
        if (a->sac_victim_id == 31) { boar = true; CHECK(a->chosen_x == 2); CHECK(a->cost.generic == 2); }
        CHECK(a->cost.blue == 2);
    }
    CHECK(elves);
    CHECK(boar);
    // Summoning sick: the {T} X-bounce is gone, the grandeur stays.
    GameState sick = s;
    sick.battlefield[0].entered_this_turn = true;
    const std::vector<Action> sacts = TurnSolver::CollectActionsForTest(sick, true);
    CHECK(ModeActs(sacts, kLinessa, PermAbilityMode::TapBounceMvX).empty());
    CHECK(ModeActs(sacts, kLinessa, PermAbilityMode::Grandeur).size() == 1u);
}

TEST_CASE("P10 Linessa X-bounce: the target's mana value is rechecked at resolution")
{
    GameState s = GState();
    GAdd(s, kLinessa, 10);
    GAdd(s, "Llanowar Elves", 30, 1);   // MV 1
    CHECK(TapBounceMvXTargetLive(s, 0, 30, 1));
    CHECK_FALSE(TapBounceMvXTargetLive(s, 0, 30, 2));
    CHECK(TapBounceMvXTargetLive(s, 0, 0, -1));
    {
        TapTargetPumpPinScope pin(30, 2);   // X paid = 2, the target's MV is 1: the ability does nothing
        ApplyPermAbility(s, 0, 10, PermAbilityMode::TapBounceMvX);
    }
    CHECK(OnBattlefield(s, 30));
    {
        TapTargetPumpPinScope pin(30, 1);
        ApplyPermAbility(s, 0, 10, PermAbilityMode::TapBounceMvX);
    }
    CHECK_FALSE(OnBattlefield(s, 30));
    CHECK(HandCount(s, 1, "Llanowar Elves") == 1);
}

// ---- Korlash --------------------------------------------------------------------------------------------------------

TEST_CASE("P10 Korlash: P/T = Swamps you control (a CDA); the opponent's Swamps do not count")
{
    GameState s = GState();
    const CardDefinition& kor = GDef(kKorlash);
    CHECK(DynamicBasePower(kor, s, 0) == 0);
    GAdd(s, "Swamp", 50);
    GAdd(s, "Swamp", 51);
    GAdd(s, "Forest", 52);
    GAdd(s, "Swamp", 53, 1);
    CHECK(DynamicBasePower(kor, s, 0) == 2);
    CHECK(DynamicBaseToughness(kor, s, 0) == 2);
    CHECK(DynamicBasePower(kor, s, 1) == 1);
}

TEST_CASE("P10 Korlash grandeur: up to two Swamp cards onto the battlefield tapped; only one when one is left")
{
    for (int in_lib = 1; in_lib <= 3; ++in_lib)
    {
        CAPTURE(in_lib);
        GameState s = GState();
        GAdd(s, "Swamp", 50);
        GAdd(s, kKorlash, 10, 0, /*sick=*/true);
        s.players[0].hand.push_back(GZone(kKorlash, 11));
        for (int k = 0; k < in_lib; ++k) { s.players[0].library.push_back(GZone("Swamp", 300 + k)); }
        REQUIRE(PermAbilitySourceLive(s, 0, 10, PermAbilityMode::GrandeurLandSearch, nullptr));
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 10, PermAbilityMode::Grandeur, nullptr));
        ApplyPermAbility(s, 0, 10, PermAbilityMode::GrandeurLandSearch);
        const int found = std::min(2, in_lib);
        CHECK(CountLands(s, 0, "Swamp", false) == 1 + found);
        CHECK(CountLands(s, 0, "Swamp", true) == found);
        CHECK(GraveCount(s, 0, kKorlash) == 1);
        CHECK(DynamicBasePower(GDef(kKorlash), s, 0) == 1 + found);
    }
}

TEST_CASE("P10 Korlash variants and lockstep: one no-target variant per K; apply and executor fetch the same lands")
{
    GameState s = GState();
    GAdd(s, "Swamp", 50);
    GAdd(s, "Swamp", 51);
    GAdd(s, kKorlash, 10);
    s.players[0].hand.push_back(GZone(kKorlash, 11));
    for (int k = 0; k < 3; ++k) { s.players[0].library.push_back(GZone("Swamp", 300 + k)); }
    const std::vector<const Action*> g =
        ModeActs(TurnSolver::CollectActionsForTest(s, true), kKorlash, PermAbilityMode::GrandeurLandSearch);
    REQUIRE(g.size() == 1u);
    CHECK(g[0]->draw_target == 0);
    CHECK(g[0]->chosen_x == 1);
    bool seen = false;
    for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (PlanAct(plan, PermAbilityMode::GrandeurLandSearch) == nullptr || plan.actions.size() != 1u) { continue; }
        seen = true;
        GameState t = s;
        TurnSolver::ApplyPlan(t, plan, true);
        CHECK(CountLands(t, 0, "Swamp", false) == 4);
        CHECK(CountLands(t, 0, "Swamp", true) == 2);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        GameState x = s;
        eng.TakeTurn(x, true, GResolveStack);
        CHECK(CountLands(x, 0, "Swamp", false) == 4);
        CHECK(GraveCount(x, 0, kKorlash) == 1);
        break;
    }
    CHECK(seen);
}

// ---- duel -----------------------------------------------------------------------------------------------------------

TEST_CASE("P10 duel Oriss grandeur: offered on the opponent's draw step; taking it locks X's casts and attacks")
{
    using duelhook::Window;
    GameState own = GDuelFresh(), X = GDuelFresh();
    GOurs(own, X, kOriss, 20);
    // No copy in hand: no option, no window bit from the grandeur.
    CHECK(CountLabelPrefix(GMenuAt(X, own, Window::DrawStep), std::string(kOriss) + " (grandeur") == 0);
    own.players[0].hand.push_back(GDef(kOriss).card);
    own.players[0].hand.back().m_number = 12;
    CHECK((opresp::Windows(own) & duelhook::WindowBit(Window::DrawStep)) != 0u);
    std::vector<duelresp::Option> m = GMenuAt(X, own, Window::DrawStep);
    REQUIRE(CountLabelPrefix(m, std::string(kOriss) + " (grandeur") == 1);
    CHECK(CountLabelPrefix(GMenuAt(X, own, Window::AfterAttackers), std::string(kOriss) + " (grandeur") == 1);
    const duelresp::Option* g = nullptr;
    for (const duelresp::Option& o : m) { if (o.label.rfind(std::string(kOriss) + " (grandeur", 0) == 0) { g = &o; } }
    REQUIRE(g != nullptr);
    CHECK(g->spell_def == nullptr);   // an ability: no counterspell answers it
    GameState x2 = X, own2 = own;
    if (g->pay_active) { g->pay_active(x2); }
    if (g->resolve) { g->resolve(x2); }
    if (g->pay) { g->pay(own2); }
    CHECK(AllSpellsCastLocked(x2, 0));
    CHECK(CantAttackThisTurn(x2, 0));
    CHECK(own2.players[0].hand.empty());
    CHECK(GraveCount(own2, 0, kOriss) == 1);
    // X locked and its attack already stopped: no further grandeur option, before or after attackers.
    CHECK(CountLabelPrefix(GMenuAt(x2, own, Window::BeginCombat), std::string(kOriss) + " (grandeur") == 0);
    CHECK(CountLabelPrefix(GMenuAt(x2, own, Window::AfterAttackers), std::string(kOriss) + " (grandeur") == 0);
}
