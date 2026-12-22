// Apex Altisaur (USER 2026-12-22, duel Q11 S2): "When this creature enters, it fights up to one target creature you don't
// control." + "Enrage -- Whenever this creature is dealt damage, it fights up to one target creature you don't control."
//   * the chain enumeration (AltisaurFightChains): every distinct outcome, identity-folded, the Enrage continuation only
//     after a fight that dealt damage, nothing after the Altisaur dies;
//   * the resolver (ResolveAltisaurFights): a pinned chain is fought link by link, "AF" declines, a gone target ends the
//     chain, a 0-power target raises no Enrage, deathtouch kills the Altisaur;
//   * the unpinned entry: the goldfish provider declines (USER 2026-11-11), a duel class fights the front of its order
//     (survive with more toughness left than the opponent's biggest burn first).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

namespace
{
const CardDefinition& AaDef(const std::string& name)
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
const Decklist& AaDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    AaDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kStompy = "decks/Stompy Surprise/Stompy Surprise.cod";
const char* const kMer    = "decks/Merfolk/Merfolk.cod";
const char* const kMidBurn = "decks/Midrange Burn/Midrange Burn.cod";
const DecisionProvider& StompyGold() { return DetectDecisionProvider(AaDeck(kStompy)); }
const DecisionProvider& StompyVs(const char* opp)
{
    const Decklist& o = AaDeck(opp);
    return duelprov::SelectDuelProvider(StompyGold(), o, DetectDecisionProvider(o));
}
constexpr int kAlt = 77;
// Our (player 0) Apex Altisaur on the battlefield and opposing vanilla bodies (power / toughness) for player 1.
GameState Board(const std::vector<std::pair<int, int>>& bodies, const DecisionProvider& prov)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    Permanent a;
    a.card = AaDef("Apex Altisaur").card;
    a.card.m_number = kAlt;
    a.controller_index = a.owner_index = 0;
    s.battlefield.push_back(a);
    int n = 500;
    for (const auto& pt : bodies)
    {
        Card c;
        // Same-statted bodies share a name (real copies do; the identity fold keys the name).
        c.m_name = "Body " + std::to_string(pt.first) + "/" + std::to_string(pt.second);
        c.RehashName();
        c.AddType(CardType::Creature);
        c.m_power = pt.first;
        c.m_toughness = pt.second;
        c.m_number = n++;
        Permanent p;
        p.card = c;
        p.controller_index = p.owner_index = 1;
        s.battlefield.push_back(p);
    }
    s.m_provider = &prov;
    return s;
}
const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool HasChain(const std::vector<AltisaurChain>& v, const std::vector<int>& t)
{
    return std::any_of(v.begin(), v.end(), [&](const AltisaurChain& c) { return c.targets == t; });
}
}  // namespace

TEST_CASE("Apex Altisaur: the card data carries both fights")
{
    const CardDefinition& d = AaDef("Apex Altisaur");
    CHECK(d.params.etb_fight_up_to_one_opp_creature);
    CHECK(d.params.enrage_fight_up_to_one_opp_creature);
    CHECK(d.card.m_power == 10);
    CHECK(d.card.m_toughness == 10);
}

TEST_CASE("Apex Altisaur: the chain list -- Enrage continues after damage, ends at the Altisaur's death, identity-folded")
{
    // 3/3 (500), 4/4 (501), 5/5 (502), and two identical 2/2s (503, 504).
    const GameState s = Board({ { 3, 3 }, { 4, 4 }, { 5, 5 }, { 2, 2 }, { 2, 2 } }, StompyGold());
    const std::vector<AltisaurChain> ch = AltisaurFightChains(s, 0, 0);
    REQUIRE(!ch.empty());
    // Single links to each distinct body; the two 2/2s fold to one first link.
    CHECK(HasChain(ch, { 500 }));
    CHECK(HasChain(ch, { 501 }));
    CHECK(HasChain(ch, { 502 }));
    CHECK(HasChain(ch, { 503 }));
    CHECK_FALSE(HasChain(ch, { 504 }));
    // 3 then 4: survives with 3 left, two killed.
    const auto it = std::find_if(ch.begin(), ch.end(), [](const AltisaurChain& c) { return c.targets == std::vector<int>{ 500, 501 }; });
    REQUIRE(it != ch.end());
    CHECK(it->killed == 2);
    CHECK_FALSE(it->self_dies);
    CHECK(it->self_left == 3);
    CHECK(it->self_damage == 7);
    // 4 then 3 reaches the SAME end board: folded (offered once).
    CHECK_FALSE(HasChain(ch, { 501, 500 }));
    // 4 then 5 = 9 survives (offered; 5 then 4 is the same end board, folded); a third fight after it (the 3/3: 12) kills
    // the Altisaur and is offered with nothing after it.
    CHECK(HasChain(ch, { 501, 502 }));
    CHECK_FALSE(HasChain(ch, { 502, 501 }));
    for (const AltisaurChain& c : ch)
    {
        if (c.self_dies) { CHECK(c.self_left == 0); }
        // No link after the death: a chain that dies is never the strict prefix of another offered chain.
        if (!c.self_dies) { continue; }
        for (const AltisaurChain& o : ch)
        {
            if (o.targets.size() <= c.targets.size()) { continue; }
            CHECK_FALSE(std::equal(c.targets.begin(), c.targets.end(), o.targets.begin()));
        }
    }
}

TEST_CASE("Apex Altisaur: the resolver fights a pinned chain link by link; AF declines; 0 power ends it; deathtouch kills")
{
    {
        GameState s = Board({ { 3, 3 }, { 4, 4 }, { 5, 5 } }, StompyGold());
        ResolveAltisaurFights(s, 0, kAlt, AltisaurPin({ 500, 501 }));
        CHECK(Find(s, 500) == nullptr);
        CHECK(Find(s, 501) == nullptr);
        REQUIRE(Find(s, 502) != nullptr);
        REQUIRE(Find(s, kAlt) != nullptr);
        CHECK(Find(s, kAlt)->damage == 7);
    }
    {
        GameState s = Board({ { 3, 3 } }, StompyGold());
        ResolveAltisaurFights(s, 0, kAlt, AltisaurPin({}));   // "AF": the decline
        CHECK(Find(s, 500) != nullptr);
        CHECK(Find(s, kAlt)->damage == 0);
    }
    {
        // A 0-power body deals no damage: no Enrage, the rest of the pin is never reached.
        GameState s = Board({ { 0, 4 }, { 3, 3 } }, StompyGold());
        ResolveAltisaurFights(s, 0, kAlt, AltisaurPin({ 500, 501 }));
        CHECK(Find(s, 500) == nullptr);
        CHECK(Find(s, 501) != nullptr);
    }
    {
        // A pinned target that is gone ends the chain at that link.
        GameState s = Board({ { 3, 3 }, { 4, 4 } }, StompyGold());
        ResolveAltisaurFights(s, 0, kAlt, AltisaurPin({ 999, 501 }));
        CHECK(Find(s, 500) != nullptr);
        CHECK(Find(s, 501) != nullptr);
        CHECK(Find(s, kAlt)->damage == 0);
    }
    {
        // 6 + 5 = 11 >= 10: the Altisaur dies in the second fight (its target dies too, simultaneously).
        GameState s = Board({ { 6, 6 }, { 5, 5 }, { 1, 1 } }, StompyGold());
        ResolveAltisaurFights(s, 0, kAlt, AltisaurPin({ 500, 501, 502 }));
        CHECK(Find(s, kAlt) == nullptr);
        CHECK(Find(s, 500) == nullptr);
        CHECK(Find(s, 501) == nullptr);
        CHECK(Find(s, 502) != nullptr);   // no fight after the death (CR 701.14b)
    }
}

TEST_CASE("Apex Altisaur: an unpinned entry declines in the goldfish and fights the duel order's front")
{
    {
        GameState s = Board({ { 3, 3 }, { 4, 4 } }, StompyGold());
        ResolveAltisaurFights(s, 0, kAlt, "");
        CHECK(Find(s, 500) != nullptr);
        CHECK(Find(s, 501) != nullptr);
        CHECK(Find(s, kAlt)->damage == 0);
    }
    {
        // Merfolk (no burn): the front kills both and survives (7 damage, 3 left).
        GameState s = Board({ { 3, 3 }, { 4, 4 } }, StompyVs(kMer));
        ResolveAltisaurFights(s, 0, kAlt, "");
        CHECK(Find(s, 500) == nullptr);
        CHECK(Find(s, 501) == nullptr);
        REQUIRE(Find(s, kAlt) != nullptr);
    }
    {
        // The duel order: burn-safe survivors first. Against a burn deck (Lightning Bolt-class reach >= 3) a chain
        // leaving 3 toughness is in reach, one leaving more is not.
        const DecisionProvider& prov = StompyVs(kMidBurn);
        const GameState s = Board({ { 3, 3 }, { 4, 4 } }, prov);
        std::vector<AltisaurChain> ch = AltisaurFightChains(s, 0, 0);
        prov.AltisaurFightChainOrder(s, 0, 0, ch);
        REQUIRE(!ch.empty());
        CHECK_FALSE(ch.front().self_dies);
        CHECK(ch.front().self_left > 4);   // Fireblast's 4 is Midrange Burn's biggest reach
        CHECK(ch.front().targets == std::vector<int>{ 501 });   // the most threat killed among the burn-safe chains
    }
}
