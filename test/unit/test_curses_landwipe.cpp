// Unit tests for the Curses LAND WIPES (2026-12-24, integrator int-b; docs/design/analysis-Curses.md):
//   * Jokulhaups (`destroy_all_artifacts_creatures_lands`): one simultaneous destroy of every artifact, creature and
//     land on both sides; our untapped lands float first; an Aura on a destroyed host is binned; indestructible stays.
//   * Wildfire (`each_player_sacrifices_lands` 4 + `damage_all_creatures` 4): the identity-folded multiset menu of
//     our four, the opponent heads' oldest four, then 4 damage to each creature (dealt ONCE, after the sacrifices);
//     the searched chosen_x axis; the human `sacrifice` clicks.
//   * The land-drop position (deck_has_land_wipe / PutsLandfallWatcher) and the free-turn lock trait.
//   * The CursesProvider rules, called as the free functions they are until the merge (CursesWipe*).
//   * THE LOCK through the real opponent turn (int-a4, 2026-12-25; USER: "Jokulhaups has actual lock potential, though
//     it doesn't lock an opponent with lands in hand"): both worlds' end-of-turn path after a Jokulhaups.
//   * (W5) the USER-ruled Curses-working gate on Jokulhaups / Wildfire (CursesWipeGateRefuses, OffersCastNow).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "core/GameEngine.h"
#include "cards/CardDatabase.h"
#include "core/FreeTurns.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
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
    const int birds = LwPut(s, "Birds of Paradise", 104);
    s.battlefield[static_cast<std::size_t>(birds)].entered_this_turn = true;   // summoning-sick: cannot tap, no float
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 0, 1);
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 1, 1);
    LwPutBear(s, GameState::kFirstOppSpawnNumber, 1);       // a spawn body
    const ManaPool before = s.floating_mana;
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, LwDef("Jokulhaups"));
    CHECK(s.battlefield.empty());
    CHECK(s.floating_mana.red == before.red + 1);
    CHECK(s.floating_mana.Total() == before.Total() + 1);   // only the untapped Mountain floated (Birds is sick)
    CHECK(LwCount(s.players[0].graveyard, "Utopia Sprawl") == 1);   // CR 704.5m
    CHECK(LwCount(s.players[0].graveyard, "Birds of Paradise") == 1);
    CHECK(LwCount(s.players[0].graveyard, "Forest") == 1);
    CHECK(LwCount(s.players[0].graveyard, "Mountain") == 1);
    CHECK(LwCount(s.players[1].graveyard, "Mountain") == 2);
    CHECK(LwCount(s.players[1].graveyard, "Test Bear") == 0);   // a token ceases to exist
}

// USER 2026-12-26 (Q11): "We should float mana for our line for sure." An untapped mana creature that can tap (Birds of
// Paradise, not summoning-sick) floats its mana with the wipe on the stack, exactly as the doomed lands do -- the mana
// solver's colour rule, no branch (a five-colour Birds floats one WILD unit). A tapped or sick Birds does not.
TEST_CASE("Jokulhaups: an untapped, non-sick Birds floats its mana before it is destroyed; a tapped / sick one does not")
{
    GameState s = LwBase();
    LwPut(s, "Mountain", 100, 0, /*tapped=*/true);
    LwPut(s, "Birds of Paradise", 101);                          // untapped, been here: floats
    LwPut(s, "Birds of Paradise", 102, 0, /*tapped=*/true);      // already used
    const int sick = LwPut(s, "Birds of Paradise", 103);
    s.battlefield[static_cast<std::size_t>(sick)].entered_this_turn = true;
    const ManaPool before = s.floating_mana;
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, LwDef("Jokulhaups"));
    CHECK(s.battlefield.empty());
    CHECK(s.floating_mana.Total() == before.Total() + 1);
    CHECK(s.floating_mana.wild == before.wild + 1);
    CHECK(LwCount(s.players[0].graveyard, "Birds of Paradise") == 3);
}

TEST_CASE("Wildfire: an untapped Birds the 4 damage kills floats first; the float survives the resolution")
{
    GameState s = LwBase();
    for (int k = 0; k < 6; ++k) { LwPut(s, "Mountain", 100 + k, 0, /*tapped=*/true); }   // every victim tapped
    LwPut(s, "Birds of Paradise", 110);
    const ManaPool before = s.floating_mana;
    ResolveEachPlayerSacrificesLands(s, 0, LwDef("Wildfire"), -1);
    CHECK(LwByNum(s, 110) == nullptr);                       // dead to the 4 damage...
    CHECK(s.floating_mana.Total() == before.Total() + 1);    // ...after tapping for its mana
    CHECK(s.floating_mana.wild == before.wild + 1);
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

// ======================================== THE LOCK (int-a4, 2026-12-25) ========================================
// Through the REAL opponent turn of both worlds (TurnSolver's SimulateEndAndStartNextTurn and GameEngine's RunTurnFrom
// via AdvanceToFirstMainForTest): the opponent draws, plays the leftmost land of its hand (opponentdeck), and the lock
// is read at the end of its turn (freeturn::NoteOpponentTurnEnd). A free turn keeps turn_number (the round).
namespace
{
struct LwFreeTurns
{
    int saved = freeturn::t_force, saved_h = freeturn::t_force_hurdles;
    LwFreeTurns() { freeturn::t_force = 1; freeturn::t_force_hurdles = 0; }
    ~LwFreeTurns() { freeturn::t_force = saved; freeturn::t_force_hurdles = saved_h; }
};
// A real-opponent game (GoldFishRunner::SetupGame), zones then set by hand: six Mountains of ours, the opponent on two
// Mountains and a 2/2 spawn, its hand and library as given; then our Jokulhaups resolves.
GameState LwAfterJokulhaups(std::initializer_list<const char*> opp_hand, std::initializer_list<const char*> opp_library)
{
    LwDef("Forest");
    GameState s = GoldFishRunner::SetupGame(LwDeck({ "Jokulhaups" }), 8, 0);
    REQUIRE(s.opponent_plays_lands);
    s.players[1].hand.clear();
    s.opponent2_hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 3;
    s.deck_has_free_turn = true;   // stamped for the Curses list by DeckMayLockOpponent (the wipes are in it)
    for (int k = 0; k < 6; ++k) { LwPut(s, "Mountain", 100 + k); }
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 0, 1);
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 1, 1);
    LwPutBear(s, GameState::kFirstOppSpawnNumber, 1);
    int n = opponentdeck::kNumberBase + 20;
    for (const char* c : opp_hand) { s.players[1].hand.push_back(LwCard(c, n++)); }
    while (!s.players[1].library.empty()) { s.players[1].library.erase(s.players[1].library.begin()); }
    for (const char* c : opp_library) { s.players[1].library.push_back(LwCard(c, n++)); }
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, LwDef("Jokulhaups"));
    for (const Permanent& p : s.battlefield) { REQUIRE(p.controller_index == 0); }
    return s;
}
struct LwTurnResult { int turn; bool free; bool opp_land; };
LwTurnResult LwRollout(GameState s)
{
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    return { s.turn_number, static_cast<bool>(s.in_free_turn), freeturn::OpponentControlsLand(s) };
}
LwTurnResult LwExecutor(GameState s)
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    REQUIRE(engine.AdvanceToFirstMainForTest(s));
    return { s.turn_number, static_cast<bool>(s.in_free_turn), freeturn::OpponentControlsLand(s) };
}
}   // namespace

TEST_CASE("Jokulhaups lock (a): an opponent holding a land replays it (leftmost land) -- NO free turn, both worlds")
{
    LwFreeTurns on;
    const GameState s = LwAfterJokulhaups({ "Lightning Bolt", "Mountain" }, { "Lightning Bolt", "Lightning Bolt" });
    for (const LwTurnResult& r : { LwRollout(s), LwExecutor(s) })
    {
        CHECK(r.opp_land);          // the Mountain from its hand is on the battlefield again
        CHECK(r.turn == 4);         // the round advanced: a land out AND a nonland (Bolt) in hand -> not locked
        CHECK_FALSE(r.free);
    }
}

TEST_CASE("Jokulhaups lock (b): no land in hand and no creature -> a FREE turn (the round does not advance), both worlds")
{
    LwFreeTurns on;
    const GameState s = LwAfterJokulhaups({ "Lightning Bolt", "Lightning Bolt" }, { "Lightning Bolt", "Lightning Bolt" });
    for (const LwTurnResult& r : { LwRollout(s), LwExecutor(s) })
    {
        CHECK_FALSE(r.opp_land);
        CHECK(r.turn == 3);
        CHECK(r.free);
    }
    // ...and the draw can break it: a land on top is played, the Bolts stay in hand -> not locked.
    const GameState d = LwAfterJokulhaups({ "Lightning Bolt", "Lightning Bolt" }, { "Mountain", "Lightning Bolt" });
    for (const LwTurnResult& r : { LwRollout(d), LwExecutor(d) })
    {
        CHECK(r.opp_land);
        CHECK(r.turn == 4);
        CHECK_FALSE(r.free);
    }
}

TEST_CASE("Jokulhaups lock: a LANDS-ONLY hand replays a land and is still locked (nothing to cast; the USER's rule)")
{
    // FreeTurns.h's head rule is (no land) OR (no nonland card in hand): an opponent holding only lands puts one back
    // but has nothing to cast, so it stays locked. (With the flood hurdle a dealt hand starts with >= 2 nonlands, and
    // the passive opponent never casts them, so in a real game this needs the cleanup to have shed them.)
    LwFreeTurns on;
    const GameState s = LwAfterJokulhaups({ "Mountain" }, { "Forest", "Forest" });
    for (const LwTurnResult& r : { LwRollout(s), LwExecutor(s) })
    {
        CHECK(r.opp_land);
        CHECK(r.turn == 3);
        CHECK(r.free);
    }
}

TEST_CASE("Wildfire lock: a full wipe (<= 4 lands, a 2/2) locks a land-less hand; a fifth land keeps the round moving")
{
    LwFreeTurns on;
    for (int opp_lands : { 4, 5 })
    {
        LwDef("Forest");
        GameState s = GoldFishRunner::SetupGame(LwDeck({ "Wildfire" }), 8, 0);
        REQUIRE(s.opponent_plays_lands);
        s.players[1].hand = { LwCard("Lightning Bolt", opponentdeck::kNumberBase + 40) };
        s.opponent2_hand.clear();
        s.battlefield.clear();
        s.opponent_spawns = nullptr;
        s.turn_number = 3;
        s.deck_has_free_turn = true;
        for (int k = 0; k < 6; ++k) { LwPut(s, "Mountain", 100 + k); }
        for (int k = 0; k < opp_lands; ++k) { LwPut(s, "Mountain", opponentdeck::kNumberBase + k, 1); }
        LwPutBear(s, GameState::kFirstOppSpawnNumber, 1);
        while (!s.players[1].library.empty()) { s.players[1].library.erase(s.players[1].library.begin()); }
        s.players[1].library.push_back(LwCard("Lightning Bolt", opponentdeck::kNumberBase + 41));
        s.players[1].library.push_back(LwCard("Lightning Bolt", opponentdeck::kNumberBase + 42));
        CHECK(CursesWildfireFullyWipesOpponent(s, 0, LwDef("Wildfire")) == (opp_lands <= 4));
        ResolveEachPlayerSacrificesLands(s, 0, LwDef("Wildfire"), -1);
        INFO("opponent lands = " << opp_lands);
        const LwTurnResult r = LwRollout(s);
        CHECK(r.free == (opp_lands <= 4));
        CHECK(r.turn == (opp_lands <= 4 ? 3 : 4));
    }
}

// ================================ (W5) THE CURSES-WORKING GATE (int-a4, 2026-12-25) ================================
namespace
{
const CursesProvider& LwProv() { static const CursesProvider p; return p; }
struct LwArm
{
    explicit LwArm(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<std::size_t>(slot)] = static_cast<std::int8_t>(v); }
    ~LwArm() { heurarm::Clear(); }
};
void LwCurse(GameState& s, const char* name, int number, int who)
{
    const int i = LwPut(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].enchanted_player = static_cast<int8_t>(who);
}
// The opponent on two Mountains and a 2/2 (so W1 never folds); six Mountains of ours.
GameState LwGateBase()
{
    GameState s = LwBase();
    s.deck_has_player_curses = true;
    s.deck_has_curse_pt = true;
    for (int k = 0; k < 6; ++k) { LwPut(s, "Mountain", 100 + k); }
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 0, 1);
    LwPut(s, "Mountain", opponentdeck::kNumberBase + 1, 1);
    LwPutBear(s, GameState::kFirstOppSpawnNumber, 1);
    return s;
}
bool LwOffered(const GameState& s, const char* card) { return LwProv().OffersCastNow(s, 0, LwDef(card)); }
}   // namespace

TEST_CASE("Curses provider (W5): Jokulhaups only while a damage Curse or a Misfortunes enchants an opposing head")
{
    // The OLD on-board gate (MTG_CURSES_WIPE_KILL_TURNS=0, the temporary A/B selector); the clock is tested below.
    heurarm::t_arm[static_cast<std::size_t>(heurarm::CURSES_WIPE_KILL_TURNS)] = 0;
    const GameState base = LwGateBase();
    CHECK(CursesJokulhaupsGateOn());   // DEFAULT ON
    CHECK(CursesWildfireGateOn());
    CHECK_FALSE(LwOffered(base, "Jokulhaups"));
    CHECK(CursesWipeGateRefuses(base, 0, LwDef("Jokulhaups")));
    CHECK_FALSE(CursesWipeGateRefuses(base, 0, LwDef("Lightning Bolt")));   // a non-wipe is never gated
    CHECK(LwOffered(base, "Lightning Bolt"));
    struct Case { const char* curse; int who; bool offered; };
    for (const Case& c : { Case{ "Curse of Thirst", 1, true }, Case{ "Curse of the Pierced Heart", 1, true },
                           Case{ "Curse of Misfortunes", 1, true }, Case{ "Curse of Thirst", 2, true },
                           Case{ "Cruel Reality", 1, true }, Case{ "Curse of Fool's Wisdom", 1, true },
                           Case{ "Curse of Bloodletting", 1, false }, Case{ "Curse of Death's Hold", 1, false },
                           Case{ "Curse of Thirst", 0, false } })
    {
        GameState s = base;
        LwCurse(s, c.curse, 300, c.who);
        INFO(c.curse << " on player " << c.who);
        CHECK(CursesWorkingOnOpponent(s, 0) == c.offered);
        CHECK(LwOffered(s, "Jokulhaups") == c.offered);
    }
    // Bloodletting beside a damage Curse: offered (the damage Curse opens it).
    GameState bt = base;
    LwCurse(bt, "Curse of Bloodletting", 300, 1);
    LwCurse(bt, "Curse of the Pierced Heart", 301, 1);
    CHECK(LwOffered(bt, "Jokulhaups"));
    // W1 still folds a wipe that removes nothing, Curse or not.
    GameState empty = LwBase();
    LwPut(empty, "Mountain", 100);
    LwCurse(empty, "Curse of Thirst", 300, 1);
    CHECK_FALSE(LwOffered(empty, "Jokulhaups"));
    // MTG_CURSES_JOKULHAUPS_GATE=0 (the per-job arm): offered with no Curse; the Wildfire switch is independent.
    {
        LwArm off(heurarm::CURSES_JOKULHAUPS_GATE, 0);
        CHECK_FALSE(CursesJokulhaupsGateOn());
        CHECK(LwOffered(base, "Jokulhaups"));
        CHECK_FALSE(LwOffered(base, "Wildfire"));
    }
    CHECK_FALSE(LwOffered(base, "Jokulhaups"));
}

TEST_CASE("Curses provider (W5): Wildfire only under the Curse condition AND a full wipe (live toughness, per head)")
{
    heurarm::t_arm[static_cast<std::size_t>(heurarm::CURSES_WIPE_KILL_TURNS)] = 0;   // the OLD on-board gate
    GameState s = LwGateBase();   // two opposing Mountains + a 2/2
    CHECK_FALSE(LwOffered(s, "Wildfire"));   // no Curse
    LwCurse(s, "Curse of Thirst", 300, 1);
    CHECK(LwOffered(s, "Wildfire"));
    CHECK(LwOffered(s, "Jokulhaups"));
    // Lands: four per head is a full wipe, a fifth is not.
    GameState l4 = s;
    LwPut(l4, "Mountain", opponentdeck::kNumberBase + 2, 1);
    LwPut(l4, "Mountain", opponentdeck::kNumberBase + 3, 1);
    CHECK(LwOffered(l4, "Wildfire"));
    GameState l5 = l4;
    LwPut(l5, "Mountain", opponentdeck::kNumberBase + 4, 1);
    CHECK_FALSE(LwOffered(l5, "Wildfire"));
    CHECK(LwOffered(l5, "Jokulhaups"));
    // Creatures: a 5-toughness spawn survives 4 damage...
    GameState t5 = s;
    const int big = LwPutBear(t5, GameState::kFirstOppSpawnNumber + 1, 1, /*toughness=*/5);
    CHECK_FALSE(LwOffered(t5, "Wildfire"));
    // ...unless Curse of Death's Hold on its controller makes it 4 (the engine's live LethalToughness)...
    GameState dh = t5;
    LwCurse(dh, "Curse of Death's Hold", 301, 1);
    CHECK(LethalToughness(dh.battlefield[static_cast<std::size_t>(big)], dh) == 4);
    CHECK(LwOffered(dh, "Wildfire"));
    // ...or it already carries marked damage (6 toughness, 2 marked).
    GameState dmg = s;
    const int six = LwPutBear(dmg, GameState::kFirstOppSpawnNumber + 2, 1, /*toughness=*/6);
    CHECK_FALSE(LwOffered(dmg, "Wildfire"));
    dmg.battlefield[static_cast<std::size_t>(six)].damage = 2;
    CHECK(LwOffered(dmg, "Wildfire"));
    // An indestructible 1/1 never dies to damage.
    GameState ind = s;
    const int tiny = LwPutBear(ind, GameState::kFirstOppSpawnNumber + 3, 1, /*toughness=*/1);
    ind.battlefield[static_cast<std::size_t>(tiny)].card.AddKeyword(Keyword::Indestructible);
    CHECK_FALSE(LwOffered(ind, "Wildfire"));
    // 2HG: each head sacrifices four of its own.
    GameState h = s;
    h.opponent2_slot = 0;
    REQUIRE(opponentdeck::HasSecondHead(h));
    for (int k = 0; k < 4; ++k) { LwPut(h, "Forest", opponentdeck::kNumberBase2 + k, 1); }
    CHECK(LwOffered(h, "Wildfire"));
    LwPut(h, "Forest", opponentdeck::kNumberBase2 + 4, 1);
    CHECK_FALSE(LwOffered(h, "Wildfire"));
    // MTG_CURSES_WILDFIRE_GATE=0: offered everywhere W1 allows (no Curse, a fifth land); Jokulhaups keeps its gate.
    {
        LwArm off(heurarm::CURSES_WILDFIRE_GATE, 0);
        heurarm::t_arm[static_cast<std::size_t>(heurarm::CURSES_WIPE_KILL_TURNS)] = 0;
        GameState n = LwGateBase();
        LwPut(n, "Mountain", opponentdeck::kNumberBase + 2, 1);
        LwPut(n, "Mountain", opponentdeck::kNumberBase + 3, 1);
        LwPut(n, "Mountain", opponentdeck::kNumberBase + 4, 1);
        CHECK(LwOffered(n, "Wildfire"));
        CHECK_FALSE(LwOffered(n, "Jokulhaups"));
    }
    // Both switches =0: both wipes offered with no Curse.
    {
        LwArm a(heurarm::CURSES_JOKULHAUPS_GATE, 0);
        heurarm::t_arm[static_cast<std::size_t>(heurarm::CURSES_WILDFIRE_GATE)] = 0;
        const GameState n = LwGateBase();
        CHECK(LwOffered(n, "Jokulhaups"));
        CHECK(LwOffered(n, "Wildfire"));
    }
}

TEST_CASE("Curses provider (W5): the gate holds at the CollectActions choke point (search, rollouts, d0 re-solves)")
{
    LwArm old_gate(heurarm::CURSES_WIPE_KILL_TURNS, 0);   // the OLD on-board gate; the clock at the choke point below
    GameState s = LwGateBase();
    s.m_provider = &LwProv();
    s.players[0].hand.push_back(LwCard("Jokulhaups", 400));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(LwCard("Forest", 900 + k)); }
    auto offers = [](const GameState& g) {
        for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Jokulhaups") { return true; } }
        return false;
    };
    CHECK_FALSE(offers(s));
    LwCurse(s, "Curse of Misfortunes", 300, 1);
    CHECK(offers(s));
    // The clock (default N = 4): a lone Misfortunes with no Curse left to fetch kills nothing -> refused; a Thirst
    // beside it with the opponent on 2 kills at the next upkeep -> offered.
    heurarm::Clear();
    CHECK(CursesWipeKillTurns() == 4);
    CHECK_FALSE(offers(s));
    LwCurse(s, "Curse of Thirst", 301, 1);
    s.players[1].life = 2;
    CHECK(offers(s));
}

// ================================ THE CURSE CLOCK (USER 2026-12-26) ================================
// "the bigger question is actually turns remaining to the kill. It should be something like 4 or 5 at most, possibly 4."
TEST_CASE("Curse clock: the USER's worked projections (Thirst+Bloodletting+FW = 3, Thirst+FW = 5, Cruel Reality = 4)")
{
    struct Case { std::vector<const char*> curses; int kill; };
    for (const Case& c : { Case{ { "Curse of Thirst", "Curse of Bloodletting", "Curse of Fool's Wisdom" }, 3 },
                           Case{ { "Curse of Thirst", "Curse of Fool's Wisdom" }, 5 },
                           Case{ { "Cruel Reality" }, 4 },
                           Case{ { "Curse of Thirst" }, 0 } })
    {
        GameState s = LwGateBase();
        int n = 300;
        for (const char* nm : c.curses) { LwCurse(s, nm, n++, 1); }
        INFO("curses = " << c.curses.size() << " first " << c.curses.front());
        CHECK(CursesProjectedKillUpkeep(s, 0, 8) == c.kill);
        // The gate at N = 4 (default) and N = 5 (the per-job integer arm).
        CHECK(CursesWipeGateRefuses(s, 0, LwDef("Jokulhaups")) == !(c.kill > 0 && c.kill <= 4));
        {
            LwArm five(heurarm::CURSES_WIPE_KILL_TURNS, 5);
            CHECK(CursesWipeKillTurns() == 5);
            CHECK(CursesWipeGateRefuses(s, 0, LwDef("Jokulhaups")) == !(c.kill > 0 && c.kill <= 5));
        }
    }
}

TEST_CASE("Curse clock: Misfortunes fetches at OUR upkeeps (from upkeep 2), by the situational order; 2HG heads sum")
{
    // Misfortunes + Thirst on the opponent (Thirst deals 2), Cruel Reality and Fool's Wisdom in our library. Upkeep 1:
    // 2 (life 20 -> 18). Our upkeep fetches Cruel Reality (marginal 3 + 5 = 6 beats FW 1 + 2 = 3): upkeep 2 deals
    // 3 + 5 = 8 (-> 10). Next fetch FW: 4 + 5 + 2 = 11 (-> -1). Kill at upkeep 3.
    GameState s = LwGateBase();
    LwCurse(s, "Curse of Misfortunes", 300, 1);
    LwCurse(s, "Curse of Thirst", 301, 1);
    s.players[0].library.push_back(LwCard("Curse of Fool's Wisdom", 500));
    s.players[0].library.push_back(LwCard("Cruel Reality", 501));
    CHECK(CursesProjectedKillUpkeep(s, 0, 8) == 3);
    // A Curse attached to US is not projected; nothing attached -> 0.
    GameState me = LwGateBase();
    LwCurse(me, "Curse of Thirst", 300, 0);
    CHECK(CursesProjectedKillUpkeep(me, 0, 8) == 0);
    // 2HG: Cruel Reality on each head is 10 a round against the shared 30: kill at upkeep 3.
    GameState h = LwGateBase();
    h.opponent2_slot = 0;
    REQUIRE(opponentdeck::HasSecondHead(h));
    h.players[1].life = 30;
    LwCurse(h, "Cruel Reality", 300, 1);
    LwCurse(h, "Cruel Reality", 301, 2);
    CHECK(CursesProjectedKillUpkeep(h, 0, 8) == 3);
    // 2HG N = 5 (USER 2026-12-27): ONE Cruel Reality against the shared 30 kills at upkeep 6 -> refused even at 5; with
    // the opponents on 25 it kills at upkeep 5 -> admitted in 2HG, while the same projection is refused at the 1v1 N = 4.
    GameState h1 = LwGateBase();
    h1.opponent2_slot = 0;
    h1.players[1].life = 30;
    LwCurse(h1, "Cruel Reality", 300, 1);
    CHECK(CursesWipeKillTurns(h1) == 5);
    CHECK(CursesProjectedKillUpkeep(h1, 0, 8) == 6);
    CHECK(CursesWipeGateRefuses(h1, 0, LwDef("Jokulhaups")));
    h1.players[1].life = 25;
    CHECK(CursesProjectedKillUpkeep(h1, 0, 8) == 5);
    CHECK_FALSE(CursesWipeGateRefuses(h1, 0, LwDef("Jokulhaups")));
    CHECK(CursesWipeKillTurns(LwGateBase()) == 4);
    // USER 2026-12-27: "Though I guess this still won't be enough for Cruel Reality it should for Curse of Misfortunes
    // which is the standard go to." A LONE Misfortunes vs the shared 30 with the Curses in our library: 0, then Cruel
    // Reality 5 (-> 25), Thirst 8 (-> 17), Bloodletting 13 (-> 4), Fool's Wisdom 17 -> dead at upkeep 5: admitted at N = 5.
    GameState h2 = LwGateBase();
    h2.opponent2_slot = 0;
    h2.players[1].life = 30;
    LwCurse(h2, "Curse of Misfortunes", 300, 1);
    for (const char* nm : { "Curse of Fool's Wisdom", "Cruel Reality", "Curse of Thirst", "Curse of Bloodletting" })
    { h2.players[0].library.push_back(LwCard(nm, 600 + static_cast<int>(h2.players[0].library.size()))); }
    CHECK(CursesProjectedKillUpkeep(h2, 0, 8) == 5);
    CHECK_FALSE(CursesWipeGateRefuses(h2, 0, LwDef("Jokulhaups")));
}

// USER 2026-12-27, VERBATIM: "But, to be clear, Curse of Misfortunes or Cruel Reality are perfectly able of killing in 4
// turns on their own. It's only the other curses that may fall short without any help." Cruel Reality alone = 4 is the
// worked case above. A LONE Misfortunes with the other Curses in our library: upkeep 1 deals 0; it fetches Cruel Reality
// (5) -> upkeep 2: 5 (-> 15); then Thirst (3 curses: 3 + 5 = 8 beats Fool's Wisdom 0 + 5 + 2) -> upkeep 3: 8 (-> 7); then
// Bloodletting ((4 Thirst) x 2 + 5 = 13) -> upkeep 4: dead. So the N = 4 gate admits the wipe on Misfortunes alone.
TEST_CASE("Curse clock: a lone Curse of Misfortunes with the Curses in our library kills by upkeep 4 (USER 2026-12-27)")
{
    GameState s = LwGateBase();
    LwCurse(s, "Curse of Misfortunes", 300, 1);
    s.players[0].library.push_back(LwCard("Curse of Fool's Wisdom", 500));
    s.players[0].library.push_back(LwCard("Cruel Reality", 501));
    s.players[0].library.push_back(LwCard("Curse of Thirst", 502));
    s.players[0].library.push_back(LwCard("Curse of Bloodletting", 503));
    CHECK(CursesProjectedKillUpkeep(s, 0, 8) == 4);
    CHECK_FALSE(CursesWipeGateRefuses(s, 0, LwDef("Jokulhaups")));
}

TEST_CASE("Curse clock: the USER's situational Misfortunes order (refined 2026-12-26)")
{
    const std::vector<std::string> all = { "Curse of Bloodletting", "Curse of Thirst", "Cruel Reality",
                                           "Curse of Fool's Wisdom" };
    auto first = [&](const std::vector<std::string>& legal, const std::vector<std::string>& on, int life, int cr,
                     bool thirst, bool bolt, bool wipe = false)
    { return CursesSituationalTutorOrder(legal, on, life, cr, thirst, bolt, wipe).front(); };
    // Nothing attached, no creatures, no Thirst in hand -> Cruel Reality (5 beats Thirst 1, Fool's Wisdom 2).
    CHECK(first(all, {}, 20, 0, false, false) == "Cruel Reality");
    // ...the Thirst followup (a castable Thirst in hand, none attached) -> Thirst.
    CHECK(first(all, {}, 20, 0, true, false) == "Curse of Thirst");
    // With a creature Cruel Reality counts 0 -> Fool's Wisdom (2) beats Thirst (1).
    CHECK(first(all, {}, 20, 1, false, false) == "Curse of Fool's Wisdom");
    // Thirst + 2 others attached, no creatures (Thirst deals 3): Cruel Reality 4 + 5 = marginal 6 beats Bloodletting
    // 4 doubled = 8, marginal 5.
    const std::vector<std::string> on3 = { "Curse of Thirst", "Curse of Misfortunes", "Curse of Death's Hold" };
    const std::vector<std::string> rest = { "Curse of Bloodletting", "Cruel Reality", "Curse of Fool's Wisdom" };
    CHECK(first(rest, on3, 20, 0, false, false) == "Cruel Reality");
    // ...but with a creature to sacrifice, Bloodletting (5) beats Fool's Wisdom (1 + 2 = 3).
    CHECK(first(rest, on3, 20, 1, false, false) == "Curse of Bloodletting");
    // Bloodletting sets up lethal: Thirst attached on 3 curses, opponent on 8 -> doubled 4 x 2 = 8 >= 8.
    CHECK(first(rest, on3, 8, 0, false, false) == "Curse of Bloodletting");
    // ...or with a castable Bolt: nothing attached, Bolt doubled 6 + Bloodletting's upkeep 0 >= 6.
    CHECK(first(all, {}, 6, 0, true, true) == "Curse of Bloodletting");
    CHECK(first(all, {}, 7, 0, true, true) == "Curse of Thirst");
    // A castable sweeper (USER 2026-12-26): one creature but the sweeper clears it -> Cruel Reality counts 5 again.
    CHECK(first(all, {}, 20, 1, false, false, true) == "Cruel Reality");
    CHECK(first(rest, on3, 20, 1, false, false, true) == "Cruel Reality");
    // The order is a permutation of `legal`, the tail in the tie order.
    const std::vector<std::string> o = CursesSituationalTutorOrder(all, {}, 20, 0, false, false, false);
    CHECK(o == std::vector<std::string>{ "Cruel Reality", "Curse of Thirst", "Curse of Bloodletting",
                                         "Curse of Fool's Wisdom" });
    // Through the provider (CurseTutorOrdered): Misfortunes on an opponent with ONE creature (the 2/2), our six untapped
    // Mountains. Without a wipe in hand Cruel Reality adds 0 and Thirst (2) ties Fool's Wisdom (2) -> Thirst; holding a
    // castable Jokulhaups we are going to wipe, so Cruel Reality counts 5.
    GameState g = LwGateBase();
    g.m_provider = &LwProv();
    // Opponent on 2 (the kill is one upkeep away): Cruel Reality's first upkeep would only take the creature, so it does
    // not speed the projected kill and Thirst does -- the Q15 condition under which the restriction applies.
    g.players[1].life = 2;
    LwCurse(g, "Curse of Misfortunes", 300, 1);
    for (const char* nm : { "Curse of Fool's Wisdom", "Cruel Reality", "Curse of Thirst" })
    { g.players[0].library.push_back(LwCard(nm, 500 + static_cast<int>(g.players[0].library.size()))); }
    CHECK(CurseTutorOrdered(g, 0, 1).front() == "Curse of Thirst");
    auto menu = [](const GameState& st) {
        return CurseTutorMenu(st, 0, 1, CurseTutorOrdered(st, 0, 1), -1, false, true);
    };
    auto has = [](const std::vector<std::string>& v, const char* n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    // MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER (USER 2026-12-26, default ON): one creature and no sweeper -> Cruel Reality is
    // NOT offered; the other names are.
    CHECK(CursesTutorCrNeedsSweeperOn());
    CHECK_FALSE(has(menu(g), "Cruel Reality"));
    CHECK(menu(g).size() == 2);
    // Holding a castable Jokulhaups (a sweeper): Cruel Reality is offered AND first (valued 5).
    GameState w = g;
    w.players[0].hand.push_back(LwCard("Jokulhaups", 400));
    {
        LwArm old(heurarm::CURSES_TUTOR_BLOOD_PROMOTE, 0);   // the order before the USER's 2026-12-27 Bloodletting ruling
        CHECK(CurseTutorOrdered(w, 0, 1).front() == "Cruel Reality");
        CHECK(menu(w).front() == "Cruel Reality");
    }
    // MTG_CURSES_TUTOR_BLOOD_PROMOTE (default ON): the sweeper clears the creature and there is no Thirst followup, so
    // the 2026-12-26 refinement keeps Cruel Reality ahead of Thirst (2a then puts Thirst second).
    CHECK(CurseTutorOrdered(w, 0, 1).front() == "Cruel Reality");
    CHECK(CurseTutorOrdered(w, 0, 1)[1] == "Curse of Thirst");
    CHECK(menu(w).front() == "Cruel Reality");
    // Toxic Deluge ({2}{B}) is a sweeper too -- castable once a Swamp joins the six Mountains, not before.
    GameState td = g;
    td.players[0].hand.push_back(LwCard("Toxic Deluge", 401));
    CHECK_FALSE(has(menu(td), "Cruel Reality"));
    LwPut(td, "Swamp", 120);
    CHECK(has(menu(td), "Cruel Reality"));
    // An uncastable Jokulhaups (two Mountains tapped -> four untapped) is no sweeper.
    GameState un = w;
    int tapped = 0;
    for (Permanent& p : un.battlefield) { if (p.controller_index == 0 && p.card.IsLand() && tapped < 2) { p.tapped = true; ++tapped; } }
    CHECK_FALSE(has(menu(un), "Cruel Reality"));
    // "Castable this turn" counts the turn's land drop (the trigger resolves in our upkeep, before it): five untapped
    // Mountains and Jokulhaups ({4}{R}{R}) is no sweeper; a Mountain in hand with the drop open makes it one; with the
    // drop already used it is not.
    GameState five = un;
    for (Permanent& p : five.battlefield) { if (p.controller_index == 0 && p.card.IsLand() && p.tapped) { p.tapped = false; break; } }
    five.players[0].lands_played_this_turn = 0;   // the drop open (LwBase has it used)
    CHECK_FALSE(has(menu(five), "Cruel Reality"));
    five.players[0].hand.push_back(LwCard("Mountain", 402));
    CHECK(has(menu(five), "Cruel Reality"));
    five.players[0].lands_played_this_turn = 1;
    CHECK_FALSE(has(menu(five), "Cruel Reality"));
    // No creatures: unchanged (Cruel Reality offered and, at 5, first).
    GameState nc = g;
    nc.battlefield.erase(std::remove_if(nc.battlefield.begin(), nc.battlefield.end(), [](const Permanent& p)
                         { return p.controller_index == 1 && p.card.IsCreature(); }), nc.battlefield.end());
    {
        LwArm old(heurarm::CURSES_TUTOR_BLOOD_PROMOTE, 0);
        CHECK(menu(nc).front() == "Cruel Reality");
    }
    CHECK(menu(nc).front() == "Cruel Reality");   // no creatures, no Thirst followup: the 2026-12-26 refinement
    CHECK(menu(nc)[1] == "Curse of Thirst");       // 2a among the rest
    // Never the last name: Cruel Reality the only legal name stays offered.
    GameState last = g;
    while (!last.players[0].library.empty()) { last.players[0].library.erase(last.players[0].library.begin()); }
    last.players[0].library.push_back(LwCard("Cruel Reality", 600));
    CHECK(menu(last) == std::vector<std::string>{ "Cruel Reality" });
    // MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER=0 (the per-job arm): offered again.
    {
        LwArm off(heurarm::CURSES_TUTOR_CR_NEEDS_SWEEPER, 0);
        CHECK(has(menu(g), "Cruel Reality"));
    }
}

// The fixture the USER's ruling asks for: lands + Birds, Jokulhaups then Lightning Bolt in ONE plan, applied through
// the rollout world's real plan apply. Six Mountains and a Birds are seven mana: Jokulhaups takes six, and the Bolt is
// paid from what the wipe floated -- whichever source the payer left untapped (a land or the Birds) floats.
TEST_CASE("Jokulhaups then Bolt in one plan: the Bolt is paid from the pre-wipe float (lands AND Birds)")
{
    for (int sick_birds = 0; sick_birds <= 1; ++sick_birds)
    {
        GameState s = LwBase();
        s.m_provider = &LwProv();
        s.deck_has_player_curses = true;
        for (int k = 0; k < 6; ++k) { LwPut(s, "Mountain", 100 + k); }
        const int birds = LwPut(s, "Birds of Paradise", 110);
        if (sick_birds) { s.battlefield[static_cast<std::size_t>(birds)].entered_this_turn = true; }
        LwCurse(s, "Curse of Thirst", 300, 1);                   // the W5 gate: a damage Curse is working
        s.players[1].life = 3;                                   // ...and its clock kills within 4 upkeeps (3 x 1)
        LwPut(s, "Mountain", opponentdeck::kNumberBase + 0, 1);
        s.players[0].hand.push_back(LwCard("Jokulhaups", 400));
        s.players[0].hand.push_back(LwCard("Lightning Bolt", 401));
        for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(LwCard("Forest", 900 + k)); }
        const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
        TurnSolver::Plan plan;
        plan.land_decided = true;
        for (const char* want : { "Jokulhaups", "Lightning Bolt" })
        {
            for (const Action& a : acts)
            {
                if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != want) { continue; }
                if (std::string(want) == "Lightning Bolt")
                {
                    FixedBurnPin pin;
                    if (!DecodeFixedBurnPin(a.tutor_target.str(), pin) || pin.first != 0 || pin.second != -2) { continue; }
                }
                plan.actions.push_back(a);
                break;
            }
        }
        REQUIRE(plan.actions.size() == 2);
        TurnSolver::ApplyPlanWithRecordsForTest(s, plan, true);
        CHECK(LwCount(s.players[0].graveyard, "Jokulhaups") == 1);
        if (!sick_birds)
        {
            CHECK(s.players[1].life == 0);                        // the Bolt (3) resolved off the float
            CHECK(LwCount(s.players[0].graveyard, "Lightning Bolt") == 1);
        }
        else
        {
            CHECK(s.players[1].life == 3);                        // six mana only: nothing left for the Bolt
        }
    }
}

// USER 2026-12-27: "If we haven't prune the transmute for Brainspoil it should almost always go for Curse of Misfortunes,
// with the exception being when you already have one. When you do, Curse of Thirst is usually a good follow-up."
TEST_CASE("Curses: Brainspoil's transmute finds Misfortunes, or Thirst when we already have a Misfortunes (prune + order)")
{
    heurarm::Clear();
    GameState s = LwGateBase();
    for (const char* nm : { "Curse of Bloodletting", "Curse of Thirst", "Curse of Misfortunes" })
    { s.players[0].library.push_back(LwCard(nm, 700 + static_cast<int>(s.players[0].library.size()))); }
    const CardParams tp = TransmuteSearchParams(LwCard("Brainspoil", 650));
    // THE PRUNE (USER 2026-12-27, default ON): only the rule's pick.
    std::vector<std::string> v = LwProv().TutorCandidates(s, 0, tp);
    REQUIRE(v.size() == 1);
    CHECK(v.front() == "Curse of Misfortunes");
    {
        // =0: the ORDER alone -- nothing removed.
        LwArm off(heurarm::CURSES_TRANSMUTE_TARGET_PRUNE, 0);
        v = LwProv().TutorCandidates(s, 0, tp);
        REQUIRE(v.size() >= 3);
        CHECK(v.front() == "Curse of Misfortunes");
        CHECK(v[1] == "Curse of Thirst");
    }
    s.players[0].hand.push_back(LwCard("Curse of Misfortunes", 660));
    v = LwProv().TutorCandidates(s, 0, tp);
    REQUIRE(v.size() == 1);
    CHECK(v.front() == "Curse of Thirst");
    // Neither Misfortunes nor Thirst left to find: the full list stays.
    GameState t = LwGateBase();
    t.players[0].library.push_back(LwCard("Curse of Bloodletting", 720));
    t.players[0].library.push_back(LwCard("Brainspoil", 721));
    v = LwProv().TutorCandidates(t, 0, tp);
    CHECK(v.size() >= 2);
}

// The agent's PROPOSED amendment (2026-12-28, USER-owned, DEFAULT OFF): MTG_CURSES_TRANSMUTE_BLOOD_WITH_MIS keeps
// Bloodletting beside Thirst when a Misfortunes is already ours (its next upkeep fetches Thirst anyway).
TEST_CASE("Curses: MTG_CURSES_TRANSMUTE_BLOOD_WITH_MIS (default OFF) keeps Bloodletting beside Thirst with a Misfortunes ours")
{
    heurarm::Clear();
    GameState s = LwGateBase();
    for (const char* nm : { "Curse of Bloodletting", "Curse of Thirst", "Curse of Misfortunes" })
    { s.players[0].library.push_back(LwCard(nm, 700 + static_cast<int>(s.players[0].library.size()))); }
    s.players[0].hand.push_back(LwCard("Curse of Misfortunes", 660));
    const CardParams tp = TransmuteSearchParams(LwCard("Brainspoil", 650));
    std::vector<std::string> v = LwProv().TutorCandidates(s, 0, tp);   // default OFF: the USER's prune exactly
    REQUIRE(v.size() == 1);
    CHECK(v.front() == "Curse of Thirst");
    {
        LwArm on(heurarm::CURSES_TRANSMUTE_BLOOD_WITH_MIS, 1);
        v = LwProv().TutorCandidates(s, 0, tp);
        REQUIRE(v.size() == 2);
        CHECK(v[0] == "Curse of Thirst");
        CHECK(v[1] == "Curse of Bloodletting");
        // No Misfortunes of ours: the amendment does not apply.
        GameState t = s;
        t.players[0].hand.pop_back();
        v = LwProv().TutorCandidates(t, 0, tp);
        REQUIRE(v.size() == 1);
        CHECK(v.front() == "Curse of Misfortunes");
    }
}

// The USER's Bloodletting exception (2026-12-27): "Maybe if you have a hand that would be lethal after landing it via bolts?"
TEST_CASE("Curses: the transmute prune keeps Bloodletting as a second variant when our Bolts become lethal with it")
{
    heurarm::Clear();
    GameState s = LwGateBase();
    for (const char* nm : { "Curse of Bloodletting", "Curse of Thirst", "Curse of Misfortunes" })
    { s.players[0].library.push_back(LwCard(nm, 700 + static_cast<int>(s.players[0].library.size()))); }
    const CardParams tp = TransmuteSearchParams(LwCard("Brainspoil", 650));
    s.players[0].hand.push_back(LwCard("Lightning Bolt", 661));
    s.players[0].hand.push_back(LwCard("Lightning Bolt", 662));
    s.players[1].life = 13;                                    // 2 Bolts doubled = 12 < 13: no exception
    std::vector<std::string> v = LwProv().TutorCandidates(s, 0, tp);
    REQUIRE(v.size() == 1);
    CHECK(v.front() == "Curse of Misfortunes");
    s.players[1].life = 12;                                    // 12 >= 12: Bloodletting is searched too
    v = LwProv().TutorCandidates(s, 0, tp);
    REQUIRE(v.size() == 2);
    CHECK(v[0] == "Curse of Misfortunes");
    CHECK(v[1] == "Curse of Bloodletting");
}

// USER 2026-12-27 (verbatim lines at CursesTutorBloodPromoteOn): "But typically you would prefer to drop Curse of Thirst
// first and then get bloodletting and play the extra one next turn." / "But you would still prefer to hold it if there
// isn't something crucial to play next turn and there typically isn't." -> MTG_CURSES_TUTOR_BLOOD_PROMOTE: 2a Thirst
// first while no damage Curse is attached; 2b otherwise Bloodletting when a damage Curse is attached or burn is castable;
// holding a Bloodletting promotes nothing; tie order Thirst > Bloodletting > Cruel Reality > Fool's Wisdom.
TEST_CASE("Curse clock: Bloodletting's place in the Misfortunes order (USER 2026-12-27, MTG_CURSES_TUTOR_BLOOD_PROMOTE)")
{
    heurarm::Clear();
    REQUIRE(CursesTutorBloodPromoteOn());
    // The opponent with NO creatures (Cruel Reality counts 5); Misfortunes on head 1; six untapped Mountains of ours.
    auto base = [](bool thirst_in_library) {
        GameState g = LwGateBase();
        g.m_provider = &LwProv();
        g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(), [](const Permanent& p)
                            { return p.controller_index == 1 && p.card.IsCreature(); }), g.battlefield.end());
        LwCurse(g, "Curse of Misfortunes", 300, 1);
        std::vector<const char*> lib = { "Curse of Bloodletting", "Cruel Reality", "Curse of Fool's Wisdom" };
        if (thirst_in_library) { lib.push_back("Curse of Thirst"); }
        for (const char* nm : lib) { g.players[0].library.push_back(LwCard(nm, 500 + static_cast<int>(g.players[0].library.size()))); }
        return g;
    };
    auto front = [](const GameState& g) { return CurseTutorOrdered(g, 0, 1).front(); };
    auto front_off = [&](const GameState& g)
    { LwArm old(heurarm::CURSES_TUTOR_BLOOD_PROMOTE, 0); return front(g); };

    // A Thirst legal, no damage Curse attached, the head creatureless and no Thirst followup: the 2026-12-26 refinement
    // keeps Cruel Reality first; 2a puts Thirst second (ahead of the castable Bloodletting we hold).
    GameState a = base(true);
    a.players[0].hand.push_back(LwCard("Curse of Bloodletting", 400));
    CHECK(front(a) == "Cruel Reality");
    CHECK(CurseTutorOrdered(a, 0, 1)[1] == "Curse of Thirst");
    CHECK(front_off(a) == "Cruel Reality");
    // ...with a castable Thirst in hand (the followup) -> Thirst first (rule 2, both arms).
    GameState af = a;
    af.players[0].hand.push_back(LwCard("Curse of Thirst", 402));
    LwPut(af, "Swamp", 121);                                 // {4}{B}: castable with a Swamp beside the Mountains
    REQUIRE(CursesTutorSituationOf(af, 0, 1).thirst_castable);
    CHECK(front(af) == "Curse of Thirst");
    // 2a over the marginal order (pure function): nothing attached, ONE creature -> ON Thirst (2a) over Fool's Wisdom's
    // larger marginal (2 vs 1); without the promotion argument, or =0, Fool's Wisdom.
    const std::vector<std::string> four = { "Curse of Bloodletting", "Curse of Thirst", "Cruel Reality", "Curse of Fool's Wisdom" };
    CHECK(CursesSituationalTutorOrder(four, {}, 20, 1, false, false, false, true, false).front() == "Curse of Thirst");
    CHECK(CursesSituationalTutorOrder(four, {}, 20, 1, false, false, false).front() == "Curse of Fool's Wisdom");
    // ...and creatureless: Cruel Reality, then Thirst.
    CHECK(CursesSituationalTutorOrder(four, {}, 20, 0, false, false, false, true, false)
          == std::vector<std::string>{ "Cruel Reality", "Curse of Thirst", "Curse of Bloodletting", "Curse of Fool's Wisdom" });
    {
        LwArm old(heurarm::CURSES_TUTOR_BLOOD_PROMOTE, 0);
        CHECK(CursesSituationalTutorOrder(four, {}, 20, 1, false, false, false, true, false).front() == "Curse of Fool's Wisdom");
    }

    // Holding a castable Bloodletting, no damage Curse attached, no burn, no Thirst legal: NO promotion (the hand copy is
    // usually held) -> the marginal order (Cruel Reality 5).
    GameState h = base(false);
    h.players[0].hand.push_back(LwCard("Curse of Bloodletting", 400));
    CHECK(front(h) == "Cruel Reality");
    CHECK(front_off(h) == "Cruel Reality");

    // 2b: a Thirst attached -> Bloodletting promoted over Cruel Reality's larger marginal (Thirst 3 + 5 = +6 vs
    // Bloodletting's doubled 3 = +4).
    GameState t = base(false);
    LwCurse(t, "Curse of Thirst", 301, 1);
    CHECK(front(t) == "Curse of Bloodletting");
    CHECK(front_off(t) == "Cruel Reality");

    // 2b: burn castable (a Lightning Bolt, {R}), nothing damaging attached, no Thirst legal -> Bloodletting promoted.
    GameState b = base(false);
    b.players[0].hand.push_back(LwCard("Lightning Bolt", 401));
    CHECK(CursesTutorSituationOf(b, 0, 1).burn_castable);
    CHECK(front(b) == "Curse of Bloodletting");
    CHECK(front_off(b) == "Cruel Reality");
    // ...an UNCASTABLE Bolt (every Mountain tapped) is no burn -> marginal order.
    GameState bt = b;
    for (Permanent& p : bt.battlefield) { if (p.controller_index == 0 && p.card.IsLand()) { p.tapped = true; } }
    CHECK_FALSE(CursesTutorSituationOf(bt, 0, 1).burn_castable);
    CHECK(front(bt) == "Cruel Reality");

    // 2a beats burn: a Thirst legal and nothing damaging attached -> Cruel Reality (creatureless, no followup), then
    // Thirst, even with a castable Bolt; Bloodletting is not promoted.
    GameState ab = base(true);
    ab.players[0].hand.push_back(LwCard("Lightning Bolt", 401));
    CHECK(front(ab) == "Cruel Reality");
    CHECK(CurseTutorOrdered(ab, 0, 1)[1] == "Curse of Thirst");

    // The tie order (pure function, no promotion): one creature, nothing attached -> Fool's Wisdom (2) first, then the
    // zero-marginal names by the tie order: ON Bloodletting > Cruel Reality, =0 Cruel Reality > Bloodletting.
    const std::vector<std::string> legal = { "Cruel Reality", "Curse of Bloodletting", "Curse of Fool's Wisdom" };
    CHECK(CursesSituationalTutorOrder(legal, {}, 20, 1, false, false, false)
          == std::vector<std::string>{ "Curse of Fool's Wisdom", "Curse of Bloodletting", "Cruel Reality" });
    {
        LwArm old(heurarm::CURSES_TUTOR_BLOOD_PROMOTE, 0);
        CHECK(CursesSituationalTutorOrder(legal, {}, 20, 1, false, false, false)
              == std::vector<std::string>{ "Curse of Fool's Wisdom", "Cruel Reality", "Curse of Bloodletting" });
        // =0 with the promotion argument set: still the old order (the lever gates 2a / 2b too).
        CHECK(CursesSituationalTutorOrder(legal, { "Curse of Thirst" }, 20, 0, false, false, false, true, true).front()
              == "Cruel Reality");
    }
    // The pure function with the promotion argument: a Thirst attached -> Bloodletting; the projection's call (false)
    // keeps the marginal pick.
    CHECK(CursesSituationalTutorOrder(legal, { "Curse of Thirst" }, 20, 0, false, false, false, true, false).front()
          == "Curse of Bloodletting");
    CHECK(CursesSituationalTutorOrder(legal, { "Curse of Thirst" }, 20, 0, false, false, false).front() == "Cruel Reality");
}

// Q15 (USER 2026-12-27, VERBATIM): "15. Sure that makes sense. Naturally we should not skip it if we run out of other
// curses to search. Any curse is better than no curse, but it should be skipped if we have options that help our clock."
// "Helps our clock is entirely about a projection. If it doesn't speed it up then we don't need to consider it. ..." /
// "But either way, when no other curses remain you still would grab cruel reality."
TEST_CASE("Curses: the Cruel Reality tutor restriction is projection-based -- off only when it does not speed the kill and another Curse does (Q15)")
{
    heurarm::Clear();
    REQUIRE(CursesTutorCrNeedsSweeperOn());
    // The opponent with ONE creature (the 2/2), no sweeper of ours; Misfortunes on head 1.
    auto base = [](std::vector<const char*> lib, int life) {
        GameState g = LwGateBase();
        g.m_provider = &LwProv();
        g.players[1].life = life;
        LwCurse(g, "Curse of Misfortunes", 300, 1);
        for (const char* nm : lib) { g.players[0].library.push_back(LwCard(nm, 500 + static_cast<int>(g.players[0].library.size()))); }
        return g;
    };
    auto menu = [](const GameState& st) { return CurseTutorMenu(st, 0, 1, CurseTutorOrdered(st, 0, 1), -1, false, true); };
    auto has = [](const std::vector<std::string>& v, const char* n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    // (a) Kill soon (life 2): fetching nothing kills at upkeep 2 (Thirst fetched next upkeep deals 2); Thirst now kills at
    // upkeep 1; Cruel Reality now spends upkeep 1 on the sacrifice and kills at 2 -- no speed-up -> off.
    GameState soon = base({ "Cruel Reality", "Curse of Thirst" }, 2);
    CHECK(LwProv().CurseTutorExcludes(soon, 0, 1, "Cruel Reality"));
    CHECK(menu(soon) == std::vector<std::string>{ "Curse of Thirst" });
    // (b) Kill far (life 20): nothing now -> upkeep 5; Cruel Reality now (sacrifice at 1, then 5 a turn with the fetched
    // Thirst) -> upkeep 4: it helps even with a creature to sacrifice first -> offered.
    GameState distantKill = base({ "Cruel Reality", "Curse of Thirst" }, 20);
    CHECK_FALSE(LwProv().CurseTutorExcludes(distantKill, 0, 1, "Cruel Reality"));
    CHECK(has(menu(distantKill), "Cruel Reality"));
    // (c) Cruel Reality the only name: offered (also when the kill is soon).
    GameState only = base({ "Cruel Reality" }, 2);
    CHECK_FALSE(LwProv().CurseTutorExcludes(only, 0, 1, "Cruel Reality"));
    CHECK(menu(only) == std::vector<std::string>{ "Cruel Reality" });
    // No other name speeds the kill (Bloodletting with nothing damaging attached): Cruel Reality stays offered.
    GameState bl = base({ "Cruel Reality", "Curse of Bloodletting" }, 2);
    CHECK_FALSE(LwProv().CurseTutorExcludes(bl, 0, 1, "Cruel Reality"));
    CHECK(has(menu(bl), "Cruel Reality"));
    // MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER=0: never excluded.
    {
        LwArm off(heurarm::CURSES_TUTOR_CR_NEEDS_SWEEPER, 0);
        CHECK_FALSE(LwProv().CurseTutorExcludes(soon, 0, 1, "Cruel Reality"));
    }
}
