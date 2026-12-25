// Fixes from the duel Claude-play sweep 2, second batch (logs/duel/claude-play-sweep-2/*.md).
//   EE N1: a Force of Vigor plan never targets a permanent that enters earlier in the same plan (a fetched land) unless
//          it would be a legal target there.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"

#include <string>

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

void Put(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}

GameState Board()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.active_player_index = 0;
    s.turn_number = 3;
    return s;
}
}  // namespace

TEST_CASE("Duel sweep 2 fixb EE N1: a Force of Vigor pin naming a land still in the library is illegal")
{
    Load();
    GameState s = Board();
    Put(s, "Aether Vial", 1, 1);
    Put(s, "Wooded Foothills", 2, 0);
    s.players[0].library.push_back(Real("Forest", 19));
    s.players[0].library.push_back(Real("Temple Garden", 44));
    s.players[0].hand.push_back(Real("Enchanted Evening", 30));
    s.players[0].hand.push_back(Real("Wild Growth", 31));
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    // The plan's Wooded Foothills fetches Forest #19 / Temple Garden #44: neither is an artifact or an enchantment.
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV19"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV44"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1,19"));
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1"));
    // An enchantment the plan casts first is a legal target (Wild Growth from the hand).
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV31"));
    // A number found in no zone is still ignored.
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV99"));
    // With Enchanted Evening already out, the fetched land enters as an enchantment: legal.
    s.deck_has_type_statics = true;
    Put(s, "Enchanted Evening", 5, 0);
    RefreshTypeStatics(s);
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV19"));
}
