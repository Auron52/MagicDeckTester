// s12fix-manaland (logs/duel/s12fix-manaland.md): the early land-drop prune (MTG_DUEL_EARLY_LAND, DEFAULT OFF) counts
// MANA, not lands (USER 2027-01-02: "I guess rather than lands we should probably make the thresholds mana if that isn't
// what you are doing already."). duelland::StandingMana: the mana our permanents make at our next main phase; the per-deck
// thresholds (DuelBase::EarlyLandThresholds, placeholders awaiting the USER's numbers); the premise's verdicts.
#include <doctest/doctest.h>

#include "ai/duel/DuelBase.h"
#include "ai/duel/CycloneDuel.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/duel/MerfolkDuel.h"
#include "ai/duel/MidrangeBurnDuel.h"
#include "ai/duel/StompyDuel.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void MlLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card MlCard(const std::string& name, int number)
{
    MlLoad();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
// Our permanents (controller 0), the opponent's (controller 1), our hand. Card numbers from 100 in that order.
GameState MlState(const std::vector<std::string>& bf, const std::vector<std::string>& hand,
                  const std::vector<std::string>& opp_bf = {})
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int num = 100;
    for (const std::string& n : bf)
    {
        Permanent p;
        p.card = MlCard(n, num++);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    for (const std::string& n : opp_bf)
    {
        Permanent p;
        p.card = MlCard(n, num++);
        p.controller_index = 1;
        p.owner_index = 1;
        s.battlefield.push_back(p);
    }
    for (const std::string& n : hand) { s.players[0].hand.push_back(MlCard(n, num++)); }
    return s;
}
Permanent& MlPerm(GameState& s, const std::string& name)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_name == name) { return p; } }
    FAIL("no permanent ", name);
    return s.battlefield.front();
}
void MlAttach(GameState& s, const std::string& aura, const std::string& land)
{
    MlPerm(s, aura).aura_attached_to = MlPerm(s, land).card.m_number;
}
}   // namespace

TEST_CASE("s12fix-manaland: StandingMana counts lands, land Auras, dorks (sick or tapped) and scaled dorks")
{
    // Basics: one each.
    CHECK(duelland::StandingMana(MlState({ "Forest", "Forest" }, {}), 0) == 2);
    // A TAPPED land still counts (it untaps by our next main).
    GameState tapped = MlState({ "Forest", "Forest" }, {});
    tapped.battlefield[0].tapped = true;
    CHECK(duelland::StandingMana(tapped, 0) == 2);
    // A mana creature counts; a SUMMONING-SICK one too (it can tap at our next main).
    GameState elves = MlState({ "Forest", "Llanowar Elves", "Elvish Mystic" }, {});
    MlPerm(elves, "Elvish Mystic").entered_this_turn = true;
    CHECK(duelland::StandingMana(elves, 0) == 3);
    // Utopia Sprawl / Wild Growth ride the enchanted land's tap (LandAuraBonus): Forest + Sprawl = 2, + Wild Growth = 3.
    GameState sprawl = MlState({ "Forest", "Utopia Sprawl", "Forest" }, {});
    MlAttach(sprawl, "Utopia Sprawl", "Forest");
    CHECK(duelland::StandingMana(sprawl, 0) == 3);
    GameState two_auras = MlState({ "Forest", "Utopia Sprawl", "Wild Growth" }, {});
    MlAttach(two_auras, "Utopia Sprawl", "Forest");
    MlAttach(two_auras, "Wild Growth", "Forest");
    CHECK(duelland::StandingMana(two_auras, 0) == 3);
    // Priest of Titania reads the live Elf count (the engine's ScaledDorkCount: every Elf on the battlefield, itself
    // included): Priest + Llanowar + Mystic = 3 Elves -> Priest 3 + Llanowar 1 + Mystic 1 = 5, plus the Forest = 6.
    GameState priest = MlState({ "Forest", "Priest of Titania", "Llanowar Elves", "Elvish Mystic" }, {});
    MlPerm(priest, "Priest of Titania").entered_this_turn = true;
    CHECK(duelland::StandingMana(priest, 0) == 6);
    // Sol Ring makes 2.
    CHECK(duelland::StandingMana(MlState({ "Forest", "Sol Ring" }, {}), 0) == 3);
    // An uncracked fetch counts as the land it becomes.
    CHECK(duelland::StandingMana(MlState({ "Scalding Tarn", "Island" }, {}), 0) == 2);
    // The opponent's permanents never count for us.
    CHECK(duelland::StandingMana(MlState({ "Forest" }, {}, { "Forest", "Llanowar Elves" }), 0) == 1);
    CHECK(duelland::StandingMana(MlState({ "Forest" }, {}, { "Forest", "Llanowar Elves" }), 1) == 2);
}

TEST_CASE("s12fix-manaland: one-shot mana and cards in hand are not standing mana")
{
    // Seething Song / spirit guides are in hand, never permanents: the hand adds nothing.
    CHECK(duelland::StandingMana(MlState({ "Mountain", "Island" }, { "Seething Song", "Mountain" }), 0) == 2);
    // A sacrifice-for-mana permanent (Lotus Petal) is a one-shot: not counted, when cards.json has one.
    if (CardDatabase::Instance().Lookup("Lotus Petal") != nullptr)
    { CHECK(duelland::StandingMana(MlState({ "Forest", "Lotus Petal" }, {}), 0) == 1); }
}

TEST_CASE("s12fix-manaland: the premise compares the CURRENT mana (no drop) to the thresholds")
{
    const duelland::Thresholds t{ 3, 4 };
    // Two Forests (2 < always 3): forced, whatever the punisher.
    CHECK(duelland::Premise(MlState({ "Forest", "Forest" }, { "Forest" }), t, false) == 1);
    CHECK(duelland::Premise(MlState({ "Forest", "Forest" }, { "Forest" }), t, true) == 1);
    // One Forest + two elves = 3: between always and ideal -> forced, or searched with a punisher. Under the old
    // land count (L = 1) this read "below always" -- the mana count is what the USER asked for.
    const GameState mid = MlState({ "Forest", "Llanowar Elves", "Fyndhorn Elves" }, { "Forest" });
    CHECK(duelland::Premise(mid, t, false) == 1);
    CHECK(duelland::Premise(mid, t, true) == 2);
    // Two Forests + two elves = 4 = ideal: hold freely (the old land count, L = 2, would have forced it below 3 lands).
    CHECK(duelland::Premise(MlState({ "Forest", "Forest", "Llanowar Elves", "Elvish Mystic" }, { "Forest" }), t, false) == 0);
    // A Sprawled Forest + Forest = 3 mana from 2 lands: between the thresholds.
    GameState sprawl = MlState({ "Forest", "Utopia Sprawl", "Forest" }, { "Forest" });
    MlAttach(sprawl, "Utopia Sprawl", "Forest");
    CHECK(duelland::Premise(sprawl, t, false) == 1);
    CHECK(duelland::Premise(sprawl, duelland::Thresholds{ 2, 3 }, false) == 0);
    // The land in hand does not count: 3 lands in hand, 2 on the battlefield -> still 2 < 3.
    CHECK(duelland::Premise(MlState({ "Forest", "Forest" }, { "Forest", "Forest", "Forest" }), t, false) == 1);
    // Not applicable: no land in hand, the drop already made, the landfall hold.
    CHECK(duelland::Premise(MlState({ "Forest" }, { "Elvish Mystic" }), t, false) == 0);
    GameState made = MlState({ "Forest" }, { "Forest" });
    made.players[0].lands_played_this_turn = 1;
    CHECK(duelland::Premise(made, t, false) == 0);
    CHECK(duelland::Premise(MlState({ "Mountain" }, { "Mountain", "Searing Blaze" }), t, false) == 0);
    CHECK_FALSE(duelland::EarlyLandOn());   // DEFAULT OFF: it removes lines (A/B + the USER's call)
}

TEST_CASE("s12fix-manaland: per-deck thresholds (Stompy / Merfolk / Midrange Burn USER-set 2027-01-02) and the generic default")
{
    const duelprov::OpponentProfile opp;
    const GameState s = MlState({ "Forest" }, { "Forest" });
    auto th = [&](const auto& prov) { const duelland::Thresholds t = prov.EarlyLandThresholds(s); return std::vector<int>{ t.always, t.ideal }; };
    CHECK(th(StompyDuel(opp)) == std::vector<int>{ 3, 6 });   // USER 2027-01-02: "increasing it to 6 is best"
    CHECK(th(MerfolkDuel(opp)) == std::vector<int>{ 3, 4 });
    CHECK(th(EnchantedEveningDuel(opp)) == std::vector<int>{ 3, 5 });
    CHECK(th(CycloneDuel(opp)) == std::vector<int>{ 4, 6 });
    CHECK(th(MidrangeBurnDuel(opp)) == std::vector<int>{ 3, 4 });
    const duelland::Thresholds g = duelland::DefaultThresholds();   // MTG_DUEL_LAND_ALWAYS / _IDEAL unset in the test run
    CHECK(g.always == 2);
    CHECK(g.ideal == 3);
}

TEST_CASE("s12fix-manaland: S10r__Stompy__EE__01 seq 32 -- Forest, Forest, Llanowar Elves out; Forest in hand")
{
    // Stompy passed holding Forest + Elvish Archdruid + Elvish Mystic (set11 FIX-QUEUE #2). Standing mana 3 (two Forests +
    // Llanowar): at Stompy's always (3), below its ideal (4); Enchanted Evening's list holds no land-drop punisher ->
    // forced: with MTG_DUEL_EARLY_LAND=1 the no-land plans (the pass, Archdruid alone) are not offered and Forest is played.
    const GameState s = MlState({ "Forest", "Forest", "Llanowar Elves" }, { "Elvish Mystic", "Forest", "Elvish Archdruid" });
    CHECK(duelland::StandingMana(s, 0) == 3);
    const duelprov::OpponentProfile opp;
    const StompyDuel stompy(opp);
    CHECK(duelland::Premise(s, stompy.EarlyLandThresholds(s), false) == 1);
    CHECK_FALSE(stompy.OpponentPunishesLandDrop(s));   // an empty decklist: no punisher
    // Seq 15 (T2, one Forest + Llanowar = 2 < 3): forced too.
    const GameState t2 = MlState({ "Forest", "Llanowar Elves" }, { "Forest", "Elvish Mystic", "Worldly Tutor", "Forest" });
    CHECK(duelland::Premise(t2, stompy.EarlyLandThresholds(t2), false) == 1);
}
