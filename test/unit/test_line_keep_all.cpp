// MTG_LINE_KEEP_ALL (LineReducerKeepHold's rung on lines with NO same-turn reducer credit; ManaPayment.cpp,
// docs/design/line-keep-all-2026-11-18.md). Two boards from the mana-clean gate claude-regate-20261118 APPLY-DROP
// section, plus an inert control. In both, an earlier cast's greedy payment strands the rest of an admitted line that
// the board pays together.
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
void EnsureCardsLka()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefLka(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutLka(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefLka(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Card CardLka(const std::string& name, int number)
{
    Card c     = DefLka(name).card;
    c.m_number = number;
    return c;
}

struct ArmLka
{
    heurarm::Slot slot;
    ArmLka(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~ArmLka() { heurarm::t_arm[slot] = -1; }
};

Action CastLka(const GameState& s, const std::string& n)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = n;
    a.def       = &DefLka(n);
    a.cost      = EffectiveSpellCost(DefLka(n), s);
    return a;
}

GameState BaseLka(int turn)
{
    EnsureCardsLka();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    return s;
}

// Pay line[pay] under the seeds the apply worlds bind (LineUnpaidCostScope + LineReducerCreditScope, the AIEngine /
// ApplyPlanDirect twin), then ask whether `rest` is still payable on the board the payment left.
bool PayThenRest(GameState& s, const std::vector<Action>& line, std::size_t pay, const ManaCost& rest,
                 bool rest_creature)
{
    LineUnpaidCostScope luc(LineCastCostTotal(line));
    const int credit = LineReducerCredit(s, line);
    const int bound = LineKeepBound(line);
    LineReducerCreditScope lrc(credit, (credit > 0 || bound) ? LineNoncreatureMv(line) : 0, bound);
    REQUIRE(TapForCostDirect(s, line[pay].cost, /*for_creature=*/false));
    return TapForCostDirect(s, rest, rest_creature);
}
}   // namespace

// The native payment rung (LineReducerKeepHold) was deleted with the native payer's line rungs (2026-12-27): the line
// payer owns these lines. What remains is the binding bookkeeping (LineKeepBound / LineReducerCredit) the seeds carry.
TEST_CASE("Line keep (all lines): MTG_LINE_KEEP_ALL binds {Atsushi, Mind Stone} (Dragons s30086708 T4), never a one-cast line")
{
    ArmLka crit_off(heurarm::LINE_KEEP_CRIT, false);   // MTG_LINE_KEEP_CRIT binds these lines too: pinned off (test_line_keep_crit.cpp)
    // Mountain#41, Mind Stone#30, Urza's Incubator#57 (Dragon) and Gruul Turf#13 in play; the line {Atsushi, Mind
    // Stone}. With the Incubator ALREADY in play there is no same-turn reducer credit: Atsushi is priced {R}{R} at
    // enumeration.
    GameState s0 = BaseLka(4);
    PutLka(s0, "Mountain", 41);
    PutLka(s0, "Mind Stone", 30);
    PutLka(s0, "Urza's Incubator", 57).chosen_subtype_id =
        static_cast<std::uint16_t>(SubtypeRegistry::Instance().Id("Dragon"));
    PutLka(s0, "Gruul Turf", 13);
    s0.players[0].hand.push_back(CardLka("Atsushi, the Blazing Sky", 20));
    s0.players[0].hand.push_back(CardLka("Mind Stone", 29));
    for (int k = 0; k < 20; ++k)
    { s0.players[0].library.push_back(CardLka(k % 2 ? "Mountain" : "Scourge of Valkas", 900 + k)); }
    const std::vector<Action> line = { CastLka(s0, "Atsushi, the Blazing Sky"), CastLka(s0, "Mind Stone") };
    REQUIRE(line[0].cost.generic == 0);
    REQUIRE(line[0].cost.red == 2);
    REQUIRE(line[1].cost.generic == 2);
    {
        ArmLka arm(heurarm::LINE_KEEP_ALL, true);
        CHECK(LineReducerCredit(s0, line) == 0);   // not a reducer line
        CHECK(LineKeepBound(line));
    }
    // MTG_LINE_KEEP_ROCK (default ON) binds this Mind Stone line by itself (test_line_keep_rock.cpp); pinned off here so
    // the off arm is the line no lever binds.
    {
        ArmLka arm(heurarm::LINE_KEEP_ALL, false);
        ArmLka rock(heurarm::LINE_KEEP_ROCK, false);
        CHECK_FALSE(LineKeepBound(line));
    }
    // One held cast: the line is not bound, whatever the lever says.
    ArmLka arm(heurarm::LINE_KEEP_ALL, true);
    const std::vector<Action> one = { CastLka(s0, "Mind Stone") };
    CHECK_FALSE(LineKeepBound(one));
}
