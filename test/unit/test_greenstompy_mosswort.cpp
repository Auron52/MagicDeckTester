// Unit tests for Mosswort Bridge (Green Stompy onboarding, 2026-12-20):
//   "Hideaway 4 (When this land enters, look at the top four cards of your library, exile one face down, then put the
//    rest on the bottom in a random order.) This land enters tapped. {T}: Add {G}. {G}, {T}: You may play the exiled
//    card without paying its mana cost if creatures you control have total power 10 or greater."
//
//  1. Card data: the params, the land-entry pin, the {T} mode.
//  2. The hideaway trigger on the land drop: the searched pick (rank pins, the clamp), the rest bottomed, the link.
//  3. A short / empty library; the pin menu is one option per NAME (none for a single name).
//  4. The power condition (CombatPowerOf: printed, pumps, Rancor) and the activation's enumeration gate.
//  5. The free play of a spell (a real cast), of a land (uses the land play), of Primordial Hydra (X = 0).
//  6. A free Rancor's host is a searched variant and the pinned host is the one used.
//  7. Both worlds realise the activation; human play's dig prompt.
//  8. Breakpoints: the activation marks site 9; the spent link is a new site-9 key.
//  9. Forgotten Ancient: the menu unfolds while a Bridge threshold is live; the reader reach counts a hideaway land.
// 10. Garruk's emblem: a hidden creature's free cast is sized on the in-plan pin axis; GreenStompyProvider orders the
//     emblem's candidates by projected power.
// 11. The idle pass survives with the activation available.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace
{
const char* const kBridge = "Mosswort Bridge";
constexpr int kBridgeNum = 50;
constexpr int kHiddenNum = 700;

const CardDefinition& MDef(const std::string& name)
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
Card MCard(const std::string& name, int number)
{
    Card c = MDef(name).card;
    c.m_number = number;
    c.RehashName();
    return c;
}
int MPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = MCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState MBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.game_seed           = 4243;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
const Permanent* MNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
bool MInZone(const std::vector<Card>& zone, int num)
{
    return std::any_of(zone.begin(), zone.end(), [num](const Card& c) { return c.m_number == num; });
}
std::vector<int> MLib(const GameState& s)
{
    std::vector<int> v;
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { v.push_back(s.players[0].library[i].m_number); }
    return v;
}
void MResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
void MCheckWorlds(const GameState& s, const TurnSolver::Plan& plan, const std::function<void(const GameState&)>& check)
{
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, MResolveAll);
    for (const GameState* g : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        check(*g);
    }
}
// An untapped Bridge (#50) holding `hidden` (#700) face down, an untapped Forest (#31) for the {G}, and Gigantosaurus
// (#32, power 10) unless `power10` is false.
GameState MBridgeBoard(const std::string& hidden, bool power10 = true)
{
    GameState s = MBase();
    const int bi = MPut(s, kBridge, kBridgeNum);
    s.exile.push_back(MCard(hidden, kHiddenNum));
    s.battlefield[static_cast<std::size_t>(bi)].scepter_imprinted_card_number = kHiddenNum;
    MPut(s, "Forest", 31);
    if (power10) { MPut(s, "Gigantosaurus", 32); }
    return s;
}
std::vector<Action> MHideawayActions(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::HideawayPlay)
        { out.push_back(a); }
    }
    return out;
}
// A library: Forest #900, Gigantosaurus #901, Rancor #902, Forest #903, Kalonian Tusker #904, Forest #905..#907.
void MLibrary(GameState& s)
{
    s.players[0].library.push_back(MCard("Forest", 900));
    s.players[0].library.push_back(MCard("Gigantosaurus", 901));
    s.players[0].library.push_back(MCard("Rancor", 902));
    s.players[0].library.push_back(MCard("Forest", 903));
    s.players[0].library.push_back(MCard("Kalonian Tusker", 904));
    for (int k = 905; k <= 907; ++k) { s.players[0].library.push_back(MCard("Forest", k)); }
}
}   // namespace

TEST_CASE("Mosswort Bridge: card data")
{
    const CardDefinition& b = MDef(kBridge);
    CHECK(b.card.IsLand());
    CHECK(b.params.enters_tapped);
    CHECK(b.params.hideaway_count == 4);
    REQUIRE(b.params.hideaway_play_cost.has_value());
    CHECK(b.params.hideaway_play_cost->ManaValue() == 1);
    CHECK(b.params.hideaway_play_cost->green == 1);
    CHECK(b.params.hideaway_play_min_total_power == 10);
    CHECK(LandHasEntryPinChoice(b));
    CHECK(PermAbilityTaps(PermAbilityMode::HideawayPlay));
    CHECK(b.library_reach_audited);
}

TEST_CASE("Mosswort Bridge: the land drop hides the PINNED rank; the rest go to the bottom; the link is set")
{
    // HideawayRanking (base) over Forest, Gigantosaurus, Rancor, Forest: Gigantosaurus (MV 7), Rancor (MV 1), Forest.
    const std::vector<std::pair<int, int>> pin_to_hidden{ { 0, 901 }, { 1, 902 }, { 2, 900 }, { 9, 900 }, { -1, 901 } };
    for (const auto& [pin, hidden] : pin_to_hidden)
    {
        INFO("pin " << pin);
        GameState s = MBase();
        s.players[0].lands_played_this_turn = 0;
        MLibrary(s);
        s.players[0].hand.push_back(MCard(kBridge, kBridgeNum));
        LandPlayOptions o;
        o.rad_mode = pin;
        REQUIRE(PlayLandFromHand(s, 0, MDef(kBridge), o));
        const Permanent* b = MNum(s, kBridgeNum);
        REQUIRE(b != nullptr);
        CHECK(b->tapped);
        CHECK(b->scepter_imprinted_card_number == hidden);
        CHECK(MInZone(s.exile, hidden));
        const std::vector<int> lib = MLib(s);
        REQUIRE(lib.size() == 7u);
        CHECK(lib.front() == 904);                                   // the old fifth card is the new top
        std::set<int> bottom(lib.end() - 3, lib.end());
        std::set<int> looked{ 900, 901, 902, 903 };
        looked.erase(hidden);
        CHECK(bottom == looked);
        CHECK(s.players[0].lands_played_this_turn == 1);
    }
}

TEST_CASE("Mosswort Bridge: a short library hides what is there; the pin menu is one option per name")
{
    GameState s = MBase();
    s.players[0].lands_played_this_turn = 0;
    s.players[0].library.push_back(MCard("Forest", 900));
    s.players[0].library.push_back(MCard("Gigantosaurus", 901));
    s.players[0].hand.push_back(MCard(kBridge, kBridgeNum));
    REQUIRE(PlayLandFromHand(s, 0, MDef(kBridge), LandPlayOptions{}));
    CHECK(MNum(s, kBridgeNum)->scepter_imprinted_card_number == 901);
    CHECK(MLib(s) == std::vector<int>{ 900 });

    GameState e = MBase();
    e.players[0].lands_played_this_turn = 0;
    e.players[0].hand.push_back(MCard(kBridge, kBridgeNum));
    REQUIRE(PlayLandFromHand(e, 0, MDef(kBridge), LandPlayOptions{}));
    CHECK(MNum(e, kBridgeNum)->scepter_imprinted_card_number == 0);
    CHECK(e.exile.empty());

    const DecisionProvider& prov = ResolveProvider(s);
    GameState m = MBase();
    MLibrary(m);
    CHECK(prov.LandEntryPinCandidates(m, 0, MDef(kBridge)) == std::vector<int>{ 0, 1, 2 });
    GameState f = MBase();
    for (int k = 0; k < 4; ++k) { f.players[0].library.push_back(MCard("Forest", 900 + k)); }
    f.players[0].library.push_back(MCard("Gigantosaurus", 950));   // fifth: not looked at
    CHECK(prov.LandEntryPinCandidates(f, 0, MDef(kBridge)).empty());
}

TEST_CASE("Mosswort Bridge: the total-power condition and the activation's enumeration gate")
{
    GameState s = MBridgeBoard("Kalonian Tusker", /*power10=*/false);
    for (int k = 0; k < 3; ++k) { MPut(s, "Kalonian Tusker", 40 + k); }   // 3 x 3 = 9
    CHECK(TotalPowerOfOwnCreatures(s, 0) == 9);
    CHECK_FALSE(HideawayPlayLive(s, 0, *MNum(s, kBridgeNum)));
    CHECK(MHideawayActions(s).empty());

    GameState pump = s;                                   // an until-end-of-turn pump (Overwhelming Stampede's shape)
    for (Permanent& q : pump.battlefield) { if (q.card.m_number == 40) { q.temp_power_bonus = 1; } }
    CHECK(TotalPowerOfOwnCreatures(pump, 0) == 10);
    CHECK(HideawayPlayLive(pump, 0, *MNum(pump, kBridgeNum)));
    CHECK(MHideawayActions(pump).size() == 1u);

    GameState rancor = s;                                 // Rancor's +2/+0 through the Aura bonus
    const int ri = MPut(rancor, "Rancor", 60);
    rancor.battlefield[static_cast<std::size_t>(ri)].aura_attached_to = 40;
    CHECK(TotalPowerOfOwnCreatures(rancor, 0) == 11);
    CHECK(HideawayPlayLive(rancor, 0, *MNum(rancor, kBridgeNum)));

    GameState tapped = pump;                              // {T} is part of the cost
    for (Permanent& q : tapped.battlefield) { if (q.card.m_number == kBridgeNum) { q.tapped = true; } }
    CHECK(MHideawayActions(tapped).empty());

    GameState none = pump;                                // no hidden card: nothing to play
    none.exile.clear();
    CHECK_FALSE(HideawayPlayLive(none, 0, *MNum(none, kBridgeNum)));
    CHECK(MHideawayActions(none).empty());
}

TEST_CASE("Mosswort Bridge: a hidden spell is CAST free (counted, link spent); a hidden land uses the land play")
{
    GameState s = MBridgeBoard("Kalonian Tusker");
    const int cast_before = s.spells_cast_this_turn;
    ApplyPermAbility(s, 0, kBridgeNum, PermAbilityMode::HideawayPlay);
    CHECK(MNum(s, kHiddenNum) != nullptr);
    CHECK_FALSE(MInZone(s.exile, kHiddenNum));
    CHECK(s.spells_cast_this_turn == cast_before + 1);
    CHECK(MNum(s, kBridgeNum)->scepter_imprinted_card_number == 0);
    CHECK_FALSE(HideawayPlayLive(s, 0, *MNum(s, kBridgeNum)));

    GameState land = MBridgeBoard("Forest");
    land.players[0].lands_played_this_turn = 1;           // the drop is spent: not playable now
    CHECK_FALSE(HideawayPlayLive(land, 0, *MNum(land, kBridgeNum)));
    CHECK(MHideawayActions(land).empty());
    land.players[0].bonus_land_drops_this_turn = 1;       // Exploration's extra drop
    REQUIRE(HideawayPlayLive(land, 0, *MNum(land, kBridgeNum)));
    ApplyPermAbility(land, 0, kBridgeNum, PermAbilityMode::HideawayPlay);
    REQUIRE(MNum(land, kHiddenNum) != nullptr);
    CHECK_FALSE(MNum(land, kHiddenNum)->tapped);
    CHECK(land.players[0].lands_played_this_turn == 2);
    CHECK(land.spells_cast_this_turn == 0);
    CHECK(MNum(land, kBridgeNum)->scepter_imprinted_card_number == 0);

    GameState hydra = MBridgeBoard("Primordial Hydra");    // X = 0: it enters with no counters
    ApplyPermAbility(hydra, 0, kBridgeNum, PermAbilityMode::HideawayPlay);
    const Permanent* h = MNum(hydra, kHiddenNum);
    CHECK((h == nullptr || PlusCountersOn(*h) == 0));
    CHECK(hydra.spells_cast_this_turn == 1);
}

TEST_CASE("Mosswort Bridge: a free Rancor's host is a searched variant; the pinned host is used")
{
    GameState s = MBridgeBoard("Rancor");
    MPut(s, "Kalonian Tusker", 33);
    const std::vector<Action> acts = MHideawayActions(s);
    std::set<int> hosts;
    for (const Action& a : acts) { hosts.insert(a.enchant_target); }
    CHECK(hosts == std::set<int>{ 32, 33 });
    for (int host : { 32, 33 })
    {
        INFO("host " << host);
        GameState g = s;
        {
            const HideawayPlayPinScope pins(host, -1, std::string());
            ApplyPermAbility(g, 0, kBridgeNum, PermAbilityMode::HideawayPlay);
        }
        const Permanent* r = MNum(g, kHiddenNum);
        REQUIRE(r != nullptr);
        CHECK(r->aura_attached_to == host);
    }
}

TEST_CASE("Mosswort Bridge: both worlds realise the activation; human play's hideaway prompt")
{
    GameState s = MBridgeBoard("Leatherback Baloth");
    const std::vector<Action> acts = MHideawayActions(s);
    REQUIRE(acts.size() == 1u);
    TurnSolver::Plan p;
    p.actions.push_back(acts.front());
    MCheckWorlds(s, p, [&](const GameState& g) {
        CHECK(MNum(g, kHiddenNum) != nullptr);
        CHECK(MNum(g, kBridgeNum)->tapped);
        CHECK(MNum(g, 31)->tapped);                      // the {G}: the Bridge never pays for itself
        CHECK(MNum(g, kBridgeNum)->scepter_imprinted_card_number == 0);
    });

    GameState h = MBase();
    h.players[0].lands_played_this_turn = 0;
    MLibrary(h);
    h.players[0].hand.push_back(MCard(kBridge, kBridgeNum));
    int asked = 0;
    std::string src;
    std::size_t n_examined = 0, n_legal = 0;
    DigChooser choose = [&](const GameState&, int, const std::string& source, const std::vector<Card>& examined,
                            const std::vector<int>& legal, int) {
        ++asked; src = source; n_examined = examined.size(); n_legal = legal.size();
        return -1;                                        // the AI's pick
    };
    DigChooser* prior = g_play_dig_chooser;
    g_play_dig_chooser = &choose;
    REQUIRE(PlayLandFromHand(h, 0, MDef(kBridge), LandPlayOptions{}));
    g_play_dig_chooser = prior;
    CHECK(asked == 1);
    CHECK(src == "Mosswort Bridge (hideaway)");
    CHECK(n_examined == 4u);
    CHECK(n_legal == 4u);
    CHECK(MNum(h, kBridgeNum)->scepter_imprinted_card_number == 901);   // the ranking's front
}

TEST_CASE("Mosswort Bridge: the activation marks site 9; the spent link is a new site-9 key")
{
    GameState s = MBridgeBoard("Kalonian Tusker");
    const std::vector<Action> acts = MHideawayActions(s);
    REQUIRE_FALSE(acts.empty());
    TurnSolver::Plan p;
    p.actions.push_back(acts.front());
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, p) & (1 << 9)) != 0);
    if (TurnSolver::PostEntryBreakpointClassOn())
    {
        const std::vector<uint64_t> before = TurnSolver::SnapshotActivatableAbilities(s);
        GameState after = s;
        ApplyPermAbility(after, 0, kBridgeNum, PermAbilityMode::HideawayPlay);
        for (Permanent& q : after.battlefield) { if (q.card.m_number == kBridgeNum) { q.tapped = true; } }
        CHECK(TurnSolver::PostEntryActivationPending(after, before));
    }
}

TEST_CASE("Mosswort Bridge x Forgotten Ancient: the move menu unfolds while the threshold is live; hideaway reach")
{
    GameState s = MBridgeBoard("Kalonian Tusker");
    const int fa = MPut(s, "Forgotten Ancient", 70);
    s.battlefield[static_cast<std::size_t>(fa)].counters.Add(Counter::Type::PlusOnePlusOne, 3);
    MPut(s, "Kalonian Tusker", 41);
    MPut(s, "Kalonian Tusker", 42);
    // Classes: the two Tuskers (one class), Gigantosaurus. Splits of 3 over (Gigantosaurus share g, Tusker share t),
    // g + t <= 3, each Tusker share as a partition over <= 2 members (t = 2: {2}, {1,1}; t = 3: {3}, {2,1}):
    // g = 0: 1 + 2 + 2, g = 1: 1 + 1 + 2, g = 2: 1 + 1, g = 3: 1 -- 12 moves, plus keep.
    CHECK(FaMoveThresholdLive(s, 0));
    CHECK(FaMoveMenu(s, fa).size() == 13u);
    GameState folded = s;
    for (Permanent& q : folded.battlefield) { if (q.card.m_number == kBridgeNum) { q.scepter_imprinted_card_number = 0; } }
    CHECK_FALSE(FaMoveThresholdLive(folded, 0));
    CHECK(FaMoveMenu(folded, fa).size() < 13u);

    // The reader reach: Overwhelming Stampede fourth in the library is beyond the draw, but within a hideaway land's
    // look when the Bridge is in hand.
    GameState r = MBase();
    for (int k = 0; k < 3; ++k) { r.players[0].library.push_back(MCard("Forest", 900 + k)); }
    r.players[0].library.push_back(MCard("Overwhelming Stampede", 950));
    for (int k = 0; k < 4; ++k) { r.players[0].library.push_back(MCard("Forest", 960 + k)); }
    CHECK_FALSE(FaGreatestPowerReaderReachable(r, 0));
    r.players[0].hand.push_back(MCard(kBridge, kBridgeNum));
    CHECK(FaGreatestPowerReaderReachable(r, 0));
}

TEST_CASE("Mosswort Bridge x Garruk's emblem: the free creature cast is sized on the in-plan pin axis")
{
    GameState s = MBridgeBoard("Leatherback Baloth");
    s.players[0].emblem_creature_cast_tutor = true;
    s.players[0].library.push_back(MCard("Kitchen Finks", 301));
    s.players[0].library.push_back(MCard("Kalonian Tusker", 302));
    for (int k = 0; k < 4; ++k) { s.players[0].library.push_back(MCard("Forest", 920 + k)); }
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || p.actions.front().kind != Action::Kind::ActivatePermAbility
            || p.actions.front().ability_mode != Action::AbilityMode::HideawayPlay) { continue; }
        pins.insert(p.land_search_pins.empty() ? 0 : p.land_search_pins.front());
    }
    CHECK(pins.count(1) == 1u);
    CHECK(pins.count(kLandSearchPinMask) == 1u);

    // GreenStompyProvider: the emblem's candidates by projected power (Primalcrux's chroma counts its own six pips).
    GameState t = MBase();
    t.players[0].library.push_back(MCard("Kitchen Finks", 301));
    t.players[0].library.push_back(MCard("Primalcrux", 302));
    t.players[0].library.push_back(MCard("Gigantosaurus", 303));
    const GreenStompyProvider prov;
    const std::vector<std::string> order = prov.TutorCandidates(t, 0, GarrukEmblemTutorSpec());
    REQUIRE(order.size() >= 3u);
    CHECK(order[0] == "Gigantosaurus");
    CHECK(order[1] == "Primalcrux");
}

TEST_CASE("Mosswort Bridge: with the activation available the search still offers doing nothing")
{
    GameState s = MBridgeBoard("Kalonian Tusker");
    bool hide = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::HideawayPlay)
            { hide = true; }
        }
    }
    // The pass is appended by the hosts, never by the enumerator (IdlePassWithAxes: element 0 is the pass).
    const std::vector<TurnSolver::Plan> idle = TurnSolver::IdlePassWithAxes(s);
    REQUIRE_FALSE(idle.empty());
    CHECK(idle[0].actions.empty());
    CHECK(hide);
}
