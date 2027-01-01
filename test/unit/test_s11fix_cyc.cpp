// s11fix-cyc (logs/duel/s11fix-cyc.md): the cycle walk's cast-trigger target pin is post-reveal and folds out of the NC-K
// root key (item 2, MTG_NCK_CTT_REVEAL_FOLD), and the cycling life paid into a live Cyclone walk is not saveable life for
// the vote's own-life key (item 1b, MTG_NCK_OWN_LIFE_WALK).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void CLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CCard(const std::string& name, int number)
{
    CLoad();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
Action CCast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
// A cycle SEED (CollectActions' shape: a DigDraw by name, hand_index -1, carrying its definition).
Action CSeed(const std::string& name)
{
    CLoad();
    Action a;
    a.kind = Action::Kind::DigDraw;
    a.card_name = InternedName(name);
    a.hand_index = -1;
    a.def = CardDatabase::Instance().Lookup(name);
    REQUIRE(a.def != nullptr);
    return a;
}
GameState CState(const std::vector<std::string>& bf)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.players[0].life = 3;
    s.players[1].life = 16;
    s.deck_has_cycle_draw_replacement = true;
    int num = 100;
    for (const std::string& n : bf)
    {
        Permanent p;
        p.card = CCard(n, num++);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    return s;
}
}   // namespace

TEST_CASE("s11fix-cyc item 2: a cycle walk's cast-trigger rank is not part of the root key")
{
    TurnSolver::Plan base;
    base.land_decided = true;
    base.actions = { CCast("Unpredictable Cyclone"), CSeed("Street Wraith") };
    TurnSolver::Plan r1 = base, r7 = base;
    r1.cast_trigger_target_choice = 1;
    r7.cast_trigger_target_choice = 7;
    // Folded (the default): every rank is the base plan's key, so an exclusion round removes them all at once.
    CHECK(nck::CttIsPostReveal(r1));
    CHECK(nck::RootKey(r1) == nck::RootKey(base));
    CHECK(nck::RootKey(r7) == nck::RootKey(base));
    CHECK(nck::RootKey(r1).find("#ctt") == std::string::npos);

    // A plan that CASTS the trigger card from hand keeps its rank in the key (a root decision on visible targets).
    TurnSolver::Plan hand = base;
    hand.actions = { CCast("Ulamog, the Ceaseless Hunger") };
    TurnSolver::Plan h1 = hand, h2 = hand;
    h1.cast_trigger_target_choice = 1;
    h2.cast_trigger_target_choice = 2;
    CHECK_FALSE(nck::CttIsPostReveal(h1));
    if (nck::KeyAxesOn()) { CHECK(nck::RootKey(h1) != nck::RootKey(h2)); }

    // ...and so does a plan with no cycle seed at all.
    TurnSolver::Plan noseed = base;
    noseed.actions = { CCast("Unpredictable Cyclone") };
    noseed.cast_trigger_target_choice = 3;
    CHECK_FALSE(nck::CttIsPostReveal(noseed));
}

TEST_CASE("s11fix-cyc item 1b: cycling life paid into a live Cyclone walk is not saveable life")
{
    // Cyclone cast by the plan, then the Wraith seed: the walk is live, the Wraith's 2 life buys it.
    const GameState none = CState({ "Island", "Island", "Blood Crypt", "Cascade Bluffs" });
    TurnSolver::Plan walk;
    walk.land_decided = true;
    walk.actions = { CCast("Unpredictable Cyclone"), CSeed("Street Wraith") };
    CHECK(nck::WalkCycleLife(walk, none) == 2);

    // A blind Wraith cycle with no Cyclone out or cast: the life stays counted (holding the Wraith saves it).
    TurnSolver::Plan blind;
    blind.land_decided = true;
    blind.actions = { CSeed("Street Wraith") };
    CHECK(nck::WalkCycleLife(blind, none) == 0);

    // A Cyclone already on the battlefield: the same lone seed walks.
    const GameState out = CState({ "Island", "Unpredictable Cyclone" });
    CHECK(nck::WalkCycleLife(blind, out) == 2);

    // A mana cycle (Curator, {U}) pays no life.
    TurnSolver::Plan cur;
    cur.land_decided = true;
    cur.actions = { CSeed("Curator of Mysteries") };
    CHECK(nck::WalkCycleLife(cur, out) == 0);

    // A deck without a cycle-draw replacement: nothing is excluded.
    GameState plain = out;
    plain.deck_has_cycle_draw_replacement = false;
    CHECK(nck::WalkCycleLife(blind, plain) == 0);
}

TEST_CASE("s11fix-cyc item 3: the honest reduction removes exactly the dropped casts, the last copy first")
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Cascade Bluffs";
    p.actions = { CCast("Seething Song"), CCast("Ponder"), CCast("Brainsurge") };
    const TurnSolver::Plan r = nck::HonestReduction(p, { "Seething Song", "Brainsurge" });
    REQUIRE(r.actions.size() == 1);
    CHECK(r.actions[0].card_name.str() == "Ponder");
    CHECK(r.land_to_play == "Cascade Bluffs");
    CHECK(nck::RootKey(r) != nck::RootKey(p));

    // Two copies, one dropped: the later copy goes (the mana ran out for it).
    TurnSolver::Plan two;
    two.land_decided = true;
    two.actions = { CCast("Brainstorm"), CCast("Ponder"), CCast("Brainstorm") };
    const TurnSolver::Plan t = nck::HonestReduction(two, { "Brainstorm" });
    REQUIRE(t.actions.size() == 2);
    CHECK(t.actions[0].card_name.str() == "Brainstorm");
    CHECK(t.actions[1].card_name.str() == "Ponder");

    // A name the plan does not cast changes nothing; a cycle seed is never removed.
    TurnSolver::Plan s;
    s.land_decided = true;
    s.actions = { CCast("Unpredictable Cyclone"), CSeed("Street Wraith") };
    CHECK(nck::HonestReduction(s, { "Street Wraith" }).actions.size() == 2);
    CHECK(nck::HonestReduction(s, {}).actions.size() == 2);
}
