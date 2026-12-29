// SET8 FIX GROUP "hulk2" (logs/duel/s8fix-hulk2.md): World War Hulk chapter I's freed Ghalta and the chapter-I axis.
//   * item 1 (S8__Stompy__EE__00 seq 48): the freed Ghalta's "put any number" was a fixed put-all inside the search
//     window. Plan::saga_ch1_choice = kSagaCh1GhaltaHold + mask frees Ghalta by name and holds `mask` (read on the hand
//     at the trigger); TurnSolver emits those masks for a Saga-casting plan behind the provider's OffersPutSubset; after a
//     response (to the freed Ghalta, or to the Saga) the hold-back is re-decided through duelhook::t_redecide.
//   * item 2: chapter-I variants only on plans where a chapter I can fire (MTG_SAGA_CH1_SCOPE, default on); a
//     continuation's decline now rides ContPins.
//   * item 3: rank 0 (the first red/green creature in hand) is a variant -- it is not the heuristic pick -- and the
//     ranks are no longer capped at three.
#include <doctest/doctest.h>

#include "ai/ContPinScope.h"
#include "ai/DecisionProviders.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <deque>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& HDef(const std::string& name)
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
Card HCard(const std::string& name, int number)
{
    Card c = HDef(name).card;
    c.m_number = number;
    return c;
}
constexpr int kGhalta = 80, kHoof = 81, kDruid = 82, kElves = 83, kLlanowar = 84;

// Our main phase, World War Hulk on the battlefield with its first lore counter (chapter I about to resolve).
GameState HulkBoard(const std::vector<std::pair<std::string, int>>& hand)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(HCard("Forest", 900 + k)); }
    for (int k = 0; k < 6; ++k) { s.players[1].library.push_back(HCard("Island", 100900 + k)); }
    Permanent hulk;
    hulk.card = HCard("World War Hulk", 60);
    hulk.controller_index = hulk.owner_index = 0;
    hulk.lore_counters = 1;
    s.battlefield.push_back(hulk);
    for (const auto& [name, number] : hand) { s.players[0].hand.push_back(HCard(name, number)); }
    return s;
}
bool OnBattlefield(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [number](const Permanent& p) { return p.card.m_number == number; });
}
bool InHand(const GameState& s, int number)
{
    return std::any_of(s.players[0].hand.begin(), s.players[0].hand.end(),
                       [number](const Card& c) { return c.m_number == number; });
}
// Hand order Archdruid, Craterhoof, Ghalta: cand_slots ranks them 0, 1, 2. With Ghalta gone the hold-back classes are
// Craterhoof (mana value 8, bit 0) and Elvish Archdruid (3, bit 1).
std::vector<std::pair<std::string, int>> DruidHoofGhalta()
{
    return { { "Elvish Archdruid", kDruid }, { "Craterhoof Behemoth", kHoof }, { "Ghalta, Stampede Tyrant", kGhalta } };
}

// A duel window recorder: `g_changed` = the AfterCast window "changed our state" (no counter).
bool g_changed = false;
int g_windows = 0;
bool Recorder(GameState&, duelhook::PrioritySite& site)
{
    ++g_windows;
    return g_changed && site.window == duelhook::Window::AfterCast;
}
// The re-decision stand-in: records what it was handed, answers "hold Craterhoof" (mask 1).
int g_redecide_calls = 0;
int g_redecide_kx = -9;
std::string g_redecide_carrier = "unset";
bool HoldHoof(void*, const GameState&, StackEntry& e, const CardDefinition&)
{
    ++g_redecide_calls;
    g_redecide_kx = e.chosen_x.value_or(-1);
    g_redecide_carrier = e.tutor_target;
    e.chosen_x = 1;
    e.tutor_target = GhaltaPutChoicePin(std::string(), 1);
    return true;
}
struct RealTurnScope
{
    RealTurnScope(const GameState* real, bool changed)
    {
        g_changed = changed;
        g_windows = 0;
        g_redecide_calls = 0;
        g_redecide_kx = -9;
        g_redecide_carrier = "unset";
        duelhook::t_priority = &Recorder;
        duelhook::t_real = real;
        duelhook::t_resolution_changed = false;
    }
    ~RealTurnScope()
    {
        duelhook::t_priority = nullptr;
        duelhook::t_real = nullptr;
        duelhook::t_resolution_changed = false;
        duelhook::t_turn_over = false;
        g_changed = false;
    }
};

const Decklist& HDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    HDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const DecisionProvider& StompyVsEE()
{
    const Decklist& st = HDeck("decks/Stompy Surprise/Stompy Surprise.cod");
    const Decklist& opp = HDeck("decks/Enchanted Evening/Enchanted Evening.cod");
    return duelprov::SelectDuelProvider(DetectDecisionProvider(st), opp, DetectDecisionProvider(opp));
}
}  // namespace

TEST_CASE("s8fix hulk2-1: a Ghalta-hold pin frees Ghalta by name and holds the masked class")
{
    // Bit 0 = Craterhoof: Ghalta enters, Archdruid comes with it, Craterhoof stays in hand.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        ScriptedSagaCh1 pin(kSagaCh1GhaltaHold + 1);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(OnBattlefield(s, kGhalta));
        CHECK(OnBattlefield(s, kDruid));
        CHECK(InHand(s, kHoof));
        CHECK(g_scripted_saga_ch1 == kSagaCh1Heuristic);   // consumed once
    }
    // Bit 1 = Archdruid, although Archdruid is rank 0 in hand order: the pin names Ghalta, not a rank.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        ScriptedSagaCh1 pin(kSagaCh1GhaltaHold + 2);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(OnBattlefield(s, kGhalta));
        CHECK(OnBattlefield(s, kHoof));
        CHECK(InHand(s, kDruid));
    }
    // Mask 3 holds both: Ghalta enters alone.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        ScriptedSagaCh1 pin(kSagaCh1GhaltaHold + 3);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(OnBattlefield(s, kGhalta));
        CHECK(InHand(s, kHoof));
        CHECK(InHand(s, kDruid));
    }
}

TEST_CASE("s8fix hulk2-1: the plain rank still frees Ghalta with put-all, and a stale pin without a Ghalta frees the heuristic pick")
{
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        ScriptedSagaCh1 pin(2);   // rank 2 = Ghalta
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(OnBattlefield(s, kGhalta));
        CHECK(OnBattlefield(s, kHoof));
        CHECK(OnBattlefield(s, kDruid));
    }
    {
        GameState s = HulkBoard({ { "Fyndhorn Elves", kElves } });
        ScriptedSagaCh1 pin(kSagaCh1GhaltaHold + 1);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(OnBattlefield(s, kElves));   // nothing to name: the (only) heuristic candidate, as the base plan
    }
}

TEST_CASE("s8fix hulk2-1: a put-all freed Ghalta never consumes an outer armed hold-back")
{
    GameState s = HulkBoard(DruidHoofGhalta());
    GhaltaPutChoiceScope outer(GhaltaPutChoicePin(std::string(), 1));
    REQUIRE(g_ghalta_put_choice.armed);
    {
        ScriptedSagaCh1 pin(2);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
    }
    CHECK(OnBattlefield(s, kHoof));          // put all: the outer mask was not read
    CHECK(g_ghalta_put_choice.armed);        // ...and is still armed for whatever it belongs to
    CHECK(g_ghalta_put_choice.hold_mask == 1);
}

TEST_CASE("s8fix hulk2-1: after a response to the freed Ghalta its hold-back is re-decided (duelhook::t_redecide)")
{
    // The window changed our state: the chooser gets the plan's pin (put-all: kx 0, no carrier) and its answer resolves.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        RealTurnScope real(&s, /*changed=*/true);
        duelhook::RedecideScope hook(&HoldHoof, nullptr, /*responded=*/false);
        ScriptedSagaCh1 pin(2);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(g_windows == 2);                 // AfterCast + EtbTrigger (Ghalta has its own enters trigger)
        CHECK(g_redecide_calls == 1);
        CHECK(g_redecide_kx == 0);
        CHECK(g_redecide_carrier.empty());
        CHECK(OnBattlefield(s, kGhalta));
        CHECK(OnBattlefield(s, kDruid));
        CHECK(InHand(s, kHoof));               // the re-decided mask, not the stale put-all
    }
    // A pinned mask is handed over as the entry's chosen_x / carrier (option 0 of the chooser).
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        RealTurnScope real(&s, /*changed=*/true);
        duelhook::RedecideScope hook(&HoldHoof, nullptr, /*responded=*/false);
        ScriptedSagaCh1 pin(kSagaCh1GhaltaHold + 3);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(g_redecide_calls == 1);
        CHECK(g_redecide_kx == 3);
        CHECK(g_redecide_carrier == GhaltaPutChoicePin(std::string(), 3));
        CHECK(InHand(s, kHoof));
        CHECK(OnBattlefield(s, kDruid));
    }
    // No window changed anything and the Saga was not responded to: the pin stands, no chooser runs.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        RealTurnScope real(&s, /*changed=*/false);
        duelhook::RedecideScope hook(&HoldHoof, nullptr, /*responded=*/false);
        ScriptedSagaCh1 pin(2);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(g_redecide_calls == 0);
        CHECK(OnBattlefield(s, kHoof));
    }
    // A response to the World War Hulk itself (ResolveStack's responded flag) re-decides too.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        RealTurnScope real(&s, /*changed=*/false);
        duelhook::RedecideScope hook(&HoldHoof, nullptr, /*responded=*/true);
        ScriptedSagaCh1 pin(2);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(g_redecide_calls == 1);
        CHECK(InHand(s, kHoof));
    }
    // A search copy (t_real elsewhere) never reaches the chooser.
    {
        GameState s = HulkBoard(DruidHoofGhalta());
        GameState other;
        RealTurnScope real(&other, /*changed=*/true);
        duelhook::RedecideScope hook(&HoldHoof, nullptr, /*responded=*/true);
        ScriptedSagaCh1 pin(2);
        FireSagaChapter(s, 0, HDef("World War Hulk"), 1);
        CHECK(g_redecide_calls == 0);
        CHECK(OnBattlefield(s, kHoof));
    }
}

TEST_CASE("s8fix hulk2-1/2/3: chapter-I variants -- ranks from 0, the decline, the freed Ghalta's masks; none on a plan without the Saga")
{
    const DecisionProvider& prov = StompyVsEE();
    GameState s;
    s.m_provider          = &prov;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(HCard("Forest", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(HCard("Plains", 100900 + k)); }
    for (int k = 0; k < 9; ++k)
    {
        Permanent p;
        p.card = HCard("Forest", 101 + k);
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[0].hand.push_back(HCard("World War Hulk", 60));
    s.players[0].hand.push_back(HCard("Elvish Archdruid", kDruid));
    s.players[0].hand.push_back(HCard("Craterhoof Behemoth", kHoof));
    s.players[0].hand.push_back(HCard("Ghalta, Stampede Tyrant", kGhalta));
    s.players[0].hand.push_back(HCard("Llanowar Elves", kLlanowar));
    RefreshTypeStatics(s);
    REQUIRE(prov.OffersPutSubset(s, 0, HDef("Ghalta, Stampede Tyrant")));   // EE: the Wave + Opalescence sweeper pair

    TurnSolver::Plan hulk_plan, druid_plan;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::CastFromHand || a.chosen_x != 0) { continue; }
        if (a.card_name.str() == "World War Hulk" && hulk_plan.actions.empty()) { hulk_plan.actions.push_back(a); }
        if (a.card_name.str() == "Elvish Archdruid" && druid_plan.actions.empty()) { druid_plan.actions.push_back(a); }
    }
    REQUIRE(hulk_plan.actions.size() == 1);
    REQUIRE(druid_plan.actions.size() == 1);
    const auto options = TurnSolver::SubdecisionAxesForTest(s, true, { hulk_plan, druid_plan });
    std::set<int> hulk_ch1, druid_ch1;
    for (const TurnSolver::Plan& p : options)
    {
        if (p.actions.size() != 1) { continue; }
        const std::string nm = p.actions[0].card_name.str();
        if (nm == "World War Hulk") { hulk_ch1.insert(p.saga_ch1_choice); }
        if (nm == "Elvish Archdruid") { druid_ch1.insert(p.saga_ch1_choice); }
    }
    // Item 3: four red/green names -> ranks 0..3 (rank 0 = Elvish Archdruid, first in hand; rank 3 = Llanowar Elves,
    // past the old cap of three) + the heuristic base + the decline.
    CHECK(hulk_ch1.count(-1) == 1);
    for (int k = 0; k < 4; ++k) { CHECK(hulk_ch1.count(k) == 1); }
    CHECK(hulk_ch1.count(4) == 0);
    CHECK(hulk_ch1.count(kSagaCh1Decline) == 1);
    // Item 1: with Ghalta freed, three classes remain (Craterhoof 8, Archdruid 3, Llanowar 1): masks 1..7; no one-copy
    // (no duplicates) and no hold-all (not more than three classes).
    for (int m = 1; m <= 7; ++m) { CHECK(hulk_ch1.count(kSagaCh1GhaltaHold + m) == 1); }
    CHECK(hulk_ch1.count(kSagaCh1GhaltaHold + 8) == 0);
    CHECK(hulk_ch1.count(kSagaCh1GhaltaHold + 9) == 0);
    // Item 2: the Archdruid-only plan fires no chapter I, so it carries no chapter-I variant at all.
    CHECK(druid_ch1 == std::set<int>{ -1 });

    // The mask variant applied: Ghalta enters, Craterhoof (bit 0) held, the rest put.
    bool applied = false;
    for (const TurnSolver::Plan& p : options)
    {
        if (p.actions.size() != 1 || p.saga_ch1_choice != kSagaCh1GhaltaHold + 1) { continue; }
        GameState copy = s;
        TurnSolver::ApplyPlan(copy, p, true);
        CHECK(OnBattlefield(copy, kGhalta));
        CHECK(OnBattlefield(copy, kDruid));
        CHECK(OnBattlefield(copy, kLlanowar));
        CHECK(InHand(copy, kHoof));
        applied = true;
    }
    CHECK(applied);
}

TEST_CASE("s8fix hulk2-1/2: keys and continuation pins carry the new chapter-I values")
{
    // A chapter I fires only when a Saga enters, so a real plan carrying a chapter-I value is never empty; give these a
    // land drop (an empty plan keys as "<pass>" before any axis is read, nck::RootKey).
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Forest";
    p.saga_ch1_choice = kSagaCh1GhaltaHold + 2;
    const std::string k = nck::RootKey(p);
    CHECK(k.find("#sch1gh2") != std::string::npos);
    TurnSolver::Plan q;
    q.land_decided = true;
    q.land_to_play = "Forest";
    q.saga_ch1_choice = 2;
    const std::string kq = nck::RootKey(q);
    CHECK(kq.find("#sch12") != std::string::npos);
    CHECK(k != kq);

    // A continuation's DECLINE is a pin: it is recorded (Any) and installed over an outer rank.
    TurnSolver::Plan d;
    d.saga_ch1_choice = kSagaCh1Decline;
    const ContPins pins = ContPinsOf(d);
    CHECK(pins.Any());
    GameState st;
    ScriptedSagaCh1 outer(1);
    {
        ContPinScope scope(&pins, st);
        CHECK(g_scripted_saga_ch1 == kSagaCh1Decline);
    }
    CHECK(g_scripted_saga_ch1 == 1);
}
