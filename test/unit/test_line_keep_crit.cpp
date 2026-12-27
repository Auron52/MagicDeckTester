// MTG_LINE_KEEP_CRIT (the line-keep rung on every line of two or more held casts, gated per payment on a last-source
// colour: LineKeepCritGate + LineReducerKeepHold, ManaPayment.cpp; docs/design/line-keep-crit-2026-11-24.md). The
// defect the static line-critical re-ranks 7a / 7b targeted (docs/design/bruna-line-critical-levers.md): the greedy
// pays a pip with the LAST source of a colour the rest of the line owes, where another source could pay it. Here the
// payment changes only when the greedy's own payment strands the rest and a hold-out of its sources keeps it.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <cstdint>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLkc()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefLkc(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutLkc(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefLkc(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Card CardLkc(const std::string& name, int number)
{
    Card c     = DefLkc(name).card;
    c.m_number = number;
    return c;
}

struct ArmLkc
{
    heurarm::Slot slot;
    ArmLkc(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~ArmLkc() { heurarm::t_arm[slot] = -1; }
};

Action CastLkc(const GameState& s, const std::string& n)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = n;
    a.def       = &DefLkc(n);
    a.cost      = EffectiveSpellCost(DefLkc(n), s);
    return a;
}

GameState BaseLkc(int turn)
{
    EnsureCardsLkc();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardLkc(k % 2 ? "Forest" : "Plains", 900 + k)); }
    return s;
}

// Pay line[0] under the seeds the apply worlds bind (LineUnpaidCostScope + LineReducerCreditScope, the AIEngine /
// ApplyPlanDirect twin), with `paying` as the spell being paid for when set (SpellSubtypePayScope, the cast site's
// binding); `then` (a rock that entered) is put on the board; then whether line[1]'s cost is still payable.
bool PayFirstThenRest(GameState& s, const std::vector<Action>& line, const Card* paying = nullptr,
                      const Card* then = nullptr)
{
    LineUnpaidCostScope luc(LineCastCostTotal(line));
    const int credit = LineReducerCredit(s, line);
    const int bound = LineKeepBound(line);
    LineReducerCreditScope lrc(credit, (credit > 0 || bound) ? LineNoncreatureMv(line) : 0, bound);
    {
        SpellSubtypePayScope pay(paying);
        REQUIRE(TapForCostDirect(s, line[0].cost, /*for_creature=*/false));
    }
    if (then != nullptr)
    {
        Permanent p;
        p.card             = *then;
        p.controller_index = 0;
        p.owner_index      = 0;
        s.battlefield.push_back(p);
    }
    return TapForCostDirect(s, line[1].cost, /*for_creature=*/false);
}

std::vector<int> TappedOf(const GameState& s)
{
    std::vector<int> t;
    for (const Permanent& p : s.battlefield)
    {
        t.push_back(p.tapped ? 1 : 0);
        for (const Counter& c : p.counters) { t.push_back(static_cast<int>(c.type) * 1000 + c.count); }
        t.push_back(p.storage_counters);
    }
    t.push_back(s.floating_mana.Total());
    return t;
}
}   // namespace

TEST_CASE("Line keep (crit): the binding modes -- full for KEEP_ALL / KEEP_ROCK lines, crit for the rest, none for one cast")
{
    GameState s0 = BaseLkc(3);
    const std::vector<Action> rock = { CastLkc(s0, "Sol Ring"), CastLkc(s0, "Arcanum Wings") };
    const std::vector<Action> plain = { CastLkc(s0, "Lightning Greaves"), CastLkc(s0, "Arcanum Wings") };
    const std::vector<Action> one = { CastLkc(s0, "Lightning Greaves") };
    {
        ArmLkc crit(heurarm::LINE_KEEP_CRIT, true);
        ArmLkc r(heurarm::LINE_KEEP_ROCK, true);
        ArmLkc all(heurarm::LINE_KEEP_ALL, false);
        CHECK(LineKeepBound(rock) == kLineKeepFull);
        CHECK(LineKeepBound(plain) == kLineKeepCrit);
        CHECK(LineKeepBound(one) == 0);
    }
    {
        ArmLkc crit(heurarm::LINE_KEEP_CRIT, true);
        ArmLkc all(heurarm::LINE_KEEP_ALL, true);
        CHECK(LineKeepBound(plain) == kLineKeepFull);
    }
    {
        ArmLkc crit(heurarm::LINE_KEEP_CRIT, false);
        ArmLkc r(heurarm::LINE_KEEP_ROCK, false);
        ArmLkc all(heurarm::LINE_KEEP_ALL, false);
        CHECK(LineKeepBound(rock) == 0);
        CHECK(LineKeepBound(plain) == 0);
    }
}

// The native payment rung (LineReducerKeepHold + LineKeepCritGate) was deleted with the native payer's line rungs
// (2026-12-27): the line payer owns these lines. What remains is the binding bookkeeping (LineKeepBound) the seeds carry.
TEST_CASE("Line keep (crit): Dragonstorm gi679's ritual line {Desperate Ritual x2, Scourge of Valkas} binds in the crit mode")
{
    GameState s0 = BaseLkc(3);
    PutLkc(s0, "Mercadian Bazaar", 30).storage_counters = 2;
    PutLkc(s0, "Sandstone Needle", 31).counters.Add(Counter::Type::Depletion, 2);
    PutLkc(s0, "Mountain", 32);
    const std::vector<Action> line = { CastLkc(s0, "Desperate Ritual"), CastLkc(s0, "Desperate Ritual"),
                                       CastLkc(s0, "Scourge of Valkas") };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmLkc crit(heurarm::LINE_KEEP_CRIT, on);
        CHECK(LineKeepBound(line) == (on ? kLineKeepCrit : 0));
    }
}
