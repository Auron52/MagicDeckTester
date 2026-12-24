// W1-1 sub-batch D (2026-12-24): Wizards misc -- Archmage of Echoes (on-cast token copy + the Wizards provider's
// legend-keep prune, USER ruling), the WizardsProvider routing, Thassa's Oracle (devotion look, searched keep-on-top,
// alternate win), Triskaidekaphile (upkeep exact-hand win) and Harbinger of the Seas (nonbasic lands are Islands).
#include <doctest/doctest.h>
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr const char* kArchmage = "Archmage of Echoes";
constexpr const char* kThassa   = "Thassa's Oracle";
constexpr const char* kTrisk    = "Triskaidekaphile";
constexpr const char* kHarb     = "Harbinger of the Seas";
constexpr const char* kAzami    = "Azami, Lady of Scrolls";
constexpr const char* kPatron   = "Patron Wizard";

const CardDefinition& WDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card WCard(const char* name, int number)
{
    Card c = WDef(name).card;
    c.m_number = number;
    return c;
}
int WPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = WCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState WBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(WCard("Forest", 900 + k)); }
    return s;
}
int CountNamed(const GameState& s, const char* name, bool token)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name == name && p.is_token == token) { ++n; } }
    return n;
}
struct WSearchedScope
{
    bool saved = g_searched_play;
    WSearchedScope() { TurnSolver::SetSearchedPlay(true); }
    ~WSearchedScope() { TurnSolver::SetSearchedPlay(saved); }
};
Action WCast(const char* name, int legend_keep)
{
    Action a;
    a.kind        = Action::Kind::CastFromHand;
    a.card_name   = name;
    a.def         = &WDef(name);
    a.hand_index  = -1;
    a.cost        = WDef(name).card.m_mana_cost;
    a.card_mv     = WDef(name).card.m_mana_cost.ManaValue();
    a.legend_keep = static_cast<std::int8_t>(legend_keep);
    return a;
}
// Archmage #10 on the battlefield, Azami #20 in hand, five Islands for {2}{U}{U}{U}.
GameState ArchmageAzamiBoard()
{
    GameState s = WBase();
    WPut(s, kArchmage, 10);
    for (int k = 0; k < 5; ++k) { WPut(s, "Island", 50 + k); }
    s.players[0].hand.push_back(WCard(kAzami, 20));
    return s;
}
std::vector<int> AzamiKeeps(const GameState& s)
{
    std::vector<int> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name == kAzami) { out.push_back(a.legend_keep); } }
    std::sort(out.begin(), out.end());
    return out;
}
}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Archmage of Echoes: "Whenever you cast a Faerie or Wizard permanent spell, copy it." -- the copy resolves first, so it
// enters as a token copy (CastCopyWatcherMatches / CreateTokenCopyOfSpellEntering) before the original resolves.
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("W1-1 Archmage of Echoes: casting a Wizard permanent spell makes a token copy")
{
    GameState s = WBase();
    WPut(s, kArchmage, 10);
    FireOnCastTriggers(s, WDef(kPatron), 3);
    CHECK(CountNamed(s, kPatron, /*token=*/true) == 1);
    CHECK(CountNamed(s, kPatron, /*token=*/false) == 0);   // the original is still a spell
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_name == kPatron) { CHECK(p.entered_this_turn); } }
}

TEST_CASE("W1-1 Archmage of Echoes: no copy without an Archmage, for a non-Wizard, or for an opponent's Archmage")
{
    {
        GameState s = WBase();
        FireOnCastTriggers(s, WDef(kPatron), 3);
        CHECK(CountNamed(s, kPatron, true) == 0);
    }
    {
        GameState s = WBase();
        WPut(s, kArchmage, 10);
        FireOnCastTriggers(s, WDef("Island"), 0);   // a land is never a cast permanent spell of the subtypes
        CHECK(s.battlefield.size() == 1u);
    }
    {
        GameState s = WBase();
        WPut(s, kArchmage, 10, /*controller=*/1);
        FireOnCastTriggers(s, WDef(kPatron), 3);
        CHECK(CountNamed(s, kPatron, true) == 0);
    }
    {   // two Archmages: two copies
        GameState s = WBase();
        WPut(s, kArchmage, 10);
        WPut(s, kArchmage, 11);
        FireOnCastTriggers(s, WDef(kPatron), 3);
        CHECK(CountNamed(s, kPatron, true) == 2);
    }
}

// The legend rule after Archmage copies a legendary Wizard: the ENGINE searches both keeps (another deck might want the
// token); the WIZARDS PROVIDER prunes to keeping the card (USER 2026-12-24, verbatim: "Yeah, I think it's fine to just
// keep the card when you have a legend. I don't think there is any benefit to keeping the token in the deck." and
// "Technically that should probably be a provider prune rather than a forced decision, though, since it is possible
// some other deck could have a reason to keep the token.").
TEST_CASE("W1-1 Archmage legend keep: Generic searches both keeps, the Wizards provider keeps the card only")
{
    WSearchedScope searched;
    {
        const GameState s = ArchmageAzamiBoard();
        CHECK(AzamiKeeps(s) == std::vector<int>{ 1, 2 });
    }
    {
        static const WizardsProvider wiz;
        GameState s = ArchmageAzamiBoard();
        s.m_provider = &wiz;
        CHECK(AzamiKeeps(s) == std::vector<int>{ 2 });
    }
    {   // no Archmage: a lone legend, no keep twin
        GameState s = ArchmageAzamiBoard();
        s.battlefield.erase(s.battlefield.begin());
        CHECK(AzamiKeeps(s) == std::vector<int>{ 0 });
    }
}

TEST_CASE("W1-1 Archmage legend keep: the rollout applies keep-oldest (token) and keep-newest (card)")
{
    for (int keep : { 1, 2 })
    {
        CAPTURE(keep);
        GameState s = ArchmageAzamiBoard();
        TurnSolver::Plan plan;
        plan.actions = { WCast(kAzami, keep) };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(CountNamed(s, kAzami, /*token=*/true) == (keep == 1 ? 1 : 0));
        CHECK(CountNamed(s, kAzami, /*token=*/false) == (keep == 2 ? 1 : 0));
    }
}

TEST_CASE("W1-1 WizardsProvider: LegendKeepIndex keeps the nontoken copy; other providers are unchanged")
{
    GameState s = WBase();
    const int tok = WPut(s, kAzami, 30);
    s.battlefield[static_cast<std::size_t>(tok)].is_token = true;
    const int card = WPut(s, kAzami, 31);
    const WizardsProvider wiz;
    CHECK(wiz.LegendKeepIndex(s, 0, { tok, card }) == card);
    CHECK(wiz.LegendKeepCardOverTokenCopy(s, 0));
    const GenericProvider gen;
    CHECK_FALSE(gen.LegendKeepCardOverTokenCopy(s, 0));
}

TEST_CASE("W1-1 WizardsProvider routing: the Wizards cards route to Wizards (and its duel class); Harbinger alone does not")
{
    Decklist deck;
    for (const char* n : { kArchmage, kThassa, kTrisk, kHarb, kAzami, kPatron })
    { for (int k = 0; k < 4; ++k) { deck.mainboard.push_back(WCard(n, 0)); } }
    for (int k = 0; k < 36; ++k) { deck.mainboard.push_back(WCard("Island", 0)); }
    const DecisionProvider& gold = DetectDecisionProvider(deck);
    CHECK(std::string(gold.Name()) == "Wizards");
    const DecisionProvider* duel = duelprov::DuelProviderFor(gold, duelprov::OpponentProfile{});
    REQUIRE(duel != nullptr);
    CHECK(std::string(duel->DuelName()) == "WizardsDuel");

    Decklist merfolkish;
    for (int k = 0; k < 4; ++k) { merfolkish.mainboard.push_back(WCard(kHarb, 0)); }
    for (int k = 0; k < 56; ++k) { merfolkish.mainboard.push_back(WCard("Island", 0)); }
    CHECK(std::string(DetectDecisionProvider(merfolkish).Name()) != "Wizards");
}

// ---------------------------------------------------------------------------------------------------------------------
// Thassa's Oracle: look at the top X (X = devotion to blue), up to one back on top, the rest on the bottom in a random
// order; then win if X >= library size. The keep is the SEARCHED ETB-dig pick (g_scripted_etbdig_choice).
// ---------------------------------------------------------------------------------------------------------------------
namespace
{
// Thassa #10 ({U}{U}) + Archmage #11 ({4}{U}) on the battlefield: devotion to blue 3. Library top: Island, Mountain,
// Plains, then Forests (13 cards by default).
GameState ThassaBoard(int library_size = 13)
{
    GameState s = WBase();
    s.players[0].library = Library();
    const char* top[] = { "Island", "Mountain", "Plains" };
    for (int k = 0; k < library_size; ++k)
    { s.players[0].library.push_back(WCard(k < 3 ? top[k] : "Forest", 801 + k)); }
    WPut(s, kThassa, 10);
    WPut(s, kArchmage, 11);
    return s;
}
}   // namespace

TEST_CASE("W1-1 Thassa's Oracle: devotion look -- the pinned keep goes on top, the rest to the bottom")
{
    const CardParams& pp = WDef(kThassa).params;
    REQUIRE(DevotionTo(ThassaBoard(), 0, "U") == 3);
    std::vector<Card> examined = { WCard("Island", 801), WCard("Mountain", 802), WCard("Plains", 803) };
    const std::vector<int> cands = DevotionLookKeepCandidates(ThassaBoard(), 0, examined, 1);
    REQUIRE(cands.size() == 4u);          // three names + none-on-top
    CHECK(cands.back() == -1);
    for (std::size_t pin = 0; pin < cands.size(); ++pin)
    {
        CAPTURE(pin);
        GameState s = ThassaBoard();
        const std::size_t lib0 = s.players[0].library.size();
        g_scripted_etbdig_choice = static_cast<int>(pin);
        ResolveEtbDevotionLook(s, 0, pp, kThassa);
        CHECK(g_scripted_etbdig_choice == -1);   // consumed
        CHECK(s.players[0].library.size() == lib0);
        CHECK_FALSE(s.won_by_effect);
        const Card& top = s.players[0].library.front();
        if (cands[pin] < 0) { CHECK(top.m_name == "Forest"); }
        else                { CHECK(top.m_number == examined[static_cast<std::size_t>(cands[pin])].m_number); }
        // the three looked-at cards not kept are at the bottom
        int bottom_looked = 0;
        for (std::size_t i = lib0 - 3; i < lib0; ++i)
        { if (s.players[0].library[i].m_number >= 801 && s.players[0].library[i].m_number <= 803) { ++bottom_looked; } }
        CHECK(bottom_looked == (cands[pin] < 0 ? 3 : 2));
    }
}

TEST_CASE("W1-1 Thassa's Oracle: wins when devotion >= library size, only then")
{
    const CardParams& pp = WDef(kThassa).params;
    {   // devotion 3, library 3: win
        GameState s = ThassaBoard(3);
        ResolveEtbDevotionLook(s, 0, pp, kThassa);
        CHECK(s.won_by_effect);
        CHECK(s.players[0].library.size() == 3u);
    }
    {   // devotion 3, library 4: no win
        GameState s = ThassaBoard(4);
        ResolveEtbDevotionLook(s, 0, pp, kThassa);
        CHECK_FALSE(s.won_by_effect);
    }
    {   // empty library: win
        GameState s = ThassaBoard(0);
        ResolveEtbDevotionLook(s, 0, pp, kThassa);
        CHECK(s.won_by_effect);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Triskaidekaphile: "At the beginning of your upkeep, if you have exactly thirteen cards in your hand, you win the game."
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("W1-1 Triskaidekaphile: exactly thirteen cards at upkeep wins; twelve or fourteen do not")
{
    for (int n : { 12, 13, 14 })
    {
        CAPTURE(n);
        GameState s = WBase();
        WPut(s, kTrisk, 10);
        for (int k = 0; k < n; ++k) { s.players[0].hand.push_back(WCard("Island", 200 + k)); }
        ResolveUpkeepWinExactHand(s);
        CHECK(s.won_by_effect == (n == 13));
    }
    {   // the opponent's Triskaidekaphile does not win for us
        GameState s = WBase();
        WPut(s, kTrisk, 10, /*controller=*/1);
        for (int k = 0; k < 13; ++k) { s.players[0].hand.push_back(WCard("Island", 200 + k)); }
        ResolveUpkeepWinExactHand(s);
        CHECK_FALSE(s.won_by_effect);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Harbinger of the Seas: "Nonbasic lands are Islands." -- either player's Harbinger, either player's nonbasic land.
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("W1-1 Harbinger of the Seas: nonbasic lands are Islands, basics are untouched")
{
    for (int harb_ctl : { 0, 1 })
    {
        CAPTURE(harb_ctl);
        GameState s = WBase();
        s.deck_has_islandize = true;
        const int cavern = WPut(s, "Cavern of Souls", 60);
        const int forest = WPut(s, "Forest", 61);
        const int island = WPut(s, "Island", 62);
        CHECK_FALSE(LandTypeChangedToIsland(s, s.battlefield[static_cast<std::size_t>(cavern)]));
        WPut(s, kHarb, 10, harb_ctl);
        CHECK(LandTypeChangedToIsland(s, s.battlefield[static_cast<std::size_t>(cavern)]));
        CHECK_FALSE(LandTypeChangedToIsland(s, s.battlefield[static_cast<std::size_t>(forest)]));
        CHECK_FALSE(LandTypeChangedToIsland(s, s.battlefield[static_cast<std::size_t>(island)]));
    }
}
