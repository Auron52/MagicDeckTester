// KEEP MANA phase B (2026-12-03): Eye of Ugin (the colorless-Eldrazi reducer and the {7},{T} tutor to hand),
// Kozilek, Butcher of Truth's cast-trigger draw, the legend rule on the deck's legends, the deck's provider routing,
// and THE KILL -- the Emrakul loop on the USER's minimal boards ("It can be Awakening and 10 mana or Awakening +
// Wilderness Reclamation and 7 mana"), played in BOTH worlds (the executor's GameEngine::PlayOutFrom and the
// rollout's SimulateToEnd).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
constexpr const char* kEye     = "Eye of Ugin";
constexpr const char* kEmrakul = "Emrakul, the Aeons Torn";
constexpr const char* kKozilek = "Kozilek, Butcher of Truth";
constexpr const char* kUlamog  = "Ulamog, the Ceaseless Hunger";

const CardDefinition& KDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    (void)loaded;
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card KCard(const std::string& name, int number)
{
    Card c = KDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& KPut(GameState& s, const std::string& name, int number, bool tapped = false, bool sick = false)
{
    Permanent p;
    p.card = KCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* KFind(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
template <class Zone>
int KCount(const Zone& zone, const std::string& name)
{
    return static_cast<int>(std::count_if(zone.begin(), zone.end(), [&](const Card& c) { return c.m_name.str() == name; }));
}
int KCountBoard(const GameState& s, const std::string& name)
{
    return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(),
                                          [&](const Permanent& p) { return p.controller_index == 0 && p.card.m_name.str() == name; }));
}
const Decklist& KeepManaDeck()
{
    static const Decklist d = [] {
        (void)KDef(kEye);
        return DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Keep Mana/Keep Mana.cod"));
    }();
    return d;
}
// A main-1 state of ours stamped with the Keep Mana deck's real traits (cost reducer, extra turn, graveyard
// shuffle, annihilator, the fold's crossing-land gate) and routed to its own provider.
GameState KBase(int turn)
{
    GameState s;
    GoldFishRunner::StampDeckTraits(s, KeepManaDeck());
    s.m_provider = &SelectDecisionProvider(KeepManaDeck());
    s.active_player_index = 0;
    s.turn_number = turn;
    s.on_the_play = true;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
std::vector<std::string> EyeTargets(const GameState& s)
{
    std::vector<std::string> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut
            && a.card_name.str() == kEye)
        {
            out.push_back(a.tutor_target.str());
            CHECK(a.cost.generic == 7);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}
}   // namespace

TEST_CASE("Keep Mana B: the deck routes to its own KeepManaProvider; the signature survives cutting any one card")
{
    CHECK(std::string(DetectDecisionProvider(KeepManaDeck()).Name()) == "KeepMana");
    for (const char* cut : { "Omnath, Locus of Mana", "Wilderness Reclamation", "Awakening", kEye })
    {
        Decklist d = KeepManaDeck();
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(),
                                         [&](const Card& c) { return c.m_name.str() == cut; }),
                          d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "KeepMana", "cutting ", cut);
    }
    // A LAND carrying reduces_spell_subtype never sets the goblin signature: Forests alone are Generic, and Eye
    // beside them routes by its own colorless-only reducer (the keep-mana signature), never to Goblins.
    Decklist forests;
    for (int i = 0; i < 20; ++i) { forests.mainboard.push_back(KCard("Forest", 100 + i)); }
    CHECK(std::string(DetectDecisionProvider(forests).Name()) == "Generic");
    Decklist with_eye = forests;
    with_eye.mainboard.push_back(KCard(kEye, 200));
    CHECK(std::string(DetectDecisionProvider(with_eye).Name()) == "KeepMana");
}

TEST_CASE("Keep Mana B: Eye of Ugin -- colorless Eldrazi spells cost {2} less (generic only, floored); nothing else")
{
    GameState s = KBase(5);
    CHECK(s.deck_has_cost_reducer);
    CHECK(EffectiveSpellCost(KDef(kEmrakul), s).generic == 15);
    KPut(s, kEye, 10);
    CHECK(EffectiveSpellCost(KDef(kEmrakul), s).generic == 13);
    CHECK(EffectiveSpellCost(KDef(kEmrakul), s).ManaValue() == 13);
    CHECK(EffectiveSpellCost(KDef(kUlamog), s).generic == 8);
    CHECK(EffectiveSpellCost(KDef(kKozilek), s).generic == 8);
    // A DEVOID Eldrazi is colorless (its definition carries "colors": []): discounted, its {B} pip untouched.
    const ManaCost dep = EffectiveSpellCost(KDef("Essence Depleter"), s);
    CHECK(dep.generic == 0);
    CHECK(dep.black == 1);
    // A COLOURED Eldrazi (Nest Invader {1}{G}) is not discounted; nor is a non-Eldrazi colorless or coloured spell.
    CHECK(EffectiveSpellCost(KDef("Nest Invader"), s).generic == 1);
    CHECK(EffectiveSpellCost(KDef("Horizon Stone"), s).generic == 5);
    const ManaCost kru = EffectiveSpellCost(KDef("Kruphix, God of Horizons"), s);
    CHECK(kru.generic == 3);
    CHECK(kru.green == 1);
    CHECK(kru.blue == 1);
    // Stacking per copy (as two boards would hold, not through the legend rule), floored at 0.
    for (int i = 0; i < 5; ++i) { KPut(s, kEye, 11 + i); }
    CHECK(EffectiveSpellCost(KDef(kKozilek), s).generic == 0);
    CHECK(EffectiveSpellCost(KDef(kEmrakul), s).generic == 3);
    // Activations are not spells: the Eye's own {7} is never reduced.
    CHECK(EffectiveActivationCost(s, 0, KCard(kEye, 10), *KDef(kEye).params.tap_tutor_put_cost).generic == 7);
}

TEST_CASE("Keep Mana B: Eye of Ugin's tutor -- every colorless creature name + fail-to-find; to HAND; shuffles")
{
    // The ENGINE's full menu: the USER's Eye prune (KeepManaProvider, MTG_KEEPMANA_EYE_PRUNE, default ON) is pinned
    // off for this case; its own cases are in test_keep_mana_search_prunes.cpp. One check below runs it ON.
    struct EyePruneOff
    {
        heurarm::Arm saved = heurarm::t_arm;
        EyePruneOff() { heurarm::t_arm[heurarm::KEEPMANA_EYE_PRUNE] = 0; }
        ~EyePruneOff() { heurarm::t_arm = saved; }
    } eye_prune_off;
    GameState s = KBase(5);
    const int eye = 10;
    KPut(s, kEye, eye);
    for (int i = 0; i < 7; ++i) { KPut(s, "Forest", 20 + i); }
    s.players[0].library = GameState{}.players[0].library;
    for (const Card& c : { KCard(kEmrakul, 40), KCard(kKozilek, 41), KCard("Kruphix, God of Horizons", 42),
                           KCard("Omnath, Locus of Mana", 43), KCard("Horizon Stone", 44), KCard("Forest", 45),
                           KCard(kEmrakul, 46) })
    { s.players[0].library.push_back(c); }
    // Searched: one Action per distinct legal name (two Emrakuls are one choice) + the fail-to-find. Kruphix and
    // Omnath are coloured creatures, Horizon Stone a colorless NON-creature, the Forest neither.
    const std::vector<std::string> want = [] {
        std::vector<std::string> w = { kEmrakul, kKozilek, std::string(kTutorDeclineTarget) };
        std::sort(w.begin(), w.end());
        return w;
    }();
    CHECK(EyeTargets(s) == want);
    {   // The prune ON: Emrakul alone (no mana left after the {7}, so the cast exception cannot fire).
        heurarm::t_arm[heurarm::KEEPMANA_EYE_PRUNE] = 1;
        CHECK(EyeTargets(s) == std::vector<std::string>{ kEmrakul });
        heurarm::t_arm[heurarm::KEEPMANA_EYE_PRUNE] = 0;
    }
    // Not enough mana ({7}): no activation.
    {
        GameState poor = s;
        for (Permanent& p : poor.battlefield) { if (p.card.m_number == 20) { p.tapped = true; } }
        CHECK(EyeTargets(poor).empty());
    }
    // The shared resolution (both worlds reach ApplyPermAbility's TapTutorPut case): the pick goes to hand.
    {
        GameState g = s;
        const std::string target = kEmrakul;
        const SacNamedPinScope pin(0, &target);
        REQUIRE(PermAbilitySourceLive(g, 0, eye, PermAbilityMode::TapTutorPut, nullptr));
        ApplyPermAbility(g, 0, eye, PermAbilityMode::TapTutorPut);
        CHECK(KCount(g.players[0].hand, kEmrakul) == 1);
        CHECK(KCount(g.players[0].library, kEmrakul) == 1);
        CHECK(g.players[0].library.size() == 6);
        CHECK(KCountBoard(g, kEmrakul) == 0);                    // to hand, never onto the battlefield
    }
    {   // Fail to find: nothing moves, the library is still a permutation of itself.
        GameState g = s;
        const std::string target = kTutorDeclineTarget;
        const SacNamedPinScope pin(0, &target);
        ApplyPermAbility(g, 0, eye, PermAbilityMode::TapTutorPut);
        CHECK(g.players[0].hand.empty());
        CHECK(g.players[0].library.size() == 7);
    }
    // The rollout's plan apply: the {T} and the {7} are paid, the Eldrazi arrives in hand.
    {
        GameState g = s;
        TurnSolver::Plan plan;
        plan.land_decided = true;
        for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut
                && a.tutor_target.str() == kKozilek)
            { plan.actions.push_back(a); }
        }
        REQUIRE(plan.actions.size() == 1);
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        CHECK(KCount(g.players[0].hand, kKozilek) == 1);
        CHECK(KFind(g, eye)->tapped);
        int tapped = 0;
        for (const Permanent& p : g.battlefield) { if (p.card.IsLand() && p.tapped) { ++tapped; } }
        CHECK(tapped == 8);                                       // the Eye + seven Forests
    }
    // Eye has no mana ability: the bank fold never taps it.
    {
        GameState g = s;
        KPut(g, "Kruphix, God of Horizons", 60);
        BankFoldTapAll(g, false, false);
        CHECK_FALSE(KFind(g, eye)->tapped);
    }
}

TEST_CASE("Keep Mana B: Kozilek's cast trigger draws four BEFORE it resolves -- executor and rollout")
{
    {   // Executor: PushCastTriggers puts one CastDraw above the spell; resolving it draws four.
        GameState s = KBase(5);
        for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(KCard("Forest", 300 + i)); }
        EffectHandler::PushCastTriggers(s, KDef(kKozilek), 0);
        REQUIRE(s.stack.size() == 1);
        CHECK(s.stack.back().trigger_kind == StackEntry::TriggerKind::CastDraw);
        StackEntry e = s.stack.back();
        s.stack.pop_back();
        EffectHandler::Resolve(s, e, KDef(kKozilek));
        CHECK(s.players[0].hand.size() == 4);
        CHECK(s.players[0].library.size() == 2);
        CHECK(s.players[0].cards_drawn_this_turn == 4);
        CHECK_FALSE(s.player_lost_on_draw);
    }
    {   // A FREE cast (PushFreeCast) fires it too, above the spell.
        GameState s = KBase(5);
        for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(KCard("Forest", 300 + i)); }
        CHECK(EffectHandler::PushFreeCast(s, KCard(kKozilek, 61), 0));
        REQUIRE(s.stack.size() == 2);
        CHECK(s.stack.back().trigger_kind == StackEntry::TriggerKind::CastDraw);
    }
    {   // Rollout: a hard cast with 10 Forests -- four cards in hand, Kozilek on the battlefield.
        GameState s = KBase(5);
        for (int i = 0; i < 10; ++i) { KPut(s, "Forest", 20 + i); }
        for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(KCard("Forest", 300 + i)); }
        s.players[0].hand.push_back(KCard(kKozilek, 61));
        TurnSolver::Plan plan;
        plan.land_decided = true;
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = kKozilek;
        a.def = &KDef(kKozilek);
        a.cost = EffectiveSpellCost(KDef(kKozilek), s);
        a.hand_index = 0;
        plan.actions.push_back(a);
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(KFind(s, 61) != nullptr);
        CHECK(s.players[0].hand.size() == 4);
        CHECK(s.players[0].cards_drawn_this_turn == 4);
    }
    {   // Drawing from a short library is the draw loss (both worlds share ResolveCastTriggerDraw).
        GameState s = KBase(5);
        s.players[0].library.push_back(KCard("Forest", 300));
        ResolveCastTriggerDraw(s, 0, 4, kKozilek);
        CHECK(s.player_lost_on_draw);
    }
}

TEST_CASE("Keep Mana B: the legend rule resolves on the deck's legends (a second Eye, Omnath, Kruphix, Kozilek)")
{
    for (const char* nm : { kEye, "Omnath, Locus of Mana", "Kruphix, God of Horizons", kKozilek })
    {
        GameState s = KBase(5);
        KPut(s, nm, 10);
        KPut(s, nm, 11, false, /*sick=*/true);
        EnforceLegendRule(s, 0);
        CHECK_MESSAGE(KCountBoard(s, nm) == 1, nm);
        CHECK_MESSAGE(KFind(s, 10) != nullptr, nm);              // the oldest is kept
    }
    {   // Kozilek's dying copy shuffles the graveyard (it included) back into the library.
        GameState s = KBase(5);
        KPut(s, kKozilek, 10);
        KPut(s, kKozilek, 11, false, true);
        s.players[0].graveyard.push_back(KCard("Forest", 70));
        const std::size_t lib = s.players[0].library.size();
        EnforceLegendRule(s, 0);
        CHECK(s.players[0].graveyard.empty());
        CHECK(s.players[0].library.size() == lib + 2);
    }
}

// THE EMRAKUL LOOP on the USER's two minimal boards. Each starts in round 5, main 1, with one Emrakul already ours
// and ready to attack, one more Emrakul in the library, Eye of Ugin, Awakening, a retention source, and the board's
// lands plus whatever mana the earlier untaps banked. The opponent is at 45: three Emrakul attacks are needed, so
// the kill needs TWO chained extra turns, each paid by Eye's tutor ({7}) + the discounted Emrakul ({13}) -- 20 mana
// rebuilt by the bank fold before every untap -- and each new copy dies to the legend rule (the old, non-sick one is
// kept) and shuffles the graveyard back so the next tutor finds it again. Both worlds must win in ROUND 5.
namespace
{
// A GAME START for the rollout world, the way GameEngine opens every game: the per-game caches cleared and the run's
// searched-play bit set from its depth (AIEngine's constructor: depth > 0 -> searched). Both are THREAD-LOCAL run
// state, so a test that skips this inherits whatever the previous test case left behind (an AIEngine's searched bit;
// the rollout game cache's stored answers) and its result depends on test order. Restores the bit on exit.
struct KGameStart
{
    bool saved;
    explicit KGameStart(bool searched) : saved(g_searched_play)
    { TurnSolver::ClearPerGameCaches(); TurnSolver::SetSearchedPlay(searched); }
    ~KGameStart() { TurnSolver::ClearPerGameCaches(); TurnSolver::SetSearchedPlay(saved); }
};
GameState LoopBoard(bool reclamation)
{
    GameState s = KBase(5);
    s.players[1].life = 45;
    KPut(s, kEmrakul, 10);                                         // not sick: it attacks this turn
    KPut(s, kEye, 11);
    KPut(s, "Awakening", 12);
    KPut(s, "Kruphix, God of Horizons", 13);
    const int lands = reclamation ? 7 : 10;
    if (reclamation) { KPut(s, "Wilderness Reclamation", 14); }
    for (int i = 0; i < lands; ++i) { KPut(s, "Forest", 20 + i); }
    // What the earlier untaps banked (Kruphix keeps it as colorless): this turn's 20 = banked + lands.
    s.floating_mana.colorless = 20 - lands;
    s.players[0].library.push_back(KCard(kEmrakul, 40));
    for (int i = 0; i < 20; ++i) { s.players[0].library.push_back(KCard("Forest", 400 + i)); }
    return s;
}
}   // namespace

TEST_CASE("Keep Mana B: the Emrakul loop -- Awakening + Kruphix + 10 mana, two chained extra turns, both worlds")
{
    const KGameStart game(/*searched=*/true);                     // depth 1 is searched play
    const GameState s = LoopBoard(/*reclamation=*/false);
    // Executor (the real game, searching at depth 1 -- the extra turns are inside round 5 -- unbudgeted).
    GameState e = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    GameEngine ge(eng);
    CHECK(ge.PlayOutFrom(e, /*max_turns=*/8, GameEngine::ResumeAt::Main1) == 5);
    CHECK(e.turn_number == 5);
    CHECK(e.extra_turns_taken >= 2);
    CHECK(KCountBoard(e, kEmrakul) == 1);                          // the legend rule kept one copy
    CHECK(KFind(e, 10) != nullptr);                                // ...the OLD one, which attacked every turn
    // Rollout: the same game, the same round -- its own game (per-game caches cleared), same depth.
    TurnSolver::ClearPerGameCaches();
    CHECK(TurnSolver::SimulateToEndForTest(s, 1, 8, 9, false) == 5);
}

TEST_CASE("Keep Mana B: the Emrakul loop -- Awakening + Wilderness Reclamation + Kruphix + 7 mana, both worlds")
{
    const KGameStart game(/*searched=*/true);                     // depth 1 is searched play
    const GameState s = LoopBoard(/*reclamation=*/true);
    GameState e = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    GameEngine ge(eng);
    CHECK(ge.PlayOutFrom(e, /*max_turns=*/8, GameEngine::ResumeAt::Main1) == 5);
    CHECK(e.turn_number == 5);
    CHECK(e.extra_turns_taken >= 2);
    CHECK(KCountBoard(e, kEmrakul) == 1);
    CHECK(KFind(e, 10) != nullptr);
    TurnSolver::ClearPerGameCaches();
    CHECK(TurnSolver::SimulateToEndForTest(s, 1, 8, 9, false) == 5);
}

TEST_CASE("Keep Mana B: the loop's pieces step by step in the rollout -- tutor, {13} cast, legend death, reshuffle")
{
    // The tutor plan's apply depends on the run's searched bit, so each half pins it (KGameStart). At DEPTH 0 the
    // found Emrakul is NOT cast by the apply: casting a second copy of a legend we control is pruned from d0's
    // options (DecisionProviders' duplicate-legend gate, USER 2026-08-29 / 2026-11-18: "have d0 ignore that option"),
    // so the continuation has nothing to cast and the pieces can be stepped one at a time.
    {
        const KGameStart game(/*searched=*/false);
        GameState s = LoopBoard(/*reclamation=*/false);
        // Tutor (the Eye's {7}) ...
        TurnSolver::Plan tutor;
        tutor.land_decided = true;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut
                && a.tutor_target.str() == kEmrakul)
            { tutor.actions.push_back(a); }
        }
        REQUIRE(tutor.actions.size() == 1);
        TurnSolver::ApplyPlan(s, tutor, true);
        REQUIRE(KCount(s.players[0].hand, kEmrakul) == 1);
        CHECK(KCount(s.players[0].library, kEmrakul) == 0);
        CHECK(s.floating_mana.colorless == 3);                    // the {7} came out of the banked 10
        // ... the discounted {13} cast (the rest of the 20) ...
        CHECK(EffectiveSpellCost(KDef(kEmrakul), s).generic == 13);
        TurnSolver::Plan cast;
        cast.land_decided = true;
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = kEmrakul;
        a.def = &KDef(kEmrakul);
        a.cost = EffectiveSpellCost(KDef(kEmrakul), s);
        a.hand_index = 0;
        cast.actions.push_back(a);
        TurnSolver::ApplyPlan(s, cast, true);
        // ... an extra turn owed, the new copy dead to the legend rule, and the graveyard shuffled back.
        CHECK(s.pending_extra_turns == 1);
        CHECK(KCountBoard(s, kEmrakul) == 1);
        CHECK(KFind(s, 10) != nullptr);
        CHECK(s.players[0].graveyard.empty());
        CHECK(KCount(s.players[0].library, kEmrakul) == 1);
    }
    // SEARCHED play: the tutor's find is a mid-phase hand entry (site 10, which a to-hand Eye activation now marks in
    // PlanOpensBreakpoint), so the SAME tutor plan's apply re-decides the rest of the phase and casts the found Emrakul
    // for {13} -- the whole 20 spent in one apply, exactly as the executor re-solves after the find.
    {
        const KGameStart game(/*searched=*/true);
        GameState s = LoopBoard(/*reclamation=*/false);
        TurnSolver::Plan tutor;
        tutor.land_decided = true;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut
                && a.tutor_target.str() == kEmrakul)
            { tutor.actions.push_back(a); }
        }
        REQUIRE(tutor.actions.size() == 1);
        TurnSolver::ApplyPlan(s, tutor, true);
        CHECK(KCount(s.players[0].hand, kEmrakul) == 0);
        CHECK(s.pending_extra_turns == 1);
        CHECK(s.floating_mana.colorless == 0);
        int untapped = 0;
        for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && !p.tapped) { ++untapped; } }
        CHECK(untapped == 0);
        CHECK(KCountBoard(s, kEmrakul) == 1);
        CHECK(KFind(s, 10) != nullptr);                           // the old copy, which can attack, is kept
        CHECK(s.players[0].graveyard.empty());
        CHECK(KCount(s.players[0].library, kEmrakul) == 1);
    }
}
