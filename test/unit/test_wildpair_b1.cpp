// Unit tests for the WILD PAIR onboarding, integrator batch B1 (2026-12-25).
//
//  1. RHONAS THE INDOMITABLE: "can't attack or block unless you control another creature with power 4 or greater"
//     (CardParams::attack_requires_other_power, Keyword::AttackRestricted stamped at load) -- both CanAttackFull
//     overloads; "{2}{G}: ANOTHER target creature gets +2/+0 and gains trample" (target_pump_excludes_self) -- the
//     shared TapTargetPumpTargetLegalFor, the liveness check and the resolver all refuse Rhonas itself.
//  2. HUNTED HORROR: the opponent's two 3/3 GREEN Centaur tokens WITH PROTECTION FROM BLACK (created_token_color,
//     etb_created_token_keywords through the gift site); the protected token's name carries the protection so every
//     name-keyed identity sees it; PermanentProtectedFromSource. Hunted Phantasm's gift is unchanged.
//  3. ARBITER OF KNOLLRIDGE: "each player's life total becomes the highest life total among all players"
//     (etb_each_player_life_becomes_highest) -- a raise is a life GAIN (CR 119.5).
//  4. ROUTING: the Wild Pair list selects WildPairProvider (above StorageLands); Certificate NotAssessed; storage
//     activation PlanExact (PROVISIONAL); the Storage Lands list still routes to StorageLands.
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{

void LoadWp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState FreshWp()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.game_seed           = 1225;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}

int PutW(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false,
         bool sick = false)
{
    Permanent p;
    p.card              = Dw(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.tapped            = tapped;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent* ByNumW(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool RhonasMayAttack(const GameState& s, int idx)
{
    const Permanent& r = s.battlefield[static_cast<std::size_t>(idx)];
    const bool a = CanAttackFull(r, s.battlefield, 0);
    const bool b = CanAttackFull(r, s.battlefield, 0, nullptr);
    CHECK(a == b);   // the two overloads cannot disagree
    return a;
}

constexpr const char* kRhonas = "Rhonas the Indomitable";
constexpr const char* kHorror = "Hunted Horror";
constexpr const char* kBear   = "Vexing Shusher";   // a 2/2

}   // namespace

// ---- 1. RHONAS ---------------------------------------------------------------------------------------------

TEST_CASE("Rhonas: the AttackRestricted marker is stamped from the param, on Rhonas only")
{
    LoadWp();
    CHECK(Dw(kRhonas).params.attack_requires_other_power == 4);
    CHECK(Dw(kRhonas).card.HasKeyword(Keyword::AttackRestricted));
    CHECK(Dw(kRhonas).params.target_pump_excludes_self);
    CHECK_FALSE(Dw(kHorror).card.HasKeyword(Keyword::AttackRestricted));
    CHECK_FALSE(Dw(kBear).card.HasKeyword(Keyword::AttackRestricted));
    CHECK_FALSE(Dw("Nylea, God of the Hunt").params.target_pump_excludes_self);
}

TEST_CASE("Rhonas: attacks only beside ANOTHER own creature of power 4 or greater (both CanAttackFull overloads)")
{
    LoadWp();
    {   // alone: cannot attack
        GameState s = FreshWp();
        const int r = PutW(s, kRhonas, 1);
        CHECK_FALSE(RhonasMayAttack(s, r));
    }
    {   // a 2/2 does not enable it
        GameState s = FreshWp();
        const int r = PutW(s, kRhonas, 1);
        PutW(s, kBear, 2);
        CHECK_FALSE(RhonasMayAttack(s, r));
        // ... until it is pumped to power 4 (until-end-of-turn pump counts)
        s.battlefield.back().temp_power_bonus = 2;
        CHECK(RhonasMayAttack(s, r));
    }
    {   // a TAPPED, summoning-sick 7/7 still enables it (it need not attack)
        GameState s = FreshWp();
        const int r = PutW(s, kRhonas, 1);
        PutW(s, kHorror, 2, 0, /*tapped*/ true, /*sick*/ true);
        CHECK(RhonasMayAttack(s, r));
    }
    {   // an OPPONENT's 7/7 never counts
        GameState s = FreshWp();
        const int r = PutW(s, kRhonas, 1);
        PutW(s, kHorror, 2, /*controller*/ 1);
        CHECK_FALSE(RhonasMayAttack(s, r));
    }
    {   // the restriction does not lift summoning sickness: enabled but sick still cannot attack
        GameState s = FreshWp();
        const int r = PutW(s, kRhonas, 1, 0, false, /*sick*/ true);
        PutW(s, kHorror, 2);
        CHECK_FALSE(RhonasMayAttack(s, r));
    }
}

TEST_CASE("Rhonas: the pump targets ANOTHER creature -- legality, liveness and the resolver refuse Rhonas itself")
{
    LoadWp();
    GameState s = FreshWp();
    const int r    = PutW(s, kRhonas, 1);
    const int bear = PutW(s, kBear, 2);
    const CardDefinition& rd = Dw(kRhonas);
    CHECK_FALSE(TapTargetPumpTargetLegalFor(s, s.battlefield[r], 0, rd, 1));
    CHECK(TapTargetPumpTargetLegalFor(s, s.battlefield[bear], 0, rd, 1));
    {   // Nylea (no "another"): its own pump may target itself
        const CardDefinition& nd = Dw("Nylea, God of the Hunt");
        GameState t = FreshWp();
        const int ny = PutW(t, "Nylea, God of the Hunt", 7);
        CHECK(TapTargetPumpTargetLegalFor(t, t.battlefield[ny], 0, nd, 7));
    }
    {   // pinned on Rhonas: not live (no substitution)
        TapTargetPumpPinScope pin(1, 0);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TargetPump));
    }
    {   // pinned on the bear: live, and it resolves +2/+0 on the bear only
        TapTargetPumpPinScope pin(2, 0);
        REQUIRE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TargetPump));
        ApplyPermAbility(s, 0, 1, PermAbilityMode::TargetPump);
    }
    REQUIRE(ByNumW(s, 2) != nullptr);
    CHECK(ByNumW(s, 2)->temp_power_bonus == 2);
    CHECK(ByNumW(s, 2)->temp_tough_bonus == 0);
    CHECK(ByNumW(s, 1)->temp_power_bonus == 0);
    {   // Rhonas alone: no other legal target, so the ability is not live at all (CR 602.2b)
        GameState t = FreshWp();
        PutW(t, kRhonas, 1);
        CHECK_FALSE(PermAbilitySourceLive(t, 0, 1, PermAbilityMode::TargetPump));
    }
}

// ---- 2. HUNTED HORROR ---------------------------------------------------------------------------------------

TEST_CASE("Hunted Horror: the opponent gets two 3/3 green Centaurs with protection from black, named apart")
{
    LoadWp();
    GameState s = FreshWp();
    const int h = PutW(s, kHorror, 1);
    FireOwnEtbTriggers(s, 0, h, std::string(), -1);
    std::vector<const Permanent*> tokens;
    for (const Permanent& p : s.battlefield) { if (p.is_token) { tokens.push_back(&p); } }
    REQUIRE(tokens.size() == 2);
    for (const Permanent* t : tokens)
    {
        CHECK(t->controller_index == 1);
        CHECK(t->card.m_power == 3);
        CHECK(t->card.m_toughness == 3);
        CHECK(t->card.HasColor(Color::Green));
        CHECK(t->card.HasKeyword(Keyword::ProtectionFromBlack));
        CHECK_FALSE(t->card.HasKeyword(Keyword::ProtectionFromWhite));
        CHECK(CardHasSubtype(t->card, "Centaur"));
        CHECK(t->card.m_name.str() == "3/3 Centaur Token (protection from black)");
        // Ashen Rider is white AND black: a black source cannot target it. Rhonas (green) can.
        CHECK(PermanentProtectedFromSource(*t, Dw("Ashen Rider").card));
        CHECK_FALSE(PermanentProtectedFromSource(*t, Dw(kRhonas).card));
    }
    // An unprotected permanent is never protected from a coloured source.
    CHECK_FALSE(PermanentProtectedFromSource(s.battlefield[h], Dw("Ashen Rider").card));
}

TEST_CASE("Hunted Phantasm's gift is unchanged: five uncoloured, keyword-free 1/1 Goblins under the old name")
{
    LoadWp();
    GameState s = FreshWp();
    const int h = PutW(s, "Hunted Phantasm", 1);
    FireOwnEtbTriggers(s, 0, h, std::string(), -1);
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        ++n;
        CHECK(p.controller_index == 1);
        CHECK(p.card.m_name.str() == "1/1 Goblin Token");
        CHECK(ProtectionColorMask(p.card) == 0u);
    }
    CHECK(n == 5);
}

// ---- 3. ARBITER OF KNOLLRIDGE -------------------------------------------------------------------------------

TEST_CASE("Arbiter of Knollridge: each life total becomes the highest; a raise is a life gain")
{
    LoadWp();
    {   // we are lower: we gain the difference
        GameState s = FreshWp();
        s.players[0].life = 12;
        const int a = PutW(s, "Arbiter of Knollridge", 1);
        FireOwnEtbTriggers(s, 0, a, std::string(), -1);
        CHECK(s.players[0].life == 20);
        CHECK(s.players[0].life_gained_this_turn == 8);
        CHECK(s.players[1].life == 20);
    }
    {   // the opponent is lower: it rises to ours
        GameState s = FreshWp();
        s.players[1].life = 9;
        const int a = PutW(s, "Arbiter of Knollridge", 1);
        FireOwnEtbTriggers(s, 0, a, std::string(), -1);
        CHECK(s.players[0].life == 20);
        CHECK(s.players[0].life_gained_this_turn == 0);
        CHECK(s.players[1].life == 20);
    }
    {   // equal: nothing changes
        GameState s = FreshWp();
        const int a = PutW(s, "Arbiter of Knollridge", 1);
        FireOwnEtbTriggers(s, 0, a, std::string(), -1);
        CHECK(s.players[0].life == 20);
        CHECK(s.players[1].life == 20);
        CHECK(s.players[0].life_gained_this_turn == 0);
    }
}

// ---- 4. ROUTING ---------------------------------------------------------------------------------------------

TEST_CASE("Wild Pair routes to WildPairProvider above StorageLands; NotAssessed; storage PlanExact")
{
    LoadWp();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const DecisionProvider& wp = SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod"));
    CHECK(std::string(wp.Name()) == "WildPair");
    const auto* dp = dynamic_cast<const DeckProvider*>(&wp);
    REQUIRE(dp != nullptr);
    CHECK(dp->Certificate().state == CertState::NotAssessed);
    CHECK(wp.StorageActivationAmount(FreshWp()) == StorageAmount::PlanExact);
    CHECK_FALSE(wp.ClassifiesMainPhases());
    const DecisionProvider& sl =
        SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Storage Lands" / "Storage Lands.cod"));
    CHECK(std::string(sl.Name()) == "StorageLands");
}
