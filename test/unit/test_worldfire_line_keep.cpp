// Worldfire APPLY-DROP (mana-clean gate claude-queue-20261125a, 6,938 of the deck's 7,392 issues): two reach gaps of
// the crit-mode line-keep rung (LineKeepCritGate / LineKeepBound; docs/design/worldfire-apply-drop-2026-11-25.md).
//   MTG_LINE_KEEP_SUSPEND    -- a {suspend + one cast} line was unbound: a paid suspend was not a held payment.
//   (MTG_LINE_KEEP_CRIT_MULTI, the gate's multi-source test, was deleted with the rung.)
// The native payment rung (LineReducerKeepHold) and its boards' cases were deleted with the native payer's line rungs
// (2026-12-27): the line payer owns these lines. What remains is the binding bookkeeping (LineKeepBound /
// LineNoncreatureMv) the seeds still carry.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
void EnsureCardsWfl()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefWfl(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutWfl(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefWfl(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Card CardWfl(const std::string& name, int number)
{
    Card c     = DefWfl(name).card;
    c.m_number = number;
    return c;
}

struct ArmWfl
{
    heurarm::Slot slot;
    ArmWfl(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~ArmWfl() { heurarm::t_arm[slot] = -1; }
};

Action CastWfl(const GameState& s, const std::string& n)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = n;
    a.def       = &DefWfl(n);
    a.cost      = EffectiveSpellCost(DefWfl(n), s);
    return a;
}

// The enumerator's suspend action (TurnSolver's Suspend emission): cost = the card's suspend cost.
Action SuspendWfl(const std::string& n)
{
    Action a;
    a.kind           = Action::Kind::Suspend;
    a.card_name      = n;
    a.def            = &DefWfl(n);
    a.cost           = DefWfl(n).params.suspend_cost.value_or(ManaCost{});
    a.is_noncreature = true;
    return a;
}

GameState BaseWfl(int turn)
{
    EnsureCardsWfl();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardWfl(k % 2 ? "Island" : "Mountain", 900 + k)); }
    return s;
}

// Pay line[0] under the seeds the apply worlds bind (LineUnpaidCostScope + LineReducerCreditScope, the AIEngine /
// ApplyPlanDirect twin), then whether line[1]'s cost is still payable.
bool PayFirstThenRestWfl(GameState& s, const std::vector<Action>& line)
{
    LineUnpaidCostScope luc(LineCastCostTotal(line));
    const int credit = LineReducerCredit(s, line);
    const int bound = LineKeepBound(line);
    LineReducerCreditScope lrc(credit, (credit > 0 || bound) ? LineNoncreatureMv(line) : 0, bound);
    REQUIRE(TapForCostDirect(s, line[0].cost, /*for_creature=*/false));
    SubManaCost(g_line_unpaid_cost, line[0].cost);   // the cast / ApplySuspend site's decrement
    return TapForCostDirect(s, line[1].cost, /*for_creature=*/false);
}
}   // namespace

TEST_CASE("Worldfire line keep: a paid suspend is a held payment of the line (MTG_LINE_KEEP_SUSPEND)")
{
    GameState s0 = BaseWfl(3);
    const std::vector<Action> line = { SuspendWfl("Keldon Halberdier"), CastWfl(s0, "Ponder") };
    const std::vector<Action> bloom = { SuspendWfl("Lotus Bloom"), CastWfl(s0, "Ponder") };
    ArmWfl crit(heurarm::LINE_KEEP_CRIT, true);
    ArmWfl all(heurarm::LINE_KEEP_ALL, false);
    {
        ArmWfl su(heurarm::LINE_KEEP_SUSPEND, true);
        CHECK(LineKeepBound(line) == kLineKeepCrit);
        CHECK(LineKeepBound(bloom) == 0);                  // a {0} suspend pays nothing: not a payment
        CHECK(LineNoncreatureMv(line) == 2);               // Halberdier's {R} is no creature spell's cost
    }
    {
        ArmWfl su(heurarm::LINE_KEEP_SUSPEND, false);
        CHECK(LineKeepBound(line) == 0);
        CHECK(LineNoncreatureMv(line) == 1);
    }
}
