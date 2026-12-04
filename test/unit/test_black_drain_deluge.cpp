// Unit tests for Toxic Deluge in Black Drain (2026-12-04):
//   "As an additional cost to cast this spell, pay X life. All creatures get -X/-X until end of turn."
// USER 2026-12-04: "Toxic Deluge could be worth it with Wurm and opponent creatures, but that is the only case I can
// think of." The card stays goldfish_inert for every provider that does not opt in (Unpredictable Cyclone's ruling,
// USER 2026-10-27, is unchanged); BlackDrainProvider opts in (CastsModelledInertCard) and its removal prune offers
// the cast only with Massacre Wurm on our battlefield AND an opponent creature (MTG_BLACKDRAIN_REMOVAL_PRUNE).
//   * the life payment at the cast (rollout ApplyPlan), the -X/-X sweep (toughness <= X dies), Massacre Wurm's drain
//     per opponent death (including the CR 603.10a look-back when the Wurm dies in the same sweep), the undying
//     return of Geralf's Messenger (a new object, untouched by the -X/-X);
//   * the X menu: the distinct minimal death thresholds (the sound dominance fold), the unfolded range when a later
//     same-turn shrink is reachable, the life cap (X <= life - 1), and life-dependent toughness (Divinity of Pride);
//   * the provider gate and the Cyclone / default providers never casting it.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& TdDef(const std::string& name)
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

int g_ntd = 31000;
int TdPut(GameState& s, const std::string& name, int controller = 0)
{
    Permanent p;
    p.card             = TdDef(name).card;
    p.card.m_number    = g_ntd++;
    p.controller_index = controller;
    p.owner_index      = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
void TdHand(GameState& s, const std::string& name)
{
    Card c = TdDef(name).card; c.m_number = g_ntd++; s.players[0].hand.push_back(c);
}
GameState TdBoard(int swamps = 3)
{
    TdDef("Swamp");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 777;
    s.players[0].lands_played_this_turn = 1;   // no land drop: keeps the plan space small
    for (int k = 0; k < swamps; ++k) { TdPut(s, "Swamp"); }
    return s;
}
const Permanent* TdFind(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
const Permanent* TdFindName(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return &p; } }
    return nullptr;
}
// The X values of the Toxic Deluge casts the enumeration offers (sorted).
std::vector<int> DelugeXs(const GameState& s)
{
    std::vector<int> xs;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Toxic Deluge") { xs.push_back(a.chosen_x); }
    }
    std::sort(xs.begin(), xs.end());
    return xs;
}
struct PruneArm
{
    std::int8_t saved;
    explicit PruneArm(int v) : saved(heurarm::t_arm[heurarm::BLACKDRAIN_REMOVAL_PRUNE])
    { heurarm::t_arm[heurarm::BLACKDRAIN_REMOVAL_PRUNE] = static_cast<std::int8_t>(v); }
    ~PruneArm() { heurarm::t_arm[heurarm::BLACKDRAIN_REMOVAL_PRUNE] = saved; }
};
struct FoldArm
{
    std::int8_t saved;
    explicit FoldArm(int v) : saved(heurarm::t_arm[heurarm::TOXIC_DELUGE_X_FOLD])
    { heurarm::t_arm[heurarm::TOXIC_DELUGE_X_FOLD] = static_cast<std::int8_t>(v); }
    ~FoldArm() { heurarm::t_arm[heurarm::TOXIC_DELUGE_X_FOLD] = saved; }
};
} // namespace

TEST_CASE("Toxic Deluge: params -- still goldfish_inert (Cyclone), the sweep is modelled behind its own param")
{
    const CardDefinition& d = TdDef("Toxic Deluge");
    CHECK(d.params.goldfish_inert);
    CHECK(d.params.pay_x_life_all_creatures_minus_x);
    CHECK_FALSE(CastableOnItsOwn(d));
    CHECK(AllCreaturesMinusXLifeCost(d, 4) == 4);
    CHECK(AllCreaturesMinusXLifeCost(TdDef("Doom Blade"), 4) == 0);
    GameState s = TdBoard(0);
    s.players[0].life = 5;
    CHECK(AllCreaturesMinusXLifePayable(s, 0, d, 4));
    CHECK_FALSE(AllCreaturesMinusXLifePayable(s, 0, d, 5));   // paying to 0 loses before the sweep resolves
    CHECK(AllCreaturesMinusXLifePayable(s, 0, d, 0));
}

TEST_CASE("Toxic Deluge sweep: toughness <= X dies; Wurm drains per opponent death; Messenger returns through undying")
{
    GameState s = TdBoard(0);
    const int wurm  = TdPut(s, "Massacre Wurm");          // 6/5
    const int msg   = TdPut(s, "Geralf's Messenger");     // 3/2, undying
    const int hawk  = TdPut(s, "Vampire Nighthawk");      // 2/3
    const int boar  = TdPut(s, "Flinthoof Boar", 1);      // 2/2 (theirs)
    const int merch = TdPut(s, "Gray Merchant of Asphodel", 1);   // 2/4 (theirs)
    const CardDefinition& d = TdDef("Toxic Deluge");

    GameState r = s;
    const int died = ResolveAllCreaturesMinusX(r, 0, d, 3);
    CHECK(died == 3);                                      // Messenger, Nighthawk, Boar
    CHECK(TdFind(r, hawk) == nullptr);
    CHECK(TdFind(r, boar) == nullptr);
    const Permanent* m = TdFindName(r, "Geralf's Messenger");
    REQUIRE(m != nullptr);                                 // undying: back with a +1/+1 counter ...
    CHECK(PlusCountersOn(*m) == 1);
    CHECK(m->temp_tough_bonus == 0);                       // ... as a NEW object the -3/-3 never touched
    (void)msg;
    const Permanent* w = TdFind(r, wurm);
    REQUIRE(w != nullptr);
    CHECK(w->EffectiveToughness() == 2);                   // 6/5 -> 3/2 until end of turn
    CHECK(w->EffectivePower() == 3);
    const Permanent* g = TdFind(r, merch);
    REQUIRE(g != nullptr);
    CHECK(g->EffectiveToughness() == 1);
    CHECK(r.players[1].life == 20 - 2 - 2);                // Wurm on the Boar, Messenger's undying ETB
    CHECK(r.players[0].life == 20);                        // the LIFE is a cost, paid at the cast, not here

    // Executor twin: EffectHandler resolves the same stack entry the cast site builds (chosen_x = X).
    GameState ex = s;
    TdHand(ex, "Toxic Deluge");
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = ex.players[0].hand.back();
    ex.players[0].hand.pop_back();
    e.controller_index = 0;
    e.chosen_x = 3;
    EffectHandler::Resolve(ex, e, d);
    CHECK(ex.players[1].life == r.players[1].life);
    CHECK(TdFind(ex, boar) == nullptr);
    CHECK(TdFind(ex, hawk) == nullptr);
    REQUIRE(TdFind(ex, wurm) != nullptr);
    CHECK(TdFind(ex, wurm)->EffectiveToughness() == 2);
}

TEST_CASE("Toxic Deluge X = Wurm's toughness: the Wurm dies WITH the opponent creatures and still sees them (CR 603.10a)")
{
    GameState s = TdBoard(0);
    TdPut(s, "Massacre Wurm");                 // 6/5
    TdPut(s, "Flinthoof Boar", 1);             // 2/2
    TdPut(s, "Gray Merchant of Asphodel", 1);  // 2/4
    GameState r = s;
    CHECK(ResolveAllCreaturesMinusX(r, 0, TdDef("Toxic Deluge"), 5) == 3);
    CHECK(TdFindName(r, "Massacre Wurm") == nullptr);
    CHECK(r.players[1].life == 20 - 2 - 2);    // both opponent deaths drain: the Wurm left simultaneously
}

TEST_CASE("Toxic Deluge rollout: the cast pays X life, then the sweep resolves")
{
    GameState s = TdBoard(3);
    TdPut(s, "Massacre Wurm");
    const int boar = TdPut(s, "Flinthoof Boar", 1);
    TdHand(s, "Toxic Deluge");
    const BlackDrainProvider bd;
    s.m_provider = &bd;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool hit = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Toxic Deluge" && a.chosen_x == 2)
            { hit = true; }
        }
        if (!hit) { continue; }
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        CHECK(ro.players[0].life == 18);           // X = 2 life paid
        CHECK(TdFind(ro, boar) == nullptr);
        CHECK(ro.players[1].life == 18);           // the Wurm drain
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Toxic Deluge X menu: the distinct minimal death thresholds; unfolded with a later shrink; capped by life")
{
    GameState s = TdBoard(0);
    TdPut(s, "Massacre Wurm");                 // dies at 5
    TdPut(s, "Flinthoof Boar", 1);             // dies at 2
    TdPut(s, "Gray Merchant of Asphodel", 1);  // dies at 4
    // Folded: one X per distinct death set -- {} at 0, {Boar} at 2, {Boar, Merchant} at 4, everything at 5.
    CHECK(AllCreaturesMinusXCandidates(s, 0, /*fold=*/true) == std::vector<int>{0, 2, 4, 5});
    // Unfolded (fold off, a later shrink reachable, or the human menu): every X up to the top threshold.
    CHECK(AllCreaturesMinusXCandidates(s, 0, /*fold=*/false) == std::vector<int>{0, 1, 2, 3, 4, 5});
    // Life caps X at life - 1 (paying to 0 loses before the sweep resolves).
    s.players[0].life = 4;
    CHECK(AllCreaturesMinusXCandidates(s, 0, true) == std::vector<int>{0, 2});
    CHECK(AllCreaturesMinusXCandidates(s, 0, false) == std::vector<int>{0, 1, 2, 3});
    // No creature anywhere: only X = 0.
    GameState e = TdBoard(0);
    CHECK(AllCreaturesMinusXCandidates(e, 0, true) == std::vector<int>{0});

    // A later same-turn shrink of a survivor (Liliana of the Dark Realms' -3 in hand) breaks the dominance: a larger
    // X that kills the same creatures leaves the Merchant smaller for her -X/-X.
    CHECK_FALSE(MinusXSurvivorShrinkMatters(s, 0));
    TdHand(s, "Liliana of the Dark Realms");
    CHECK(MinusXSurvivorShrinkMatters(s, 0));
    // One Toxic Deluge in hand is the cast itself; a SECOND copy is a later shrink.
    GameState t = TdBoard(0);
    TdHand(t, "Toxic Deluge");
    CHECK_FALSE(MinusXSurvivorShrinkMatters(t, 0));
    TdHand(t, "Toxic Deluge");
    CHECK(MinusXSurvivorShrinkMatters(t, 0));
}

TEST_CASE("Toxic Deluge X menu: life-dependent toughness (Divinity of Pride loses +4/+4 below 25 life)")
{
    GameState s = TdBoard(0);
    s.players[0].life = 26;
    TdPut(s, "Divinity of Pride");   // 4/4, +4/+4 at 25+ life: 8/8 now
    // X = 1 -> 25 life, 8/8 -1 = 7: lives. X = 2 -> 24 life, 4/4 -2 = 2: lives. X = 4 -> 22 life, 4/4 -4 = 0: dies.
    CHECK(AllCreaturesMinusXCandidates(s, 0, true) == std::vector<int>{0, 4});
}

TEST_CASE("Toxic Deluge provider gate: BlackDrainProvider offers it only with Wurm out AND an opponent creature")
{
    const BlackDrainProvider bd;
    GameState s = TdBoard(3);
    s.m_provider = &bd;
    TdHand(s, "Toxic Deluge");
    TdPut(s, "Geralf's Messenger");            // 3/2
    // Default (MTG_BLACKDRAIN_DELUGE_UNDYING on): a counterless undying Messenger is the USER's re-drain exception,
    // so the sweep is offered without Wurm (X = 2 kills it; it returns and drains 2).
    CHECK(DelugeXs(s) == std::vector<int>{0, 2});
    heurarm::t_arm[heurarm::BLACKDRAIN_DELUGE_UNDYING] = 0;    // the strict rule: Wurm + an opponent creature only
    CHECK(DelugeXs(s).empty());                // no Wurm, no opponent creature
    TdPut(s, "Flinthoof Boar", 1);
    CHECK(DelugeXs(s).empty());                // an opponent creature, no Wurm
    {
        PruneArm off(0);                       // =0 restores it as freely castable
        CHECK(DelugeXs(s) == std::vector<int>{0, 2});
    }
    TdPut(s, "Massacre Wurm");
    CHECK(DelugeXs(s) == std::vector<int>{0, 2, 5});   // Boar + Messenger at 2, the Wurm at 5
    {
        FoldArm off(0);                        // the fold's lever: every X up to the top threshold
        CHECK(DelugeXs(s) == std::vector<int>{0, 1, 2, 3, 4, 5});
    }
    // Wurm but no opponent creature: not offered.
    GameState t = TdBoard(3);
    t.m_provider = &bd;
    TdHand(t, "Toxic Deluge");
    TdPut(t, "Massacre Wurm");
    CHECK(DelugeXs(t).empty());
    CHECK(bd.CastsModelledInertCard(TdDef("Toxic Deluge")));
    CHECK_FALSE(bd.CastsModelledInertCard(TdDef("Memory Lapse")));
    heurarm::t_arm[heurarm::BLACKDRAIN_DELUGE_UNDYING] = -1;
}

TEST_CASE("Toxic Deluge: the Cyclone provider and the default provider never cast it")
{
    const CycloneProvider cy;
    GameState s = TdBoard(3);
    TdHand(s, "Toxic Deluge");
    TdPut(s, "Massacre Wurm");
    TdPut(s, "Flinthoof Boar", 1);
    CHECK(DelugeXs(s).empty());                // default provider
    s.m_provider = &cy;
    CHECK(DelugeXs(s).empty());
    CHECK_FALSE(cy.CastsModelledInertCard(TdDef("Toxic Deluge")));
    PruneArm off(0);
    CHECK(DelugeXs(s).empty());                // the Black Drain lever does not reach another provider
}
