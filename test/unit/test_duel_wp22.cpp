// WP22: the deck-independent duel-onboarding fixes X1, X4 and X11 (docs/design/duel-deck-onboarding.md 3.2).
//   X1  every provider class SelectDecisionProvider can route to has its own registered duel class (exact typeid);
//   X4  "can't block" is a card param honoured by ctrlblock::CanBlock (CR 509.1b), and is blocking-only;
//   X11 the board-lethal short-circuit is off on every duel class (DuelBase), whatever the goldfish opt-in.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <set>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <vector>

namespace
{
void Wp22LoadDb()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Wp22Fresh()
{
    Wp22LoadDb();
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);
    return s;
}

int Wp22Body(GameState& s, const std::string& name, int pw, int tg, int number, int controller)
{
    Card c;
    c.m_name = "WP22 " + name;
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = tg;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int Wp22Real(GameState& s, const std::string& name, int number, int controller)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent& At(const GameState& s, int i) { return s.battlefield[static_cast<std::size_t>(i)]; }
}  // namespace

TEST_CASE("WP22 X1: every provider instance has its own duel class (exact typeid), subclasses included")
{
    Wp22LoadDb();
    const std::vector<const DecisionProvider*>& all = AllDecisionProviderInstances();
    REQUIRE(all.size() >= 69);
    CHECK(duelprov::RegisteredDuelClasses() == static_cast<int>(all.size()));
    std::set<std::type_index> types;
    std::set<std::string> duel_names;
    for (const DecisionProvider* g : all)
    {
        REQUIRE(g != nullptr);
        CAPTURE(g->Name());
        CHECK(types.insert(std::type_index(typeid(*g))).second);   // one instance per provider class
        CHECK(!g->IsDuelProvider());
        const DecisionProvider* d = duelprov::DuelProviderFor(*g, duelprov::OpponentProfile{});
        REQUIRE(d != nullptr);                                      // no "[duel] provider X has no duel class"
        CHECK(d->IsDuelProvider());
        CHECK(typeid(*d) != typeid(*g));
        CHECK(std::string(d->Name()) == g->Name());                 // Name()-keyed sites still see the deck
        const std::string dn = d->DuelName() != nullptr ? d->DuelName() : "";
        CHECK(dn.size() > 4);
        CHECK(dn.substr(dn.size() - 4) == "Duel");
        CHECK(duel_names.insert(dn).second);
        const bool profile_key = dn == "StompyDuel" || dn == "GiantsDuel" || dn == "LandfallElementalsDuel";
        // EE's bucket keep depends on the opponent terms, so its key appends them (EnchantedEveningDuel.cpp).
        const std::string ee_suffix = dn == "EnchantedEveningDuel" ? "|eeh=0.00/0.00/0.00/0.00" : "";
        CHECK(d->DuelMulliganKey() == "duel:" + dn + (profile_key ? "|opp=0" : "") + ee_suffix);
    }
    // Subclass providers: their own entry, and the parent's dynamic_casts still hold on the duel instance.
    auto duel_of = [&](const char* deck) -> const DecisionProvider*
    {
        const Decklist dl = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(deck));
        return duelprov::DuelProviderFor(DetectDecisionProvider(dl), duelprov::OpponentProfile{});
    };
    const DecisionProvider* lhc = duel_of("decks/Lifegain Heliod Combo/Lifegain Heliod Combo.cod");
    REQUIRE(lhc != nullptr);
    CHECK(std::string(lhc->DuelName()) == "LifegainHeliodComboDuel");
    CHECK(dynamic_cast<const CritterLifegainProvider*>(lhc) != nullptr);
    const DecisionProvider* mar = duel_of("decks/Martyr Lifegain/Martyr Lifegain.cod");
    REQUIRE(mar != nullptr);
    CHECK(std::string(mar->DuelName()) == "MartyrLifegainDuel");
    CHECK(dynamic_cast<const EquipmentProvider*>(mar) != nullptr);
    const DecisionProvider* gob = duel_of("decks/Goblins/Goblins.cod");
    REQUIRE(gob != nullptr);
    CHECK(std::string(gob->DuelName()) == "GoblinsDuel");
}

TEST_CASE("WP22 X11: the board-lethal short-circuit is off on every duel class, on whatever the goldfish opts in")
{
    Wp22LoadDb();
    int opted_in = 0;
    for (const DecisionProvider* g : AllDecisionProviderInstances())
    {
        CAPTURE(g->Name());
        if (g->UseLethalShortCircuit()) { ++opted_in; }
        const DecisionProvider* d = duelprov::DuelProviderFor(*g, duelprov::OpponentProfile{});
        REQUIRE(d != nullptr);
        CHECK_FALSE(d->UseLethalShortCircuit());
    }
    CHECK(opted_in >= 5);   // Goblins, Mirrorwing, Equipment (+ Martyr Lifegain), Stompy, Bruna / Shadowborn
}

TEST_CASE("WP22 X4: 'can't block' is a param, blocking-only, and CanBlock honours it (own text and a bestowed Aura)")
{
    Wp22LoadDb();
    const CardDatabase& db = CardDatabase::Instance();
    for (const char* n : { "Gravecrawler", "Bloodghast", "Carrion Feeder", "Gnarled Scarhide" })
    {
        CAPTURE(n);
        const CardDefinition* d = db.Lookup(n);
        REQUIRE(d != nullptr);
        CHECK(d->params.cant_block);
    }
    const CardDefinition* scar = db.Lookup("Gnarled Scarhide");
    CHECK(scar->params.aura_grants_cant_block);
    const CardDefinition* bestowed = db.Lookup("Gnarled Scarhide (Bestowed)");
    REQUIRE(bestowed != nullptr);
    CHECK(bestowed->params.is_aura);
    CHECK(bestowed->params.aura_grants_cant_block);
    CHECK_FALSE(bestowed->params.cant_block);
    CHECK(IsBlockingOnlyParamKey("cant_block"));                // no fold / prune premise reads it (goldfish-inert)
    CHECK(IsBlockingOnlyParamKey("aura_grants_cant_block"));

    GameState s = Wp22Fresh();
    const int atk = Wp22Body(s, "attacker", 3, 3, 101, 0);
    const int grave = Wp22Real(s, "Gravecrawler", 201, 1);
    const int ghast = Wp22Real(s, "Bloodghast", 202, 1);
    const int feeder = Wp22Real(s, "Carrion Feeder", 203, 1);
    const int scarc = Wp22Real(s, "Gnarled Scarhide", 204, 1);
    const int plain = Wp22Body(s, "plain", 2, 2, 205, 1);
    const int host = Wp22Body(s, "host", 2, 2, 206, 1);
    for (int b : { grave, ghast, feeder, scarc })
    {
        CAPTURE(At(s, b).card.m_name.str());
        CHECK(ctrlblock::CantBlock(s, At(s, b)));
        CHECK_FALSE(ctrlblock::CanBlock(s, At(s, b), At(s, atk)));
    }
    CHECK(ctrlblock::CanBlock(s, At(s, plain), At(s, atk)));
    CHECK(ctrlblock::CanBlock(s, At(s, host), At(s, atk)));
    // Bestow Scarhide onto `host`: "Enchanted creature gets +2/+1 and can't block".
    const int aura = Wp22Real(s, "Gnarled Scarhide (Bestowed)", 207, 1);
    s.battlefield[static_cast<std::size_t>(aura)].aura_attached_to = 206;
    CHECK(ctrlblock::CantBlock(s, At(s, host)));
    CHECK_FALSE(ctrlblock::CanBlock(s, At(s, host), At(s, atk)));
    CHECK(ctrlblock::CanBlock(s, At(s, plain), At(s, atk)));    // the Aura grants it to its host only
    // A declaration using a can't-block creature is illegal (CR 509.1b); the plain one is legal.
    ctrlblock::Plan bad;
    bad.by_atk = { { 201 } };
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { atk }, bad));
    ctrlblock::Plan ok;
    ok.by_atk = { { 205 } };
    CHECK(ctrlblock::LegalDeclaration(s, { atk }, ok));
    // The rule-based blocker never assigns a creature that can't block.
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, { atk });
    for (const std::vector<int>& bl : rule.by_atk)
    {
        for (int num : bl) { CHECK(num != 201); CHECK(num != 202); CHECK(num != 203); CHECK(num != 204); CHECK(num != 206); }
    }
}
