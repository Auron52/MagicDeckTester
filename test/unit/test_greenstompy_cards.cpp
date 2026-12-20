// Unit tests for the Green Stompy onboarding (2026-12-20), Tier-1 cards: the three vanillas
// (Gigantosaurus, Kalonian Tusker, Leatherback Baloth) and the two regenerating legends (Silvos,
// Rogue Elemental; Thrun, the Last Troll).
//
//  1. Card data matches Scryfall (cost, MV, P/T, types, keywords, template).
//  2. Thrun's hexproof is CONTROLLER-RELATIVE (CR 702.11b): our own Rancor may enchant it and our own
//     Lightning Greaves may equip it; the engine never treats hexproof as shroud.
//  3. Once Greaves is on Thrun, shroud (CR 702.18a) binds our own Aura SPELLS, but a Rancor attached
//     before the equip stays attached (the 704.5m sweep only removes Auras whose host is gone).
//  4. The legend rule leaves exactly one Thrun.
//  5. Regenerate is an inert tag: it makes the redundant-legend fold decline (dup_legend_inert false).
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"

#include <string>

namespace
{

void EnsureCardsGs()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefGs(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

struct BoardGs
{
    GameState s;
    int next = 1;
    BoardGs()
    {
        EnsureCardsGs();
        s.active_player_index = 0;
        s.turn_number         = 5;
        s.players[0].life     = 20;
        s.players[1].life     = 20;
    }
    int Put(const std::string& name, int controller = 0, int attached_to = 0, int equipped_to = 0)
    {
        Permanent p;
        p.card              = DefGs(name).card;
        p.card.m_number     = next++;
        p.card.RehashName();
        p.controller_index  = controller;
        p.owner_index       = controller;
        p.aura_attached_to  = attached_to;
        p.equipped_to       = equipped_to;
        s.battlefield.push_back(p);
        return p.card.m_number;
    }
    const Permanent* ByNum(int num) const
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
        return nullptr;
    }
};

void CheckVanilla(const std::string& name, const std::string& cost, int mv, int power, int toughness,
                  const char* subtype)
{
    const CardDefinition& d = DefGs(name);
    CHECK(d.card.m_mana_cost.ToString() == cost);
    CHECK(d.card.m_mana_cost.ManaValue() == mv);
    CHECK(d.card.IsCreature());
    CHECK(d.card.m_power.value_or(-1) == power);
    CHECK(d.card.m_toughness.value_or(-1) == toughness);
    CHECK(CardHasSubtype(d.card, subtype));
    CHECK(d.tmpl == CardTemplate::VanillaCreature);
}

}   // namespace

TEST_CASE("Green Stompy vanillas: Gigantosaurus, Kalonian Tusker, Leatherback Baloth card data")
{
    EnsureCardsGs();
    CheckVanilla("Gigantosaurus", "{G}{G}{G}{G}{G}", 5, 10, 10, "Dinosaur");
    CheckVanilla("Kalonian Tusker", "{G}{G}", 2, 3, 3, "Beast");
    CheckVanilla("Leatherback Baloth", "{G}{G}{G}", 3, 4, 5, "Beast");
    CHECK(DefGs("Gigantosaurus").card.m_mana_cost.green == 5);
}

TEST_CASE("Silvos and Thrun: card data, legendary, keywords, can't be countered")
{
    EnsureCardsGs();
    const CardDefinition& silvos = DefGs("Silvos, Rogue Elemental");
    CHECK(silvos.card.m_mana_cost.ManaValue() == 6);
    CHECK(silvos.card.m_mana_cost.green == 3);
    CHECK(silvos.card.m_power.value_or(-1) == 8);
    CHECK(silvos.card.m_toughness.value_or(-1) == 5);
    CHECK(silvos.card.HasSupertype(Supertype::Legendary));
    CHECK(silvos.card.HasKeyword(Keyword::Trample));
    CHECK(silvos.card.HasKeyword(Keyword::Regenerate));
    CHECK(silvos.tmpl == CardTemplate::VanillaCreature);

    const CardDefinition& thrun = DefGs("Thrun, the Last Troll");
    CHECK(thrun.card.m_mana_cost.ManaValue() == 4);
    CHECK(thrun.card.m_mana_cost.green == 2);
    CHECK(thrun.card.m_power.value_or(-1) == 4);
    CHECK(thrun.card.m_toughness.value_or(-1) == 4);
    CHECK(thrun.card.HasSupertype(Supertype::Legendary));
    CHECK(CardHasSubtype(thrun.card, "Troll"));
    CHECK(CardHasSubtype(thrun.card, "Shaman"));
    CHECK(thrun.card.HasKeyword(Keyword::Hexproof));
    CHECK(thrun.card.HasKeyword(Keyword::Regenerate));
    CHECK(thrun.params.cant_be_countered);
    // Regenerate is not a static-only keyword, so the redundant-legend fold declines (fails closed).
    CHECK_FALSE(thrun.dup_legend_inert);
    CHECK_FALSE(silvos.dup_legend_inert);
}

TEST_CASE("Thrun: hexproof is controller-relative -- our Rancor and Greaves may target it")
{
    BoardGs b;
    const int thrun = b.Put("Thrun, the Last Troll");
    const CardDefinition& rancor = DefGs("Rancor");
    CHECK(CreatureTargetableByAuraSpell(*b.ByNum(thrun), b.s, /*controller=*/0, &rancor));
    CHECK_FALSE(CreatureTargetableByAuraSpell(*b.ByNum(thrun), b.s, /*controller=*/1, &rancor));
    CHECK_FALSE(CreatureHasShroud(*b.ByNum(thrun), b.s));
    const int greaves = b.Put("Lightning Greaves");
    CHECK(AttachTargetEquipmentLegal(b.s, 0, greaves, thrun));
}

TEST_CASE("Thrun: Greaves' shroud refuses a new Rancor but keeps one attached before the equip")
{
    BoardGs b;
    const int thrun  = b.Put("Thrun, the Last Troll");
    const int rancor = b.Put("Rancor", 0, /*attached_to=*/thrun);
    b.Put("Lightning Greaves", 0, 0, /*equipped_to=*/thrun);
    CHECK(CreatureHasShroud(*b.ByNum(thrun), b.s));
    CHECK_FALSE(CreatureTargetableByAuraSpell(*b.ByNum(thrun), b.s, 0, &DefGs("Rancor")));
    CHECK(SweepOrphanedAuras(b.s) == 0);
    CHECK(b.ByNum(rancor) != nullptr);
}

TEST_CASE("Thrun x2: the legend rule leaves exactly one copy")
{
    BoardGs b;
    b.Put("Thrun, the Last Troll");
    b.Put("Thrun, the Last Troll");
    EnforceLegendRule(b.s, 0);
    int on_bf = 0;
    for (const Permanent& p : b.s.battlefield) { if (p.card.m_name.str() == "Thrun, the Last Troll") { ++on_bf; } }
    CHECK(on_bf == 1);
    int in_gy = 0;
    for (const Card& c : b.s.players[0].graveyard) { if (c.m_name.str() == "Thrun, the Last Troll") { ++in_gy; } }
    CHECK(in_gy == 1);
}
