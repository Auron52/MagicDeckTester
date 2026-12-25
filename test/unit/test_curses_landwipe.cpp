// Unit tests for the Curses LAND WIPES (2026-12-24, integrator int-b; docs/design/analysis-Curses.md):
//   * Jokulhaups (`destroy_all_artifacts_creatures_lands`): one simultaneous destroy of every artifact, creature and
//     land on both sides; our untapped lands float first; an Aura on a destroyed host is binned; indestructible stays.
//   * Wildfire (`each_player_sacrifices_lands` 4 + `damage_all_creatures` 4): the identity-folded multiset menu of
//     our four, the opponent heads' oldest four, then 4 damage to each creature (dealt ONCE, after the sacrifices);
//     the searched chosen_x axis; the human `sacrifice` clicks.
//   * The land-drop position (deck_has_land_wipe / PutsLandfallWatcher) and the free-turn lock trait.
//   * The CursesProvider rules, called as the free functions they are until the merge (CursesWipe*).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/FreeTurns.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& LwDef(const char* name)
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
Card LwCard(const char* name, int number)
{
    Card c = LwDef(name).card;
    c.m_number = number;
    return c;
}
int LwPut(GameState& s, const char* name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = LwCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int LwPutBear(GameState& s, int number, int controller, int toughness = 2)
{
    Permanent p;
    p.card.m_name = "Test Bear";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = 2;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState LwBase()
{
    LwDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
const Permanent* LwByNum(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
template <class Zone>
int LwCount(const Zone& zone, const char* name)
{
    int n = 0;
    for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } }
    return n;
}
std::multiset<std::string> LwOwnLands(const GameState& s)
{
    std::multiset<std::string> out;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 0 && p.card.IsLand()) { out.insert(p.card.m_name.str()); } }
    return out;
}
std::multiset<std::string> LwKept(const GameState& s, const std::vector<int>& pick)
{
    std::multiset<std::string> out;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index != 0 || !p.card.IsLand()) { continue; }
        if (std::find(pick.begin(), pick.end(), i) == pick.end()) { out.insert(p.card.m_name.str()); }
    }
    return out;
}
Decklist LwDeck(const std::vector<std::string>& extra)
{
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(LwDef("Forest").card); }
    for (const std::string& n : extra) { deck.mainboard.push_back(LwDef(n.c_str()).card); }
    return deck;
}
}   // namespace

TEST_CASE("Land wipes: card data matches Scryfall and carries the modelled params")
{
    const CardDefinition& j = LwDef("Jokulhaups");
    const CardDefinition& w = LwDef("Wildfire");
    for (const CardDefinition* d : { &j, &w })
    {
        CHECK(d->card.IsSorcery());
        CHECK(d->card.m_mana_cost.ManaValue() == 6);
        CHECK(d->card.m_mana_cost.red == 2);
        CHECK(d->card.m_mana_cost.generic == 4);
    }
    CHECK(j.params.destroy_all_artifacts_creatures_lands);
    CHECK(j.params.each_player_sacrifices_lands == 0);
    CHECK(w.params.each_player_sacrifices_lands == 4);
    CHECK(w.params.damage_all_creatures == 4);
    CHECK_FALSE(w.params.destroy_all_artifacts_creatures_lands);
    CHECK(SweepDamageAmount(GameState{}, w) == 0);   // the resolver deals it, after the sacrifices
    CHECK(SweepDamageAmount(GameState{}, LwDef("Pyroclasm")) == 2);   // every other sweeper unchanged
}

TEST_CASE("Jokulhaups: every artifact, creature and land on both sides is destroyed; Sprawl binned; untapped lands float")
{
    GameState s = LwBase();
    const int forest = 100;
    LwPut(s, "Forest", forest, 0, /*tapped=*/true);
    LwPut(s, "Mountain", 101);                              // untapped: floats {R} first
    LwPut(s, "Swamp", 102, 0, /*tapped=*/true);
    const int sprawl = LwPut(s, "Utopia Sprawl", 103);
    s.battlefield[static_cast<std::size_t>(sprawl)].aura_attached_to = forest;
    LwPut(s, "Birds of Paradise", 104);
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 0, 1);
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 1, 1);
    LwPutBear(s, GameState::kFirstOppSpawnNumber, 1);       // a spawn body
    const ManaPool before = s.floating_mana;
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, LwDef("Jokulhaups"));
    CHECK(s.battlefield.empty());
    CHECK(s.floating_mana.red == before.red + 1);
    CHECK(s.floating_mana.Total() == before.Total() + 1);   // only the untapped Mountain floated
    CHECK(LwCount(s.players[0].graveyard, "Utopia Sprawl") == 1);   // CR 704.5m
    CHECK(LwCount(s.players[0].graveyard, "Birds of Paradise") == 1);
    CHECK(LwCount(s.players[0].graveyard, "Forest") == 1);
    CHECK(LwCount(s.players[0].graveyard, "Mountain") == 1);
    CHECK(LwCount(s.players[1].graveyard, "Mountain") == 2);
    CHECK(LwCount(s.players[1].graveyard, "Test Bear") == 0);   // a token ceases to exist
}

TEST_CASE("Jokulhaups: an untapped Sprawl host floats both its mana; an indestructible creature survives")
{
    GameState s = LwBase();
    LwPut(s, "Forest", 100);
    const int sprawl = LwPut(s, "Utopia Sprawl", 101);
    s.battlefield[static_cast<std::size_t>(sprawl)].aura_attached_to = 100;
    s.battlefield[static_cast<std::size_t>(sprawl)].chosen_color = static_cast<int>(Color::Red);
    const int bear = LwPutBear(s, 300, 1);
    s.battlefield[static_cast<std::size_t>(bear)].card.AddKeyword(Keyword::Indestructible);
    const int before = s.floating_mana.Total();
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, LwDef("Jokulhaups"));
    CHECK(s.floating_mana.Total() == before + 2);   // Forest {G} + the Sprawl's extra mana ride the tap
    CHECK(LwByNum(s, 300) != nullptr);              // CR 702.12b
    CHECK(LwByNum(s, 100) == nullptr);
    CHECK(LwByNum(s, 101) == nullptr);
}

TEST_CASE("Wildfire menu: identity-folded multisets of four; four or fewer lands is one pick of all")
{
    GameState s = LwBase();
    for (int k = 0; k < 4; ++k) { LwPut(s, "Forest", 100 + k); }
    LwPut(s, "Mountain", 104);
    LwPut(s, "Swamp", 105);
    const auto picks = EachPlayerSacLandsPicks(s, 0, 4);
    CHECK(picks.size() == 4);   // FFFF, FFFM, FFFS, FFMS
    std::set<std::multiset<std::string>> keeps;
    for (const auto& p : picks) { CHECK(p.size() == 4); keeps.insert(LwKept(s, p)); }
    CHECK(keeps.size() == picks.size());
    GameState t = LwBase();
    for (int k = 0; k < 3; ++k) { LwPut(t, "Forest", 100 + k); }
    REQUIRE(EachPlayerSacLandsPicks(t, 0, 4).size() == 1);
    CHECK(EachPlayerSacLandsPicks(t, 0, 4)[0].size() == 3);
    // F-L1: a tapped twin is sacrificed before an untapped one.
    GameState u = LwBase();
    LwPut(u, "Forest", 100);
    LwPut(u, "Forest", 101, 0, /*tapped=*/true);
    for (int k = 0; k < 4; ++k) { LwPut(u, "Mountain", 110 + k); }
    for (const auto& p : EachPlayerSacLandsPicks(u, 0, 4))
    {
        const bool takes_untapped = std::find(p.begin(), p.end(), 0) != p.end();
        const bool takes_tapped   = std::find(p.begin(), p.end(), 1) != p.end();
        CHECK((!takes_untapped || takes_tapped));
    }
}

TEST_CASE("Wildfire width: an upper bound counting the land drop, a land put, a land Aura and a fetch crack")
{
    GameState s = LwBase();
    for (int k = 0; k < 3; ++k) { LwPut(s, "Forest", 100 + k); }
    LwPut(s, "Mountain", 103);
    LwPut(s, "Mountain", 104);
    const int bare = EachPlayerSacLandsPickCount(s, 0, 4);
    CHECK(bare == static_cast<int>(EachPlayerSacLandsPicks(s, 0, 4).size()));
    GameState t = s;
    t.players[0].lands_played_this_turn = 0;
    t.players[0].hand.push_back(LwCard("Swamp", 400));
    t.players[0].hand.push_back(LwCard("Cultivate", 401));
    t.players[0].hand.push_back(LwCard("Utopia Sprawl", 402));
    LwPut(t, "Wooded Foothills", 105);
    // Every real resolution board the line can reach is bounded: e.g. land drop Swamp + a Foothills crack for a
    // Stomping Ground + Cultivate's Mountain + Sprawl on a Forest.
    GameState r = s;
    LwPut(r, "Swamp", 400);
    LwPut(r, "Stomping Ground", 106);
    LwPut(r, "Mountain", 107, 0, /*tapped=*/true);
    const int sp = LwPut(r, "Utopia Sprawl", 402);
    r.battlefield[static_cast<std::size_t>(sp)].aura_attached_to = 100;
    CHECK(EachPlayerSacLandsPickCount(t, 0, 4) >= static_cast<int>(EachPlayerSacLandsPicks(r, 0, 4).size()));
    CHECK(EachPlayerSacLandsPickCount(t, 0, 4) > bare);
}

// 2d review finding 2: the node has no land in hand, but Kodama's Reach puts a Mountain onto the battlefield and a Swamp
// into hand, which the open drop then plays (and a Diabolic Tutor can fetch a land to play). The width must bound the
// resolution menu, or picks past the node's count are unreachable.
TEST_CASE("Wildfire width: a land search to hand opens the drop; Reach counts both of its lands")
{
    GameState s = LwBase();
    s.players[0].lands_played_this_turn = 0;
    LwPut(s, "Forest", 100);
    LwPut(s, "Forest", 101);
    LwPut(s, "Forest", 102);
    const int sp = LwPut(s, "Utopia Sprawl", 103);
    s.battlefield[static_cast<std::size_t>(sp)].aura_attached_to = 102;
    LwPut(s, "Overgrown Tomb", 104);
    LwPut(s, "Overgrown Tomb", 105);
    LwPut(s, "Savage Lands", 106);
    LwPut(s, "Blood Crypt", 107);
    LwPut(s, "Birds of Paradise", 108);
    GameState t = s;
    t.players[0].hand.push_back(LwCard("Kodama's Reach", 400));
    t.players[0].hand.push_back(LwCard("Wildfire", 401));
    // Resolution board: Reach's Mountain (tapped) put, its Swamp played as the drop.
    GameState r = s;
    LwPut(r, "Mountain", 402, 0, /*tapped=*/true);
    LwPut(r, "Swamp", 403);
    const int reach_menu = static_cast<int>(EachPlayerSacLandsPicks(r, 0, 4).size());
    CHECK(reach_menu > static_cast<int>(EachPlayerSacLandsPicks(s, 0, 4).size()));
    CHECK(EachPlayerSacLandsPickCount(t, 0, 4) >= reach_menu);
    // Diabolic Tutor for a land, played with the open drop.
    GameState u = s;
    u.players[0].hand.push_back(LwCard("Diabolic Tutor", 410));
    u.players[0].hand.push_back(LwCard("Wildfire", 411));
    GameState ru = s;
    LwPut(ru, "Mountain", 412);
    CHECK(EachPlayerSacLandsPickCount(u, 0, 4) >= static_cast<int>(EachPlayerSacLandsPicks(ru, 0, 4).size()));
    // The drop already used: the tutor adds nothing (no way to play the land this turn).
    GameState used = u; used.players[0].lands_played_this_turn = 1;
    CHECK(EachPlayerSacLandsPickCount(used, 0, 4) == static_cast<int>(EachPlayerSacLandsPicks(s, 0, 4).size()));
}

TEST_CASE("Wildfire resolution: our pinned four, the opponent's oldest four, then 4 damage to each creature once")
{
    GameState s = LwBase();
    for (int k = 0; k < 4; ++k) { LwPut(s, "Forest", 100 + k); }
    LwPut(s, "Mountain", 104);
    LwPut(s, "Swamp", 105);
    LwPut(s, "Birds of Paradise", 106);
    for (int k = 0; k < 5; ++k) { LwPut(s, "Mountain", opponentdeck::kNumberBase + k, 1); }
    const int big = LwPutBear(s, GameState::kFirstOppSpawnNumber, 1, /*toughness=*/5);
    LwPutBear(s, GameState::kFirstOppSpawnNumber + 1, 1, /*toughness=*/4);
    const auto picks = EachPlayerSacLandsPicks(s, 0, 4);
    REQUIRE(picks.size() >= 2);
    GameState a = s, b = s;
    ResolveEachPlayerSacrificesLands(a, 0, LwDef("Wildfire"), 0);
    ResolveEachPlayerSacrificesLands(b, 0, LwDef("Wildfire"), 1);
    CHECK(LwOwnLands(a).size() == 2);
    CHECK(LwOwnLands(b).size() == 2);
    CHECK(LwOwnLands(a) == LwKept(s, picks[0]));
    CHECK(LwOwnLands(b) == LwKept(s, picks[1]));
    CHECK(LwOwnLands(a) != LwOwnLands(b));
    CHECK(LwByNum(a, opponentdeck::kNumberBase + 4) != nullptr);   // the newest opponent land is kept
    for (int k = 0; k < 4; ++k) { CHECK(LwByNum(a, opponentdeck::kNumberBase + k) == nullptr); }
    CHECK(LwCount(a.players[1].graveyard, "Mountain") == 4);
    CHECK(LwByNum(a, 106) == nullptr);                               // Birds: 4 damage
    CHECK(LwByNum(a, GameState::kFirstOppSpawnNumber + 1) == nullptr);   // toughness 4 dies
    REQUIRE(LwByNum(a, GameState::kFirstOppSpawnNumber) != nullptr);     // toughness 5 survives...
    CHECK(LwByNum(a, GameState::kFirstOppSpawnNumber)->damage == 4);     // ...with 4 damage (dealt once, not 8)
    (void)big;
    // A pin past the menu clamps to its last entry (duplicate-not-whiff).
    GameState c = s;
    ResolveEachPlayerSacrificesLands(c, 0, LwDef("Wildfire"), 999);
    CHECK(LwOwnLands(c) == LwKept(s, picks.back()));
}

TEST_CASE("Wildfire: untapped victims float their mana first; kept lands stay untapped")
{
    GameState s = LwBase();
    LwPut(s, "Mountain", 100);
    LwPut(s, "Mountain", 101);
    for (int k = 0; k < 4; ++k) { LwPut(s, "Forest", 110 + k, 0, /*tapped=*/k < 2); }
    // The front pick sacrifices tapped Forests first (F-L1), then the untapped ones: 2 tapped + 2 untapped Forests
    // or Mountains. Whatever it is, every untapped victim floats exactly one mana.
    const auto picks = EachPlayerSacLandsPicks(s, 0, 4);
    REQUIRE(!picks.empty());
    int untapped_victims = 0;
    for (int i : picks[0]) { if (!s.battlefield[static_cast<std::size_t>(i)].tapped) { ++untapped_victims; } }
    const int before = s.floating_mana.Total();
    ResolveEachPlayerSacrificesLands(s, 0, LwDef("Wildfire"), -1);
    CHECK(s.floating_mana.Total() == before + untapped_victims);
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0) { CHECK_FALSE(p.tapped); } }
}

TEST_CASE("Wildfire 2HG: each opposing head sacrifices four of its own lands")
{
    GameState s = LwBase();
    s.opponent2_slot = 0;
    REQUIRE(opponentdeck::HasSecondHead(s));
    for (int k = 0; k < 5; ++k) { LwPut(s, "Mountain", opponentdeck::kNumberBase + k, 1); }
    for (int k = 0; k < 3; ++k) { LwPut(s, "Forest", opponentdeck::kNumberBase2 + k, 1); }
    ResolveEachPlayerSacrificesLands(s, 0, LwDef("Wildfire"), -1);
    int h1 = 0, h2 = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (opponentdeck::HeadControls(p, 1) && p.card.IsLand()) { ++h1; }
        if (opponentdeck::HeadControls(p, 2) && p.card.IsLand()) { ++h2; }
    }
    CHECK(h1 == 1);
    CHECK(h2 == 0);
}

TEST_CASE("Wildfire human play: four sacrifice prompts over every remaining land; the picks are honoured")
{
    GameState s = LwBase();
    for (int k = 0; k < 6; ++k) { LwPut(s, k < 3 ? "Forest" : "Mountain", 100 + k); }
    int prompts = 0;
    std::vector<int> totals;
    BounceChooser chooser = [&](const GameState& st, int who, const std::string& source,
                                const std::vector<int>& legal, int) -> int
    {
        CHECK(who == 0);
        CHECK(source == "Wildfire");
        CHECK(static_cast<int>(legal.size()) == 6 - prompts);   // unfolded: every remaining land of ours
        totals.push_back(g_sac_burst_disclosure.total);
        ++prompts;
        for (int j = 0; j < static_cast<int>(legal.size()); ++j)   // always pick a Mountain while one is offered
        { if (st.battlefield[static_cast<std::size_t>(legal[j])].card.m_name.str() == "Mountain") { return j; } }
        return 0;
    };
    struct Restore { BounceChooser* saved = g_play_sacrifice_chooser; ~Restore() { g_play_sacrifice_chooser = saved; } } r;
    g_play_sacrifice_chooser = &chooser;
    ResolveEachPlayerSacrificesLands(s, 0, LwDef("Wildfire"), -1);
    CHECK(prompts == 4);
    for (int t : totals) { CHECK(t == 4); }
    CHECK(LwCount(s.players[0].graveyard, "Mountain") == 3);
    CHECK(LwCount(s.players[0].graveyard, "Forest") == 1);
    // Four lands or fewer: nothing to choose, no prompt.
    GameState t = LwBase();
    for (int k = 0; k < 4; ++k) { LwPut(t, "Forest", 100 + k); }
    prompts = 0;
    ResolveEachPlayerSacrificesLands(t, 0, LwDef("Wildfire"), -1);
    CHECK(prompts == 0);
    CHECK(LwOwnLands(t).empty());
}

TEST_CASE("Wildfire search axis: one cast variant per menu index (chosen_x 1..width); the playout keeps one cast")
{
    GameState s = LwBase();
    LwPut(s, "Forest", 100);
    LwPut(s, "Forest", 101);
    LwPut(s, "Mountain", 102);
    LwPut(s, "Mountain", 103);
    LwPut(s, "Swamp", 104);
    LwPut(s, "Overgrown Tomb", 105);
    s.players[0].hand.push_back(LwCard("Wildfire", 400));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(LwCard("Forest", 900 + k)); }
    const int width = EachPlayerSacLandsPickCount(s, 0, 4);
    REQUIRE(width > 1);
    std::set<int> xs;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Wildfire") { xs.insert(a.chosen_x); }
    }
    std::set<int> want;
    for (int k = 1; k <= width; ++k) { want.insert(k); }
    CHECK(xs == want);
    // The plans apply through the rollout's apply_one: two different pins keep different land sets.
    std::set<std::multiset<std::string>> kept;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool wf = false;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Wildfire") { wf = true; } }
        if (!wf) { continue; }
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        CHECK(LwCount(ro.players[0].graveyard, "Wildfire") == 1);
        CHECK(LwOwnLands(ro).size() == 2);
        kept.insert(LwOwnLands(ro));
    }
    CHECK(kept.size() >= 2);
}

TEST_CASE("Land wipes: the land-drop position axis (deck_has_land_wipe, PutsLandfallWatcher)")
{
    Action j;
    j.kind = Action::Kind::CastFromHand;
    j.def = &LwDef("Jokulhaups");
    j.card_name = "Jokulhaups";
    CHECK(TurnSolver::PutsLandfallWatcher(j));
    Action w = j;
    w.def = &LwDef("Wildfire");
    w.card_name = "Wildfire";
    CHECK(TurnSolver::PutsLandfallWatcher(w));
    Action b = j;
    b.def = &LwDef("Lightning Bolt");
    b.card_name = "Lightning Bolt";
    CHECK_FALSE(TurnSolver::PutsLandfallWatcher(b));

    GameState with, without;
    GoldFishRunner::StampDeckTraits(with, LwDeck({ "Jokulhaups" }));
    GoldFishRunner::StampDeckTraits(without, LwDeck({ "Lightning Bolt" }));
    CHECK(static_cast<bool>(with.deck_has_land_wipe));
    CHECK_FALSE(static_cast<bool>(without.deck_has_land_wipe));
    GameState wf;
    GoldFishRunner::StampDeckTraits(wf, LwDeck({ "Wildfire" }));
    CHECK(static_cast<bool>(wf.deck_has_land_wipe));
    CHECK(LandOrderMatters(with));
    CHECK(static_cast<bool>(GameState{}.deck_has_land_wipe));   // DEFAULT TRUE for an unstamped state
}

TEST_CASE("Land wipes join the free-turn lock trait; a stripped opponent with no land in hand is locked")
{
    CHECK(GoldFishRunner::DeckMayLockOpponent(LwDeck({ "Jokulhaups" })));
    CHECK(GoldFishRunner::DeckMayLockOpponent(LwDeck({ "Wildfire" })));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(LwDeck({ "Pyroclasm" })));
    GameState s = LwBase();
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 0, 1);
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 1, 1);
    s.players[1].hand = { LwCard("Lightning Bolt", opponentdeck::kNumberBase + 50),
                          LwCard("Lightning Bolt", opponentdeck::kNumberBase + 51) };   // nonlands only
    CHECK_FALSE(freeturn::HeadLocked(s, 1));
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, LwDef("Jokulhaups"));
    CHECK(freeturn::HeadLocked(s, 1));
    CHECK(freeturn::NoOpposingCreature(s));
}

TEST_CASE("Curses provider (W1): a land wipe that removes nothing of the opponent's is not offered (sound fold)")
{
    const CardDefinition& j = LwDef("Jokulhaups");
    const CardDefinition& w = LwDef("Wildfire");
    GameState s = LwBase();
    LwPut(s, "Forest", 100);
    CHECK(CursesWipeRemovesNothing(s, 0, j));
    CHECK(CursesWipeRemovesNothing(s, 0, w));
    CHECK_FALSE(CursesWipeRemovesNothing(s, 0, LwDef("Lightning Bolt")));   // not a wipe: never folded
    GameState l = s;
    LwPut(l, "Mountain", opponentdeck::kNumberBase, 1);
    CHECK_FALSE(CursesWipeRemovesNothing(l, 0, j));
    CHECK_FALSE(CursesWipeRemovesNothing(l, 0, w));
    // A creature only: Jokulhaups destroys any; Wildfire damages one that is not indestructible.
    GameState c = s;
    const int big = LwPutBear(c, GameState::kFirstOppSpawnNumber, 1, /*toughness=*/7);
    CHECK_FALSE(CursesWipeRemovesNothing(c, 0, j));
    CHECK_FALSE(CursesWipeRemovesNothing(c, 0, w));   // Bolt can finish what 4 damage starts
    c.battlefield[static_cast<std::size_t>(big)].card.AddKeyword(Keyword::Indestructible);
    CHECK(CursesWipeRemovesNothing(c, 0, j));
    CHECK(CursesWipeRemovesNothing(c, 0, w));
}

TEST_CASE("Curses provider (W2): Wildfire keep-dominance -- keep Tomb / keep Mountain survive, keep Forest / Swamp drop")
{
    GameState s = LwBase();
    LwPut(s, "Overgrown Tomb", 100);
    LwPut(s, "Forest", 101);
    LwPut(s, "Swamp", 102);
    LwPut(s, "Mountain", 103);
    LwPut(s, "Mountain", 104);
    std::vector<std::vector<int>> picks = EachPlayerSacLandsPicks(s, 0, 4);   // the base provider: no restriction
    REQUIRE(picks.size() == 4);
    CursesWipeKeepDominance(s, 0, 4, picks);
    std::set<std::multiset<std::string>> keeps;
    for (const auto& p : picks) { keeps.insert(LwKept(s, p)); }
    CHECK(keeps == std::set<std::multiset<std::string>>{ { "Overgrown Tomb" }, { "Mountain" } });
    // Tapped-ness: a TAPPED Tomb does not cover an untapped Forest (the Forest could still tap this turn).
    GameState t = s;
    t.battlefield[0].tapped = true;
    std::vector<std::vector<int>> tp = EachPlayerSacLandsPicks(t, 0, 4);
    CursesWipeKeepDominance(t, 0, 4, tp);
    std::set<std::multiset<std::string>> tkeeps;
    for (const auto& p : tp) { tkeeps.insert(LwKept(t, p)); }
    CHECK(tkeeps.count({ "Forest" }) == 1);
    CHECK(tkeeps.count({ "Swamp" }) == 1);
    // A fetchland is never compared: it neither covers nor is covered.
    GameState f = LwBase();
    LwPut(f, "Wooded Foothills", 100);
    for (int k = 0; k < 4; ++k) { LwPut(f, "Forest", 101 + k); }
    std::vector<std::vector<int>> fp = EachPlayerSacLandsPicks(f, 0, 4);
    const std::size_t n = fp.size();
    CursesWipeKeepDominance(f, 0, 4, fp);
    CHECK(fp.size() == n);
}

TEST_CASE("Curses provider (W3/W4): the victim order is a permutation; the PROVISIONAL cast order around the wipes")
{
    GameState s = LwBase();
    LwPut(s, "Wooded Foothills", 100);
    LwPut(s, "Overgrown Tomb", 101);
    LwPut(s, "Forest", 102, 0, /*tapped=*/true);
    LwPut(s, "Mountain", 103);
    const std::vector<int> base = { 0, 1, 2, 3 };
    const std::vector<int> r = CursesWipeSacrificeRanking(s, 0, base);
    CHECK(std::is_permutation(r.begin(), r.end(), base.begin()));
    CHECK(r.front() == 2);   // the tapped basic first
    CHECK(r.back() == 0);    // the uncracked fetchland last
    int rj = 0, rw = 0, rb = 0, rs = 0, rc = 0, rx = 0;
    REQUIRE(CursesWipeCastOrderRank(LwDef("Jokulhaups"), rj));
    REQUIRE(CursesWipeCastOrderRank(LwDef("Wildfire"), rw));
    REQUIRE(CursesWipeCastOrderRank(LwDef("Birds of Paradise"), rb));
    REQUIRE(CursesWipeCastOrderRank(LwDef("Utopia Sprawl"), rs));
    REQUIRE(CursesWipeCastOrderRank(LwDef("Cultivate"), rc));   // Kodama's Reach's twin (int-a1's card)
    CHECK(rj < rs);
    CHECK(rs == rc);
    CHECK(rc < rw);
    CHECK(rw < rb);
    CHECK_FALSE(CursesWipeCastOrderRank(LwDef("Lightning Bolt"), rx));
    CHECK_FALSE(CursesWipeCastOrderRank(LwDef("Toxic Deluge"), rx));
    CHECK(CursesWipeSignature(LwDef("Jokulhaups").params));
    CHECK(CursesWipeSignature(LwDef("Wildfire").params));
    CHECK_FALSE(CursesWipeSignature(LwDef("Pyroclasm").params));
}
