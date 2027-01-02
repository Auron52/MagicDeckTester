// CROSS-DECK DUEL RULES FIXES (docs/design/duel-idea-xdeck-rules.md). Filter: -tc='XDECK*'.
//   XDECK-1 a library emptied by the other side loses at the owner's next draw, not at once (CR 704.5b);
//   XDECK-2 GameState::lib_searches counts real library searches only (Archive Trap's "searched their library");
//   XDECK-3 a mana permanent about to be destroyed by the other player's spell is activated first (sound dominance);
//   XDECK-4 the Scourge of Valkas ping is damage (Elderscale's floor) and a hard-cast Scourge's ping takes its pin.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelXdeckRules.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.phase = Phase::PreCombatMain;
    return s;
}

int Put(GameState& s, const std::string& name, int number, int ctrl)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

bool OnBattlefield(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [number](const Permanent& q) { return q.card.m_number == number; });
}
}  // namespace

// ---- XDECK-1 -------------------------------------------------------------------------------------------------------
TEST_CASE("XDECK-1: an emptied library does not lose at once; the legacy rule does")
{
    GameState owner = Fresh();
    std::vector<duel::Msg> msgs(1);
    msgs[0].kind = duel::MsgKind::Mill;
    msgs[0].amount = 13;
    REQUIRE(owner.players[0].library.empty());
    CHECK_FALSE(duel::DeckOutLosesNow(owner, msgs, /*deck_at_draw=*/true));   // loses at its next draw instead
    CHECK(duel::DeckOutLosesNow(owner, msgs, /*deck_at_draw=*/false));        // MTG_DUEL_DECK_AT_DRAW=0
    // A life message alone never decks anyone, and a library with cards left never loses.
    std::vector<duel::Msg> life(1);
    life[0].kind = duel::MsgKind::Life;
    CHECK_FALSE(duel::DeckOutLosesNow(owner, life, false));
    Load();
    owner.players[0].library.push_back(Real("Forest", 5));
    CHECK_FALSE(duel::DeckOutLosesNow(owner, msgs, false));
}

TEST_CASE("XDECK-1: the draw itself is what loses (MarkLostOnDraw, the active player's draw)")
{
    GameState s = Fresh();
    REQUIRE_FALSE(s.player_lost_on_draw);
    MarkLostOnDraw(s);   // every draw-from-empty site goes through this (GameEngine::DrawStep included)
    CHECK(s.player_lost_on_draw);
}

// ---- XDECK-2 -------------------------------------------------------------------------------------------------------
TEST_CASE("XDECK-2: a search counts, a shuffle that is not a search does not; both move the shuffle ordinal")
{
    Load();
    GameState s = Fresh();
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(Real("Forest", 10 + i)); }
    const std::uint64_t sc0 = s.search_count;
    ShuffleAfterSearch(s, 0);                          // a fetch / tutor
    CHECK(s.lib_searches[0] == 1);
    CHECK(s.lib_searches[1] == 0);
    ShuffleNotSearch(s, 0);                            // Ponder's "you may shuffle"
    ShuffleSelfIntoLibrary(s, 0, Real("Forest", 30));  // a card shuffled into its library
    CHECK(s.lib_searches[0] == 1);
    CHECK(s.search_count == sc0 + 3);                  // the shuffle ordinal is unchanged in meaning
    // The duel's pre-turn mark: the true counter, or (flag off) the ordinal.
    CHECK(duel::LibrarySearchMark(s, true) == 1);
    CHECK(duel::LibrarySearchMark(s, false) == s.search_count);
}

TEST_CASE("XDECK-2: a graveyard reshuffle (Emrakul) is not a search")
{
    Load();
    GameState s = Fresh();
    s.players[0].graveyard.push_back(Real("Forest", 40));
    s.players[0].graveyard.push_back(Real("Forest", 41));
    const std::uint8_t before = s.lib_searches[0];
    NoteLibrarySearch(s, 2);   // a 2HG second head: ignored, no out-of-range write
    ShuffleNotSearch(s, 0);
    CHECK(s.lib_searches[0] == before);
}

// ---- XDECK-3 -------------------------------------------------------------------------------------------------------
TEST_CASE("XDECK-3: Force of Vigor on our untapped Sol Ring in our main phase: tapped for {C}{C} first")
{
    Load();
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    GameState s = Fresh();
    Put(s, "Sol Ring", 21, 0);
    ResolveDestroyUpToArtEnch(s, /*controller=*/1, *fov, DestroyUpToArtEnchPin({ 21 }));
    CHECK_FALSE(OnBattlefield(s, 21));
    CHECK(s.floating_mana.colorless == 2);
}

TEST_CASE("XDECK-3: no fold outside a main phase, for our own destroy, or for a tapped rock")
{
    Load();
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    {
        GameState s = Fresh();
        s.phase = Phase::Combat;   // the turn-scoped pool would outlive the step
        Put(s, "Sol Ring", 21, 0);
        ResolveDestroyUpToArtEnch(s, 1, *fov, DestroyUpToArtEnchPin({ 21 }));
        CHECK_FALSE(OnBattlefield(s, 21));
        CHECK(s.floating_mana.colorless == 0);
    }
    {
        GameState s = Fresh();
        Put(s, "Sol Ring", 21, 0);
        ResolveDestroyUpToArtEnch(s, /*controller=*/0, *fov, DestroyUpToArtEnchPin({ 21 }));   // our own spell
        CHECK(s.floating_mana.colorless == 0);
    }
    {
        GameState s = Fresh();
        const int i = Put(s, "Sol Ring", 21, 0);
        s.battlefield[static_cast<std::size_t>(i)].tapped = true;
        ResolveDestroyUpToArtEnch(s, 1, *fov, DestroyUpToArtEnchPin({ 21 }));
        CHECK(s.floating_mana.colorless == 0);
    }
}

TEST_CASE("XDECK-3: Lotus Bloom is sacrificed for three of the list's one colour; a two-colour list is a choice")
{
    Load();
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    {
        GameState s = Fresh();
        s.deck_spell_pip_colors = 1u << static_cast<int>(Color::Red);
        Put(s, "Lotus Bloom", 22, 0);
        ResolveDestroyUpToArtEnch(s, 1, *fov, DestroyUpToArtEnchPin({ 22 }));
        CHECK_FALSE(OnBattlefield(s, 22));
        CHECK(s.floating_mana.red == 3);
    }
    {
        GameState s = Fresh();
        s.deck_spell_pip_colors = (1u << static_cast<int>(Color::Red)) | (1u << static_cast<int>(Color::Black));
        Put(s, "Lotus Bloom", 22, 0);
        ResolveDestroyUpToArtEnch(s, 1, *fov, DestroyUpToArtEnchPin({ 22 }));
        CHECK_FALSE(OnBattlefield(s, 22));
        CHECK(s.floating_mana.Total() == 0);   // not folded: the colour is a choice (design doc, X-DS2)
    }
}

// ---- XDECK-4 -------------------------------------------------------------------------------------------------------
TEST_CASE("XDECK-4: the DP pin round-trips")
{
    CHECK(DragonPingPin(1234) == "DP1234");
    CHECK(DragonPingPinTarget("DP1234") == 1234);
    CHECK(DragonPingPinTarget("OT12") == 0);
    CHECK(DragonPingPinTarget("DP") == 0);
    CHECK(DragonPingPinTarget("DP1x") == 0);
}

TEST_CASE("XDECK-4: an unpinned Scourge pings the face; a pinned one kills the opposing creature")
{
    Load();
    {
        GameState s = Fresh();
        s.deck_has_dragon_ping = true;
        const int si = Put(s, "Scourge of Valkas", 31, 0);
        FireEtbWatchers(s, 0, si);
        CHECK(s.players[1].life == 19);   // one Dragon: 1 damage to the face
    }
    {
        GameState s = Fresh();
        s.deck_has_dragon_ping = true;
        Put(s, "Llanowar Elves", 901, 1);
        const int si = Put(s, "Scourge of Valkas", 31, 0);
        const std::string pin = DragonPingPin(901);
        {
            DragonPingPinScope scope(31, &pin);
            FireEtbWatchers(s, 0, si);
        }
        CHECK_FALSE(OnBattlefield(s, 901));
        CHECK(s.players[1].life == 20);
        CHECK(g_dragon_ping_pin.entrant == 0);   // the scope restored
    }
}

TEST_CASE("XDECK-4: the ping is damage, so the opponent's Elderscale Wurm floors it")
{
    Load();
    GameState s = Fresh();
    s.deck_has_dragon_ping = true;
    Put(s, "Elderscale Wurm", 902, 1);
    s.players[1].life = 8;
    Put(s, "Scourge of Valkas", 31, 0);
    const int si = Put(s, "Scourge of Valkas", 32, 0);
    FireEtbWatchers(s, 0, si);   // two Scourges each deal 2 (two Dragons): 8 -> 7 (floored), 7 -> 7
    CHECK(s.players[1].life == 7);
}
