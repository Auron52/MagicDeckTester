// SET7 FIX GROUP v12 (logs/duel/s7fix-v12.md): the FAILs and new misplays found verifying the int12d build.
//   1  Spreading Seas resolving in the EXECUTOR: EffectHandler::EnterBattlefield's land-type sweep ran before the Aura
//      was attached, filed the unattached Seas as an orphan, skipped its draw, and the caller attached the permanent
//      that was then last (an opposing Parallax Wave projection) to the Forest (S7__Merfolk__EE__02 r6 seq 91).
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void V12LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState V12Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 6;
    duel::PrepareDuelState(s);
    return s;
}

Card V12Card(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& V12Real(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = V12Card(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int V12Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
}   // namespace

TEST_CASE("v12 item 1: the executor resolves Spreading Seas onto the Sprawls' Forest -- attached, draws, Sprawls die, "
          "no other permanent is attached")
{
    V12LoadCards();
    // EE's r6 board (S7__Merfolk__EE__02 seq 91): Forest #17 with two Utopia Sprawls, Opalescence, Sterling Grove, and a
    // Parallax Wave LAST on the battlefield (the permanent the old code attached to the Forest).
    GameState ee = V12Fresh();
    V12Real(ee, "Forest", 17);
    V12Real(ee, "Utopia Sprawl", 45).aura_attached_to = 17;
    V12Real(ee, "Temple Garden", 44);
    V12Real(ee, "Opalescence", 26);
    V12Real(ee, "Utopia Sprawl", 48).aura_attached_to = 17;
    V12Real(ee, "Sterling Grove", 36);
    V12Real(ee, "Parallax Wave", 30);

    GameState mer = V12Fresh();
    V12Real(mer, "Island", 14);
    mer.players[0].library.push_back(V12Card("Island", 70));
    mer.players[0].library.push_back(V12Card("Island", 71));
    (void)duel::Project(mer, duel::Snapshot(ee));
    const int forest = duel::kProjBase + 17;
    REQUIRE(V12Find(mer, forest) >= 0);
    REQUIRE(V12Find(mer, duel::kProjBase + 45) >= 0);
    REQUIRE(V12Find(mer, duel::kProjBase + 30) >= 0);
    const std::size_t hand0 = mer.players[0].hand.size();
    const std::size_t lib0  = mer.players[0].library.size();

    // The Seas is a legal target at the cast (CR 601.2c) ...
    const CardDefinition* seas = CardDatabase::Instance().Lookup("Spreading Seas");
    REQUIRE(seas != nullptr);
    const std::vector<int> legal = LegalEnchantTargets(mer, 0, seas->params);
    REQUIRE(std::find(legal.begin(), legal.end(), forest) != legal.end());

    // ... and resolves (CR 608.2b agrees: the same predicate holds at resolution).
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = V12Card("Spreading Seas", 46);
    e.controller_index = 0;
    e.enchant_target   = forest;
    EffectHandler::Resolve(mer, e, *seas);

    const int si = V12Find(mer, 46);
    REQUIRE(si >= 0);                                                          // on the battlefield, not the graveyard
    CHECK(mer.battlefield[static_cast<std::size_t>(si)].aura_attached_to == forest);
    CHECK(mer.players[0].hand.size() == hand0 + 1);                            // its enters trigger drew
    CHECK(mer.players[0].library.size() == lib0 - 1);
    CHECK(V12Find(mer, duel::kProjBase + 45) < 0);                             // "Enchant Forest" on an Island (704.5m)
    CHECK(V12Find(mer, duel::kProjBase + 48) < 0);
    for (const Permanent& p : mer.battlefield)                                 // nothing else got attached to the land
    {
        if (p.card.m_number == 46) { continue; }
        CHECK_MESSAGE(p.aura_attached_to != forest, p.card.m_name.str(), " attached to the Forest");
    }
    const int wi = V12Find(mer, duel::kProjBase + 30);
    REQUIRE(wi >= 0);
    CHECK(mer.battlefield[static_cast<std::size_t>(wi)].aura_attached_to == 0);
}
