// Keep Mana: the USER's search prunes (2026-12-04; KeepManaProvider, DecisionProviders.cpp "KeepManaProvider: the
// USER's search prunes").
//   (L) MTG_KEEPMANA_LAND_PRUNE: every land search keeps ONE pick -- Breeding Pool for a search that can find it
//       (Nature's Lore, Misty Rainforest), Forest for every other (Search for Tomorrow; Myriad Landscape at the full
//       count), the other land when the wanted one is gone.
//   (E) MTG_KEEPMANA_EYE_PRUNE: Eye of Ugin's tutor -> Emrakul; else Kozilek; else Ulamog; no fail-to-find.
//       MTG_KEEPMANA_EYE_CAST_EXCEPTION: Emrakul + Kozilek (else Ulamog) when only the latter is castable after the {7}.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/LandSearch.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <string>
#include <vector>

namespace
{
const char* const kPool    = "Breeding Pool";
const char* const kForest  = "Forest";
const char* const kEmrakul = "Emrakul, the Aeons Torn";
const char* const kKozilek = "Kozilek, Butcher of Truth";
const char* const kUlamog  = "Ulamog, the Ceaseless Hunger";
const char* const kEye     = "Eye of Ugin";

const CardDefinition& KmDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card KmCard(const std::string& name, int number)
{
    Card c = KmDef(name).card;
    c.m_number = number;
    return c;
}

void KmPut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = KmCard(name, number);
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
}

const Decklist& KmDeck()
{
    static const Decklist d = [] {
        Decklist k;
        int n = 1;
        for (const char* nm : { "Kruphix, God of Horizons", "Omnath, Locus of Mana", "Wilderness Reclamation",
                                "Awakening", kEye, kEmrakul, kKozilek, kUlamog, "Nature's Lore",
                                "Search for Tomorrow", "Myriad Landscape", "Misty Rainforest", kPool, kForest })
        { k.mainboard.push_back(KmCard(nm, n++)); }
        return k;
    }();
    return d;
}

GameState KmBoard(const std::vector<std::string>& library)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.m_provider = &DetectDecisionProvider(KmDeck());
    GoldFishRunner::StampDeckTraits(s, KmDeck());
    int n = 500;
    for (const std::string& nm : library) { s.players[0].library.push_back(KmCard(nm, n++)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(KmCard(kForest, 100900 + k)); }
    return s;
}

struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    ArmScope(heurarm::Slot slot, int v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm = saved; }
};

std::vector<std::vector<std::string>> Picks(const GameState& s, const char* card)
{ return LandSearchPicks(s, 0, LandSearchSpecOf(KmDef(card).params)); }

std::vector<std::string> EyeMenu(const GameState& s, const std::vector<std::string>& legal, bool* narrowed = nullptr)
{
    std::vector<std::string> names = legal;
    const bool n = ResolveProvider(s).TapTutorPutCandidates(s, KmDef(kEye), names);
    if (narrowed != nullptr) { *narrowed = n; }
    return names;
}
}   // namespace

TEST_CASE("Keep Mana prunes: routed to the deck's provider; three heurarm slots, default ON")
{
    GameState s = KmBoard({ kForest });
    CHECK(std::string(ResolveProvider(s).Name()) == "KeepMana");
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_LAND_PRUNE") == heurarm::KEEPMANA_LAND_PRUNE);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_EYE_PRUNE") == heurarm::KEEPMANA_EYE_PRUNE);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_EYE_CAST_EXCEPTION") == heurarm::KEEPMANA_EYE_CAST_EXCEPTION);
    CHECK(keepmanaprune::LandOn());
    CHECK(keepmanaprune::EyeOn());
    CHECK(keepmanaprune::EyeCastException());
}

TEST_CASE("Keep Mana land prune: Nature's Lore gets Breeding Pool, else Forest; one pick")
{
    GameState s = KmBoard({ kForest, kForest, kPool, kPool });
    CHECK(Picks(s, "Nature's Lore") == std::vector<std::vector<std::string>>{ { kPool } });
    {
        ArmScope off(heurarm::KEEPMANA_LAND_PRUNE, 0);
        const auto all = Picks(s, "Nature's Lore");
        CHECK(all.size() == 2);   // the unrestricted search: both Forest cards
    }
    GameState t = KmBoard({ kForest, kForest });
    CHECK(Picks(t, "Nature's Lore") == std::vector<std::vector<std::string>>{ { kForest } });
}

TEST_CASE("Keep Mana land prune: Search for Tomorrow and Myriad Landscape get Forest, Myriad at the full count")
{
    GameState s = KmBoard({ kForest, kForest, kForest, kPool });
    CHECK(Picks(s, "Search for Tomorrow") == std::vector<std::vector<std::string>>{ { kForest } });
    CHECK(Picks(s, "Myriad Landscape") == std::vector<std::vector<std::string>>{ { kForest, kForest } });
    {
        ArmScope off(heurarm::KEEPMANA_LAND_PRUNE, 0);
        CHECK(Picks(s, "Myriad Landscape").size() == 3);   // two, one, or none
    }
    GameState one = KmBoard({ kForest, kPool });
    CHECK(Picks(one, "Myriad Landscape") == std::vector<std::vector<std::string>>{ { kForest } });
}

TEST_CASE("Keep Mana land prune: Misty Rainforest's crack on play takes Breeding Pool, else Forest")
{
    const CardDefinition& misty = KmDef("Misty Rainforest");
    GameState s = KmBoard({ kForest, kForest, kPool });
    std::vector<std::string> c = OnPlayFetchCandidates(s, 0, misty);
    REQUIRE(!c.empty());
    CHECK(c.front() == kPool);
    NarrowOnPlayFetch(s, 0, misty, c);
    CHECK(c == std::vector<std::string>{ kPool });
    GameState t = KmBoard({ kForest, kForest });
    std::vector<std::string> d = OnPlayFetchCandidates(t, 0, misty);
    NarrowOnPlayFetch(t, 0, misty, d);
    CHECK(d == std::vector<std::string>{ kForest });
    // The battlefield activation's list (a held Misty: the viewer's route) agrees.
    const auto picks = LandSearchPicks(s, 0, LandSearchSpecOf(misty.params));
    REQUIRE(!picks.empty());
    CHECK(picks.size() == 1);
    CHECK(picks.front() == std::vector<std::string>{ kPool });
}

TEST_CASE("Keep Mana Eye prune: Emrakul; else Kozilek; else Ulamog; the fail-to-find withheld")
{
    GameState s = KmBoard({ kForest });
    KmPut(s, kEye, 10);
    bool narrowed = false;
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }, &narrowed) == std::vector<std::string>{ kEmrakul });
    CHECK(narrowed);
    CHECK(EyeMenu(s, { kUlamog, kKozilek }) == std::vector<std::string>{ kKozilek });
    CHECK(EyeMenu(s, { kUlamog }) == std::vector<std::string>{ kUlamog });
    ArmScope off(heurarm::KEEPMANA_EYE_PRUNE, 0);
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }, &narrowed).size() == 3);
    CHECK_FALSE(narrowed);
}

TEST_CASE("Keep Mana Eye prune exception: Emrakul uncastable after the {7}, Kozilek castable -> both kept")
{
    // 16 untapped Forests: 9 left after the {7}. Emrakul costs 13 with the Eye out, Kozilek / Ulamog 8.
    GameState s = KmBoard({ kForest });
    KmPut(s, kEye, 10);
    for (int k = 0; k < 16; ++k) { KmPut(s, kForest, 20 + k); }
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }) == std::vector<std::string>{ kEmrakul, kKozilek });
    CHECK(EyeMenu(s, { kUlamog, kEmrakul }) == std::vector<std::string>{ kEmrakul, kUlamog });
    {
        ArmScope off(heurarm::KEEPMANA_EYE_CAST_EXCEPTION, 0);
        CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }) == std::vector<std::string>{ kEmrakul });
    }
    // 20 Forests: 13 left -> Emrakul castable -> Emrakul alone.
    for (int k = 0; k < 4; ++k) { KmPut(s, kForest, 40 + k); }
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }) == std::vector<std::string>{ kEmrakul });
    // 12 Forests: 5 left -> neither castable -> Emrakul alone.
    GameState t = KmBoard({ kForest });
    KmPut(t, kEye, 10);
    for (int k = 0; k < 12; ++k) { KmPut(t, kForest, 20 + k); }
    CHECK(EyeMenu(t, { kUlamog, kEmrakul, kKozilek }) == std::vector<std::string>{ kEmrakul });
}
