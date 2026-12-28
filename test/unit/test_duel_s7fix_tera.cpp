// SET7 FIX GROUP "tera" (logs/duel/s7fix-tera.md): Stompy's Terastodon and the opponent-model gaps Stompy hits.
//   * tera-1 (S7__MBurn__Stompy__01 seq 56): TeraMenuPrune no longer collapses the opponent's lands OUT against a fast deck
//     when we are desperate or Terastodon reaches every land the opponent has: they are uncertain (0), so searched.
//   * tera-2 (S7__Stompy__Cyclone__00 seq 57-61): a Terastodon World War Hulk's chapter I frees (directly, or through a
//     freed Ghalta) decides its targets AT THE TRIGGER, searched (Plan::call_tera_choices), not by the provider's pick.
//   * tera-4 (S7__Stompy__EE__01 seq 62-64): the active side's own-turn combat models the defender's free Force of Vigor
//     from its SAMPLED hand (duelhook::g_defender_hand) -- under Enchanted Evening it destroys attackers.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "ai/DuelDefenderModel.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <deque>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& SDef(const std::string& name)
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
Card SCard(const std::string& name, int number)
{
    Card c = SDef(name).card;
    c.m_number = number;
    return c;
}
int SPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = SCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
const Decklist& SDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    SDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const DecisionProvider& StompyVs(const char* path)
{
    const Decklist& st = SDeck("decks/Stompy Surprise/Stompy Surprise.cod");
    const Decklist& opp = SDeck(path);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(st), opp, DetectDecisionProvider(opp));
}
const char* const kBurn = "decks/Midrange Burn/Midrange Burn.cod";
const char* const kEE   = "decks/Enchanted Evening/Enchanted Evening.cod";

GameState TeraBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 8;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(SCard("Forest", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(SCard("Mountain", 100900 + k)); }
    for (int k = 0; k < 9; ++k) { SPut(s, "Forest", 101 + k); }
    s.players[0].hand.push_back(SCard("Terastodon", 50));
    return s;
}
const Permanent* SFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
// The verdict TeraMenuPrune gives the opposing permanent `number`.
int VerdictOf(const GameState& s, const DecisionProvider& prov, int number)
{
    const duelprov::OpponentProfile* opp = prov.DuelOpponent();
    REQUIRE(opp != nullptr);
    std::vector<std::vector<int>> classes;
    TeraOppTargetClasses(s, 0, classes);
    std::vector<int> reps;
    for (const auto& c : classes) { reps.push_back(c.front()); }
    std::vector<int> verdict;
    int kmin = -1, kmax = -1;
    REQUIRE(duelprov::TeraMenuPrune(s, 0, SDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    for (std::size_t i = 0; i < reps.size(); ++i)
    {
        for (int idx : classes[i])
        { if (s.battlefield[static_cast<std::size_t>(idx)].card.m_number == number) { return verdict[i]; } }
    }
    FAIL("no class holds ", number);
    return 99;
}
}  // namespace

TEST_CASE("s7fix tera-1: against a fast deck the opponent's lands are searched when we are desperate or they are all reachable")
{
    const DecisionProvider& prov = StompyVs(kBurn);
    // Five lands, our life 20: the "no Elephants against a fast deck" rule still collapses them out.
    GameState s = TeraBoard();
    s.m_provider = &prov;
    for (int k = 0; k < 5; ++k) { SPut(s, "Mountain", 100010 + k, 1); }
    REQUIRE(VerdictOf(s, prov, 100010) == -1);

    // At 2 life (the set7 seq 56 shape) the same lands reach the searched margin.
    s.players[0].life = 2;
    CHECK(VerdictOf(s, prov, 100010) == 0);

    // At 20 life but with only two lands (Terastodon strands the whole hand): searched as well.
    GameState two = TeraBoard();
    two.m_provider = &prov;
    SPut(two, "Mountain", 100020, 1);
    SPut(two, "Fiery Islet", 100021, 1);
    CHECK(VerdictOf(two, prov, 100020) == 0);
    CHECK(VerdictOf(two, prov, 100021) == 0);

    // The menu itself: desperate, Burn on exactly two lands -> the line destroying both is a cast variant.
    two.players[0].life = 2;
    std::set<std::pair<std::string, int>> variants;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(two, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Terastodon")
            { variants.insert({ a.tutor_target.str(), a.chosen_x }); }
        }
    }
    bool both = false;
    for (const auto& [pin, k] : variants)
    {
        std::vector<int> nums;
        REQUIRE(TeraOppPinTargets(pin, nums));
        if (std::count(nums.begin(), nums.end(), 100020) == 1 && std::count(nums.begin(), nums.end(), 100021) == 1)
        { both = true; }
    }
    CHECK(both);
}

TEST_CASE("s7fix tera-2: World War Hulk's freed Terastodon decides its targets at the trigger, searched")
{
    const DecisionProvider& prov = StompyVs(kEE);
    GameState s = TeraBoard();
    s.m_provider = &prov;
    s.players[0].hand.clear();
    s.players[0].hand.push_back(SCard("World War Hulk", 60));
    s.players[0].hand.push_back(SCard("Terastodon", 50));
    SPut(s, "Opalescence", 100001, 1);   // a lock piece: the provider's unpinned pick destroys it
    SPut(s, "Plains", 100005, 1);
    RefreshTypeStatics(s);
    TurnSolver::Plan base;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "World War Hulk")
        { base.actions.push_back(a); break; }
    }
    REQUIRE(base.actions.size() == 1);
    const auto options = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    REQUIRE(!options.empty());
    bool kept = false, destroyed = false, any_tera = false;
    for (const TurnSolver::Plan& p : options)
    {
        GameState copy = s;
        TurnSolver::ApplyPlan(copy, p, true);
        if (SFind(copy, 50) == nullptr) { continue; }   // the chapter declined or freed nothing
        any_tera = true;
        CHECK(p.call_tera_choices.size() == 1);          // the trigger is a searched choice
        if (SFind(copy, 100001) != nullptr) { kept = true; } else { destroyed = true; }
    }
    CHECK(any_tera);
    CHECK(kept);        // a line that leaves the opponent's permanents alone (the set7 exact-lethal shape)
    CHECK(destroyed);   // and the lock-piece line
}

namespace
{
constexpr int kProj = GameState::kDuelProjectionBase;
std::vector<Card> g_test_hand;
const std::vector<Card>* TestHand(const GameState&) { return g_test_hand.empty() ? nullptr : &g_test_hand; }
struct HandHook
{
    duelhook::DefenderHandFn old = duelhook::g_defender_hand;
    explicit HandHook(std::vector<Card> hand) { g_test_hand = std::move(hand); duelhook::g_defender_hand = &TestHand; }
    ~HandHook() { duelhook::g_defender_hand = old; g_test_hand.clear(); }
};
GameState FovBoard(bool evening)
{
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(SDef("Forest").card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 5;
    s.active_player_index = 0;
    s.players[1].life = 12;
    s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);   // no blocks: the Force alone answers
    s.duel_hex_search = true;
    s.deck_has_type_statics = true;
    for (int n = 11; n <= 13; ++n) { SPut(s, "Silvergill Adept", n); }   // 3 x 2 power (no lord)
    SPut(s, "Craterhoof Behemoth", 14);                                 // 5 power
    if (evening)
    {
        Permanent p;
        p.card = SCard("Enchanted Evening", kProj + 70);   // a cross-side card keeps its definition
        p.controller_index = p.owner_index = 1;
        s.battlefield.push_back(p);
    }
    RefreshTypeStatics(s);
    return s;
}
bool Gone(const GameState& s, int number) { return SFind(s, number) == nullptr; }
}  // namespace

TEST_CASE("s7fix tera-4: the defender's sampled free Force of Vigor answers an attack under Enchanted Evening")
{
    // Force of Vigor + another green card to pitch: one cast, the two attackers that matter most.
    {
        GameState s = FovBoard(true);
        HandHook hook({ SCard("Force of Vigor", 100), SCard("Calming Verse", 101) });
        RolloutSimulateCombat(s);
        CHECK(Gone(s, 14));                          // the Craterhoof (5) first
        int bears_gone = 0;
        for (int n = 11; n <= 13; ++n) { bears_gone += Gone(s, n) ? 1 : 0; }
        CHECK(bears_gone == 1);
        CHECK(s.players[1].life == 12 - 4);          // two Adepts connect: a "kill" of 11 is no kill
    }
    // Two Forces, one pitching the other is not enough for both: Force + Force pays for ONE cast (the other is the pitch).
    {
        GameState s = FovBoard(true);
        HandHook hook({ SCard("Force of Vigor", 100), SCard("Force of Vigor", 102) });
        RolloutSimulateCombat(s);
        CHECK(s.players[1].life == 12 - 4);
    }
    // No pitch card and no mana: no answer.
    {
        GameState s = FovBoard(true);
        HandHook hook({ SCard("Force of Vigor", 100) });
        RolloutSimulateCombat(s);
        CHECK(s.players[1].life == 12 - 11);
    }
    // Without Enchanted Evening the creatures are not legal targets: the full swing connects.
    {
        GameState s = FovBoard(false);
        HandHook hook({ SCard("Force of Vigor", 100), SCard("Calming Verse", 101) });
        RolloutSimulateCombat(s);
        CHECK(s.players[1].life == 12 - 11);
    }
    // No sampled hand on this thread (the hook returns null): unchanged.
    {
        GameState s = FovBoard(true);
        RolloutSimulateCombat(s);
        CHECK(s.players[1].life == 12 - 11);
    }
}
