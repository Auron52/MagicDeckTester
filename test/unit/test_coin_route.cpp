// The Coin Flip go-off route (CoinRouteTrial / CoinRouteApply, DecisionProviders.cpp; USER 2026-12-09:
// "It is pretty easy to go-off when you have the three combo pieces."). With Tavern Scoundrel, Frenetic
// Efreet and Braingeyser reachable this turn, the route casts what is missing, stacks the Efreet's free
// flips for Tavern Treasures and casts Braingeyser at the opponent for the lethal X. The trial runs on a
// copy; the apply plays the identical procedure on the live state (all-or-nothing).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"

#include <algorithm>

#include <string>
#include <vector>

namespace
{
void EnsureCardsCr()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefCr(const std::string& name)
{
    EnsureCardsCr();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_cr_num = 9600;

void PutCr(GameState& s, const std::string& name)
{
    Permanent p;
    p.card             = DefCr(name).card;
    p.card.m_number    = g_cr_num++;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

void HandCr(GameState& s, const std::string& name)
{
    Card c = DefCr(name).card; c.m_number = g_cr_num++; s.players[0].hand.push_back(c);
}

const CoinFlipProvider& CoinProvCr()
{
    static const CoinFlipProvider p;
    return p;
}

// Turn 5, five untapped lands (two blue, three red), no land drop left, an opponent library of `opp` cards.
GameState FreshCr(int opp)
{
    EnsureCardsCr();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.game_seed           = 424242;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &CoinProvCr();
    for (const char* land : {"Island", "Island", "Mountain", "Mountain", "Mountain"}) { PutCr(s, land); }
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefCr("Island").card; c.m_number = 300 + k;
        s.players[0].library.push_back(c);
    }
    s.opponent_library_dealt = true;
    for (int k = 0; k < opp; ++k)
    {
        Card c = DefCr("Forest").card; c.m_number = opponentdeck::kNumberBase + k;
        s.players[1].library.push_back(c);
    }
    return s;
}
}   // namespace

TEST_CASE("coin route: the three pieces in hand on five lands go off this turn")
{
    GameState s = FreshCr(12);
    HandCr(s, "Tavern Scoundrel");
    HandCr(s, "Frenetic Efreet");
    HandCr(s, "Braingeyser");
    REQUIRE(CoinRoutePiecesInPlace(s, 0));
    CHECK(CoinRouteTrial(s, 0) == 1);
    // The trial ran on a copy: the live board is untouched.
    CHECK(s.players[0].hand.size() == 3);
    CHECK(s.players[1].library.size() == 12);
    // ...and the apply realises the same kill on the live state.
    CHECK(CoinRouteApply(s, 0) == 1);
    CHECK(OpponentHasLost(s));
}

TEST_CASE("coin route: Muddle stands in for Braingeyser, paid from the Treasures")
{
    GameState s = FreshCr(8);
    PutCr(s, "Tavern Scoundrel");
    HandCr(s, "Frenetic Efreet");
    HandCr(s, "Muddle the Mixture");
    Card g = DefCr("Braingeyser").card; g.m_number = 777;
    s.players[0].library.insert(s.players[0].library.begin() + 5, g);
    REQUIRE(CoinRoutePiecesInPlace(s, 0));
    CHECK(CoinRouteTrial(s, 0) == 1);
    CHECK(CoinRouteApply(s, 0) == 1);
    CHECK(OpponentHasLost(s));
}

TEST_CASE("coin route: no finisher, or no mana for the pieces, emits nothing")
{
    GameState none = FreshCr(12);
    HandCr(none, "Tavern Scoundrel");
    HandCr(none, "Frenetic Efreet");
    CHECK_FALSE(CoinRoutePiecesInPlace(none, 0));
    CHECK(CoinRouteTrial(none, 0) == 0);

    GameState poor = FreshCr(12);
    for (int k = 0; k < 2; ++k) { poor.battlefield[static_cast<std::size_t>(k)].tapped = true; }
    HandCr(poor, "Tavern Scoundrel");
    HandCr(poor, "Frenetic Efreet");
    HandCr(poor, "Braingeyser");
    CHECK_FALSE(CoinRoutePiecesInPlace(poor, 0));     // three untapped lands cannot cast both creatures
    CHECK(CoinRouteApply(poor, 0) == 0);
    CHECK(poor.players[0].hand.size() == 3);          // all-or-nothing: nothing was played
}

// ---------------------------------------------------------------------------------------------------------------
// FIERY GAMBIT'S TARGET IS SEARCHED (no greedy pick inside the window). The old engine fixed it: the first opposing
// creature, else our HIGHEST-toughness creature (cards.json damage 0 made FindSurvivingOwnCreature's filter inert),
// i.e. Tavern Scoundrel or Yusri, both of which die to the 3 damage. Now every legal creature is its own cast
// variant (enchant_target), in CoinFlipProvider's order, with identical opposing Spirits folded to one; a Krark copy's
// retarget is a second pin (fiery_copy_target). Both worlds read the shared resolvers (SpellEffects.h).
namespace
{
int FirstNumbered(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return p.card.m_number; } }
    return 0;
}
std::vector<const Action*> GambitCasts(const std::vector<Action>& acts, int stop)
{
    std::vector<const Action*> out;
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::CastFromHand && a.def != nullptr && a.def->params.fiery_gambit
            && a.chosen_x == stop)
        { out.push_back(&a); }
    }
    return out;
}
bool OnBoard(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}
int GambitHandNumber(const GameState& s)
{
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == "Fiery Gambit") { return c.m_number; } }
    return 0;
}
// A tape on which the Gambit's first two flips are won (also without a Thumb), so no stop-1 variant is folded by the
// losing-flip fold (FieryFlipFold) whatever card number the test order handed the Gambit.
void WinningGambitTape(GameState& s)
{
    const int gambit = GambitHandNumber(s);
    while (!CoinFlipResultAt(s, gambit, 0, 0, true) || !CoinFlipResultAt(s, gambit, 1, 0, true)) { ++s.game_seed; }
}
// A board where Fiery Gambit has five creatures to choose from: two identical opposing Spirits, Scoundrel, Recruiter.
GameState GambitBoard()
{
    GameState s = FreshCr(12);
    PutCr(s, "Tavern Scoundrel");
    PutCr(s, "Imperial Recruiter");
    SpawnOpponentSpirit(s);
    SpawnOpponentSpirit(s);
    HandCr(s, "Fiery Gambit");
    WinningGambitTape(s);
    return s;
}
}   // namespace

TEST_CASE("fiery target: every distinct legal creature is a cast variant, opposing Spirits folded, in the provider order")
{
    GameState s = GambitBoard();
    const int scoundrel = FirstNumbered(s, "Tavern Scoundrel");
    const int recruiter = FirstNumbered(s, "Imperial Recruiter");
    int spirit = 0, spirits = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 1 && p.card.IsCreature()) { ++spirits; if (spirit == 0) { spirit = p.card.m_number; } } }
    REQUIRE(spirits == 2);
    // The provider: the Spirit representative, then Recruiter (spent tutor), then Scoundrel (the Treasure engine).
    const std::vector<int> order = FieryGambitTargetIndices(s, 0);
    REQUIRE(order.size() == 3);
    CHECK(s.battlefield[static_cast<std::size_t>(order[0])].card.m_number == spirit);
    CHECK(s.battlefield[static_cast<std::size_t>(order[1])].card.m_number == recruiter);
    CHECK(s.battlefield[static_cast<std::size_t>(order[2])].card.m_number == scoundrel);
    // A Spirit that is NOT identical (tapped) is a distinct choice and is kept.
    GameState hurt = s;
    for (Permanent& p : hurt.battlefield) { if (p.controller_index == 1) { p.tapped = true; break; } }
    CHECK(FieryGambitTargetIndices(hurt, 0).size() == 4);
    // The enumeration: for each stop, one cast per candidate, same order; no Krark -> no copy pins.
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const std::vector<const Action*> one = GambitCasts(acts, 1);
    REQUIRE(one.size() == 3);
    CHECK(one[0]->enchant_target == spirit);
    CHECK(one[1]->enchant_target == recruiter);
    CHECK(one[2]->enchant_target == scoundrel);
    for (const Action* a : one) { CHECK(a->fiery_copy_target == 0); }
    // Our creatures only: both are offered (the old engine offered Scoundrel alone).
    GameState own = s;
    own.battlefield.erase(std::remove_if(own.battlefield.begin(), own.battlefield.end(),
        [](const Permanent& p) { return p.controller_index == 1; }), own.battlefield.end());
    const std::vector<const Action*> own_one = GambitCasts(TurnSolver::CollectActionsForTest(own, true), 1);
    REQUIRE(own_one.size() == 2);
    CHECK(own_one[0]->enchant_target == recruiter);
    CHECK(own_one[1]->enchant_target == scoundrel);
}

TEST_CASE("fiery target: under Krark each target also branches on the copy's new target")
{
    GameState s = GambitBoard();
    PutCr(s, "Krark, the Thumbless");
    const int krark = FirstNumbered(s, "Krark, the Thumbless");
    const std::vector<int> order = FieryGambitTargetIndices(s, 0);
    REQUIRE(order.size() == 4);   // Spirit, Recruiter, Krark, Scoundrel
    CHECK(s.battlefield[static_cast<std::size_t>(order[2])].card.m_number == krark);
    const std::vector<const Action*> one = GambitCasts(TurnSolver::CollectActionsForTest(s, true), 1);
    // 4 targets x (keep + the 3 other targets), plus one: with the original on a Spirit the copy may take the OTHER
    // (identical) Spirit -- both die and the original still resolves -- so that pin has 4 other copy targets. That is
    // 17; the copy-swap fold (both flips won at every Thumb count on this tape) then drops the mirror of each pair of
    // the three creatures whose death cannot change the original's flips (Spirit, Recruiter, Krark): 17 - 3 = 14.
    REQUIRE(one.size() == 14);
    int spirit_pin = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1) { spirit_pin = p.card.m_number; break; } }
    int other_spirit_copy = 0;
    for (const Action* a : one)
    {
        if (a->enchant_target != spirit_pin || a->fiery_copy_target <= 0) { continue; }
        for (const Permanent& p : s.battlefield)
        { other_spirit_copy += p.card.m_number == a->fiery_copy_target && p.controller_index == 1; }
    }
    CHECK(other_spirit_copy == 1);
    for (const Action* a : one)
    {
        CHECK(a->enchant_target > 0);
        CHECK(a->fiery_copy_target != a->enchant_target);
    }
}

TEST_CASE("fiery target: an untapped Orchard with no opposing creature adds the made-later Spirit pin")
{
    GameState s = FreshCr(12);
    PutCr(s, "Tavern Scoundrel");
    PutCr(s, "Forbidden Orchard");
    PutCr(s, "Krark, the Thumbless");
    HandCr(s, "Fiery Gambit");
    WinningGambitTape(s);
    const std::vector<const Action*> one = GambitCasts(TurnSolver::CollectActionsForTest(s, true), 1);
    int opposing_orig = 0, opposing_copy = 0;
    for (const Action* a : one)
    {
        opposing_orig += a->enchant_target == kFieryTargetOpposing;
        opposing_copy += a->fiery_copy_target == kFieryTargetOpposing;
    }
    CHECK(opposing_orig >= 1);
    CHECK(opposing_copy >= 1);
    // The pin resolves to nothing while no opposing creature exists (a stale variant: not cast)...
    CHECK(FieryGambitPinnedTargetIndex(s, 0, kFieryTargetOpposing) < 0);
    // ...and to the Spirit once an earlier tap made one.
    SpawnOpponentSpirit(s);
    const int at = FieryGambitPinnedTargetIndex(s, 0, kFieryTargetOpposing);
    REQUIRE(at >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(at)].controller_index == 1);
}

TEST_CASE("fiery target: the rollout and the executor hit the pinned creature; a stale pin is not cast")
{
    GameState base = GambitBoard();
    const int scoundrel = FirstNumbered(base, "Tavern Scoundrel");
    const int recruiter = FirstNumbered(base, "Imperial Recruiter");
    const int gambit = GambitHandNumber(base);
    // A tape where the Gambit's first flip wins (3 damage lands).
    do { ++base.game_seed; } while (!CoinFlipResultAt(base, gambit, 0, 0, true));
    const CardDefinition& def = DefCr("Fiery Gambit");
    for (const int pin : {recruiter, scoundrel})
    {
        CAPTURE(pin);
        Action cast;
        for (const Action& a : TurnSolver::CollectActionsForTest(base, true))
        {
            if (a.def == &def && a.chosen_x == 1 && a.enchant_target == pin && a.fiery_copy_target == 0)
            { cast = a; break; }
        }
        REQUIRE(cast.def == &def);
        // Rollout (ApplyPlan): the pinned creature dies, the other lives.
        GameState roll = base;
        TurnSolver::Plan plan; plan.actions.push_back(cast);
        TurnSolver::ApplyPlan(roll, plan, true);
        CHECK_FALSE(OnBoard(roll, pin));
        CHECK(OnBoard(roll, pin == recruiter ? scoundrel : recruiter));
        // Executor: the spell goes on the stack aimed at the same creature.
        GameState exec = base;
        AIEngine ai;
        REQUIRE(ai.CastMainSpell(exec, cast, true));
        REQUIRE_FALSE(exec.stack.empty());
        const StackEntry& top = exec.stack.back();
        CHECK(top.enchant_target == pin);
        REQUIRE(top.targets.size() == 1);
        CHECK(exec.battlefield[static_cast<std::size_t>(top.targets.front().permanent_index)].card.m_number == pin);
    }
    // A pin that is no longer on the battlefield: neither world casts the Gambit.
    Action stale;
    for (const Action& a : TurnSolver::CollectActionsForTest(base, true))
    { if (a.def == &def && a.chosen_x == 1 && a.enchant_target == recruiter) { stale = a; break; } }
    REQUIRE(stale.def == &def);
    GameState gone = base;
    gone.battlefield.erase(std::remove_if(gone.battlefield.begin(), gone.battlefield.end(),
        [&](const Permanent& p) { return p.card.m_number == recruiter; }), gone.battlefield.end());
    GameState roll = gone;
    TurnSolver::Plan plan; plan.actions.push_back(stale);
    TurnSolver::ApplyPlan(roll, plan, true);
    CHECK(GambitHandNumber(roll) == gambit);
    CHECK(OnBoard(roll, scoundrel));
    GameState exec = gone;
    AIEngine ai;
    CHECK_FALSE(ai.CastMainSpell(exec, stale, true));
    CHECK(GambitHandNumber(exec) == gambit);
}

TEST_CASE("fiery target: Krark's copy takes its searched target in both worlds, so the original still resolves")
{
    GameState base = GambitBoard();
    PutCr(base, "Krark, the Thumbless");
    // Only our creatures: the copy must not kill the original's target.
    base.battlefield.erase(std::remove_if(base.battlefield.begin(), base.battlefield.end(),
        [](const Permanent& p) { return p.controller_index == 1; }), base.battlefield.end());
    const int scoundrel = FirstNumbered(base, "Tavern Scoundrel");
    const int recruiter = FirstNumbered(base, "Imperial Recruiter");
    const int krark = FirstNumbered(base, "Krark, the Thumbless");
    const int gambit = GambitHandNumber(base);
    // Krark wins its flip, and the copy's and the original's first Gambit flips both win (one shared source tape:
    // the copy flips events 0.., the original the next).
    do { ++base.game_seed; }
    while (!CoinFlipResultAt(base, krark, 0, 0, true) || !CoinFlipResultAt(base, gambit, 0, 0, true)
           || !CoinFlipResultAt(base, gambit, 1, 0, true));
    const CardDefinition& def = DefCr("Fiery Gambit");
    Action cast;
    for (const Action& a : TurnSolver::CollectActionsForTest(base, true))
    {
        if (a.def == &def && a.chosen_x == 1 && a.enchant_target == scoundrel && a.fiery_copy_target == recruiter)
        { cast = a; break; }
    }
    REQUIRE(cast.def == &def);
    // Rollout: the copy kills Recruiter, the original then kills Scoundrel.
    GameState roll = base;
    TurnSolver::Plan plan; plan.actions.push_back(cast);
    TurnSolver::ApplyPlan(roll, plan, true);
    CHECK_FALSE(OnBoard(roll, recruiter));
    CHECK_FALSE(OnBoard(roll, scoundrel));
    CHECK(OnBoard(roll, krark));
    // Executor: the cast stamps the copy pin; the KrarkCoin trigger's copy is aimed at Recruiter.
    GameState exec = base;
    AIEngine ai;
    REQUIRE(ai.CastMainSpell(exec, cast, true));
    const StackEntry* spell = nullptr;
    const StackEntry* trigger = nullptr;
    for (const StackEntry& e : exec.stack)
    {
        if (e.type == StackEntry::EntryType::Spell) { spell = &e; }
        if (e.trigger_kind == StackEntry::TriggerKind::KrarkCoin) { trigger = &e; }
    }
    REQUIRE(spell != nullptr);
    REQUIRE(trigger != nullptr);
    CHECK(spell->enchant_target == scoundrel);
    CHECK(spell->fiery_copy_target == recruiter);
    const StackEntry trig = *trigger;
    exec.stack.erase(exec.stack.begin() + (trigger - exec.stack.data()));
    REQUIRE(EffectHandler::Resolve(exec, trig, def));
    REQUIRE_FALSE(exec.stack.empty());
    const StackEntry& copy = exec.stack.back();
    CHECK(copy.is_copy);
    CHECK(copy.enchant_target == recruiter);
    // Keeping the original's target (pin 0) is unchanged: the copy inherits it.
    StackEntry keep = *spell;
    keep.fiery_copy_target = 0;
    CHECK(FieryGambitCopyTargetIndex(exec, 0, keep.fiery_copy_target, keep.enchant_target) >= 0);
}

// THE LOSING-FLIP FOLD (TurnSolver FieryFlipFold, sound identity fold): Fiery Gambit has no effect unless every flip of
// its stop is won, so on a stop that holds a loss the target cannot matter. The verdict must hold for any plan prefix:
// at every Thumb count 0..max(1, now), with and without a Krark copy resolving first from the same tape.
TEST_CASE("fiery target: a stop that holds a lost flip folds the target fan, and the copy fan, to one cast")
{
    GameState base = GambitBoard();
    PutCr(base, "Krark, the Thumbless");
    const int gambit = GambitHandNumber(base);
    const CardDefinition& def = DefCr("Fiery Gambit");
    auto stop1 = [&](const GameState& s) { return GambitCasts(TurnSolver::CollectActionsForTest(s, true), 1); };
    // Reference: 14 casts, as above (17 less the three swap-folded mirrors).
    REQUIRE(stop1(base).size() == 14);
    // (a) Flip 0 and flip 1 both lost even WITH a Thumb: neither a lone original, nor a copy, nor the original after a
    //     copy (which used flip 0) can have an effect -> one cast, unpinned, no copy pin.
    GameState lose = base;
    while (CoinFlipResultAt(lose, gambit, 0, 1, true) || CoinFlipResultAt(lose, gambit, 1, 1, true)) { ++lose.game_seed; }
    {
        const std::vector<const Action*> one = stop1(lose);
        REQUIRE(one.size() == 1);
        CHECK(one[0]->enchant_target == 0);
        CHECK(one[0]->fiery_copy_target == 0);
        CHECK(one[0]->def == &def);
    }
    // (b) Flip 0 lost (with a Thumb) but flip 1 won without one: a copy has no effect (copy pins fold), but after a
    //     copy the original flips index 1 and wins, so its target is still searched -> 4 casts, no copy pins.
    GameState half = base;
    while (CoinFlipResultAt(half, gambit, 0, 1, true) || !CoinFlipResultAt(half, gambit, 1, 0, true)) { ++half.game_seed; }
    {
        const std::vector<const Action*> one = stop1(half);
        REQUIRE(one.size() == 4);
        for (const Action* a : one) { CHECK(a->enchant_target != 0); CHECK(a->fiery_copy_target == 0); }
    }
    // (c) Flip 0 lost WITHOUT a Thumb but won with one: a Thumb cast earlier in the plan could make it a win, so
    //     nothing folds (and with flip 1 won bare, the copy and the original differ at zero Thumbs: no swap fold).
    GameState thumbable = base;
    while (CoinFlipResultAt(thumbable, gambit, 0, 0, true) || !CoinFlipResultAt(thumbable, gambit, 0, 1, true)
           || !CoinFlipResultAt(thumbable, gambit, 1, 0, true))
    { ++thumbable.game_seed; }
    CHECK(stop1(thumbable).size() == 17);
    // (d) The folded cast is the same game as any pinned one: with the lost tape, the unpinned cast and a cast pinned
    //     on Scoundrel leave identical boards (nothing dies).
    const int scoundrel = FirstNumbered(lose, "Tavern Scoundrel");
    Action pinned = *stop1(lose)[0];
    pinned.enchant_target = scoundrel;
    GameState ra = lose, rb = lose;
    TurnSolver::Plan pa; pa.actions.push_back(*stop1(lose)[0]);
    TurnSolver::Plan pb; pb.actions.push_back(pinned);
    TurnSolver::ApplyPlan(ra, pa, true);
    TurnSolver::ApplyPlan(rb, pb, true);
    CHECK(ra.battlefield.size() == rb.battlefield.size());
    CHECK(OnBoard(ra, scoundrel));
    CHECK(OnBoard(rb, scoundrel));
}

// THE OPPOSING AGE FOLD (CoinFlipProvider::FieryTargetCandidates, MTG_FIERY_OPP_AGE_FOLD, sound identity fold): two of
// the opponent's creatures that differ only in having entered this turn are one target (summoning sickness binds only
// on their controller's turn). Our own creatures keep their age apart.
TEST_CASE("fiery target: an opposing Spirit made this turn folds with an older one; our own new creature does not")
{
    GameState s = GambitBoard();
    REQUIRE(FieryGambitTargetIndices(s, 0).size() == 3);
    // SpawnOpponentSpirit makes this turn's Spirits; age one of them (made on an earlier turn).
    bool first_new = false;
    for (Permanent& p : s.battlefield) { if (p.controller_index == 1) { first_new = p.entered_this_turn; p.entered_this_turn = !first_new; break; } }
    REQUIRE(first_new);
    CHECK(FieryGambitTargetIndices(s, 0).size() == 3);
    // ...but a TAPPED one still differs (it cannot block this turn).
    GameState tapped = s;
    for (Permanent& p : tapped.battlefield) { if (p.controller_index == 1) { p.tapped = true; break; } }
    CHECK(FieryGambitTargetIndices(tapped, 0).size() == 4);
    // Our own second Recruiter that entered this turn is a different choice.
    GameState own = s;
    PutCr(own, "Imperial Recruiter");
    own.battlefield.back().entered_this_turn = true;
    CHECK(FieryGambitTargetIndices(own, 0).size() == 4);
    // The two boards killing the old or the new Spirit are the same game: each leaves one 1/1 opposing Spirit.
    const int gambit = GambitHandNumber(s);
    do { ++s.game_seed; } while (!CoinFlipResultAt(s, gambit, 0, 0, true));
    int old_spirit = 0, new_spirit = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 1) { (p.entered_this_turn ? new_spirit : old_spirit) = p.card.m_number; } }
    REQUIRE(old_spirit != 0);
    REQUIRE(new_spirit != 0);
    const CardDefinition& def = DefCr("Fiery Gambit");
    // One stop-1 cast at a Spirit (the provider keeps the first in board order), and the same cast at the other one.
    Action cast;
    int spirit_casts = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.def != &def || a.chosen_x != 1) { continue; }
        if (a.enchant_target == old_spirit || a.enchant_target == new_spirit)
        { ++spirit_casts; if (cast.def == nullptr) { cast = a; } }
    }
    REQUIRE(cast.def == &def);
    CHECK(spirit_casts == 1);
    if (cast.enchant_target != old_spirit) { std::swap(old_spirit, new_spirit); }
    Action other = cast;
    other.enchant_target = new_spirit;
    GameState ra = s, rb = s;
    TurnSolver::Plan pa; pa.actions.push_back(cast);
    TurnSolver::Plan pb; pb.actions.push_back(other);
    TurnSolver::ApplyPlan(ra, pa, true);
    TurnSolver::ApplyPlan(rb, pb, true);
    CHECK_FALSE(OnBoard(ra, old_spirit));
    CHECK_FALSE(OnBoard(rb, new_spirit));
    int left_a = 0, left_b = 0;
    for (const Permanent& p : ra.battlefield) { left_a += p.controller_index == 1; }
    for (const Permanent& p : rb.battlefield) { left_b += p.controller_index == 1; }
    CHECK(left_a == 1);
    CHECK(left_b == 1);
}

// THE COPY-SWAP FOLD (TurnSolver FieryCopySwapFold): with a Krark copy whose result equals the original's at every
// Thumb count, (original X, copy Y) and (original Y, copy X) are one game; a pair holding Tavern Scoundrel is not (its
// Treasures depend on whether it is alive when the original flips).
TEST_CASE("fiery target: the copy-swap fold keeps one order of each pair, never one holding a flip-sensitive creature")
{
    GameState base = GambitBoard();
    PutCr(base, "Krark, the Thumbless");
    const int gambit = GambitHandNumber(base);
    const int scoundrel = FirstNumbered(base, "Tavern Scoundrel");
    const int recruiter = FirstNumbered(base, "Imperial Recruiter");
    const int krark = FirstNumbered(base, "Krark, the Thumbless");
    const CardDefinition& def = DefCr("Fiery Gambit");
    auto stop1 = [&](const GameState& s) { return GambitCasts(TurnSolver::CollectActionsForTest(s, true), 1); };
    auto has = [](const std::vector<const Action*>& v, int pin, int cp)
    {
        for (const Action* a : v) { if (a->enchant_target == pin && a->fiery_copy_target == cp) { return true; } }
        return false;
    };
    const std::vector<const Action*> one = stop1(base);
    REQUIRE(one.size() == 14);
    CHECK(has(one, recruiter, krark) != has(one, krark, recruiter));
    CHECK(has(one, recruiter, krark));                                  // the earlier pin's order is the one kept
    CHECK(has(one, scoundrel, recruiter));
    CHECK(has(one, recruiter, scoundrel));                              // Scoundrel: both orders searched
    // Copy wins its flip but the original's lose at every Thumb count: the results differ, nothing swap-folds.
    GameState split = base;
    while (!CoinFlipResultAt(split, gambit, 0, 0, true) || CoinFlipResultAt(split, gambit, 1, 1, true))
    { ++split.game_seed; }
    CHECK(stop1(split).size() == 17);
    // The two orders are the same game: Krark wins its flip, both Gambit flips win; Recruiter and Krark both die, the
    // opponent takes the same damage either way.
    GameState g = base;
    while (!CoinFlipResultAt(g, krark, 0, 0, true)) { ++g.game_seed; }
    while (!CoinFlipResultAt(g, krark, 0, 0, true) || !CoinFlipResultAt(g, gambit, 0, 0, true)
           || !CoinFlipResultAt(g, gambit, 1, 0, true)) { ++g.game_seed; }
    Action xy;
    for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
    { if (a.def == &def && a.chosen_x == 1 && a.enchant_target == recruiter && a.fiery_copy_target == krark) { xy = a; break; } }
    REQUIRE(xy.def == &def);
    Action yx = xy;
    yx.enchant_target = krark;
    yx.fiery_copy_target = recruiter;
    GameState ra = g, rb = g;
    TurnSolver::Plan pa; pa.actions.push_back(xy);
    TurnSolver::Plan pb; pb.actions.push_back(yx);
    TurnSolver::ApplyPlan(ra, pa, true);
    TurnSolver::ApplyPlan(rb, pb, true);
    CHECK(OnBoard(ra, recruiter) == OnBoard(rb, recruiter));
    CHECK(OnBoard(ra, krark) == OnBoard(rb, krark));
    CHECK(ra.battlefield.size() == rb.battlefield.size());
    CHECK(ra.players[1].life == rb.players[1].life);
    CHECK(ra.players[0].hand.size() == rb.players[0].hand.size());
}

// THE STOP FOLD (TurnSolver FieryStopFoldArmed): past three won flips only a win trigger or a Krark copy can tell two
// stops apart, so with none on our battlefield or in hand every stop above 3 that wins even without a Thumb is the
// stop-3 cast.
TEST_CASE("fiery target: with no win trigger or Krark, an all-won stop above 3 folds into stop 3")
{
    GameState s = FreshCr(12);
    PutCr(s, "Imperial Recruiter");
    SpawnOpponentSpirit(s);
    HandCr(s, "Fiery Gambit");
    const int gambit = GambitHandNumber(s);
    auto all_won = [&](const GameState& g, int n)
    {
        for (int k = 0; k < n; ++k) { if (!CoinFlipResultAt(g, gambit, k, 0, true)) { return false; } }
        return true;
    };
    while (!all_won(s, 7)) { ++s.game_seed; }
    const CardDefinition& def = DefCr("Fiery Gambit");
    auto stops_of = [&](const GameState& g)
    {
        std::vector<int> out;
        for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
        {
            if (a.def != &def || a.kind != Action::Kind::CastFromHand) { continue; }
            if (std::find(out.begin(), out.end(), a.chosen_x) == out.end()) { out.push_back(a.chosen_x); }
        }
        std::sort(out.begin(), out.end());
        return out;
    };
    CHECK(stops_of(s) == std::vector<int>{1, 2, 3});
    // A Tavern Scoundrel on the battlefield (two Treasures a win) makes the longer stops real choices again...
    GameState tavern = s;
    PutCr(tavern, "Tavern Scoundrel");
    const std::vector<int> t = stops_of(tavern);
    CHECK(std::find(t.begin(), t.end(), 4) != t.end());
    CHECK(std::find(t.begin(), t.end(), 6) != t.end());
    // ...and so does a Krark in hand (cast first, its copy moves where the original starts flipping).
    GameState krark = s;
    HandCr(krark, "Krark, the Thumbless");
    const std::vector<int> k = stops_of(krark);
    CHECK(std::find(k.begin(), k.end(), 4) != k.end());
    // The folded stop is the same game as stop 3: stop 6 and stop 3 leave the same board and hand.
    Action s3, s6;
    {
        GameState t6 = s;
        PutCr(t6, "Tavern Scoundrel");   // only to make stop 6 enumerable; removed before applying
        for (const Action& a : TurnSolver::CollectActionsForTest(t6, true))
        {
            if (a.def != &def) { continue; }
            if (a.chosen_x == 3 && s3.def == nullptr) { s3 = a; }
            if (a.chosen_x == 6 && s6.def == nullptr) { s6 = a; }
        }
    }
    REQUIRE(s3.def == &def);
    REQUIRE(s6.def == &def);
    s6.enchant_target = s3.enchant_target;
    GameState ra = s, rb = s;
    TurnSolver::Plan pa; pa.actions.push_back(s3);
    TurnSolver::Plan pb; pb.actions.push_back(s6);
    TurnSolver::ApplyPlan(ra, pa, true);
    TurnSolver::ApplyPlan(rb, pb, true);
    CHECK(ra.battlefield.size() == rb.battlefield.size());
    CHECK(ra.players[1].life == rb.players[1].life);
    CHECK(ra.players[0].hand.size() == rb.players[0].hand.size());
    CHECK(ra.players[0].library.size() == rb.players[0].library.size());
}
