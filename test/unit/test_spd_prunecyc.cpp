// spd-prunecyc (docs/design/duel-spd-prunecyc.md): deck-specific speed prunes for Unpredictable Cyclone and Enchanted
// Evening, every lever DEFAULT OFF (lossy provider prunes, USER 2027-01-02 "only open them up when there are confounding
// factors").
//   P1 MTG_DUEL_CYC_ULAMOG_OPP / _TOPK / _TOPK_FCAST -- Ulamog's cast-trigger target classes: opponent only (top k).
//   P2 MTG_DUEL_CYC_TAKE_FREE -- Cyclone's free cast of a creature / replacer hit is taken (no decline pin).
//   P3 MTG_EE_FCAST_WAVE_WINDOWS -- the prunes-ee Wave-windows rule inside forecast games only.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/CycloneDuel.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/duel/SpdPrunes.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"   // CastTriggerOptionCount

#include <string>
#include <vector>

namespace
{
void SpCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& SpDef(const std::string& name)
{
    SpCards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
void SpPut(GameState& s, const std::string& n, int num, int ctl, bool tapped = false)
{
    Permanent p;
    p.card = SpDef(n).card;
    p.card.m_number = num;
    p.controller_index = ctl;
    p.owner_index = ctl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
GameState SpState(const std::vector<std::string>& ours, const std::vector<std::string>& theirs)
{
    SpCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 8;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int num = 100;
    for (const std::string& n : ours) { SpPut(s, n, num++, 0); }
    num = 200;
    for (const std::string& n : theirs) { SpPut(s, n, num++, 1); }
    return s;
}
// One class per distinct (controller, name), battlefield order: the shape CastTriggerTargetClasses hands the provider.
std::vector<std::vector<int>> SpClasses(const GameState& s)
{
    std::vector<std::vector<int>> out;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        bool placed = false;
        for (auto& c : out)
        {
            const Permanent& f = s.battlefield[static_cast<std::size_t>(c.front())];
            const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
            if (f.controller_index == q.controller_index && f.card.m_name == q.card.m_name) { c.push_back(i); placed = true; break; }
        }
        if (!placed) { out.push_back({ i }); }
    }
    return out;
}
}  // namespace

TEST_CASE("spd-prunecyc: every lever defaults OFF")
{
    CHECK_FALSE(CycloneDuel::UlamogOppOn());
    CHECK(CycloneDuel::UlamogTopK() == 0);
    CHECK_FALSE(CycloneDuel::TakeFreeOn());
    CHECK_FALSE(EnchantedEveningDuel::FcastWaveWindowsOn());
    CHECK_FALSE(spdprune::CensusOn());
    const spdprune::Verdict v = spdprune::Gate(false, false);
    CHECK_FALSE(v.apply);
    CHECK_FALSE(v.count);
    CHECK(spdprune::Gate(true, false).apply);
    CHECK_FALSE(spdprune::Gate(true, true).apply);   // a confounder always reopens
}

TEST_CASE("spd-prunecyc P1: the keep mask and the option count")
{
    // classes in provider order: opp, opp, own, opp, own, opp
    const std::vector<char> opp = { 1, 1, 0, 1, 0, 1 };
    CHECK(spdprune::UlamogKeepMask(opp, 0) == std::vector<char>{ 1, 1, 0, 1, 0, 1 });   // opponent only
    CHECK(spdprune::UlamogKeepMask(opp, 3) == std::vector<char>{ 1, 1, 0, 1, 0, 0 });   // the first 3 opposing
    CHECK(spdprune::UlamogKeepMask(opp, 1) == std::vector<char>{ 1, 1, 0, 0, 0, 0 });   // k clamps up to 2 targets
    // The census's count is the engine's count.
    for (const std::vector<int>& counts : { std::vector<int>{ 1, 1, 1 }, std::vector<int>{ 3, 1, 2, 1 },
                                            std::vector<int>{ 2 }, std::vector<int>{ 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } })
    {
        CHECK(spdprune::OptionCount(counts, 2) == CastTriggerOptionCount(counts, 2));
        CHECK(spdprune::OptionCount(counts, 1) == CastTriggerOptionCount(counts, 1));
    }
    // The set-11 worst shape: ten own land classes + two opposing singletons + the drop = 69 -> 1 (or 3 with two singletons).
    CHECK(spdprune::OptionCount({ 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, 2) == 66);
    CHECK(spdprune::OptionCount({ 1, 1 }, 2) == 1);
}

TEST_CASE("spd-prunecyc P1: Ulamog targets keep the opponent's classes, confounders reopen")
{
    GameState s = SpState({ "Island", "Island", "Island", "Mountain", "Steam Vents", "Scalding Tarn" },
                          { "Forest", "Forest", "Utopia Sprawl", "Opalescence", "Parallax Wave" });
    SUBCASE("opponent only")
    {
        std::vector<std::vector<int>> c = SpClasses(s);
        const std::size_t n0 = c.size();
        REQUIRE(n0 == 8);
        CHECK(CycloneDuel::UlamogRestrict(s, 0, c, /*opp_on=*/true, /*top_k=*/0, /*count=*/false));
        CHECK(c.size() == 4);
        for (const auto& cl : c) { CHECK(s.battlefield[static_cast<std::size_t>(cl.front())].controller_index == 1); }
    }
    SUBCASE("top k caps the opposing classes, in the incoming order")
    {
        std::vector<std::vector<int>> c = SpClasses(s);
        CHECK(CycloneDuel::UlamogRestrict(s, 0, c, false, 2, false));   // top_k implies opponent only
        REQUIRE(c.size() == 2);
        CHECK(s.battlefield[static_cast<std::size_t>(c[0].front())].card.m_name == "Forest");
        CHECK(s.battlefield[static_cast<std::size_t>(c[1].front())].card.m_name == "Utopia Sprawl");
    }
    SUBCASE("levers off: nothing restricted")
    {
        std::vector<std::vector<int>> c = SpClasses(s);
        const auto before = c;
        CHECK_FALSE(CycloneDuel::UlamogRestrict(s, 0, c, false, 0, false));
        CHECK(c == before);
    }
    SUBCASE("K1: one targetable opposing permanent -> the full menu")
    {
        GameState t = SpState({ "Island", "Mountain" }, { "Forest" });
        std::vector<std::vector<int>> c = SpClasses(t);
        const auto before = c;
        CHECK_FALSE(CycloneDuel::UlamogRestrict(t, 0, c, true, 0, false));
        CHECK(c == before);
        CHECK(spdprune::UlamogReopenK1(CycloneDuel::UlamogFactsOf(t, 0)));
    }
    SUBCASE("K2: our graveyard-shuffle Eldrazi -> the full menu")
    {
        GameState t = SpState({ "Island", "Emrakul, the Aeons Torn" }, { "Forest", "Opalescence" });
        std::vector<std::vector<int>> c = SpClasses(t);
        const auto before = c;
        CHECK(spdprune::UlamogReopenK2(CycloneDuel::UlamogFactsOf(t, 0)));
        CHECK_FALSE(CycloneDuel::UlamogRestrict(t, 0, c, true, 0, false));
        CHECK(c == before);
    }
}

TEST_CASE("spd-prunecyc P2: take the free cast unless a confounder")
{
    GameState s = SpState({ "Island", "Unpredictable Cyclone" }, { "Forest", "Opalescence" });
    SUBCASE("Emrakul, Curator, Street Wraith, a spare Cyclone: candidates, not reopened")
    {
        for (const char* n : { "Emrakul, the Aeons Torn", "Curator of Mysteries", "Street Wraith", "Unpredictable Cyclone" })
        {
            const spdprune::TakeFacts f = CycloneDuel::TakeFactsOf(s, 0, SpDef(n));
            CHECK_MESSAGE(spdprune::TakeCandidate(f), n);
            CHECK_FALSE_MESSAGE(spdprune::TakeReopen(f), n);
        }
    }
    SUBCASE("Ulamog, the Ceaseless Hunger with two opposing targets: taken")
    {
        const spdprune::TakeFacts f = CycloneDuel::TakeFactsOf(s, 0, SpDef("Ulamog, the Ceaseless Hunger"));
        CHECK(f.trigger_targets == 2);
        CHECK_FALSE(spdprune::TakeReopen(f));
    }
    SUBCASE("C1: Ulamog with one opposing target keeps its decline")
    {
        GameState t = SpState({ "Island", "Unpredictable Cyclone" }, { "Forest" });
        CHECK(spdprune::TakeReopen(CycloneDuel::TakeFactsOf(t, 0, SpDef("Ulamog, the Ceaseless Hunger"))));
        CHECK_FALSE(spdprune::TakeReopen(CycloneDuel::TakeFactsOf(t, 0, SpDef("Ulamog, the Infinite Gyre"))));   // needs 1
    }
    SUBCASE("C2: a second Emrakul while ours is out keeps its decline")
    {
        GameState t = SpState({ "Island", "Unpredictable Cyclone", "Emrakul, the Aeons Torn" }, { "Forest", "Opalescence" });
        CHECK(spdprune::TakeReopen(CycloneDuel::TakeFactsOf(t, 0, SpDef("Emrakul, the Aeons Torn"))));
    }
    SUBCASE("a non-creature, non-replacer hit is out of scope")
    {
        CHECK_FALSE(spdprune::TakeCandidate(CycloneDuel::TakeFactsOf(s, 0, SpDef("Ponder"))));
    }
}
