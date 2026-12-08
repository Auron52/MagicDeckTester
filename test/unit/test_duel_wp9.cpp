// DUEL WP9 (docs/design/duel-audit-round2.md G5: R2-11, R2-12, R2-23): the duel turn structure.
//   * On a duel side's REAL engine the passive opponent's notional END STEP is deferred to the driver, which runs it at
//     the end of the other side's real turn (GameEngine::RunDeferredOpponentEndStep): a creature the opponent casts in
//     its main is swept at its end step, and the executor's order (its combat, then the sweep) is the lookahead's.
//   * The sweep / hold windows are offered only when the sweep would change something (duel::SweepChanges).
//   * A conditional static the other side can change travels as a live twin (Serra Ascendant's life, Heliod's and
//     Daxos's devotion; CR 611.3) and is re-evaluated in the other state.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& Def(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = Def(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    if (Def(name).params.fading_counters > 0) { p.fade_counters = Def(name).params.fading_counters; }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// An opposing creature as the channel projects one: no definition, a projection number.
void Opp(GameState& s, int pw, int number)
{
    Card c;
    c.m_name = std::to_string(pw) + "/" + std::to_string(pw) + " Creature (opp)";
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = 1;
    p.def_absent = true;
    s.battlefield.push_back(p);
}

const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int OppCount(const GameState& s)   // the opponent's creatures (a passive land drop is not counted)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsCreature()) { ++n; } }
    return n;
}

// EE at the end step of its turn: Parallax Wave (five counters) + Opalescence + one Sterling Grove (the loop enabler).
GameState SweepBoard()
{
    Def("Parallax Wave");
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::Ending;
    s.step = Step::End;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k)
    {
        Card c = Def("Plains").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    s.deck_has_wave_opal_sweep = true;
    s.deck_has_type_statics = true;
    Put(s, "Parallax Wave", 60);
    Put(s, "Opalescence", 54);
    Put(s, "Sterling Grove", 70);
    RefreshTypeStatics(s);
    return s;
}

struct Worlds
{
    AIEngine ai{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ ai };
};

// The lookahead's opponent combat, recording what it met (the hook is a plain function pointer).
int g_seen_at_combat = -1;
bool RecordCombat(GameState& s)
{
    g_seen_at_combat = OppCount(s);
    return true;
}
}  // namespace

TEST_CASE("Duel WP9 (R2-11): on a duel side's real engine the sweep waits for the opponent's end step; a creature cast "
          "in its main is swept there")
{
    // Goldfish (and every engine the driver did not mark): the notional opponent's end step runs straight after our
    // cleanup, as before -- the creature already on board is swept there.
    {
        Worlds w;
        GameState s = SweepBoard();
        Opp(s, 3, duel::kProjBase + 101);
        MtgTestSeam::GeRunTurnFromEnd(w.ge, s);
        CHECK(Find(s, duel::kProjBase + 101) == nullptr);
        CHECK(w.ge.TakeDeferredOpponentEndSteps() == 0);
    }
    // A duel side's real engine: nothing is swept at our turn's end; the end step is owed to the driver.
    Worlds w;
    w.ge.SetDuelRealSide(true);
    GameState s = SweepBoard();
    Opp(s, 3, duel::kProjBase + 101);
    MtgTestSeam::GeRunTurnFromEnd(w.ge, s);
    REQUIRE(Find(s, duel::kProjBase + 101) != nullptr);
    CHECK(w.ge.TakeDeferredOpponentEndSteps() == 1);
    CHECK(w.ge.TakeDeferredOpponentEndSteps() == 0);   // taken once
    // The opponent's real turn: it casts a creature in its main (projected into our state at its end).
    Opp(s, 2, duel::kProjBase + 102);
    GameState held = s;
    // The end of its turn, the window's "sweep": both creatures are exiled for good, the Wave is back with five.
    w.ge.RunDeferredOpponentEndStep(s, /*wave_sweep=*/true);
    CHECK(Find(s, duel::kProjBase + 101) == nullptr);
    CHECK(Find(s, duel::kProjBase + 102) == nullptr);
    REQUIRE(Find(s, 60) != nullptr);
    CHECK(Find(s, 60)->fade_counters == 5);
    // ...and "hold": nothing moves.
    w.ge.RunDeferredOpponentEndStep(held, /*wave_sweep=*/false);
    CHECK(Find(held, duel::kProjBase + 101) != nullptr);
    CHECK(Find(held, duel::kProjBase + 102) != nullptr);
}

TEST_CASE("Duel WP9 (R2-11): the lookahead order equals the executor's -- the opponent's combat, then the sweep")
{
    GameState s = SweepBoard();
    Opp(s, 3, duel::kProjBase + 101);
    // The lookahead (TurnSolver's rollout twin): the projected opponent attacks with the creature, THEN it is swept.
    {
        GameState roll = s;
        g_seen_at_combat = -1;
        duelhook::t_opp_combat = &RecordCombat;
        const bool ok = TurnSolver::SimulateEndAndStartNextTurnForTest(roll);
        duelhook::t_opp_combat = nullptr;
        REQUIRE(ok);
        CHECK(g_seen_at_combat == 1);                                // it was there to attack
        CHECK(Find(roll, duel::kProjBase + 101) == nullptr);       // and swept after
    }
    // The executor on a duel side: after our turn the creature is still there for the opponent's real turn (its
    // combat), and the end step after it sweeps -- the same order.
    {
        Worlds w;
        w.ge.SetDuelRealSide(true);
        GameState exec = s;
        MtgTestSeam::GeRunTurnFromEnd(w.ge, exec);
        CHECK(OppCount(exec) == 1);                                 // there for its combat
        REQUIRE(w.ge.TakeDeferredOpponentEndSteps() == 1);
        w.ge.RunDeferredOpponentEndStep(exec, true);
        CHECK(Find(exec, duel::kProjBase + 101) == nullptr);       // swept at its end step
    }
}

TEST_CASE("Duel WP9: the sweep windows are offered only when the sweep changes something")
{
    GameState s = SweepBoard();
    CHECK(duel::SweepEngineOut(s));
    CHECK_FALSE(duel::SweepChanges(s));         // a full Wave and no target: sweep == hold
    Opp(s, 3, duel::kProjBase + 101);
    CHECK(duel::SweepChanges(s));               // a target
    CHECK(Find(s, duel::kProjBase + 101) != nullptr);   // a probe: the real state is untouched
    GameState t = SweepBoard();
    for (Permanent& p : t.battlefield) { if (p.card.m_number == 60) { p.fade_counters = 4; } }
    CHECK(duel::SweepChanges(t));               // the top-up
    GameState u = SweepBoard();
    Put(u, "Sterling Grove", 71);               // two Groves shroud each other: no loop
    RefreshTypeStatics(u);
    Opp(u, 3, duel::kProjBase + 101);
    CHECK_FALSE(duel::SweepChanges(u));
    GameState v = SweepBoard();
    v.deck_has_wave_opal_sweep = false;         // a deck that does not adopt the rule
    Opp(v, 3, duel::kProjBase + 101);
    CHECK_FALSE(duel::SweepEngineOut(v));
    CHECK_FALSE(duel::SweepChanges(v));
}

TEST_CASE("Duel WP9 (R2-23): Serra Ascendant's 30-life bonus is re-evaluated in the other state")
{
    GameState o;
    o.players[0].life = 30;
    o.players[1].life = 20;
    Put(o, "Serra Ascendant", 1);
    const duel::PublicView v = duel::Snapshot(o);
    GameState x;
    x.players[0].life = 20;
    x.players[1].life = 20;
    duel::PrepareDuelState(x);
    duel::Project(x, v);
    const Permanent* p = Find(x, duel::kProjBase + 1);
    REQUIRE(p != nullptr);
    CHECK(p->card.m_name.str() == "Serra Ascendant (opp)");
    CHECK_FALSE(p->def_absent);
    CHECK(x.players[1].life == 30);
    CHECK(CombatPowerOf(*p, x) == 6);
    CHECK(LethalToughness(*p, x) == 6);
    CHECK(ctrlblock::HasFlying(*p, x));
    // The other side's attack takes it below 30: a 1/1 without flying, at once.
    x.players[1].life = 29;
    CHECK(CombatPowerOf(*p, x) == 1);
    CHECK(LethalToughness(*p, x) == 1);
    CHECK_FALSE(ctrlblock::HasFlying(*p, x));
    CHECK(p->card.HasKeyword(Keyword::Lifelink));   // its printed lifelink is baked as before
    // Below 30 at the snapshot: 1/1, and 6/6 flying if the view reaches 30 (a lifegain replay).
    o.players[0].life = 20;
    GameState y;
    y.players[0].life = 20;
    duel::PrepareDuelState(y);
    duel::Project(y, duel::Snapshot(o));
    const Permanent* q = Find(y, duel::kProjBase + 1);
    REQUIRE(q != nullptr);
    CHECK(CombatPowerOf(*q, y) == 1);
    y.players[1].life = 31;
    CHECK(CombatPowerOf(*q, y) == 6);
    CHECK(ctrlblock::HasFlying(*q, y));
}

TEST_CASE("Duel WP9 (R2-23): Heliod's devotion creature-ness and Daxos's devotion toughness follow the other state's board")
{
    // Devotion to white 5: Heliod {2}{W}, Daxos {W}{W}, two Serra Ascendants {W}.
    GameState o;
    o.players[0].life = 20;
    o.players[1].life = 20;
    Put(o, "Heliod, Sun-Crowned", 1);
    Put(o, "Daxos, Blessed by the Sun", 2);
    Put(o, "Serra Ascendant", 3);
    Put(o, "Serra Ascendant", 4);
    RefreshDevotionCreatures(o);
    REQUIRE(o.battlefield[0].card.IsCreature());
    REQUIRE(LethalToughness(o.battlefield[1], o) == 5);
    GameState x;
    x.players[0].life = 20;
    duel::PrepareDuelState(x);
    x.deck_has_devotion_creature = false;   // the viewer's own deck has no devotion god
    duel::Project(x, duel::Snapshot(o));
    CHECK(x.deck_has_devotion_creature);    // stamped by the projected god
    const Permanent* heliod = Find(x, duel::kProjBase + 1);
    const Permanent* daxos  = Find(x, duel::kProjBase + 2);
    REQUIRE(heliod != nullptr);
    REQUIRE(daxos != nullptr);
    CHECK(heliod->card.IsCreature());
    CHECK(CombatPowerOf(*heliod, x) == 5);
    CHECK(LethalToughness(*heliod, x) == 5);
    CHECK(LethalToughness(*daxos, x) == 5);
    // The other side exiles one Serra: devotion 4 -- Heliod stops being a creature, Daxos shrinks.
    for (std::size_t i = 0; i < x.battlefield.size(); ++i)
    {
        if (x.battlefield[i].card.m_number == duel::kProjBase + 4)
        { x.battlefield.erase(x.battlefield.begin() + static_cast<std::ptrdiff_t>(i)); break; }
    }
    RefreshDevotionCreatures(x);
    heliod = Find(x, duel::kProjBase + 1);
    daxos  = Find(x, duel::kProjBase + 2);
    CHECK_FALSE(heliod->card.IsCreature());
    CHECK(LethalToughness(*daxos, x) == 4);
    // A god that is not a creature at the snapshot is projected as a non-creature with its printed P/T kept.
    GameState o2;
    o2.players[0].life = 20;
    Put(o2, "Heliod, Sun-Crowned", 1);
    RefreshDevotionCreatures(o2);
    REQUIRE_FALSE(o2.battlefield[0].card.IsCreature());
    GameState y;
    duel::PrepareDuelState(y);
    duel::Project(y, duel::Snapshot(o2));
    const Permanent* h2 = Find(y, duel::kProjBase + 1);
    REQUIRE(h2 != nullptr);
    CHECK_FALSE(h2->card.IsCreature());
    CHECK(h2->card.m_power.value_or(-1) == 5);
}

// WP9b THE END-STEP LOOP REFUND (DuelChannel.h BlockPrune::wave_loop_need): with our Opalescence loop live at the end of
// the opponent's turn, a Wave counter spent at its combat comes back and the exiled attacker is gone for good.
TEST_CASE("Duel WP9b: WaveLoopNeed counts the Wave and its loop enablers")
{
    GameState s = SweepBoard();                 // Wave + Opalescence + one Grove: the Grove, then the Wave itself
    CHECK(duel::WaveLoopNeed(s) == 2);
    GameState u = SweepBoard();
    Put(u, "Sterling Grove", 71);               // two Groves shroud each other: no loop
    RefreshTypeStatics(u);
    CHECK(duel::WaveLoopNeed(u) == 0);
    GameState v = SweepBoard();
    v.deck_has_wave_opal_sweep = false;         // a deck that does not adopt the rule
    CHECK(duel::WaveLoopNeed(v) == 0);
    GameState w = SweepBoard();                 // no Opalescence: the Wave is no creature, no loop
    for (std::size_t i = 0; i < w.battlefield.size(); ++i)
    { if (w.battlefield[i].card.m_number == 54) { w.battlefield.erase(w.battlefield.begin() + static_cast<std::ptrdiff_t>(i)); break; } }
    RefreshTypeStatics(w);
    CHECK(duel::WaveLoopNeed(w) == 0);
}

TEST_CASE("Duel WP9b: a Wave exile the end-step loop refunds is scored as free")
{
    // The attacker's state: one 4/4 attacking us (player 1, life 20). Our Wave has 2 counters and already holds a 6/6.
    // Without the refund, spending one counter brings the 6/6 (and the 4/4) back a turn sooner; with the loop live
    // (need 1: 1 counter left after paying) the exile costs nothing and saves the 4 damage.
    Def("Parallax Wave");
    GameState a;
    a.active_player_index = 0;
    a.turn_number = 5;
    a.players[0].life = 20;
    a.players[1].life = 20;
    {
        Card c;
        c.m_name = "Ogre";
        c.RehashName();
        c.AddType(CardType::Creature);
        c.m_power = 4;
        c.m_toughness = 4;
        c.m_number = 1;
        Permanent p;
        p.card = c;
        p.controller_index = p.owner_index = 0;
        p.tapped = true;
        a.battlefield.push_back(p);
    }
    const std::vector<int> atk{ 0 };
    const std::vector<duel::LeafWave> w{ duel::LeafWave{ 2, { duel::LeafReturn{ 6, 6, false, false } } } };
    duel::BlockPrune off;
    duel::BlockPrune on;
    on.wave_loop_need = 1;
    duel::BlockPrune tight;
    tight.wave_loop_need = 2;                   // paying would leave 1 < 2: the loop is gone, no refund
    const duel::WaveChoice c_on = duel::SearchWaveBlocks(a, atk, 0, 1, 2, true, &on, /*real_exile=*/false, &w);
    const duel::WaveChoice c_off = duel::SearchWaveBlocks(a, atk, 0, 1, 2, true, &off, false, &w);
    const duel::WaveChoice c_tight = duel::SearchWaveBlocks(a, atk, 0, 1, 2, true, &tight, false, &w);
    CHECK(c_on.exile.size() == 1);
    CHECK(c_tight.exile == c_off.exile);
    CHECK(!(c_on.score < c_off.score));
    CHECK(duel::t_leaf_waves == nullptr);
}
