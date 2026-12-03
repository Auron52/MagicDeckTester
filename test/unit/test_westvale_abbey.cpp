// Westvale Abbey // Ormendahl, Profane Prince (Clerics E, 2026-12-02):
//   "{T}: Add {C}.
//    {5}, {T}, Pay 1 life: Create a 1/1 white and black Human Cleric creature token.
//    {5}, {T}, Sacrifice five creatures: Transform this land, then untap it."
//   Ormendahl: 9/7 Legendary Demon, flying, lifelink, indestructible, haste.
//
// These pin:
//   1. the token: payable with five OTHER mana sources (the Abbey never funds itself), not with four; Pay 1 life
//      is a cost (illegal at life 0); a 1/1 white AND black Human Cleric, sick; both worlds agree;
//   2. the transform: same object (number kept), untapped, a 9/7 haste creature that can attack the turn the Abbey
//      was played, no enter trigger, no longer a land, mana value 0, not a Cleric;
//   3. the five bodies: a pinned spec sacrifices exactly its bodies; a stale spec pays nothing in either world;
//      four creatures offer nothing;
//   4. the variant axis: identical bodies fold; the readiness dominance fold; every variant realises the same
//      board in both worlds and nothing applies unpinned;
//   5. simultaneity: Fiend Hunter among the five returns its card after all five are gone (a Soul Warden in the
//      same cost does not see it enter);
//   6. Ormendahl: the legend rule with a second one; sacrificed it is a Westvale Abbey card in the graveyard;
//      its lifelink is ONE gain event;
//   7. site 9: a creature cast that brings the count to five marks the plan, and the continuation offers the
//      transform;
//   8. the Bloodsun land-key classification of the new keys;
//   9. human play: five `sacrifice` prompts, forced when only the owed bodies remain;
//  10. ClericsProvider: the restricted main 2 opens for a payable Abbey and admits its token and transform.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "cards/LandAbilityClasses.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/GreedyWindow.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace
{

constexpr const char* kAbbey  = "Westvale Abbey";
constexpr const char* kOrmen  = "Ormendahl, Profane Prince";
constexpr const char* kWarden = "Soul Warden";

void EnsureCardsWv()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefWv(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

const ClericsProvider& CL()
{
    static const ClericsProvider p;
    return p;
}

struct ArmWv
{
    heurarm::Slot slot;
    ArmWv(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmWv() { heurarm::t_arm[slot] = -1; }
};

GameState FreshWv(bool main2 = false, int life = 20)
{
    EnsureCardsWv();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.game_seed           = 5151;
    s.phase               = main2 ? Phase::PostCombatMain : Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &CL();
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefWv("Plains").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

int PutWv(GameState& s, const std::string& name, int number, bool sick = false, bool tapped = false)
{
    Permanent p;
    p.card              = DefWv(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    p.tapped            = tapped;
    s.battlefield.push_back(p);
    return number;
}

void HandWv(GameState& s, const std::string& name, int number)
{
    Card c = DefWv(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

void Plains(GameState& s, int n, int first = 50)
{
    for (int k = 0; k < n; ++k) { PutWv(s, "Plains", first + k); }
}

const Permanent* FindWv(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool IsXform(const Action& a)
{ return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapSacTransform; }
bool IsAbbeyToken(const Action& a)
{ return a.kind == Action::Kind::TapForTokenPay && a.card_name == kAbbey; }

std::vector<Action> XformActions(const std::vector<TurnSolver::Plan>& plans)
{
    std::vector<Action> out;
    for (const TurnSolver::Plan& p : plans) { for (const Action& a : p.actions) { if (IsXform(a)) { out.push_back(a); } } }
    return out;
}

// The plan whose only action satisfies `pred` (no land), optionally with spec `spec`.
template <class Pred>
const TurnSolver::Plan* Sole(const std::vector<TurnSolver::Plan>& plans, Pred pred, int spec = -1)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || !pred(p.actions[0]) || !p.land_to_play.empty()) { continue; }
        if (spec >= 0 && p.actions[0].steal_spec != spec) { continue; }
        return &p;
    }
    return nullptr;
}

int CountName(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.m_name == name) { ++n; } }
    return n;
}

void ResolveAllWv(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

void ApplyNoCont(GameState& r, const TurnSolver::Plan& line0, bool pre)
{
    TurnSolver::Plan line = line0;
    if (line.bp_choice < 0) { line.bp_choice = TurnSolver::kBpEmptyChoice; line.bp_all = true; }
    TurnSolver::ApplyPlan(r, line, pre);
}

void BothWorlds(const GameState& s, const TurnSolver::Plan& line0, bool pre, GameState& roll, GameState& exec)
{
    TurnSolver::Plan line = line0;
    if (line.bp_choice < 0) { line.bp_choice = TurnSolver::kBpEmptyChoice; line.bp_all = true; }
    roll = s;
    {
        greedywindow::Frame frame(3);
        TurnSolver::ApplyPlan(roll, line, pre);
    }
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    eng.SetSearchPostCombat(true);
    MtgTestSeam::CommitPhasePlan(eng, line, pre);
    exec = s;
    eng.TakeTurn(exec, pre, ResolveAllWv);
}

void SameBoard(const GameState& roll, const GameState& exec)
{
    CHECK(roll.players[0].life == exec.players[0].life);
    CHECK(roll.battlefield.size() == exec.battlefield.size());
    for (const Permanent& q : roll.battlefield)
    {
        if (q.is_token) { continue; }
        const Permanent* e = FindWv(exec, q.card.m_number);
        REQUIRE(e != nullptr);
        CHECK(e->tapped == q.tapped);
        CHECK(e->card.m_name == q.card.m_name);
    }
    CHECK(roll.players[0].graveyard.size() == exec.players[0].graveyard.size());
}

}   // namespace

// ---- 0. card data ----------------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: card data -- front land with the token and transform params, Ormendahl back face")
{
    EnsureCardsWv();
    const CardDefinition& w = DefWv(kAbbey);
    CHECK(w.card.IsLand());
    CHECK(w.params.tap_token_cost.has_value());
    CHECK(w.params.tap_token_cost->ManaValue() == 5);
    CHECK(w.params.tap_token_life_cost == 1);
    CHECK(w.params.tap_sac_transform_count == 5);
    REQUIRE(w.params.tap_sac_transform_cost.has_value());
    CHECK(w.params.tap_sac_transform_cost->ManaValue() == 5);
    CHECK(w.params.tap_sac_transform_untap);
    CHECK(w.params.transform_back_name.empty());           // never Bloodline Keeper's {T}-less transform
    CHECK(PermAbilityTaps(PermAbilityMode::TapSacTransform)); // the Abbey's own {T}
    const CardDefinition& o = DefWv(kOrmen);
    CHECK(o.card.IsCreature());
    CHECK_FALSE(o.card.IsLand());
    CHECK(o.card.m_power.value_or(-1) == 9);
    CHECK(o.card.m_toughness.value_or(-1) == 7);
    for (Keyword k : { Keyword::Flying, Keyword::Lifelink, Keyword::Indestructible, Keyword::Haste })
    { CHECK(o.card.HasKeyword(k)); }
    CHECK(o.card.HasColor(Color::Black));
    CHECK_FALSE(CardHasSubtype(o.card, "Cleric"));
    CHECK(o.card.m_mana_cost.ManaValue() == 0);
    CHECK(o.params.transform_front_name == kAbbey);
    const std::vector<std::string> backs = CardDatabase::Instance().MdfcBackFaceNames();
    CHECK(std::find(backs.begin(), backs.end(), kOrmen) != backs.end());
}

// ---- 1. the token ----------------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: token -- five other mana sources pay, four do not; the Abbey never funds itself")
{
    for (int plains : { 5, 4 })
    {
        GameState s = FreshWv();
        PutWv(s, kAbbey, 1);
        Plains(s, plains);
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        const TurnSolver::Plan* tok = Sole(plans, IsAbbeyToken);
        INFO("plains=" << plains);
        if (plains == 4) { CHECK(tok == nullptr); CHECK_FALSE(FindWv(s, 1)->tapped); continue; }
        REQUIRE(tok != nullptr);
        GameState roll, exec;
        BothWorlds(s, *tok, true, roll, exec);
        for (const GameState* g : { &roll, &exec })
        {
            INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
            CHECK(g->players[0].life == 19);                     // Pay 1 life
            CHECK(FindWv(*g, 1)->tapped);
            const Permanent* t = nullptr;
            for (const Permanent& q : g->battlefield) { if (q.is_token) { t = &q; } }
            REQUIRE(t != nullptr);
            CHECK(t->card.m_power.value_or(-1) == 1);
            CHECK(t->card.m_toughness.value_or(-1) == 1);
            CHECK(t->card.HasColor(Color::White));
            CHECK(t->card.HasColor(Color::Black));
            CHECK(CardHasSubtype(t->card, "Human"));
            CHECK(CardHasSubtype(t->card, "Cleric"));
            CHECK(t->entered_this_turn);
        }
        SameBoard(roll, exec);
    }
}

TEST_CASE("Westvale Abbey: token -- a Soul Warden gains 1 back; at life 0 the life cost cannot be paid")
{
    {
        GameState s = FreshWv();
        PutWv(s, kAbbey, 1);
        PutWv(s, kWarden, 2);
        Plains(s, 5);
        const std::vector<TurnSolver::Plan> tok_plans = TurnSolver::EnumerateMainPlans(s, true);   // owned: the result points into it
        const TurnSolver::Plan* tok = Sole(tok_plans, IsAbbeyToken);
        REQUIRE(tok != nullptr);
        GameState r = s;
        ApplyNoCont(r, *tok, true);
        CHECK(r.players[0].life == 20);   // -1 (cost) +1 (Warden sees the token enter)
    }
    {
        GameState s = FreshWv(false, /*life=*/0);
        PutWv(s, kAbbey, 1);
        Plains(s, 5);
        CHECK_FALSE(TapTokenSourceLive(s, *FindWv(s, 1), DefWv(kAbbey)));
        CHECK(Sole(TurnSolver::EnumerateMainPlans(s, true), IsAbbeyToken) == nullptr);
    }
}

// ---- 2. the transform ----------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: transform -- same object, untapped 9/7 haste attacker, no enter trigger, not a land")
{
    GameState s = FreshWv();
    PutWv(s, kAbbey, 1, /*sick=*/true);                     // played this turn
    Plains(s, 5);
    PutWv(s, kWarden, 2);                                    // survives: a sixth creature, a Warden watching
    for (int k = 0; k < 5; ++k) { PutWv(s, "Soul's Attendant", 10 + k, true); }
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    // The fold: five identical sick Attendants are one class; the Warden is another (ready, different name).
    const TurnSolver::Plan* line = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || !IsXform(p.actions[0])) { continue; }
        const std::vector<int> b = ResolveTapSacBodies(s, 0, *stealspec::Get(p.actions[0].steal_spec));
        bool warden = false;
        for (int i : b) { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 2) { warden = true; } }
        if (!warden) { line = &p; }
    }
    REQUIRE(line != nullptr);
    GameState roll, exec;
    BothWorlds(s, *line, true, roll, exec);
    for (const GameState* g : { &roll, &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
        const Permanent* o = FindWv(*g, 1);
        REQUIRE(o != nullptr);
        CHECK(o->card.m_name == kOrmen);
        CHECK_FALSE(o->tapped);
        CHECK_FALSE(o->card.IsLand());
        CHECK(o->card.IsCreature());
        CHECK(CanAttackFull(*o, g->battlefield, 0));        // haste: the Abbey entered this turn
        CHECK(g->players[0].life == 20);                      // no Warden trigger: not an entering
        CHECK(CountName(*g, "Soul's Attendant") == 0);
        CHECK(FindWv(*g, 2) != nullptr);
        CHECK(o->card.m_mana_cost.ManaValue() == 0);
        CHECK_FALSE(CardHasSubtype(o->card, "Cleric"));
        int ss = 0;
        for (const Card& c : g->players[0].graveyard) { if (c.m_name == "Soul's Attendant") { ++ss; } }
        CHECK(ss == 5);
    }
    SameBoard(roll, exec);
}

// ---- 3. the five bodies ----------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: four creatures offer no transform; a stale spec pays nothing in either world")
{
    {
        GameState s = FreshWv();
        PutWv(s, kAbbey, 1);
        Plains(s, 5);
        for (int k = 0; k < 4; ++k) { PutWv(s, kWarden, 10 + k); }
        CHECK(XformActions(TurnSolver::EnumerateMainPlans(s, true)).empty());
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapSacTransform));
    }
    GameState s = FreshWv();
    PutWv(s, kAbbey, 1);
    Plains(s, 5);
    for (int k = 0; k < 5; ++k) { PutWv(s, kWarden, 10 + k); }
    const std::vector<TurnSolver::Plan> line_plans = TurnSolver::EnumerateMainPlans(s, true);   // owned: the result points into it
    const TurnSolver::Plan* line = Sole(line_plans, IsXform);
    REQUIRE(line != nullptr);
    // Make the spec stale: one Warden leaves before the activation.
    GameState st = s;
    st.battlefield.erase(std::remove_if(st.battlefield.begin(), st.battlefield.end(),
                         [](const Permanent& q) { return q.card.m_number == 14; }), st.battlefield.end());
    {
        const StealPinScope pin(0, line->actions[0].steal_spec);
        CHECK_FALSE(PermAbilitySourceLive(st, 0, 1, PermAbilityMode::TapSacTransform));
    }
    GameState roll, exec;
    BothWorlds(st, *line, true, roll, exec);
    for (const GameState* g : { &roll, &exec })
    {
        CHECK(FindWv(*g, 1)->card.m_name == kAbbey);
        CHECK_FALSE(FindWv(*g, 1)->tapped);
        CHECK(CountName(*g, kWarden) == 4);
        int tapped = 0;
        for (const Permanent& q : g->battlefield) { if (q.tapped) { ++tapped; } }
        CHECK(tapped == 0);                                   // no mana paid either
    }
}

// ---- 4. the variant axis ---------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: identical bodies fold; the readiness dominance fold keeps only undominated vectors")
{
    {
        // Seven identical ready Wardens: ONE class, one variant.
        GameState s = FreshWv();
        PutWv(s, kAbbey, 1);
        Plains(s, 5);
        for (int k = 0; k < 7; ++k) { PutWv(s, kWarden, 10 + k); }
        std::set<std::string> specs;
        for (const Action& a : XformActions(TurnSolver::EnumerateMainPlans(s, true))) { specs.insert(StealSpecText(a.steal_spec)); }
        CHECK(specs.size() == 1u);
    }
    {
        // Wardens: 2 X (tapped + new), 2 T (tapped), 2 U (untapped + new), 2 S (untapped). Undominated vectors of
        // five: X=2 always, then (t,u,s) with t+u+s=3, s>0 only if t=2 and u=2 (impossible with 3) -> (2,1,0),
        // (1,2,0) -- exactly two.
        GameState s = FreshWv();
        PutWv(s, kAbbey, 1);
        Plains(s, 5);
        PutWv(s, kWarden, 10, true, true);  PutWv(s, kWarden, 11, true, true);
        PutWv(s, kWarden, 12, false, true); PutWv(s, kWarden, 13, false, true);
        PutWv(s, kWarden, 14, true, false); PutWv(s, kWarden, 15, true, false);
        PutWv(s, kWarden, 16, false, false); PutWv(s, kWarden, 17, false, false);
        std::set<std::string> specs;
        for (const Action& a : XformActions(TurnSolver::EnumerateMainPlans(s, true)))
        {
            specs.insert(StealSpecText(a.steal_spec));
            const std::vector<int> b = ResolveTapSacBodies(s, 0, *stealspec::Get(a.steal_spec));
            REQUIRE(b.size() == 5u);
            int x = 0, strong = 0;
            for (int i : b)
            {
                const int r = TapSacReadiness(s.battlefield[static_cast<std::size_t>(i)]);
                if (r == 0) { ++x; }
                if (r == 3) { ++strong; }
            }
            CHECK(x == 2);
            CHECK(strong == 0);
        }
        CHECK(specs.size() == 2u);
    }
}

TEST_CASE("Westvale Abbey: every transform plan realises the same board in both worlds; nothing unpinned")
{
    for (bool main2 : { false, true })
    {
        GameState s = FreshWv(main2);
        PutWv(s, kAbbey, 1);
        Plains(s, 6);
        PutWv(s, kWarden, 10);
        PutWv(s, kWarden, 11, true);
        PutWv(s, "Voice of the Blessed", 12);
        PutWv(s, "Soul's Attendant", 13, false, true);
        PutWv(s, "Auriok Champion", 14);
        PutWv(s, "Speaker of the Heavens", 15);
        const long long before = g_tap_sac_unpinned.load();
        int checked = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, !main2))
        {
            if (std::none_of(p.actions.begin(), p.actions.end(), IsXform)) { continue; }
            GameState roll, exec;
            BothWorlds(s, p, !main2, roll, exec);
            INFO("main2=" << main2 << " plan " << checked);
            SameBoard(roll, exec);
            CHECK(FindWv(roll, 1)->card.m_name == kOrmen);
            if (++checked >= 40) { break; }
        }
        CHECK(checked > 0);
        CHECK(g_tap_sac_unpinned.load() == before);
    }
}

// ---- 5. simultaneity ---------------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: Fiend Hunter in the five returns its card after all five leave; a Warden among them sees nothing")
{
    GameState s = FreshWv();
    PutWv(s, kAbbey, 1);
    Plains(s, 5);
    PutWv(s, "Fiend Hunter", 20);
    // Fiend Hunter's linked exile: an own Soul's Attendant parked under it (the resolver the ETB uses).
    PutWv(s, "Soul's Attendant", 30);
    ResolveEtbExileNonlandUntilLeaves(s, 0, 20, "Fiend Hunter", ExileUntilLeavesPin(30));
    REQUIRE(FindWv(s, 30) == nullptr);
    for (int k = 0; k < 4; ++k) { PutWv(s, kWarden, 10 + k); }
    const std::vector<TurnSolver::Plan> line_plans = TurnSolver::EnumerateMainPlans(s, true);   // owned: the result points into it
    const TurnSolver::Plan* line = Sole(line_plans, IsXform);
    REQUIRE(line != nullptr);
    GameState roll, exec;
    BothWorlds(s, *line, true, roll, exec);
    for (const GameState* g : { &roll, &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
        CHECK(FindWv(*g, 30) != nullptr);                     // the exiled card returned
        CHECK(CountName(*g, kWarden) == 0);
        CHECK(g->players[0].life == 20);                      // no Warden saw it enter
    }
}

// ---- 6. Ormendahl ------------------------------------------------------------------------------------------

TEST_CASE("Ormendahl: a second one meets the legend rule; sacrificed it is a Westvale Abbey card")
{
    GameState s = FreshWv();
    PutWv(s, kOrmen, 2);                                     // the other Abbey, already transformed
    PutWv(s, kAbbey, 1);
    Plains(s, 5);
    for (int k = 0; k < 5; ++k) { PutWv(s, kWarden, 10 + k); }
    // The variant that sacrifices the old Ormendahl and four Wardens.
    const TurnSolver::Plan* eats = nullptr;
    const TurnSolver::Plan* keeps = nullptr;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);   // owned: eats/keeps point into it
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || !IsXform(p.actions[0])) { continue; }
        const std::vector<int> b = ResolveTapSacBodies(s, 0, *stealspec::Get(p.actions[0].steal_spec));
        bool o = false;
        for (int i : b) { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 2) { o = true; } }
        (o ? eats : keeps) = &p;
    }
    REQUIRE(eats != nullptr);
    REQUIRE(keeps != nullptr);
    {
        GameState r = s;
        ApplyNoCont(r, *eats, true);
        CHECK(CountName(r, kOrmen) == 1);
        bool abbey_card = false;
        for (const Card& c : r.players[0].graveyard) { if (c.m_number == 2) { abbey_card = c.m_name == kAbbey; } }
        CHECK(abbey_card);
    }
    {
        GameState r = s;
        ApplyNoCont(r, *keeps, true);
        CHECK(CountName(r, kOrmen) == 1);                     // the legend rule kept one
    }
}

TEST_CASE("Ormendahl: lifelink is ONE gain event of 9 (one Voice counter)")
{
    GameState s = FreshWv();
    PutWv(s, kOrmen, 1);
    PutWv(s, "Voice of the Blessed", 2, /*sick=*/true);
    const int before = PlusCountersOn(*FindWv(s, 2));
    GainLife(s, 0, 9);   // what the shared combat core does with a lifelink creature's damage
    CHECK(s.players[0].life == 29);
    CHECK(PlusCountersOn(*FindWv(s, 2)) == before + 1);
}

// ---- 7. site 9 -----------------------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: a cast that brings five creatures opens site 9, and the continuation offers the transform")
{
    GameState s = FreshWv();
    PutWv(s, kAbbey, 1);
    Plains(s, 6);
    for (int k = 0; k < 4; ++k) { PutWv(s, kWarden, 10 + k); }
    HandWv(s, kWarden, 30);
    CHECK(XformActions(TurnSolver::EnumerateMainPlans(s, true)).empty());
    const TurnSolver::Plan* cast = nullptr;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);   // owned: cast points into it
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() == 1 && p.actions[0].kind == Action::Kind::CastFromHand && p.land_to_play.empty())
        { cast = &p; }
    }
    REQUIRE(cast != nullptr);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *cast) & (1 << 9)) != 0);
    const std::vector<uint64_t> k0 = TurnSolver::SnapshotActivatableAbilities(s);
    GameState r = s;
    ApplyNoCont(r, *cast, true);
    CHECK(TurnSolver::SnapshotActivatableAbilities(r) != k0);
    CHECK_FALSE(XformActions(TurnSolver::EnumerateMainPlans(r, true)).empty());
}

// ---- 8. land-key classification --------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: every new land key is classified (Blood Sun)")
{
    for (const char* k : { "tap_token_color", "tap_token_life_cost", "tap_sac_transform_cost", "tap_sac_transform_count",
                           "tap_sac_transform_back_name", "tap_sac_transform_untap" })
    {
        INFO(k);
        CHECK(landloss::ClassifyLandKey(k) == landloss::LandKeyClass::SelfGuard);
    }
}

// ---- 9. human play -----------------------------------------------------------------------------------------

TEST_CASE("Westvale Abbey: human play -- five sacrifice prompts, forced when only the owed bodies remain")
{
    for (int bodies : { 6, 5 })
    {
        GameState s = FreshWv();
        PutWv(s, kAbbey, 1);
        Plains(s, 5);
        for (int k = 0; k < bodies; ++k) { PutWv(s, kWarden, 10 + k); }
        int prompts = 0;
        BounceChooser fn = [&](const GameState&, int, const std::string& src, const std::vector<int>& legal, int heur) -> int
        {
            CHECK(src == kAbbey);
            CHECK_FALSE(legal.empty());
            ++prompts;
            return heur;
        };
        BounceChooser* saved = g_play_sacrifice_chooser;
        g_play_sacrifice_chooser = &fn;
        {
            const StealPinScope pin(0, 0);   // unpinned: the human picks
            REQUIRE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapSacTransform));
            ApplyPermAbility(s, 0, 1, PermAbilityMode::TapSacTransform);
        }
        g_play_sacrifice_chooser = saved;
        INFO("bodies=" << bodies);
        CHECK(FindWv(s, 1)->card.m_name == kOrmen);
        CHECK(CountName(s, kWarden) == bodies - 5);
        CHECK(prompts == (bodies == 6 ? 5 : 0));
    }
}

// ---- 10. ClericsProvider -------------------------------------------------------------------------------------

TEST_CASE("ClericsProvider: the restricted main 2 opens for a payable Abbey and admits its token and transform; the lever closes it")
{
    GameState s = FreshWv(/*main2=*/true);
    PutWv(s, kAbbey, 1);
    Plains(s, 5);
    for (int k = 0; k < 5; ++k) { PutWv(s, kWarden, 10 + k, false, /*tapped=*/true); }   // they attacked
    HandWv(s, kWarden, 30);
    REQUIRE(CL().RestrictedSecondMainLive(s));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/false);
    bool empty_plan = false, xform = false, token = false;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.empty()) { empty_plan = true; }
        for (const Action& a : p.actions)
        {
            CHECK_MESSAGE(a.kind != Action::Kind::CastFromHand, "the restricted menu admitted a cast");
            if (IsXform(a)) { xform = true; }
            if (IsAbbeyToken(a)) { token = true; }
        }
    }
    // "Do nothing more" stays offered. The enumeration itself holds the pass only while the land drop is open (the
    // drop is spent here); every search host appends it when the list has none (IdlePassMissing ->
    // AppendIdlePassAxes), and element 0 of that pass is apply-empty (the group C Prophet test's shape).
    if (!empty_plan)
    {
        const std::vector<TurnSolver::Plan> pass = TurnSolver::IdlePassWithAxes(s);
        REQUIRE_FALSE(pass.empty());
        CHECK(pass.front().actions.empty());
    }
    CHECK(xform);
    CHECK(token);
    {
        const TurnSolver::Plan* line = Sole(plans, IsXform);
        REQUIRE(line != nullptr);
        GameState r = s;
        ApplyNoCont(r, *line, false);
        CHECK(FindWv(r, 1)->card.m_name == kOrmen);
        CHECK(CountName(r, kWarden) == 0);
    }
    {
        ArmWv off(heurarm::CLERICS_WESTVALE_M2, 0);
        CHECK_FALSE(CL().RestrictedSecondMainLive(s));
    }
    // Four Plains: neither ability is payable, so the window stays shut.
    GameState t = FreshWv(true);
    PutWv(t, kAbbey, 1);
    Plains(t, 4);
    for (int k = 0; k < 5; ++k) { PutWv(t, kWarden, 10 + k, false, true); }
    CHECK_FALSE(CL().RestrictedSecondMainLive(t));
}
