// W1-8, the Confusion sideboard artifacts (docs/design/control-decks-integration-plan-batch5.md, section 1b):
//   Treasure Vault      -- PermAbilityMode::TapSacXTreasures: {X}{X},{T},sac -> X Treasures; X searched 0..max from
//                          OTHER sources (the Vault's own {T} is the cost), pinned in both worlds;
//   Relic of Progenitus -- TapPlayerExileGyCard (the target player exiles a card of THEIR choice) and
//                          ExileSelfExileAllGyDraw ({1}, exile it: exile all graveyards, draw);
//   The Stone Brain     -- StoneBrainExtirpate: sorcery-speed, exile-as-cost, the name x take fan;
//   Portal to Phyrexia  -- the each-opponent triple edict (opponent's fixed rule in a goldfish) and the Emeria upkeep
//                          route widened to the opponent's graveyard (Phyrexian subtype);
//   CORE                -- ExileSourceAsCost: an exile-as-cost source lands face up in exile, where Karn's -2 sees it;
//   E43 (goldfish side) -- GyR_BothAllNames, stamped for Relic / Stone Brain and folded by dominance.
// WRITE-AHEAD: written without a build (the integrator compiles and runs these first).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProvider.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefOf(const std::string& name)
{
    Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card Real(const std::string& name, int number)
{
    Card c = DefOf(name).card;
    c.m_number = number;
    return c;
}

const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

void Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false, bool token = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    p.is_token = token;
    s.battlefield.push_back(p);
}

template <class Zone>
bool InZone(const Zone& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

template <class Zone>
int CountNamed(const Zone& z, const std::string& name)
{ return static_cast<int>(std::count_if(z.begin(), z.end(), [&](const Card& c) { return c.m_name.str() == name; })); }

int CountTreasures(const GameState& s, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == ctrl && p.card.m_name.str() == "Treasure Token") { ++n; } }
    return n;
}

// ---- goldfish boards (the W1-5 shape: the rollout's ApplyPlan and the executor's committed plan) ------------------
GameState GBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.game_seed = 777;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop in these boards
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(Real("Island", 900 + i)); }
    return s;
}
void GResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
void GBoth(const GameState& s, const TurnSolver::Plan& plan, GameState& roll, GameState& real)
{
    roll = s;
    TurnSolver::ApplyPlan(roll, plan, /*is_pre_combat=*/true);
    real = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    eng.TakeTurn(real, true, GResolveAll);
}
bool IsMode(const Action& a, PermAbilityMode m)
{ return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == m; }
// The single-action plan holding `pred`'s activation, or null.
template <class Pred>
const TurnSolver::Plan* SoloPlan(const std::vector<TurnSolver::Plan>& plans, Pred pred)
{
    for (const TurnSolver::Plan& p : plans)
    { if (p.actions.size() == 1 && pred(p.actions[0])) { return &p; } }
    return nullptr;
}

// The Stone Brain's goldfish opponent: a dealt library and hand, three zones holding Lightning Bolt.
void StoneBrainOpponent(GameState& s)
{
    s.opponent_library_dealt = true;
    Player& o = s.players[1];
    o.hand.push_back(Real("Lightning Bolt", 100010));
    o.hand.push_back(Real("Forest", 100011));
    o.graveyard.push_back(Real("Lightning Bolt", 100012));
    o.library.push_back(Real("Lightning Bolt", 100013));
    o.library.push_back(Real("Forest", 100015));
    o.library.push_back(Real("Lightning Bolt", 100014));
    o.library.push_back(Real("Forest", 100016));
    o.library.push_back(Real("Forest", 100017));
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The cards.json rows.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 cards: the four rows parse with their W1-8 params")
{
    const CardDefinition& vault = DefOf("Treasure Vault");
    CHECK(vault.card.IsLand());
    CHECK(vault.card.HasType(CardType::Artifact));
    CHECK(vault.params.tap_sac_create_x_treasures);
    const CardParams& relic = DefOf("Relic of Progenitus").params;
    CHECK(relic.tap_target_player_exiles_gy_card);
    REQUIRE(relic.exile_self_exile_all_graveyards_draw_cost.has_value());
    CHECK(relic.exile_self_exile_all_graveyards_draw_cost->ManaValue() == 1);
    const CardDefinition& brain = DefOf("The Stone Brain");
    CHECK(brain.card.HasSupertype(Supertype::Legendary));
    REQUIRE(brain.params.stone_brain_extirpate_cost.has_value());
    CHECK(brain.params.stone_brain_extirpate_cost->ManaValue() == 2);
    CHECK(brain.params.stone_brain_extirpate_max == 4);
    const CardParams& portal = DefOf("Portal to Phyrexia").params;
    CHECK(portal.etb_each_opponent_sacrifices_creatures == 3);
    CHECK(portal.upkeep_gy_reanimate);
    CHECK_FALSE(portal.upkeep_gy_reanimate_may);
    CHECK(portal.upkeep_gy_reanimate_any_graveyard);
    CHECK(portal.upkeep_gy_reanimate_add_subtype == "Phyrexian");
    // The mode predicates.
    CHECK(PermAbilityTaps(PermAbilityMode::TapSacXTreasures));
    CHECK(PermAbilityTaps(PermAbilityMode::TapPlayerExileGyCard));
    CHECK_FALSE(PermAbilityTaps(PermAbilityMode::ExileSelfExileAllGyDraw));
    CHECK(PermAbilityTaps(PermAbilityMode::StoneBrainExtirpate));
    CHECK(PermAbilityExilesSelf(PermAbilityMode::ExileSelfExileAllGyDraw));
    CHECK(PermAbilityExilesSelf(PermAbilityMode::StoneBrainExtirpate));
    CHECK_FALSE(PermAbilityExilesSelf(PermAbilityMode::SacExileGraveyard));
}

// ---------------------------------------------------------------------------------------------------------------------
// CORE: exile-as-cost.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 core: ExileSourceAsCost -- face up in exile (never the graveyard), Karn's -2 exile pin sees it")
{
    GameState s = GBase();
    Put(s, "Relic of Progenitus", 1);
    s.players[0].graveyard.push_back(Real("Sol Ring", 10));
    s.players[1].graveyard.push_back(Real("Lightning Bolt", 100001));
    const std::size_t hand0 = s.players[0].hand.size();
    ApplyPermAbility(s, 0, 1, PermAbilityMode::ExileSelfExileAllGyDraw);
    CHECK(Find(s, 1) == nullptr);
    CHECK(InZone(s.exile, 1));
    CHECK_FALSE(InZone(s.players[0].graveyard, 1));
    CHECK(s.players[0].graveyard.empty());               // exile all graveyards
    CHECK(s.players[1].graveyard.empty());
    CHECK(InZone(s.exile, 10));
    CHECK(InZone(s.exile, 100001));
    CHECK(s.players[0].hand.size() == hand0 + 1);         // draw a card
    const std::vector<std::string> pins = KarnWishPins(s, 0);
    CHECK(std::find(pins.begin(), pins.end(), std::string("EX:Relic of Progenitus")) != pins.end());
    CHECK(std::find(pins.begin(), pins.end(), std::string("EX:Sol Ring")) != pins.end());   // exiled from our graveyard
}

// ---------------------------------------------------------------------------------------------------------------------
// Treasure Vault.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 Treasure Vault: X fans 0..max from OTHER sources; the pinned X in BOTH worlds")
{
    GameState s = GBase();
    Put(s, "Treasure Vault", 1);
    Put(s, "Island", 2);
    Put(s, "Island", 3);
    Put(s, "Island", 4);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<int> xs;
    for (const TurnSolver::Plan& p : plans)
    { for (const Action& a : p.actions) { if (IsMode(a, PermAbilityMode::TapSacXTreasures)) { xs.insert(a.chosen_x); } } }
    // Three Islands pay {X}{X} up to X = 1; the Vault's own {C} would make X = 2 -- its {T} is the cost.
    CHECK(xs == std::set<int>{ 0, 1 });
    const TurnSolver::Plan* one = SoloPlan(plans, [](const Action& a)
    { return IsMode(a, PermAbilityMode::TapSacXTreasures) && a.chosen_x == 1; });
    REQUIRE(one != nullptr);
    GameState roll, real;
    GBoth(s, *one, roll, real);
    for (const GameState* g : { &roll, &real })
    {
        CHECK(Find(*g, 1) == nullptr);                    // sacrificed
        CHECK(InZone(g->players[0].graveyard, 1));
        CHECK(CountTreasures(*g, 0) == 1);
        const int tapped = (Find(*g, 2)->tapped ? 1 : 0) + (Find(*g, 3)->tapped ? 1 : 0) + (Find(*g, 4)->tapped ? 1 : 0);
        CHECK(tapped == 2);                               // the {2}
    }
    // The resolver alone: the pin is the X.
    GameState t = s;
    {
        const std::string none;
        const W18PinScope pin(3, &none);
        ApplyPermAbility(t, 0, 1, PermAbilityMode::TapSacXTreasures);
    }
    CHECK(CountTreasures(t, 0) == 3);
}

// ---------------------------------------------------------------------------------------------------------------------
// Relic of Progenitus.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 Relic {T}: the opponent picks by its fixed rule; our searched pick; the target variants")
{
    GameState s = GBase();
    Put(s, "Relic of Progenitus", 1);
    Put(s, "Island", 2);
    s.players[1].graveyard.push_back(Real("Lightning Bolt", 100001));
    s.players[1].graveyard.push_back(Real("Forest", 100002));
    s.players[0].graveyard.push_back(Real("Sol Ring", 10));
    s.players[0].graveyard.push_back(Real("Llanowar Elves", 11));
    s.players[0].graveyard.push_back(Real("Sol Ring", 12));
    {
        GameState g = s;
        const std::string none;
        const W18PinScope pin(1, &none);
        REQUIRE(PermAbilitySourceLive(g, 0, 1, PermAbilityMode::TapPlayerExileGyCard, nullptr));
        ApplyPermAbility(g, 0, 1, PermAbilityMode::TapPlayerExileGyCard);
        CHECK(InZone(g.exile, 100002));                   // a land first: THEIR choice, not ours
        CHECK(InZone(g.players[1].graveyard, 100001));
        CHECK(g.players[0].graveyard.size() == 3u);
        CHECK(Find(g, 1) != nullptr);                     // a {T} ability: the Relic stays
    }
    {
        GameState g = s;
        const std::string want = "Sol Ring";
        const W18PinScope pin(2, &want);
        ApplyPermAbility(g, 0, 1, PermAbilityMode::TapPlayerExileGyCard);
        CHECK(InZone(g.exile, 12));                       // the most recent copy
        CHECK(InZone(g.players[0].graveyard, 10));
        CHECK(g.players[1].graveyard.size() == 2u);
    }
    // The variants: the opponent once, ourselves once per distinct name; the {1} exile mode once.
    std::set<std::pair<int, std::string>> taps;
    int exile_all = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (IsMode(a, PermAbilityMode::TapPlayerExileGyCard)) { taps.insert({ a.chosen_x, a.tutor_target.str() }); }
            if (IsMode(a, PermAbilityMode::ExileSelfExileAllGyDraw)) { ++exile_all; }
        }
    }
    CHECK(taps == std::set<std::pair<int, std::string>>{ { 1, "" }, { 2, "Llanowar Elves" }, { 2, "Sol Ring" } });
    CHECK(exile_all >= 1);
    // Both graveyards empty: the {T} is a no-op, never offered (the sound fold); the exile mode still is.
    GameState e = s;
    e.players[0].graveyard.clear();
    e.players[1].graveyard.clear();
    bool any_tap = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(e, true))
    { for (const Action& a : p.actions) { any_tap = any_tap || IsMode(a, PermAbilityMode::TapPlayerExileGyCard); } }
    CHECK_FALSE(any_tap);
}

TEST_CASE("W1-8 Relic {1}, exile: both worlds exile it as the cost, exile all graveyards and draw")
{
    GameState s = GBase();
    Put(s, "Relic of Progenitus", 1);
    Put(s, "Island", 2);
    s.players[0].graveyard.push_back(Real("Sol Ring", 10));
    s.players[1].graveyard.push_back(Real("Lightning Bolt", 100001));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* ex = SoloPlan(plans, [](const Action& a)
    { return IsMode(a, PermAbilityMode::ExileSelfExileAllGyDraw); });
    REQUIRE(ex != nullptr);
    GameState roll, real;
    GBoth(s, *ex, roll, real);
    for (const GameState* g : { &roll, &real })
    {
        CHECK(Find(*g, 1) == nullptr);
        CHECK(InZone(g->exile, 1));
        CHECK(g->players[0].graveyard.empty());
        CHECK(g->players[1].graveyard.empty());
        CHECK(g->players[0].hand.size() == s.players[0].hand.size() + 1);
        CHECK(Find(*g, 2)->tapped);                       // the {1}
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The Stone Brain.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 Stone Brain: the resolver exiles the take, they shuffle and draw per hand exile; sorcery timing")
{
    GameState s = GBase();
    Put(s, "The Stone Brain", 1);
    StoneBrainOpponent(s);
    CHECK(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::StoneBrainExtirpate, nullptr));
    GameState other = s;
    other.active_player_index = 1;                        // not our turn: "Activate only as a sorcery"
    CHECK_FALSE(PermAbilitySourceLive(other, 0, 1, PermAbilityMode::StoneBrainExtirpate, nullptr));
    {
        GameState g = s;
        const std::string pin = NeedleNamePin("Lightning Bolt");
        const W18PinScope sc(StoneBrainTakeCode(/*g=*/1, /*l=*/2, /*h=*/1), &pin);
        ApplyPermAbility(g, 0, 1, PermAbilityMode::StoneBrainExtirpate);
        CHECK(Find(g, 1) == nullptr);
        CHECK(InZone(g.exile, 1));                        // exile as the cost
        CHECK(CountNamed(g.exile, "Lightning Bolt") == 4);
        CHECK(CountNamed(g.players[1].hand, "Lightning Bolt") + CountNamed(g.players[1].library, "Lightning Bolt")
              + CountNamed(g.players[1].graveyard, "Lightning Bolt") == 0);
        CHECK(g.players[1].hand.size() == 2u);            // the Forest + one draw for the hand exile
        CHECK(g.players[1].library.size() == 2u);         // 5 - 2 exiled - 1 drawn
        CHECK_FALSE(g.opponent_decked);
    }
    {
        // A smaller take is the player's choice: one from the library only, no draw.
        GameState g = s;
        const std::string pin = NeedleNamePin("Lightning Bolt");
        const W18PinScope sc(StoneBrainTakeCode(0, 1, 0), &pin);
        ApplyPermAbility(g, 0, 1, PermAbilityMode::StoneBrainExtirpate);
        CHECK(CountNamed(g.exile, "Lightning Bolt") == 1);
        CHECK(g.players[1].hand.size() == 2u);
        CHECK(g.players[1].library.size() == 4u);
    }
    {
        // The search empties the library: the opponent is decked (the TakeFromTop doctrine).
        GameState g = GBase();
        Put(g, "The Stone Brain", 1);
        g.opponent_library_dealt = true;
        g.players[1].library.push_back(Real("Lightning Bolt", 100020));
        g.players[1].library.push_back(Real("Lightning Bolt", 100021));
        const std::string pin = NeedleNamePin("Lightning Bolt");
        const W18PinScope sc(StoneBrainTakeCode(0, 2, 0), &pin);
        ApplyPermAbility(g, 0, 1, PermAbilityMode::StoneBrainExtirpate);
        CHECK(g.players[1].library.empty());
        CHECK(g.opponent_decked);
    }
}

TEST_CASE("W1-8 Stone Brain: one variant per (name, take) plus the inert class; the pin carried into BOTH worlds")
{
    GameState s = GBase();
    Put(s, "The Stone Brain", 1);
    Put(s, "Island", 2);
    Put(s, "Island", 3);
    StoneBrainOpponent(s);
    // Bolt: graveyard 1, library 2, hand 1 -> 2 x 3 x 2 - 1 = 11 takes; Forest: library 3, hand 1 -> 4 x 2 - 1 = 7.
    CHECK(StoneBrainTakes(s, 0, "Lightning Bolt", 4).size() == 11u);
    CHECK(StoneBrainTakes(s, 0, "Forest", 4).size() == 7u);
    const std::vector<std::string> menu = StoneBrainNameMenu(s, 0);
    CHECK(menu.back().empty());                           // the inert class, always there
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<std::pair<int, std::string>> variants;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        { if (IsMode(a, PermAbilityMode::StoneBrainExtirpate)) { variants.insert({ a.chosen_x, a.tutor_target.str() }); } }
    }
    CHECK(variants.size() == 11u + 7u + 1u);
    CHECK(variants.count({ StoneBrainTakeCode(0, 0, 0), NeedleNamePin("") }) == 1u);
    const int code = StoneBrainTakeCode(1, 2, 1);
    const std::string pin = NeedleNamePin("Lightning Bolt");
    const TurnSolver::Plan* full = SoloPlan(plans, [&](const Action& a)
    { return IsMode(a, PermAbilityMode::StoneBrainExtirpate) && a.chosen_x == code && a.tutor_target.str() == pin; });
    REQUIRE(full != nullptr);
    GameState roll, real;
    GBoth(s, *full, roll, real);
    for (const GameState* g : { &roll, &real })
    {
        CHECK(InZone(g->exile, 1));
        CHECK(CountNamed(g->exile, "Lightning Bolt") == 4);
        CHECK(g->players[1].hand.size() == 2u);
        CHECK(g->players[1].library.size() == 2u);
        CHECK(Find(*g, 2)->tapped);
        CHECK(Find(*g, 3)->tapped);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Portal to Phyrexia.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 Portal ETB: each opponent sacrifices three of THEIR choice (tokens, then the smallest), at once")
{
    GameState s = GBase();
    Put(s, "Llanowar Elves", 5);                                   // ours: untouched
    Put(s, "Hinata, Dawn-Crowned", 100023, 1);                     // 4/4
    Put(s, "Goblin Guide", 100021, 1);                             // 2/2
    Put(s, "Llanowar Elves", 100020, 1);                           // 1/1
    Put(s, "Goblin Guide", 1500, 1, false, /*token=*/true);        // a token goes first
    Put(s, "Elvish Mystic", 100022, 1);                            // 1/1
    Put(s, "Portal to Phyrexia", 1);
    FireOwnEtbTriggers(s, 0, static_cast<int>(s.battlefield.size()) - 1);
    CHECK(Find(s, 5) != nullptr);
    CHECK(Find(s, 1500) == nullptr);
    CHECK(Find(s, 100020) == nullptr);
    CHECK(Find(s, 100022) == nullptr);
    CHECK(Find(s, 100021) != nullptr);
    CHECK(Find(s, 100023) != nullptr);
    CHECK(InZone(s.players[1].graveyard, 100020));                 // the OWNER's graveyard
    CHECK(InZone(s.players[1].graveyard, 100022));
    CHECK_FALSE(InZone(s.players[1].graveyard, 1500));             // a token ceases to exist
    // Fewer than three: all of them.
    GameState t = GBase();
    Put(t, "Goblin Guide", 100021, 1);
    ResolveEachOpponentSacrificesCreaturesEtb(t, 0, 3);
    CHECK(Find(t, 100021) == nullptr);
}

TEST_CASE("W1-8 Portal upkeep: options span both graveyards; the opposing creature enters ours, owner kept, Phyrexian")
{
    GameState s = GBase();
    s.deck_has_upkeep_reanimate = true;
    Put(s, "Portal to Phyrexia", 1);
    s.players[0].graveyard.push_back(Real("Llanowar Elves", 10));
    s.players[1].graveyard.push_back(Real("Goblin Guide", 100030));
    s.players[1].graveyard.push_back(Real("Goblin Guide", 100031));
    s.players[1].graveyard.push_back(Real("Lightning Bolt", 100032));   // not a creature card
    const CardParams& pp = DefOf("Portal to Phyrexia").params;
    CHECK(UpkeepReanimateOptions(s, 0, pp, nullptr) == std::vector<int>{ 10, 100030 });   // one per (owner, name)
    // Emeria's own list is unchanged (the reduction to the old code).
    const CardParams& emeria = DefOf("Emeria, the Sky Ruin").params;
    CHECK(UpkeepReanimateOptions(s, 0, emeria, nullptr)
          == GyReanimateCandidateNames(s, 0, UpkeepGyReanimateFilter(emeria), nullptr));
    const UpkeepGyReanimateSnapshot snap = SnapshotUpkeepGyReanimate(s);
    REQUIRE(snap.triggers.size() == 1u);
    CHECK(std::find(snap.targets.begin(), snap.targets.end(), 100030) != snap.targets.end());
    CHECK(std::find(snap.targets.begin(), snap.targets.end(), 100032) == snap.targets.end());
    {
        GameState g = s;
        g.scripted_upkeep_gy_reanimate = 1;                        // rank 1 at ordinal 0: the opposing Goblin Guide
        PerformUpkeepGyReanimate(g, snap);
        const Permanent* gg = Find(g, 100030);
        REQUIRE(gg != nullptr);
        CHECK(gg->controller_index == 0);
        CHECK(gg->owner_index == 1);
        CHECK(CardHasSubtype(gg->card, "Phyrexian"));
        CHECK_FALSE(InZone(g.players[1].graveyard, 100030));
        CHECK(InZone(g.players[0].graveyard, 10));
    }
    {
        // NOT "may": the decline code still returns a creature (the list's last entry, duplicate-not-whiff).
        GameState g = s;
        g.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(kUpkeepReanimateDecline);
        PerformUpkeepGyReanimate(g, snap);
        CHECK(Find(g, 100030) != nullptr);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// E43, the goldfish side.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-8 E43: Relic / Stone Brain stamp GyR_BothAllNames (sideboard too); dominance then sees their graveyard")
{
    Load();
    Decklist with_relic;
    with_relic.mainboard.push_back(DefOf("Island").card);
    with_relic.sideboard.push_back(DefOf("Relic of Progenitus").card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(with_relic) & GyR_BothAllNames) != 0);
    Decklist with_brain;
    with_brain.mainboard.push_back(DefOf("The Stone Brain").card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(with_brain) & GyR_BothAllNames) != 0);
    Decklist with_portal;
    with_portal.sideboard.push_back(DefOf("Portal to Phyrexia").card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(with_portal) & GyR_BothCreatureNames) != 0);
    Decklist without;
    without.mainboard.push_back(DefOf("Island").card);
    without.mainboard.push_back(DefOf("Lightning Bolt").card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(without) & GyR_BothAllNames) == 0);

    auto snap = [](const std::string& opp_gy_card, std::uint32_t readers)
    {
        GameState s = GBase();
        s.step = Step::Untap;
        s.deck_gy_readers = readers;
        s.players[1].graveyard.push_back(Real(opp_gy_card, 100040));
        return dominance::Build(s, DefaultProvider());
    };
    const dominance::DomSnap a = snap("Lightning Bolt", GyR_BothAllNames);
    const dominance::DomSnap b = snap("Forest", GyR_BothAllNames);
    REQUIRE(a.comparable);
    REQUIRE(b.comparable);
    CHECK(a.exact != b.exact);
    CHECK(snap("Lightning Bolt", GyR_None).exact == snap("Forest", GyR_None).exact);
}
