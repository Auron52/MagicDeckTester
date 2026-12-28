// Delver of Secrets // Insectile Aberration (Delver Counterspell, 2026-12-28): the upkeep look / reveal / transform
// (CardParams::upkeep_reveal_transform_types / upkeep_reveal_transform_back_name, PerformUpkeepRevealTransform in
// core/SpellEffects.h), the in-place face swap, the back face off the battlefield (RevealedCard, CR 712.8a), the human
// reveal through the dig chooser, the duel NC public mark, and the executor / rollout upkeep agreeing.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
void LoadDelver()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefD(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardD(const std::string& name, int number)
{
    Card c = DefD(name).card;
    c.m_number = number;
    return c;
}

// Our upkeep (turn 4): `top` on top of our library, ten Islands under it; nothing else anywhere.
GameState BoardD(const std::string& top)
{
    LoadDelver();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::Beginning;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].library.push_back(CardD(top, 900));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(CardD("Island", 901 + k)); }
    return s;
}

Permanent& PutD(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardD(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

const Permanent* FindD(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int IndexD(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

std::string NameD(const GameState& s, int number)
{
    const Permanent* p = FindD(s, number);
    return p != nullptr ? p->card.m_name.str() : std::string("<gone>");
}
}   // namespace

TEST_CASE("Delver of Secrets: both faces load with their params")
{
    LoadDelver();
    const CardDefinition& f = DefD("Delver of Secrets");
    CHECK(f.card.m_mana_cost.ManaValue() == 1);
    CHECK(f.card.m_power.value_or(-1) == 1);
    CHECK(f.card.m_toughness.value_or(-1) == 1);
    CHECK(f.params.upkeep_reveal_transform_back_name == "Insectile Aberration");
    CHECK(f.params.upkeep_reveal_transform_types == std::vector<std::string>{ "Instant", "Sorcery" });
    CHECK(f.params.transform_back_name.empty());   // NOT Bloodline Keeper's activated transform
    const CardDefinition& b = DefD("Insectile Aberration");
    CHECK(b.card.m_power.value_or(-1) == 3);
    CHECK(b.card.m_toughness.value_or(-1) == 2);
    CHECK(b.card.HasKeyword(Keyword::Flying));
    CHECK(b.card.HasColor(Color::Blue));
    CHECK(b.card.m_mana_cost.ManaValue() == 0);                // no mana cost on a back face (MV 1 is a disclosed gap)
    CHECK(b.params.transform_front_name == "Delver of Secrets");
    CHECK(b.params.upkeep_reveal_transform_back_name.empty());   // one-shot
}

TEST_CASE("Delver upkeep: an instant or a sorcery on top transforms it; the card stays on top")
{
    for (const char* top : { "Counterspell", "Ponder" })
    {
        CAPTURE(top);
        GameState s = BoardD(top);
        PutD(s, "Delver of Secrets", 1);
        PerformUpkeepRevealTransform(s);
        CHECK(NameD(s, 1) == "Insectile Aberration");
        const Permanent* p = FindD(s, 1);
        REQUIRE(p != nullptr);
        CHECK(p->EffectivePower() == 3);
        CHECK(p->EffectiveToughness() == 2);
        CHECK(p->HasKeyword(Keyword::Flying));
        CHECK(s.players[0].library.size() == 11u);
        CHECK(s.players[0].library.front().m_name.str() == std::string(top));
        CHECK(s.players[0].hand.empty());
    }
}

TEST_CASE("Delver upkeep: a land or a creature on top does nothing")
{
    for (const char* top : { "Island", "Llanowar Elves" })
    {
        CAPTURE(top);
        GameState s = BoardD(top);
        PutD(s, "Delver of Secrets", 1);
        PerformUpkeepRevealTransform(s);
        CHECK(NameD(s, 1) == "Delver of Secrets");
        CHECK(s.players[0].library.front().m_name.str() == std::string(top));
        CHECK(s.players[0].library.size() == 11u);
    }
}

TEST_CASE("Delver upkeep: two Delvers look at the same top -- both flip, or neither")
{
    {
        GameState s = BoardD("Counterspell");
        PutD(s, "Delver of Secrets", 1);
        PutD(s, "Delver of Secrets", 2);
        PerformUpkeepRevealTransform(s);
        CHECK(NameD(s, 1) == "Insectile Aberration");
        CHECK(NameD(s, 2) == "Insectile Aberration");
    }
    {
        GameState s = BoardD("Island");
        PutD(s, "Delver of Secrets", 1);
        PutD(s, "Delver of Secrets", 2);
        PerformUpkeepRevealTransform(s);
        CHECK(NameD(s, 1) == "Delver of Secrets");
        CHECK(NameD(s, 2) == "Delver of Secrets");
    }
}

TEST_CASE("Delver transform keeps the permanent: number, tapped, damage, sickness, counters; not an entering")
{
    GameState s = BoardD("Counterspell");
    PutD(s, "Island", 50);
    Permanent& d = PutD(s, "Delver of Secrets", 1);
    d.tapped            = true;
    d.damage            = 1;      // (a 1/1 would have died; the swap must not touch the field either way)
    d.entered_this_turn = true;
    PutPlusCounters(s, d, 1);
    const std::size_t bf_before = s.battlefield.size();
    const int idx_before = IndexD(s, 1);
    PerformUpkeepRevealTransform(s);
    REQUIRE(s.battlefield.size() == bf_before);
    CHECK(IndexD(s, 1) == idx_before);
    const Permanent* p = FindD(s, 1);
    REQUIRE(p != nullptr);
    CHECK(p->card.m_name.str() == "Insectile Aberration");
    CHECK(CardDatabase::Instance().LookupCached(p->card) == &DefD("Insectile Aberration"));
    CHECK(p->tapped);
    CHECK(p->damage == 1);
    CHECK(p->entered_this_turn);
    CHECK(p->EffectivePower() == 4);       // 3 + its +1/+1 counter
    CHECK(p->EffectiveToughness() == 3);
}

TEST_CASE("Delver upkeep: only the active player's Delver triggers; a token copy cannot transform")
{
    {
        GameState s = BoardD("Counterspell");
        PutD(s, "Delver of Secrets", 1, /*controller=*/1);
        PerformUpkeepRevealTransform(s);
        CHECK(NameD(s, 1) == "Delver of Secrets");
    }
    {
        GameState s = BoardD("Counterspell");
        PutD(s, "Delver of Secrets", 1).is_token = true;
        PerformUpkeepRevealTransform(s);
        CHECK(NameD(s, 1) == "Delver of Secrets");
    }
}

TEST_CASE("Insectile Aberration off the battlefield is a Delver of Secrets card (bounce, sacrifice)")
{
    {
        GameState s = BoardD("Island");
        PutD(s, "Insectile Aberration", 1);
        REQUIRE(ReturnPermanentToOwnersHand(s, IndexD(s, 1), ""));
        REQUIRE(s.players[0].hand.size() == 1u);
        CHECK(s.players[0].hand[0].m_name.str() == "Delver of Secrets");
        CHECK(s.players[0].hand[0].m_number == 1);
    }
    {
        GameState s = BoardD("Island");
        PutD(s, "Insectile Aberration", 1);
        SacrificePermanentAt(s, 0, IndexD(s, 1));
        REQUIRE(s.players[0].graveyard.size() == 1u);
        CHECK(s.players[0].graveyard[0].m_name.str() == "Delver of Secrets");
    }
}

TEST_CASE("Delver upkeep: the human decides the reveal through the dig chooser; a land top is not asked")
{
    int asked = 0;
    DigChooser decline = [&](const GameState&, int, const std::string& src, const std::vector<Card>& examined,
                             const std::vector<int>& legal, int heuristic) {
        ++asked;
        CHECK(src == "Delver of Secrets (upkeep reveal: transform)");
        CHECK(examined.size() == 1u);
        CHECK(legal.size() == 1u);
        CHECK(heuristic == 0);
        return -1;
    };
    DigChooser* prior = g_play_dig_chooser;
    g_play_dig_chooser = &decline;
    GameState s = BoardD("Counterspell");
    PutD(s, "Delver of Secrets", 1);
    PerformUpkeepRevealTransform(s);
    GameState l = BoardD("Island");
    PutD(l, "Delver of Secrets", 1);
    PerformUpkeepRevealTransform(l);
    g_play_dig_chooser = prior;
    CHECK(asked == 1);                                   // the land top was not offered
    CHECK(NameD(s, 1) == "Delver of Secrets");           // declined: no transform
    CHECK(s.players[0].library.front().m_name.str() == "Counterspell");
    CHECK(NameD(l, 1) == "Delver of Secrets");
}

TEST_CASE("Delver upkeep (duel NC): a REVEALED top is public and known; an unrevealed look is not")
{
    const bool prior = duelhook::t_track_public;
    duelhook::t_track_public = true;
    GameState s = BoardD("Counterspell");
    PutD(s, "Delver of Secrets", 1);
    PerformUpkeepRevealTransform(s);
    GameState l = BoardD("Island");
    PutD(l, "Delver of Secrets", 1);
    PerformUpkeepRevealTransform(l);
    duelhook::t_track_public = prior;
    CHECK(static_cast<bool>(s.players[0].library.RawAt(0).m_public_known));
    CHECK(s.players[0].library.KnownTopRun() >= 1);
    CHECK_FALSE(static_cast<bool>(l.players[0].library.RawAt(0).m_public_known));
}

TEST_CASE("Delver: the rollout's and the executor's upkeep agree (an instant on top flips, a land does not)")
{
    for (const char* top : { "Counterspell", "Island" })
    {
        CAPTURE(top);
        // End of turn 3: a Delver that has been here since turn 2; `top` on top of our library.
        GameState board = BoardD(top);
        board.turn_number = 3;
        board.phase       = Phase::PreCombatMain;
        PutD(board, "Delver of Secrets", 1);
        const std::string want = std::string(top) == "Counterspell" ? "Insectile Aberration" : "Delver of Secrets";
        GameState ro = board;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        CHECK(NameD(ro, 1) == want);
        GameState ex = board;
        ex.turn_number = 4;
        ex.phase       = Phase::Beginning;
        AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
        GameEngine ge(eng);
        ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
        CHECK(NameD(ex, 1) == want);
    }
}
