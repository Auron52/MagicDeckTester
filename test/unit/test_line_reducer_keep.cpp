// MTG_LINE_REDUCER_KEEP (LineReducerKeepHold, ManaPayment.cpp; docs/design/dragons-incubator-drop-2026-11-18.md).
// Dragons mana-clean gate claude-moderate-20261117, s30081761 gi81761 T5: Mountain x2, Mind Stone, Gruul Turf and
// Dragonspeaker Shaman in play, the line {Urza's Incubator, Inferno of the Star Mounts}. The greedy paid the
// Incubator's {3} with Mind Stone + both Mountains, and Inferno's {R}{R} (after the Shaman's and the Incubator's {2})
// met Gruul Turf's {R}{G} alone.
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
void EnsureCardsLrk()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefLrk(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void PutLrk(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefLrk(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

Card CardLrk(const std::string& name, int number)
{
    Card c     = DefLrk(name).card;
    c.m_number = number;
    return c;
}

struct ArmLrk
{
    heurarm::Slot slot;
    ArmLrk(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~ArmLrk() { heurarm::t_arm[slot] = -1; }
};

// The s30081761 T5 board: board order as in the game (Mountain, Mind Stone, Mountain, Shaman, Gruul Turf).
GameState BoardLrk()
{
    EnsureCardsLrk();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    PutLrk(s, "Mountain", 32);
    PutLrk(s, "Mind Stone", 29);
    PutLrk(s, "Mountain", 33);
    PutLrk(s, "Dragonspeaker Shaman", 8);
    PutLrk(s, "Gruul Turf", 13);
    s.players[0].hand.push_back(CardLrk("Urza's Incubator", 54));
    s.players[0].hand.push_back(CardLrk("Inferno of the Star Mounts", 18));
    s.players[0].hand.push_back(CardLrk("Glorybringer", 11));
    for (int k = 0; k < 20; ++k)
    { s.players[0].library.push_back(CardLrk(k % 2 ? "Mountain" : "Scourge of Valkas", 900 + k)); }
    return s;
}

Action CastLrk(const GameState& s, const std::string& n)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = n;
    a.def       = &DefLrk(n);
    a.cost      = EffectiveSpellCost(DefLrk(n), s);
    return a;
}
}   // namespace

// The native payment rung (LineReducerKeepHold) was deleted with the native payer's line rungs (2026-12-27): the line
// payer owns this line. What remains here is the line's bookkeeping the seeds still carry (LineCastCostTotal,
// LineReducerCredit, LineNoncreatureMv).
TEST_CASE("Line keep: the reducer line's hold and credit -- Urza's Incubator's {2} off Inferno (MTG_LINE_REDUCER_KEEP)")
{
    const GameState s0 = BoardLrk();
    const std::vector<Action> line = { CastLrk(s0, "Urza's Incubator"), CastLrk(s0, "Inferno of the Star Mounts") };
    // The hold prices Inferno before the Incubator is in play: {2}{R}{R} (the Shaman's {2} only).
    REQUIRE(line[1].cost.generic == 2);
    REQUIRE(line[1].cost.red == 2);
    const ManaCost hold = LineCastCostTotal(line);
    CHECK(hold.generic == 5);
    CHECK(hold.red == 2);
    {
        ArmLrk arm(heurarm::LINE_REDUCER_KEEP, true);
        // The credit is the enumerator's own same-turn discount: the Incubator's {2} off Inferno.
        CHECK(LineReducerCredit(s0, line) == 2);
        CHECK(LineNoncreatureMv(line) == 3);
    }
    {
        ArmLrk arm(heurarm::LINE_REDUCER_KEEP, false);
        CHECK(LineReducerCredit(s0, line) == 0);
    }
}
