// SET7 REVIEW FIXES, group exec (logs/duel/s7fix-exec.md).
//   2c  The duel executor's DROP RE-SOLVE (src/ai/ExecDropResolve.h): a declared cast the real board cannot pay asks for a
//       fresh search of the phase; a pass that realised nothing excludes its root plan, and failing again with that
//       plan excluded ends the re-solves (S7__MBurn__Cyclone__02 seq 34/51).
//   R   CR 704.5m at a land's type change: Spreading Seas on the Temple Garden that holds a Utopia Sprawl removes the
//       Sprawl at once in the caster's state (a projection there) and tells the owner, even when the Seas is gone
//       again before the end-of-turn sync (S7__Merfolk__EE__02 seq 73-77). Wild Growth (Enchant land) stays.
#include <doctest/doctest.h>

#include "ai/ExecDropResolve.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <cstdint>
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

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& Real(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool InGraveyard(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

const CardParams& ParamsOf(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return d->params;
}

// Cyclone's turn-3 board from S7__MBurn__Cyclone__02 seq 34: two lands, the plan's three spells and an unplayed land.
GameState CycloneBoard()
{
    LoadCards();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    Real(s, "Island", 1);
    Real(s, "Mountain", 2);
    s.players[0].hand.push_back(CardOf("Seething Song", 10));
    s.players[0].hand.push_back(CardOf("Brainsurge", 11));
    s.players[0].hand.push_back(CardOf("Ponder", 12));
    s.players[0].hand.push_back(CardOf("Myriad Landscape", 13));
    s.players[0].library.push_back(CardOf("Island", 20));
    s.players[0].library.push_back(CardOf("Unpredictable Cyclone", 21));
    return s;
}
}  // namespace

TEST_CASE("S7 2c: the progress stamp sees every change a main-phase pass can make, and nothing else")
{
    const GameState s = CycloneBoard();
    const std::uint64_t s0 = execdrop::ProgressStamp(s, true);
    CHECK(execdrop::ProgressStamp(s, true) == s0);    // deterministic
    CHECK(execdrop::ProgressStamp(s, false) != s0);   // main 1 and main 2 are different positions
    {
        GameState t = s;   // a land drop
        t.players[0].lands_played_this_turn += 1;
        t.players[0].hand.pop_back();
        Real(t, "Myriad Landscape", 13).tapped = true;
        CHECK(execdrop::ProgressStamp(t, true) != s0);
    }
    {
        GameState t = s;   // a tapped source alone (a mana ability realised)
        t.battlefield[0].tapped = true;
        CHECK(execdrop::ProgressStamp(t, true) != s0);
    }
    {
        GameState t = s;   // a cast: counter, hand and graveyard
        t.spells_cast_this_turn += 1;
        t.players[0].graveyard.push_back(t.players[0].hand[2]);
        t.players[0].hand.erase(t.players[0].hand.begin() + 2);
        CHECK(execdrop::ProgressStamp(t, true) != s0);
    }
    {
        GameState t = s;   // floating mana
        t.floating_mana.red += 3;
        CHECK(execdrop::ProgressStamp(t, true) != s0);
    }
}

TEST_CASE("S7 2c: a dropped cast always asks for a re-solve; a pass that realised nothing excludes its root plan once")
{
    const GameState s = CycloneBoard();
    const std::uint64_t st = execdrop::ProgressStamp(s, true);
    std::vector<std::string> keys;
    std::uint64_t memo = 0;
    const std::string unpayable = "Seething Song|Brainsurge|Ponder";

    SUBCASE("progress on the real board (the land went down, then a cast failed): re-solve, nothing excluded")
    {
        GameState t = s;
        t.players[0].lands_played_this_turn = 1;
        bool np = true;
        CHECK(execdrop::AfterDrop(keys, memo, unpayable, st, execdrop::ProgressStamp(t, true), &np));
        CHECK_FALSE(np);
        CHECK(keys.empty());
    }
    SUBCASE("no progress: the root plan is excluded and the re-solve requested; the same failure again ends it")
    {
        bool np = false;
        CHECK(execdrop::AfterDrop(keys, memo, unpayable, st, st, &np));
        CHECK(np);
        REQUIRE(keys.size() == 1);
        CHECK(keys[0] == unpayable);
        // The re-solve's pass starts on the same board: the exclusion survives the top-of-pass reset ...
        execdrop::ResetIfMoved(keys, memo, st);
        CHECK(keys.size() == 1);
        // ... a DIFFERENT unexecutable root plan with no progress excludes that one too ...
        CHECK(execdrop::AfterDrop(keys, memo, "Brainsurge|Ponder", st, st));
        CHECK(keys.size() == 2);
        // ... and an already-excluded plan failing again (the fallback re-picked it) stops the loop.
        CHECK_FALSE(execdrop::AfterDrop(keys, memo, unpayable, st, st));
        CHECK(keys.size() == 2);
    }
    SUBCASE("a different position clears the exclusions")
    {
        CHECK(execdrop::AfterDrop(keys, memo, unpayable, st, st));
        GameState t = s;
        t.players[0].hand.pop_back();
        execdrop::ResetIfMoved(keys, memo, execdrop::ProgressStamp(t, true));
        CHECK(keys.empty());
        CHECK(memo == 0);
    }
    SUBCASE("the loop is bounded: every request excludes one more key or follows progress")
    {
        int requests = 0;
        for (int i = 0; i < 10; ++i)
        {
            if (!execdrop::AfterDrop(keys, memo, unpayable, st, st)) { break; }
            ++requests;
        }
        CHECK(requests == 1);
    }
}

TEST_CASE("S7 R: only a land-type-changing permanent triggers the immediate aura sweep")
{
    LoadCards();
    CHECK(ParamsChangeLandTypes(ParamsOf("Spreading Seas")));
    CHECK_FALSE(ParamsChangeLandTypes(ParamsOf("Wild Growth")));
    CHECK_FALSE(ParamsChangeLandTypes(ParamsOf("Utopia Sprawl")));
    CHECK_FALSE(ParamsChangeLandTypes(ParamsOf("Ponder")));
}

TEST_CASE("S7 R (CR 704.5m): Spreading Seas on the Sprawl's Temple Garden kills the projected Sprawl in Merfolk's state "
          "and the owner hears of it even after the Seas has left")
{
    LoadCards();
    GameState ee = Fresh();
    Real(ee, "Temple Garden", 3);
    Real(ee, "Utopia Sprawl", 4).aura_attached_to = 3;
    Real(ee, "Forest", 6);
    Real(ee, "Wild Growth", 7).aura_attached_to = 6;

    GameState mer = Fresh();
    const duel::Given g = duel::Project(mer, duel::Snapshot(ee));
    REQUIRE(Find(mer, duel::kProjBase + 4) >= 0);
    REQUIRE(Find(mer, duel::kProjBase + 7) >= 0);

    // Merfolk's Seas resolves on the projected Garden: the SBA runs at the type change, before any response window.
    Real(mer, "Spreading Seas", 50).aura_attached_to = duel::kProjBase + 3;
    SweepAurasAfterLandTypeChange(mer, ParamsOf("Spreading Seas"));
    CHECK(Find(mer, duel::kProjBase + 4) < 0);    // "Enchant Forest" on an Island: gone
    CHECK(Find(mer, duel::kProjBase + 7) >= 0);   // Wild Growth enchants any land: stays
    CHECK(Find(mer, duel::kProjBase + 3) >= 0);   // the Garden itself is untouched

    // EE's after-cast Force of Vigor removes the Seas before the end-of-turn sync: no Island message will be sent.
    mer.battlefield.erase(mer.battlefield.begin() + Find(mer, 50));
    const std::vector<duel::Msg> m = duel::Diff(mer, g, duel::Channel::Full);
    bool dies = false;
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Dies && x.number == 4) { dies = true; } }
    CHECK(dies);

    CHECK(duel::Apply(ee, m));
    CHECK(Find(ee, 4) < 0);
    CHECK(InGraveyard(ee, 0, 4));
    CHECK(Find(ee, 7) >= 0);
    CHECK(Find(ee, 3) >= 0);
}

TEST_CASE("S7 R (CR 704.5m): an own Spreading Seas on an own Sprawl's Forest -- the executor's sweep removes the Sprawl")
{
    LoadCards();
    GameState s = Fresh();
    Real(s, "Forest", 3);
    Real(s, "Utopia Sprawl", 4).aura_attached_to = 3;
    Real(s, "Spreading Seas", 5).aura_attached_to = 3;
    s.deck_has_islandize = true;
    SweepAurasAfterLandTypeChange(s, ParamsOf("Spreading Seas"));
    CHECK(Find(s, 4) < 0);
    CHECK(InGraveyard(s, 0, 4));
    CHECK(Find(s, 5) >= 0);
}
