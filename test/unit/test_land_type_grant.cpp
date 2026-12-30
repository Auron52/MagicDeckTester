// Layer-4 land-type grants (Last Stand, 2026-12-24): Prismatic Omen / Dryad of the Ilysian Grove / Leyline of the
// Guildpact ("lands you control are every basic land type") and Urborg / Yavimaya ("each land is a <type>"), read on
// demand by LandTypeGrantMask; the subtype reader (LandHasSubtypeNow), the CR 305.6 mana (EffectiveProduces /
// EffectiveProducesFor), the held-fetchland face (ManaGrant), the pending-grantor colour widening, the real payer,
// and the setup hard stops.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsLtg()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefLtg(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardLtg(const std::string& name, int number)
{
    Card c = DefLtg(name).card;
    c.m_number = number;
    return c;
}

void PutLtg(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card              = CardLtg(name, number);
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    p.tapped            = tapped;
    s.battlefield.push_back(p);
}

GameState BaseLtg()
{
    static const VialProvider vp;
    EnsureCardsLtg();
    GameState s;
    s.m_provider          = &vp;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(CardLtg("Swamp", 900 + k)); }
    return s;
}

const Permanent& AtNum(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return p; } }
    FAIL("no permanent ", number);
    return s.battlefield.front();
}

bool Makes(const std::vector<Color>& v, Color c) { return std::find(v.begin(), v.end(), c) != v.end(); }

}   // namespace

TEST_CASE("land-type grant: Prismatic Omen makes our lands every basic type, on demand, and nothing off the battlefield")
{
    GameState s = BaseLtg();
    PutLtg(s, "Forest", 1);
    PutLtg(s, "Forest", 2, /*controller=*/1);
    CHECK_FALSE(LandHasSubtypeNow(s, AtNum(s, 1), "Swamp"));
    PutLtg(s, "Prismatic Omen", 3);
    for (const char* t : { "Plains", "Island", "Swamp", "Mountain", "Forest" })
    { CHECK(LandHasSubtypeNow(s, AtNum(s, 1), t)); }
    CHECK_FALSE(LandHasSubtypeNow(s, AtNum(s, 2), "Swamp"));          // the opponent's land: "lands YOU control"
    CHECK(ControlledBasicLandTypeCount(s, 0) == 5);
    CHECK(CountControlledLandsWithSubtype(s, 0, "Island") == 1);
    // A library Forest is not a Plains (printed types only off the battlefield).
    CHECK_FALSE(CardHasSubtype(DefLtg("Forest").card, "Plains"));
    // The Omen leaves: nothing is left behind (on demand, so no refresh is needed).
    s.battlefield.erase(s.battlefield.begin() + 2);
    CHECK_FALSE(LandHasSubtypeNow(s, AtNum(s, 1), "Swamp"));
    // The deck stamp gates the walk.
    PutLtg(s, "Prismatic Omen", 3);
    s.deck_has_land_type_grant = false;
    CHECK_FALSE(LandHasSubtypeNow(s, AtNum(s, 1), "Swamp"));
}

TEST_CASE("land-type grant: Urborg and Yavimaya reach every land, both players, themselves included")
{
    GameState s = BaseLtg();
    PutLtg(s, "Island", 1);
    PutLtg(s, "Mountain", 2, /*controller=*/1);
    PutLtg(s, "Urborg, Tomb of Yawgmoth", 3);
    CHECK(LandHasSubtypeNow(s, AtNum(s, 1), "Swamp"));
    CHECK(LandHasSubtypeNow(s, AtNum(s, 2), "Swamp"));
    CHECK(LandHasSubtypeNow(s, AtNum(s, 3), "Swamp"));
    CHECK_FALSE(LandHasSubtypeNow(s, AtNum(s, 2), "Forest"));
    PutLtg(s, "Yavimaya, Cradle of Growth", 4, /*controller=*/1);
    CHECK(LandHasSubtypeNow(s, AtNum(s, 1), "Forest"));
    CHECK(LandTypeGrantMask(s, 0) == ((1 << 2) | (1 << 4)));
    CHECK(LandTypeGrantMask(s, 1) == ((1 << 2) | (1 << 4)));
}

TEST_CASE("land-type grant: CR 305.6 mana -- printed colours first, then the granted ones")
{
    GameState s = BaseLtg();
    PutLtg(s, "Overgrown Tomb", 1);
    const CardDefinition& tomb = DefLtg("Overgrown Tomb");
    CHECK(EffectiveProducesFor(s, 0, tomb, &AtNum(s, 1)).size() == 2);
    PutLtg(s, "Prismatic Omen", 2);
    const std::vector<Color>& v = EffectiveProducesFor(s, 0, tomb, &AtNum(s, 1));
    REQUIRE(v.size() == 5);
    CHECK(v[0] == Color::Black);
    CHECK(v[1] == Color::Green);
    for (Color c : { Color::White, Color::Blue, Color::Red }) { CHECK(Makes(v, c)); }
    // The hand-fixing estimate keeps the printed colours.
    CHECK(EffectiveProduces(s, 0, tomb, /*in_hand=*/true).size() == 2);
    // Urborg alone: a Forest also makes {B}.
    GameState u = BaseLtg();
    PutLtg(u, "Forest", 1);
    PutLtg(u, "Urborg, Tomb of Yawgmoth", 2);
    const std::vector<Color>& f = EffectiveProducesFor(u, 0, DefLtg("Forest"), &AtNum(u, 1));
    REQUIRE(f.size() == 2);
    CHECK(f[0] == Color::Green);
    CHECK(f[1] == Color::Black);
}

TEST_CASE("land-type grant: a held fetchland gains the granted colours as a mana source and keeps no printed mana")
{
    GameState s = BaseLtg();
    PutLtg(s, "Polluted Delta", 1);
    {
        const ManaGrant g = LiveManaGrant(s, 0);
        const CardDefinition* d = ManaDefOf(s, AtNum(s, 1), g);
        REQUIRE(d != nullptr);
        CHECK(d == &DefLtg("Polluted Delta"));   // no grant: the real (non-source) definition
        CHECK(EffectiveProducesFor(s, 0, *d, &AtNum(s, 1)).empty());
    }
    PutLtg(s, "Prismatic Omen", 2);
    const ManaGrant g = LiveManaGrant(s, 0);
    const CardDefinition* d = ManaDefOf(s, AtNum(s, 1), g);
    REQUIRE(d != nullptr);
    CHECK(d->tmpl == CardTemplate::BasicLand);
    CHECK(EffectiveProducesFor(s, 0, *d, &AtNum(s, 1)).size() == 5);
}

TEST_CASE("land-type grant: the real payer pays {W}{U}{B}{R}{G} off five Forests only under Prismatic Omen")
{
    ManaCost wubrg;
    wubrg.white = wubrg.blue = wubrg.black = wubrg.red = wubrg.green = 1;
    GameState s = BaseLtg();
    for (int i = 1; i <= 5; ++i) { PutLtg(s, "Forest", i); }
    {
        GameState c = s;
        CHECK_FALSE(TapForCostDirect(c, wubrg, /*for_creature=*/false));
    }
    PutLtg(s, "Prismatic Omen", 6);
    GameState c = s;
    CHECK(TapForCostDirect(c, wubrg, /*for_creature=*/false));
}

TEST_CASE("land-type grant: a grantor in hand widens the pending colour mask until it is on the battlefield")
{
    GameState s = BaseLtg();
    PutLtg(s, "Forest", 1);
    CHECK(PendingLandAuraColorMask(s) == 0);
    s.players[0].hand.push_back(CardLtg("Prismatic Omen", 10));
    CHECK(PendingLandTypeGrantMask(s) == 0x1F);
    CHECK((PendingLandAuraColorMask(s) & 0x1F) == 0x1F);
    CHECK(IsPendingColorInstaller(DefLtg("Prismatic Omen")));
    CHECK(IsPendingColorInstaller(DefLtg("Urborg, Tomb of Yawgmoth")));
    CHECK_FALSE(IsPendingColorInstaller(DefLtg("Forest")));
    PutLtg(s, "Prismatic Omen", 11);
    CHECK(PendingLandTypeGrantMask(s) == 0);
}

TEST_CASE("land-type grant: the setup hard stops (non-plain mana land, Islandize, a mainboard Leyline)")
{
    EnsureCardsLtg();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Last Stand/Last Stand.cod"));
    CHECK(GoldFishRunner::LandTypeGrantSelfGuard(deck, /*islandize=*/false).empty());
    CHECK(GoldFishRunner::LandTypeGrantSelfGuard(deck, /*islandize=*/true).find("Islandize") != std::string::npos);
    Decklist pain = deck;
    pain.mainboard.push_back(CardLtg("Karplusan Forest", 0));
    CHECK(GoldFishRunner::LandTypeGrantSelfGuard(pain, false).find("Karplusan Forest") != std::string::npos);
    Decklist ley = deck;
    ley.mainboard.push_back(CardLtg("Leyline of the Guildpact", 0));
    CHECK(GoldFishRunner::LandTypeGrantSelfGuard(ley, false).find("LEYLINE") == 0);
}

TEST_CASE("Farseek: a Plains, Island, Swamp or Mountain card -- typed nonbasics and Triomes yes, Forest-only no")
{
    EnsureCardsLtg();
    const LandSearchSpec spec = LandSearchSpecOf(DefLtg("Farseek").params);
    CHECK(spec.subtypes_any != 0);
    for (const char* ok : { "Mountain", "Plains", "Island", "Swamp", "Overgrown Tomb", "Ketria Triome",
                            "Indatha Triome", "Watery Grave" })
    { CHECK_MESSAGE(LandSearchLegal(&DefLtg(ok), spec), ok); }
    for (const char* no : { "Forest", "Dryad Arbor", "Krosan Verge", "Polluted Delta", "Urborg, Tomb of Yawgmoth" })
    { CHECK_MESSAGE(!LandSearchLegal(&DefLtg(no), spec), no); }
}

TEST_CASE("Ignis Scientia: the ETB dig puts a land onto the battlefield TAPPED and the rest on the bottom")
{
    GameState s = BaseLtg();
    { std::vector<Card> none; s.players[0].library.assign(none.begin(), none.end()); }
    s.players[0].library.push_back(CardLtg("Prismatic Omen", 50));
    s.players[0].library.push_back(CardLtg("Ketria Triome", 51));
    s.players[0].library.push_back(CardLtg("Farseek", 52));
    for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(CardLtg("Farseek", 60 + k)); }
    const std::size_t hand_before = s.players[0].hand.size();
    REQUIRE(PerformEtbDig(s, 0, DefLtg("Ignis Scientia").params, nullptr));
    CHECK(s.players[0].hand.size() == hand_before);   // not to hand
    const Permanent& t = AtNum(s, 51);
    CHECK(t.tapped);
    CHECK(t.controller_index == 0);
    CHECK(s.players[0].library.size() == 7);          // 8 - the land; the other 5 looked-at went to the bottom
}

TEST_CASE("Last Stand: five clauses in printed order under Dryad of the Ilysian Grove; the lethally damaged Dryad dies only after")
{
    GameState s = BaseLtg();
    for (int i = 1; i <= 4; ++i) { PutLtg(s, "Forest", i); }
    PutLtg(s, "Dryad of the Ilysian Grove", 20);
    s.players[0].hand.push_back(CardLtg("Last Stand", 30));
    s.players[0].hand.push_back(CardLtg("Forest", 31));
    const std::size_t hand0 = s.players[0].hand.size();
    const std::size_t gy0   = s.players[0].graveyard.size();
    const int life0 = s.players[0].life;
    CHECK(PerLandTypeCastLegal(s, 0, DefLtg("Last Stand").params, 20, false));
    ResolvePerLandTypeSpell(s, 0, DefLtg("Last Stand"), 20);
    CHECK(s.players[1].life == 20 - 8);                  // 4 Swamps (Dryad's grant) x 2
    CHECK(s.players[0].life == life0 + 8);               // 4 Plains x 2 -- counted while the Dryad still lived
    int saps = 0;
    for (const Permanent& q : s.battlefield) { if (q.is_token && q.card.IsCreature()) { ++saps; } }
    CHECK(saps == 4);                                    // 4 Forests
    CHECK(s.players[0].hand.size() == hand0);            // drew 4, discarded 4
    bool dryad = false;
    for (const Permanent& q : s.battlefield) { if (q.card.m_number == 20) { dryad = true; } }
    CHECK_FALSE(dryad);                                  // 4 Mountains of damage to a 2/4: died after resolution
    CHECK(s.players[0].graveyard.size() == gy0 + 5);     // the 4 discards + the Dryad
}

TEST_CASE("Last Stand: a creature target is required (CR 601.2c); either side is legal")
{
    GameState s = BaseLtg();
    const CardParams& p = DefLtg("Last Stand").params;
    PutLtg(s, "Forest", 1);
    CHECK(PerLandTypeNeedsCreatureTarget(p));
    CHECK_FALSE(PerLandTypeCastLegal(s, 0, p, 0, false));
    CHECK_FALSE(PerLandTypeCastLegal(s, 0, p, 0, true));
    PutLtg(s, "Dryad Arbor", 5);
    CHECK(PerLandTypeCastLegal(s, 0, p, 5, false));       // our own creature land
    CHECK_FALSE(PerLandTypeCastLegal(s, 0, p, 0, false)); // no opponent creature for the opponent variant
    CHECK(PerLandTypeCastLegal(s, 0, p, 0, true));        // human: any legal creature
    PutLtg(s, "Dryad of the Ilysian Grove", 6, /*controller=*/1);
    CHECK(PerLandTypeCastLegal(s, 0, p, 0, false));
    CHECK(PerLandTypeOppTargetIndex(s, 0) >= 0);
}

TEST_CASE("Last Stand's discard is one UNORDERED set: multisets of hand classes, counted exactly")
{
    GameState s = BaseLtg();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(CardLtg("Forest", 40));
    s.players[0].hand.push_back(CardLtg("Forest", 41));
    s.players[0].hand.push_back(CardLtg("Farseek", 42));
    s.players[0].hand.push_back(CardLtg("Last Stand", 43));
    const auto c2 = DiscardSetCandidates(s, 0, 2);
    CHECK(c2.size() == 4);                               // FF, F+Farseek, F+LS, Farseek+LS
    CHECK(DiscardSetCount({ 2, 1, 1 }, 2) == 4);
    CHECK(DiscardSetCount({ 2, 1, 1 }, 3) == 3);         // FF+Farseek, FF+LS, F+Farseek+LS
    CHECK(DiscardSetCandidates(s, 0, 3).size() == 3);
    CHECK(DiscardSetCandidates(s, 0, 9).size() == 1);    // more than the hand: the whole hand
    for (const auto& c : c2)
    {
        CHECK(c.size() == 2);
        CHECK(c[0] != c[1]);
    }
}

TEST_CASE("Mind Sludge: N = our Swamps; the opponent discards by its own rule, we discard one unordered set")
{
    GameState s = BaseLtg();
    s.deck_has_land_type_grant = true;
    for (int i = 1; i <= 3; ++i) { PutLtg(s, "Forest", i); }
    PutLtg(s, "Prismatic Omen", 10);                     // our three Forests are Swamps too
    const CardDefinition& ms = DefLtg("Mind Sludge");
    CHECK(IsDiscardTargetPlayerSpell(ms.params));
    for (int k = 0; k < 5; ++k) { s.players[1].hand.push_back(CardLtg(k < 2 ? "Swamp" : "Last Stand", 100 + k)); }
    ResolveDiscardTargetPlayerSpell(s, 0, ms, /*target_player=*/1, "");
    CHECK(s.players[1].hand.size() == 2);                // 3 discarded (oldest first: no free-turn rule here)
    for (int k = 0; k < 4; ++k) { s.players[0].hand.push_back(CardLtg("Plains", 40 + k)); }
    ResolveDiscardTargetPlayerSpell(s, 0, ms, /*target_player=*/0, "");
    CHECK(s.players[0].hand.size() == 1);                // we discard 3 of our 4
    CHECK(DiscardSetHost(ms.params, 0));
    CHECK_FALSE(DiscardSetHost(ms.params, 1));
}

TEST_CASE("Mind Sludge lock predicate: can its discards empty the opponent's nonland hand")
{
    GameState s = BaseLtg();
    const CardParams& p = DefLtg("Mind Sludge").params;
    PutLtg(s, "Swamp", 1);
    PutLtg(s, "Swamp", 2);
    s.players[1].hand.push_back(CardLtg("Last Stand", 100));
    s.players[1].hand.push_back(CardLtg("Swamp", 101));
    s.players[1].hand.push_back(CardLtg("Last Stand", 102));
    CHECK(OptimisticLandSubtypeCount(s, 0, "Swamp") == 3);   // two Swamps + a land drop
    CHECK(MindSludgeCanLock(s, 0, p));                       // 3 oldest-first discards reach both nonlands
    s.players[1].hand.push_back(CardLtg("Last Stand", 103));
    CHECK_FALSE(MindSludgeCanLock(s, 0, p));                 // the fourth card is a nonland it keeps
    s.players[1].hand.clear();
    s.players[1].hand.push_back(CardLtg("Swamp", 104));
    CHECK_FALSE(MindSludgeCanLock(s, 0, p));                 // nothing to strip
}

TEST_CASE("Global Ruin: the keep-set menu is the images of a type -> land choice; the rest is sacrificed")
{
    GameState s = BaseLtg();
    PutLtg(s, "Forest", 1);
    PutLtg(s, "Forest", 2);
    PutLtg(s, "Plains", 3);
    PutLtg(s, "Krosan Verge", 4);                         // no basic type: always sacrificed
    PutLtg(s, "Swamp", 50, /*controller=*/1);
    PutLtg(s, "Krosan Verge", 51, /*controller=*/1);
    const std::vector<std::vector<int>> menu = GlobalRuinKeepMenu(s, 0);
    REQUIRE(menu.size() == 1);                            // one Forest (either copy: one class) + the Plains
    CHECK(menu[0].size() == 2);
    CHECK(GlobalRuinCanLock(s, 0) == false);              // the opponent's Swamp has a basic type
    ResolveGlobalRuin(s, 0, DefLtg("Global Ruin"), "");
    std::vector<int> left;
    for (const Permanent& q : s.battlefield) { left.push_back(q.card.m_number); }
    std::sort(left.begin(), left.end());
    CHECK(left == std::vector<int>{ 1, 3, 50 });
}

TEST_CASE("Global Ruin under Prismatic Omen: every subset is legal; the provider keeps the maximal one; lock predicate")
{
    GameState s = BaseLtg();
    s.deck_has_land_type_grant = true;
    PutLtg(s, "Forest", 1);
    PutLtg(s, "Island", 2);
    PutLtg(s, "Plains", 3);
    PutLtg(s, "Prismatic Omen", 10);
    std::vector<std::vector<int>> menu = GlobalRuinKeepMenu(s, 0);
    CHECK(menu.size() == 7);                              // every nonempty subset of three distinct lands
    GlobalRuinKeepMaximalOnly(menu);
    REQUIRE(menu.size() == 1);
    CHECK(menu[0].size() == 3);
    ResolveGlobalRuin(s, 0, DefLtg("Global Ruin"), GlobalRuinPin({ 2 }));   // keep only the Island
    int lands = 0;
    for (const Permanent& q : s.battlefield) { if (q.card.IsLand()) { ++lands; } }
    CHECK(lands == 1);
    PutLtg(s, "Krosan Verge", 51, /*controller=*/1);
    CHECK(GlobalRuinCanLock(s, 0));                       // a typeless opponent board
}

TEST_CASE("Unordered discard fold: a simultaneous discard of two is one SET unless madness can observe the order")
{
    for (const bool madness : { false, true })
    {
        GameState s = BaseLtg();
        s.deck_has_madness = madness;
        s.players[0].hand.push_back(CardLtg("Forest", 40));
        s.players[0].hand.push_back(CardLtg("Forest", 41));
        s.players[0].hand.push_back(CardLtg("Plains", 42));
        g_scripted_putback_choice = -1;
        ResolvePutBackFromHand(s, 0, 2, "Faithless Looting", /*discard_instead=*/true);
        CHECK(s.players[0].hand.size() == 1);
        // {Forest, Forest} and {Forest, Plains} as sets; the ordered list also has (Plains, Forest).
        CHECK(g_putback_resolved_w == (madness ? 3 : 2));
    }
}
