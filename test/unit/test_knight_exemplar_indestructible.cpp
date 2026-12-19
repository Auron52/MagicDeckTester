// Knight Exemplar: "Other Knight creatures you control get +1/+1 and have indestructible." The indestructible grant is a
// live layer-6 static (CR 613.1f) read by THE indestructible test, PermanentIndestructible (SpellEffects.h): every destroy
// (targeted, several at once, "destroy all"), every lethal-damage death (the SBA in both worlds, combat damage) and the
// Force of Vigor spared-target fold read it. Indestructible saves from destroy and lethal damage only (CR 702.12b): toughness
// 0 or less still kills (CR 704.5f). "Other": an Exemplar does not protect itself, two protect each other. The grant
// ends the moment the Exemplar leaves, and a duel projection carries it through the Exemplar's live twin.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void Put(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = Def(name).card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

GameState Base()
{
    LoadCards();
    static const GenericProvider gp;
    GameState s;
    s.m_provider = &gp;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    return s;
}

int Idx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
bool On(const GameState& s, int number) { return Idx(s, number) >= 0; }
Permanent& At(GameState& s, int number) { return s.battlefield[static_cast<std::size_t>(Idx(s, number))]; }
bool Indes(GameState& s, int number) { return PermanentIndestructible(s, At(s, number)); }

void Erase(GameState& s, int number) { s.battlefield.erase(s.battlefield.begin() + Idx(s, number)); }

void DestroyAll(GameState& s, const std::vector<int>& numbers)
{
    std::vector<DestroyedTogether> gone;
    std::vector<Permanent> unearth_left;
    DestroyRemoveTogether(s, numbers, "Wrath", gone, unearth_left);
    DestroyFireTogether(s, 1, gone, unearth_left);
}

void ExecutorSba(GameState& s)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine ge(eng);
    MtgTestSeam::GeCheckSba(ge, s);
}

constexpr int kExemplar = 41, kKnight = 42, kGoblin = 43, kExemplar2 = 44, kOppKnight = 45;
}  // namespace

TEST_CASE("Knight Exemplar: the live grant -- other Knights of its controller only, gone when it leaves")
{
    GameState s = Base();
    Put(s, "Knight Exemplar", kExemplar, 0);
    Put(s, "Knight of Meadowgrain", kKnight, 0);
    Put(s, "Goblin Guide", kGoblin, 0);
    Put(s, "Knight of Meadowgrain", kOppKnight, 1);
    CHECK_FALSE(Indes(s, kExemplar));    // "Other": not itself
    CHECK(Indes(s, kKnight));
    CHECK_FALSE(Indes(s, kGoblin));      // not a Knight
    CHECK_FALSE(Indes(s, kOppKnight));   // the opponent's Knight
    CHECK(ctrlblock::IsIndestructible(s, At(s, kKnight)));   // control-mode blocking reads the same test
    Put(s, "Knight Exemplar", kExemplar2, 0);
    CHECK(Indes(s, kExemplar));          // two Exemplars protect each other
    CHECK(Indes(s, kExemplar2));
    Erase(s, kExemplar2);
    CHECK_FALSE(Indes(s, kExemplar));
    CHECK(Indes(s, kKnight));
    Erase(s, kExemplar);
    CHECK_FALSE(Indes(s, kKnight));      // the grant ends the moment the source leaves
}

TEST_CASE("Knight Exemplar vs a targeted destroy (Fatal Push, a cast-trigger destroy)")
{
    GameState s = Base();
    Put(s, "Knight Exemplar", kExemplar, 1);
    Put(s, "Knight of Meadowgrain", kKnight, 1);
    ResolveCreatureRemovalAt(s, Idx(s, kKnight), Def("Fatal Push"), 0, -1);
    CHECK(On(s, kKnight));               // targeted, not destroyed
    ResolveCastTriggerTargets(s, 0, "Ulamog, the Infinite Gyre", { kKnight }, /*destroy=*/true);
    CHECK(On(s, kKnight));
    ResolveCastTriggerTargets(s, 0, "Ulamog, the Infinite Gyre", { kExemplar }, /*destroy=*/true);
    CHECK_FALSE(On(s, kExemplar));       // the Exemplar itself is not protected
    ResolveCreatureRemovalAt(s, Idx(s, kKnight), Def("Fatal Push"), 0, -1);
    CHECK_FALSE(On(s, kKnight));         // its Knight is no longer indestructible
}

TEST_CASE("Knight Exemplar vs a destroy of several at once ('destroy all'): read before anything leaves")
{
    GameState s = Base();
    Put(s, "Knight Exemplar", kExemplar, 0);
    Put(s, "Knight of Meadowgrain", kKnight, 0);
    Put(s, "Goblin Guide", kGoblin, 0);
    // The Exemplar is first in the list, so a sequential read would see the Knight unprotected.
    DestroyAll(s, { kExemplar, kKnight, kGoblin });
    CHECK_FALSE(On(s, kExemplar));
    CHECK_FALSE(On(s, kGoblin));
    CHECK(On(s, kKnight));
    CHECK(At(s, kKnight).damage == 0);

    GameState t = Base();   // the same through a multi-target cast-trigger destroy
    Put(t, "Knight Exemplar", kExemplar, 1);
    Put(t, "Knight of Meadowgrain", kKnight, 1);
    ResolveCastTriggerTargets(t, 0, "Ulamog", { kExemplar, kKnight }, /*destroy=*/true);
    CHECK_FALSE(On(t, kExemplar));
    CHECK(On(t, kKnight));

    GameState u = Base();   // two Exemplars protect each other from the same Wrath
    Put(u, "Knight Exemplar", kExemplar, 0);
    Put(u, "Knight Exemplar", kExemplar2, 0);
    Put(u, "Knight of Meadowgrain", kKnight, 0);
    DestroyAll(u, { kExemplar, kExemplar2, kKnight });
    CHECK(On(u, kExemplar));
    CHECK(On(u, kExemplar2));
    CHECK(On(u, kKnight));
}

TEST_CASE("Knight Exemplar vs lethal damage: the SBA in both worlds and combat damage")
{
    // Rollout SBA (SbaKillDeadCreatures): the Knight (3/3 under the Exemplar) survives 3 damage, which stays marked.
    GameState s = Base();
    Put(s, "Knight Exemplar", kExemplar, 0);
    Put(s, "Knight of Meadowgrain", kKnight, 0);
    At(s, kKnight).damage = 3;
    CHECK_FALSE(CounterPingSbaDead(At(s, kKnight), s));
    SbaKillDeadCreatures(s, "test");
    CHECK(On(s, kKnight));
    CHECK(At(s, kKnight).damage == 3);
    // The executor SBA agrees.
    ExecutorSba(s);
    CHECK(On(s, kKnight));
    // The Exemplar dealt lethal damage too: it dies, and the Knight dies at the next pass of the same SBA (CR 704.3).
    At(s, kExemplar).damage = 2;
    GameState e = s;
    SbaKillDeadCreatures(s, "test");
    CHECK_FALSE(On(s, kExemplar));
    CHECK_FALSE(On(s, kKnight));
    ExecutorSba(e);
    CHECK_FALSE(On(e, kExemplar));
    CHECK_FALSE(On(e, kKnight));

    // Combat damage (control-mode blocking's ApplyCombatCreatureDamage).
    GameState c = Base();
    Put(c, "Knight Exemplar", kExemplar, 0);
    Put(c, "Knight of Meadowgrain", kKnight, 0);
    Put(c, "Goblin Guide", kGoblin, 1);
    ctrlblock::CreatureHit h;
    h.source = At(c, kGoblin).card;
    h.source_controller = 1;
    h.to_number = kKnight;
    h.amount = 5;
    CHECK(ctrlblock::ApplyCombatCreatureDamage(c, { h }) == 0);
    CHECK(On(c, kKnight));
    h.deathtouch = true;                 // a deathtouch hit is a destroy: indestructible still saves it
    CHECK(ctrlblock::ApplyCombatCreatureDamage(c, { h }) == 0);
    CHECK(On(c, kKnight));
    h.deathtouch = false;
    h.to_number = kExemplar;             // the Exemplar dies in combat: its Knight's marked damage now kills it
    CHECK(ctrlblock::ApplyCombatCreatureDamage(c, { h }) == 2);
    CHECK_FALSE(On(c, kExemplar));
    CHECK_FALSE(On(c, kKnight));
}

TEST_CASE("Knight Exemplar does not protect itself, and a 0-toughness Knight still dies")
{
    GameState s = Base();
    Put(s, "Knight Exemplar", kExemplar, 1);
    Put(s, "Knight of Meadowgrain", kKnight, 1);
    DestroyAll(s, { kExemplar });
    CHECK_FALSE(On(s, kExemplar));

    GameState t = Base();
    Put(t, "Knight Exemplar", kExemplar, 0);
    Put(t, "Knight of Meadowgrain", kKnight, 0);
    At(t, kKnight).temp_tough_bonus = -3;   // 2 printed + 1 Exemplar - 3 = 0 (CR 704.5f: not a destroy)
    REQUIRE(Indes(t, kKnight));
    GameState e = t;
    SbaKillDeadCreatures(t, "test");
    CHECK_FALSE(On(t, kKnight));
    CHECK(On(t, kExemplar));
    ExecutorSba(e);
    CHECK_FALSE(On(e, kKnight));
}

TEST_CASE("Knight Exemplar: the Force of Vigor spared-target fold follows the live grant")
{
    GameState s = Base();
    Put(s, "Knight Exemplar", kExemplar, 1);
    Put(s, "Knight of Meadowgrain", kKnight, 1);
    CHECK(DestroyTargetSpared(s, At(s, kKnight)));
    CHECK_FALSE(DestroyTargetSpared(s, At(s, kExemplar)));
    Erase(s, kExemplar);
    CHECK_FALSE(DestroyTargetSpared(s, At(s, kKnight)));
}

TEST_CASE("Knight Exemplar across a duel projection: the live twin grants it, and stops when it leaves")
{
    GameState owner = Base();
    duel::PrepareDuelState(owner);
    Put(owner, "Knight Exemplar", kExemplar, 0);
    Put(owner, "Knight of Meadowgrain", kKnight, 0);
    Put(owner, "Goblin Guide", kGoblin, 0);
    GameState other = Base();
    duel::PrepareDuelState(other);
    duel::Project(other, duel::Snapshot(owner));
    const int pe = duel::kProjBase + kExemplar, pk = duel::kProjBase + kKnight, pg = duel::kProjBase + kGoblin;
    CHECK_FALSE(At(other, pe).def_absent);   // the live twin carries the grant
    CHECK_FALSE(At(other, pk).card.HasKeyword(Keyword::Indestructible));   // not baked
    CHECK(Indes(other, pk));
    CHECK_FALSE(Indes(other, pe));
    CHECK_FALSE(Indes(other, pg));
    DestroyAll(other, { pe, pk });   // e.g. a "destroy all" on the other side
    CHECK_FALSE(On(other, pe));
    CHECK(On(other, pk));
    CHECK_FALSE(Indes(other, pk));
    DestroyAll(other, { pk });
    CHECK_FALSE(On(other, pk));
}
