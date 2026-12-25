// Wild Pair B6a -- the Stage 2d review's search-core fixes (docs/design/wildpair-research/review_core.md).
//   * BUG 1 / BUG 2 / RISK 5: the Wild Pair deck's four resolution-time choices (the Wild Pair fetch, Phyrexian
//     Dreadnought's sacrifice set, Ashen Rider's exile target, Serra's Emissary's card type) ride the per-event champion
//     stream through ConsumeChampionStreamPin, which tells an installed probe each ordinal's REAL option count; the axis
//     (TurnSolver AppendSubdecisionAxes) probes every plan and fans the real decision tree -- joint Wild Pair fetches
//     included -- instead of a sized product.
//   * RISK 7: Ashen Rider's enter target set is the battlefield as the trigger went on the stack (before a simultaneous
//     Wild Pair trigger put its creature).
//   * RISK 4: Wild Pair casts before the creatures (WildPairProvider::CastOrderRank; now the FULL draft order).
//   * RISK 6: the Emissary inert-type drop is computed (TypeProtectionLandObserversOnlyHurtUs).
// Written, not run (the CPU phase builds and runs them).
#include <doctest/doctest.h>
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/TypeProtection.h"
#include <algorithm>
#include <string>
#include <vector>

namespace
{

void LoadWp6()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw6(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

const char* const kWildPair    = "Wild Pair";
const char* const kHorror      = "Hunted Horror";
const char* const kRhonas      = "Rhonas the Indomitable";
const char* const kRider       = "Ashen Rider";
const char* const kGriselbrand = "Griselbrand";
const char* const kIona        = "Iona, Shield of Emeria";
const char* const kTomb        = "Ancient Tomb";

GameState FreshWp6()
{
    g_pending_etb_bounces.clear();
    GameState s;
    s.active_player_index         = 0;
    s.turn_number                 = 5;
    s.game_seed                   = 1225;
    s.players[0].life             = 20;
    s.players[1].life             = 20;
    s.deck_gy_readers             = 0;
    s.deck_has_endstep_reanimate  = false;
    s.deck_has_upkeep_reanimate   = false;
    s.deck_has_wild_pair          = true;
    s.deck_has_sac_power_etb      = true;
    s.deck_has_enter_dies_choice  = true;
    s.deck_has_type_protection    = true;
    return s;
}

int PutW6(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card              = Dw6(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void LibW6(GameState& s, const std::string& name, int number)
{
    Card c = Dw6(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}

bool OnBoard6(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_number == number; });
}
int CountOnBoard6(const GameState& s, const std::string& name)
{
    return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(),
                                          [&](const Permanent& p) { return p.card.m_name == name; }));
}

struct ChampionPins6
{
    std::vector<int> pins;
    explicit ChampionPins6(std::vector<int> p) : pins(std::move(p))
    { g_prophets_champion_pins = &pins; g_prophets_champion_cursor = 0; }
    ~ChampionPins6() { g_prophets_champion_pins = nullptr; g_prophets_champion_cursor = 0; }
};

// A probe that records (ordinal, ranks, decline) for every consumed ordinal.
struct Seen { int ordinal; int ranks; bool decline; };
thread_local std::vector<Seen> t_seen;
void RecordProbe(int ordinal, int ranks, bool decline, int /*kind, B6c*/) { t_seen.push_back(Seen{ ordinal, ranks, decline }); }
struct ProbeOn
{
    void (*old)(int, int, bool, int) = g_champion_stream_probe;
    ProbeOn() { t_seen.clear(); g_champion_stream_probe = &RecordProbe; }
    ~ProbeOn() { g_champion_stream_probe = old; }
};

}   // namespace

// ---- 1. THE STREAM READER ---------------------------------------------------------------------------------------

TEST_CASE("B6a stream reader: one ordinal per call, the probe sees each ordinal's options, a short list is exhausted")
{
    ProbeOn probe;
    ChampionPins6 cp({ 3, -2 });
    bool ex = false;
    CHECK(ConsumeChampionStreamPin(5, true, ex) == 3);
    CHECK_FALSE(ex);
    CHECK(ConsumeChampionStreamPin(2, false, ex) == -2);
    CHECK_FALSE(ex);
    CHECK(ConsumeChampionStreamPin(4, true, ex) == -1);
    CHECK(ex);                                   // installed list, past its end
    REQUIRE(t_seen.size() == 3);
    CHECK(t_seen[0].ordinal == 0);
    CHECK(t_seen[0].ranks == 5);
    CHECK(t_seen[0].decline);
    CHECK(t_seen[1].ordinal == 1);
    CHECK_FALSE(t_seen[1].decline);
    CHECK(t_seen[2].ordinal == 2);
}

// ---- 2. JOINT WILD PAIR FETCHES (BUG 2) -------------------------------------------------------------------------

TEST_CASE("B6a Wild Pair: two triggers take two ordinals; a joint non-front pick fetches both chosen names")
{
    LoadWp6();
    GameState s = FreshWp6();
    PutW6(s, kWildPair, 1);
    PutW6(s, kWildPair, 2);
    PutW6(s, kHorror, 10, 0, true);          // 7/7 = 14: the entrant
    LibW6(s, kGriselbrand, 101);             // 7/7 = 14
    LibW6(s, kIona, 102);                    // 7/7 = 14
    LibW6(s, kHorror, 103);                  // 7/7 = 14
    const std::vector<std::string> before = WildPairCandidates(s, 0, 14);
    REQUIRE(before.size() == 3);
    const std::string first = before[1];     // rank 1 for trigger 1
    {
        ProbeOn probe;
        ChampionPins6 cp({ 1, 1 });
        ResolveWildPairTriggers(s, 0, 10, /*cast_from_hand=*/true);
        CHECK(g_prophets_champion_cursor >= 2);
        REQUIRE(t_seen.size() >= 2);
        CHECK(t_seen[0].ranks == 3);         // three names + the decline
        CHECK(t_seen[0].decline);
        CHECK(t_seen[1].ranks == 2);         // the live menu: the first pick's last copy is gone
    }
    CHECK(CountOnBoard6(s, first) >= 1);
    // Trigger 2 took rank 1 of the two names left: neither the decline nor a repeat of the first pick.
    CHECK(s.players[0].library.size() == 1);
    CHECK(s.players[0].library[0].m_name != first);
}

TEST_CASE("B6a Wild Pair: -2 declines one trigger (no search, no shuffle) while the other fetches")
{
    LoadWp6();
    GameState s = FreshWp6();
    PutW6(s, kWildPair, 1);
    PutW6(s, kWildPair, 2);
    PutW6(s, kHorror, 10, 0, true);
    LibW6(s, kGriselbrand, 101);
    LibW6(s, kIona, 102);
    {
        ChampionPins6 cp({ -2, 0 });
        ResolveWildPairTriggers(s, 0, 10, true);
    }
    CHECK(s.battlefield.size() == 4);        // two Wild Pairs, the entrant, one fetch
    CHECK(s.players[0].library.size() == 1);
}

// ---- 3. THE PROBE-AND-FAN (BUG 1 / BUG 2 / RISK 5) ----------------------------------------------------------------

TEST_CASE("B6a axis: a Horror cast under two Wild Pairs fans every joint fetch, the double decline included")
{
    LoadWp6();
    GameState s = FreshWp6();
    PutW6(s, kWildPair, 1);
    PutW6(s, kWildPair, 2);
    PutW6(s, "Swamp", 50);
    PutW6(s, "Swamp", 51);
    Card h = Dw6(kHorror).card;
    h.m_number = 20;
    s.players[0].hand.push_back(h);
    LibW6(s, kGriselbrand, 101);
    LibW6(s, kIona, 102);
    LibW6(s, kRhonas, 103);                  // 5/5: not a 14
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.card_name  = kHorror;
    a.def        = &Dw6(kHorror);
    a.hand_index = -1;
    a.cost       = Dw6(kHorror).card.m_mana_cost;
    a.card_mv    = Dw6(kHorror).card.m_mana_cost.ManaValue();
    TurnSolver::Plan base;
    base.actions = { a };
    base.land_decided = true;
    std::vector<std::vector<int>> pins;
    for (const TurnSolver::Plan& p : TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { base }))
    { if (!p.champion_pins.empty()) { pins.push_back(p.champion_pins); } }
    auto has_prefix = [&](std::vector<int> want)
    {
        return std::any_of(pins.begin(), pins.end(), [&](const std::vector<int>& v)
        { return v.size() >= want.size() && std::equal(want.begin(), want.end(), v.begin()); });
    };
    // Trigger 1: ranks 0, 1 and the decline over {Griselbrand, Iona}; trigger 2 over the library it then sees -- ONE name
    // after a fetch (rank 0 or the decline), both after a decline. Every joint pair is a variant (the all-front pair is
    // the unpinned plan itself); a pair the live menus do not have ({0, 1}: one name left) is not.
    CHECK(has_prefix({ 1, 0 }));
    CHECK(has_prefix({ 0, -2 }));
    CHECK_FALSE(has_prefix({ 0, 1 }));
    CHECK(has_prefix({ -2, -2 }));
    CHECK(has_prefix({ 1, -2 }));
    CHECK(has_prefix({ -2, 1 }));
    // No duplicate variant, and nothing sized past the real menus (a rank 2 would be a clamped duplicate).
    std::vector<std::vector<int>> sorted = pins;
    std::sort(sorted.begin(), sorted.end());
    CHECK(std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end());
    for (const std::vector<int>& v : pins) { for (int x : v) { CHECK(x <= 1); } }
}

// ---- 4. ASHEN RIDER'S TARGET SET (RISK 7) -----------------------------------------------------------------------

TEST_CASE("B6a Ashen Rider: the creature its own Wild Pair trigger fetched is not a legal target of its enter trigger")
{
    LoadWp6();
    GameState s = FreshWp6();
    PutW6(s, kWildPair, 1);
    const int r = PutW6(s, kRider, 10, 0, true);   // 5/5 = 10: cast from hand
    (void)r;
    LibW6(s, kRhonas, 101);                         // 5/5 = 10
    {
        ProbeOn probe;
        ChampionPins6 cp({ 0, 9 });   // fetch Rhonas; then the Rider's highest rank (clamped to the last class)
        ResolveWildPairTriggers(s, 0, 10, /*cast_from_hand=*/true);
        REQUIRE(OnBoard6(s, 101));
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 10)
            { FireOwnEtbTriggers(s, 0, i, std::string(), -1); break; }
        }
        REQUIRE(g_pending_etb_bounces.size() == 1);
        CHECK(g_pending_etb_bounces[0].snapshot);
        CHECK(std::find(g_pending_etb_bounces[0].legal.begin(), g_pending_etb_bounces[0].legal.end(), 101)
              == g_pending_etb_bounces[0].legal.end());
        DrainPendingEtbBounces(s);
        REQUIRE(t_seen.size() == 2);
        CHECK(t_seen[1].ranks == 2);   // Wild Pair and the Rider itself -- not the fetched Rhonas
    }
    CHECK(OnBoard6(s, 101));           // whatever rank, Rhonas was never a target
    CHECK(g_rider_entry_snapshot_entrant == 0);
}

TEST_CASE("B6a Ashen Rider: a Rider put by Wild Pair snapshots at its own entry (it and the board then)")
{
    LoadWp6();
    GameState s = FreshWp6();
    PutW6(s, kWildPair, 1);
    PutW6(s, kRhonas, 10, 0, true);    // the entrant
    PutW6(s, "Forest", 201, 1);
    LibW6(s, kRider, 101);
    {
        ChampionPins6 cp({ 0, 0 });
        ResolveWildPairTriggers(s, 0, 10, true);
        REQUIRE(g_pending_etb_bounces.size() == 1);
        const std::vector<int>& legal = g_pending_etb_bounces[0].legal;
        CHECK(std::find(legal.begin(), legal.end(), 101) != legal.end());   // the Rider itself (no "another")
        CHECK(std::find(legal.begin(), legal.end(), 10) != legal.end());
        DrainPendingEtbBounces(s);
    }
    CHECK_FALSE(OnBoard6(s, 201));     // the front: the opponent's permanent
}

// ---- 5. CAST ORDER (RISK 4) AND THE EMISSARY DROP (RISK 6) ------------------------------------------------------

// The FULL order (USER 2026-12-25: "Yes, Wild Pair should go first, but you should create a full order for review.";
// DRAFT, WildPairProvider::CastOrderRank): every nonland card of the list on its own rank, strictly increasing in the
// draft's order -- Wild Pair before every creature, Enlightened Tutor after every creature (each Wild Pair fetch shuffles).
TEST_CASE("Wild Pair cast order: the full draft order is total and strictly increasing")
{
    LoadWp6();
    const GameState s = FreshWp6();
    WildPairProvider wp;
    const char* const order[] = { "Lotus Bloom", kWildPair, "Phyrexian Dreadnought", "Gisela, Blade of Goldnight",
                                  "Serra's Emissary", "Elderscale Wurm", kHorror, "Rhonas the Indomitable", "Ashen Rider",
                                  "Griselbrand", "Iona, Shield of Emeria", "Arbiter of Knollridge", "Enlightened Tutor",
                                  "Sterling Grove" };
    int prev = -1;
    for (const char* nm : order)
    {
        const int r = wp.CastOrderRank(s, Dw6(nm));
        CHECK_MESSAGE(r > prev, nm);
        CHECK_MESSAGE(wp.CastOrderTierName(r) != nullptr, nm);
        prev = r;
    }
    CHECK(wp.CastOrderTotalByName());
}

TEST_CASE("B6a Emissary: the inert type is dropped under Land only while every land observer just hurts us")
{
    LoadWp6();
    GameState s = FreshWp6();
    PutW6(s, kTomb, 1);
    CHECK(TypeProtectionLandObserversOnlyHurtUs(s, 0));
    LibW6(s, "Kessig Wolf Run", 101);   // a land that TARGETS (pumps our creature): Land no longer dominates
    CHECK_FALSE(TypeProtectionLandObserversOnlyHurtUs(s, 0));
    int inert = -1;
    std::vector<int> menu = TypeProtectionEngineMenu(s, 0, &inert);
    REQUIRE(inert >= 0);
    std::vector<int> ordered = menu;
    WildPairProvider().CardTypeProtectionOrder(s, 0, inert, ordered);
    CHECK(std::find(ordered.begin(), ordered.end(), inert) != ordered.end());   // kept
    CHECK(ordered.front() == static_cast<int>(CardType::Land));                  // still ordered first
}
