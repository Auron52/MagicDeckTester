// Control decks W1-4 (2026-12-24): permanents, statics and upkeep triggers.
//   * E22: cumulative upkeep age counters go through the counter doubler (Doubling Season).
//   * The batch's permanent cards (Nightmare, Lashwrithe, Phyrexian Arena, Assemble the Legion, Squee, Shrine of
//     Burning Rage, Alhammarret's Archive, Aetherflux Reservoir, Tormod's Crypt, Ratchet Bomb, Atemsis, Thalia and The
//     Gitrog Monster, Murmuring Bosk).
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/DamageEvents.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& PDef(const std::string& name)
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
const GenericProvider& PGen()
{
    static const GenericProvider p;
    return p;
}
GameState PBoard()
{
    GameState s;
    s.m_provider          = &PGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 10; ++k)
    {
        Card c = PDef("Island").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
Card PCard(const std::string& name, int number)
{
    Card c = PDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& PPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = PCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* PFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int PTokens(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.is_token && p.controller_index == controller) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("W1-4 E22: Doubling Season doubles a cumulative upkeep's age counter")
{
    GameState s = PBoard();
    PPut(s, "Varchild's War-Riders", 10);
    PPut(s, "Doubling Season", 11);
    PerformUpkeepCumulativeGifts(s);
    REQUIRE(PFind(s, 10) != nullptr);                // paid (the provider's default vs the passive opponent)
    CHECK(PFind(s, 10)->age_counters == 2);          // fails before E22: a bare ++ put one
    CHECK(PTokens(s, 1) == 2);                       // "for each age counter": two Survivors
}

TEST_CASE("W1-4 Nightmare: power and toughness equal the Swamps you control, live, not counting itself")
{
    GameState s = PBoard();
    const CardDefinition& nm = PDef("Nightmare");
    PPut(s, "Nightmare", 10);
    CHECK(DynamicBasePower(nm, s, 0) == 0);          // no Swamps: a 0/0 (dies to the SBA)
    CHECK(DynamicBaseToughness(nm, s, 0) == 0);
    PPut(s, "Swamp", 1); PPut(s, "Swamp", 2); PPut(s, "Island", 3);
    PPut(s, "Swamp", 4, /*controller=*/1);           // an opponent's Swamp: not "you control"
    CHECK(DynamicBasePower(nm, s, 0) == 2);
    CHECK(DynamicBaseToughness(nm, s, 0) == 2);
    PPut(s, "Swamp", 5);                             // a land drop pumps it at once
    CHECK(DynamicBasePower(nm, s, 0) == 3);
    CHECK(PDef("Nightmare").card.HasKeyword(Keyword::Flying));
}

TEST_CASE("W1-4 Phyrexian Arena: per copy, draw a card and lose 1 life at our upkeep (shared resolver + rollout)")
{
    GameState s = PBoard();
    PPut(s, "Phyrexian Arena", 10);
    PPut(s, "Phyrexian Arena", 11);
    PPut(s, "Phyrexian Arena", 12, /*controller=*/1);   // the opponent's: not our upkeep trigger
    REQUIRE(PerformUpkeepDrawLossAndSelfReturn(s));
    CHECK(s.players[0].hand.size() == 2);            // one per copy (no intervening-if)
    CHECK(s.players[0].life == 18);
    CHECK(s.players[0].cards_drawn_this_turn == 2);
    // Empty library: the draw loses, exactly as the draw step's.
    GameState e = PBoard();
    e.players[0].library = Library{};
    PPut(e, "Phyrexian Arena", 10);
    CHECK_FALSE(PerformUpkeepDrawLossAndSelfReturn(e));
    CHECK(e.player_lost_on_draw);
    // Rollout: the next turn's upkeep runs it (then the draw step adds one more).
    GameState r = PBoard();
    PPut(r, "Phyrexian Arena", 10);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(r));
    CHECK(r.players[0].life == 19);
    CHECK(r.players[0].hand.size() == 2);
}

TEST_CASE("W1-4 Squee: returns from our graveyard to hand at our upkeep (the 'may' folded to yes)")
{
    GameState s = PBoard();
    s.players[0].graveyard.push_back(PCard("Squee, Goblin Nabob", 20));
    s.players[0].graveyard.push_back(PCard("Island", 21));
    s.players[1].graveyard.push_back(PCard("Squee, Goblin Nabob", 22));   // the opponent's: not ours
    REQUIRE(PerformUpkeepDrawLossAndSelfReturn(s));
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_number == 20);
    CHECK(s.players[0].graveyard.size() == 1);
    CHECK(s.players[1].graveyard.size() == 1);
    CHECK(s.players[0].cards_drawn_this_turn == 0);   // a return, not a draw
    GameState r = PBoard();
    r.players[0].graveyard.push_back(PCard("Squee, Goblin Nabob", 20));
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(r));
    bool in_hand = false;
    for (const Card& c : r.players[0].hand) { if (c.m_number == 20) { in_hand = true; } }
    CHECK(in_hand);
}

TEST_CASE("W1-4 Assemble the Legion: a muster counter each upkeep, then one hasty Soldier per counter (rollout)")
{
    GameState s = PBoard();
    PPut(s, "Assemble the Legion", 10);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    REQUIRE(PFind(s, 10) != nullptr);
    CHECK(PFind(s, 10)->age_counters == 1);
    CHECK(PTokens(s, 0) == 1);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(PFind(s, 10)->age_counters == 2);
    CHECK(PTokens(s, 0) == 3);                       // 1 + 2
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        CHECK(p.card.HasKeyword(Keyword::Haste));
        CHECK(p.card.m_power.value_or(0) == 1);
    }
    // Doubling Season: two muster counters per upkeep, and each token doubled.
    GameState d = PBoard();
    PPut(d, "Assemble the Legion", 10);
    PPut(d, "Doubling Season", 11);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(d));
    CHECK(PFind(d, 10)->age_counters == 2);
    CHECK(PTokens(d, 0) == 4);                       // 2 counters -> 2 tokens, doubled
}

TEST_CASE("W1-4 Alhammarret's Archive: a draw outside the draw step becomes two; the draw step's is exempt; life doubles")
{
    GameState s = PBoard();
    s.dmg_events_armed = true;                       // the deck stamp the Archive's lifegain_multiplier sets
    PPut(s, "Alhammarret's Archive", 10);
    const DrawAttemptResult r = AttemptDrawIntoHand(s, 0, HandEntryReason::Draw);
    CHECK(r.satisfied);
    CHECK(r.drawn_count == 2);                       // fails without the doubler
    CHECK(s.players[0].hand.size() == 2);
    const DrawAttemptResult st = AttemptDrawIntoHand(s, 0, HandEntryReason::DrawStep);
    CHECK(st.drawn_count == 1);                      // "except the first one you draw in each of your draw steps"
    CHECK(s.players[0].hand.size() == 3);
    CHECK(dmgev::ApplyLifegainReplacements(s, 0, 3) == 6);
    // The opponent's draws are not ours to double.
    PPut(s, "Island", 11, /*controller=*/1);
    CHECK(DrawDoublersOf(s, 1) == 0);
    // Unarmed (no lifegain-replacement card in the deck): the gate keeps the single draw.
    GameState u = PBoard();
    PPut(u, "Alhammarret's Archive", 10);
    CHECK(AttemptDrawIntoHand(u, 0, HandEntryReason::Draw).drawn_count == 1);
    // A two-card draw through the batch primitive reads four.
    GameState b = PBoard();
    b.dmg_events_armed = true;
    PPut(b, "Alhammarret's Archive", 10);
    CHECK(DrawIntoHandDetailed(b, 0, 2, HandEntryReason::Draw).drawn == 4);
}

TEST_CASE("W1-4 Murmuring Bosk: the intrinsic {G} is painless, {W}/{B} deal 1; a Forest; Treefolk reveal entry")
{
    const CardDefinition& b = PDef("Murmuring Bosk");
    CHECK(dmgev::PainForTap(b, Color::Green, /*has_c_mode=*/false) == 0);   // fails without tap_painless_produces
    CHECK(dmgev::PainForTap(b, Color::White, false) == 1);
    CHECK(dmgev::PainForTap(b, Color::Black, false) == 1);
    CHECK(CardHasSubtype(b.card, "Forest"));
    REQUIRE(b.params.etb_untap_reveal_subtypes.size() == 1);
    CHECK(b.params.etb_untap_reveal_subtypes[0] == "Treefolk");
    // A painland is unchanged: its {C} stays the painless mode and its colours hurt.
    const CardDefinition* brush = CardDatabase::Instance().Lookup("Brushland");
    if (brush != nullptr)
    {
        CHECK(dmgev::PainForTap(*brush, Color::Green, true) == 1);
        CHECK(dmgev::PainForTap(*brush, Color::Colorless, true) == 0);
    }
}
