// s12fix-deck3 (logs/duel/s12fix-deck3.md): set 11 FIX-QUEUE #39-#41.
//   item 1 (#39) the defender's Parallax Wave answers a removal of itself in the searching side's model
//                (MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE, DEFAULT ON) and Merfolk's own-turn Sink into Stupor on a charged
//                Wave waits for the end step (MTG_DUEL_SINK_WAVE_EOT, DEFAULT OFF, lossy);
//   item 2 (#40) the kInstantAnswer hold hint needs mana that can cast the answer (MTG_HOLDHINT_ANSWER_PAYABLE, DEFAULT ON)
//                and the land-only idle yield admits a cheaper life twin (MTG_NCK_IDLE_TWIN_EXTENDS, DEFAULT ON);
//   item 3 (#41) a main-phase cycle that could wait for the opponent's end step loses an equal-wins tie
//                (MTG_NCK_EOT_CYCLE_LAST, DEFAULT OFF, a USER-owned tie order).
#include <doctest/doctest.h>

#include "ai/DuelDefenderModel.h"
#include "ai/LifeTwin.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/CyclerConserve.h"
#include "ai/duel/HoldHints.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <cstdlib>
#include <string>
#include <vector>

// ai/DuelDefenderModel.cpp and ai/duel/MerfolkDuel.cpp (declared here to keep their headers untouched).
namespace dueldef { int ApplyDefenderWaveRemovalResponse(GameState& s, int wave_number, bool pre_combat); }
bool SinkWaveWaitsForEndStep(const GameState& s, const Action& a, bool is_pre_combat);

namespace
{
constexpr int kMax = 15;
constexpr int kNw = kMax + 1;
const CardDefinition& D3Def(const std::string& name)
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
Permanent& D3Put(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = D3Def(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
Permanent* D3Find(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int D3Index(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
constexpr int kWave = duel::kProjBase + 30;
// Merfolk's own main 1 (a duel side's state) facing EE's projected Parallax Wave with `counters` fade counters, and four
// Merfolk of ours that have been under our control since the turn began.
GameState D3MerfolkVsWave(int counters)
{
    GameState ys;
    ys.active_player_index = 0;
    D3Put(ys, "Parallax Wave", 30, 0).fade_counters = counters;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 17;
    s.players[1].life = 8;
    duel::PrepareDuelState(s);
    duel::Project(s, duel::Snapshot(ys));
    D3Put(s, "Kumena's Speaker", 15, 0);
    D3Put(s, "Lord of Atlantis", 19, 0);
    D3Put(s, "Master of the Pearl Trident", 23, 0);
    D3Put(s, "Merfolk Mistbinder", 27, 0);
    return s;
}
Action D3Sink(int target)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName("Sink into Stupor");
    a.def = &D3Def("Sink into Stupor");
    a.enchant_target = target;
    return a;
}
Card D3Card(const std::string& name, int number)
{
    Card c = D3Def(name).card;
    c.m_number = number;
    return c;
}
struct D3Env
{
    std::string name;
    std::string old;
    bool had = false;
    D3Env(const char* n, const char* v) : name(n)
    {
        const char* o = std::getenv(n);
        had = o != nullptr;
        if (had) { old = o; }
        setenv(n, v, 1);
    }
    ~D3Env() { if (had) { setenv(name.c_str(), old.c_str(), 1); } else { unsetenv(name.c_str()); } }
};
}  // namespace

TEST_CASE("s12fix-deck3 item 1: the defender's Wave answers a bounce of itself; the exiled creatures return summoning sick")
{
    // AB__CH__EE__Merfolk__00 r4 seq 41-43: Merfolk's search proposed {land + Sink into Stupor -> Parallax Wave} as "win
    // T4"; the real EE exiled all four Merfolk in response and they came back unable to attack.
    GameState s = D3MerfolkVsWave(5);
    REQUIRE(D3Find(s, kWave) != nullptr);
    for (int n : { 15, 19, 23, 27 }) { REQUIRE(CanAttackFull(*D3Find(s, n), s.battlefield, 0)); }
    CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, kWave, /*pre_combat=*/true) == 4);
    CHECK(D3Find(s, kWave)->fade_counters == 1);
    for (int n : { 15, 19, 23, 27 }) { CHECK(D3Find(s, n) == nullptr); }   // linked to the Wave in exile
    // The bounce resolves: the Wave leaves, its linked cards return as new objects (CR 400.7), summoning sick.
    REQUIRE(ReturnPermanentToOwnersHand(s, D3Index(s, kWave), std::string()));
    for (int n : { 15, 19, 23, 27 })
    {
        CAPTURE(n);
        Permanent* p = D3Find(s, n);
        REQUIRE(p != nullptr);
        CHECK(p->entered_this_turn);
        CHECK_FALSE(CanAttackFull(*p, s.battlefield, 0));
    }
}

TEST_CASE("s12fix-deck3 item 1: the response is bounded by the counters, skipped after combat, and off with the lever")
{
    {
        GameState s = D3MerfolkVsWave(2);
        CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, kWave, true) == 2);   // two counters: two exiles
        CHECK(D3Find(s, kWave)->fade_counters == 0);
        // the highest combat power first: two of the four are still here
        int here = 0;
        for (int n : { 15, 19, 23, 27 }) { here += D3Find(s, n) != nullptr ? 1 : 0; }
        CHECK(here == 2);
    }
    {
        GameState s = D3MerfolkVsWave(5);
        CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, kWave, /*pre_combat=*/false) == 0);   // nothing to gain
        CHECK(D3Find(s, kWave)->fade_counters == 5);
    }
    {
        GameState s = D3MerfolkVsWave(5);
        D3Find(s, 15)->tapped = true;          // an attacker already spent: re-entering untapped would help us
        D3Find(s, 19)->entered_this_turn = true;   // summoning sick already
        CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, kWave, true) == 2);
    }
    {
        GameState s = D3MerfolkVsWave(0);      // no counter: no answer
        CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, kWave, true) == 0);
    }
    {
        GameState s = D3MerfolkVsWave(5);
        s.duel_hex_search = false;             // not a duel side's state
        CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, kWave, true) == 0);
    }
    {
        GameState s = D3MerfolkVsWave(5);
        CHECK(dueldef::ApplyDefenderWaveRemovalResponse(s, 15, true) == 0);   // not a Wave (our own creature)
    }
}

TEST_CASE("s12fix-deck3 item 1: Sink into Stupor on a charged Wave waits for the end step when it buys no attack")
{
    GameState s = D3MerfolkVsWave(5);
    CHECK(SinkWaveWaitsForEndStep(s, D3Sink(kWave), /*is_pre_combat=*/true));    // 5 counters cover 4 attackers
    CHECK(SinkWaveWaitsForEndStep(s, D3Sink(kWave), /*is_pre_combat=*/false));   // main 2: always
    GameState t = D3MerfolkVsWave(2);
    CHECK_FALSE(SinkWaveWaitsForEndStep(t, D3Sink(kWave), true));   // 2 counters, 4 attackers: it clears the way
    CHECK(SinkWaveWaitsForEndStep(t, D3Sink(kWave), false));
    GameState u = D3MerfolkVsWave(0);
    CHECK_FALSE(SinkWaveWaitsForEndStep(u, D3Sink(kWave), true));   // an empty Wave answers nothing
    Action other = D3Sink(kWave);
    other.card_name = InternedName("Lord of Atlantis");
    other.def = &D3Def("Lord of Atlantis");
    CHECK_FALSE(SinkWaveWaitsForEndStep(s, other, true));   // not a bounce spell
    CHECK_FALSE(EnvOn("MTG_DUEL_SINK_WAVE_EOT"));            // DEFAULT OFF (lossy; the USER's call)
    CHECK(EnvOn("MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE", true)); // DEFAULT ON
}

TEST_CASE("s12fix-deck3 item 2: an instant answer the turn's mana cannot cast holds nothing up")
{
    // ctl__EE__Stompy__01 r2 seq 14: Forest + Utopia Sprawl + a land drop = 3 mana; Force of Vigor costs 4.
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Permanent& forest = D3Put(s, "Forest", 100, 0);
    (void)forest;
    int num = 200;
    for (const char* n : { "Enchantress's Presence", "Force of Vigor", "Forest" }) { s.players[0].hand.push_back(D3Card(n, num++)); }
    TurnSolver::Plan presence;
    presence.land_decided = true;
    presence.land_to_play = "Forest";
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName("Enchantress's Presence");
    presence.actions.push_back(a);
    REQUIRE(holdhint::AnswerPayableOn());   // DEFAULT ON
    CHECK(holdhint::TurnMana(s) == 2);      // one untapped Forest + the open land drop
    CHECK((holdhint::For(s, presence, nullptr) & holdhint::kInstantAnswer) == 0u);
    {
        D3Env off("MTG_HOLDHINT_ANSWER_PAYABLE", "0");
        CHECK((holdhint::For(s, presence, nullptr) & holdhint::kInstantAnswer) != 0u);   // the old read
    }
    // With four mana on the board the answer could be held up: the hint holds.
    for (int k = 0; k < 3; ++k) { D3Put(s, "Forest", 101 + k, 0); }
    CHECK((holdhint::For(s, presence, nullptr) & holdhint::kInstantAnswer) != 0u);
    // A pitch spell (Force of Will) needs no held mana.
    CHECK_FALSE(holdhint::HeldManaCasts(D3Def("Force of Will"), 10));
    CHECK(holdhint::HeldManaCasts(D3Def("Force of Vigor"), 4));
    CHECK_FALSE(holdhint::HeldManaCasts(D3Def("Force of Vigor"), 3));
}

TEST_CASE("s12fix-deck3 item 2: the land-only yield admits a strictly cheaper life twin of an extending rival")
{
    // Candidates: 0 {Forest + Presence} (no life), 1 {Foothills} (the land-only lead), 2 {Foothills, crack, Presence}
    // (1 life; the same plays as 0 on another mana base).
    std::vector<lifetwin::RootCost> rc(3);
    rc[0].key = 7; rc[0].casts = 1; rc[0].life_lost = 0;
    rc[1].key = 9; rc[1].casts = 0; rc[1].life_lost = 0;
    rc[2].key = 7; rc[2].casts = 1; rc[2].life_lost = 1;
    std::vector<char> ext = { 0, 0, 1 };   // ExtendsLandOnly: only 2 drops the lead's land
    REQUIRE(holdhint::IdleTwinExtendsOn());   // DEFAULT ON
    CHECK(holdhint::TwinExtends(ext, rc) == 1);
    CHECK(ext == std::vector<char>{ 1, 0, 1 });
    // The yield then picks candidate 0: 2 carries the twin's waste bit (useless), 0 wins as many worlds and is not
    // consistently beaten by the lead (the set 11 values).
    const std::vector<std::vector<int>> v = {
        { kNw, 9, kNw, kNw, 8, kNw, kNw, kNw },
        { kNw, kNw, kNw, kNw, 7, kNw, 8, kNw },
        { kNw, kNw, kNw, kNw, kNw, kNw, 7, 8 },
    };
    const std::vector<char> keep = { 1, 1, 1 }, isp = { 0, 0, 0 }, useless = { 0, 0, 1 };
    const std::vector<unsigned> hold = { 0, 0, 0 };
    CHECK(nck::IdleRival(v, 1, keep, isp, hold, useless, kMax, {}, -1, &ext, nullptr) == 0);
    std::vector<char> ext0 = { 0, 0, 1 };
    CHECK(nck::IdleRival(v, 1, keep, isp, hold, useless, kMax, {}, -1, &ext0, nullptr) == -1);   // before the fix
    {
        D3Env off("MTG_NCK_IDLE_TWIN_EXTENDS", "0");
        std::vector<char> e = { 0, 0, 1 };
        CHECK(holdhint::TwinExtends(e, rc) == 0);
    }
    // A pricier twin is never admitted by a cheaper extending one; a non-twin never.
    std::vector<char> e2 = { 1, 0, 0 };
    CHECK(holdhint::TwinExtends(e2, rc) == 0);
}

TEST_CASE("s12fix-deck3 item 3: a main-phase cycle that nothing this turn can use is deferrable; the tie goes to a rival")
{
    // ctl__Cyclone__Merfolk__01 r1 seq 8: T1 Island + Curator of Mysteries cycled with the last {U}, vs T1 Ponder.
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 1;
    s.deck_has_cycle_draw_replacement = true;
    int num = 300;
    for (const char* n : { "Island", "Curator of Mysteries", "Ponder", "Brainstorm" }) { s.players[0].hand.push_back(D3Card(n, num++)); }
    TurnSolver::Plan cyc;
    cyc.land_decided = true;
    cyc.land_to_play = "Island";
    Action c;
    c.kind = Action::Kind::DigDraw;
    c.card_name = InternedName("Curator of Mysteries");
    c.def = &D3Def("Curator of Mysteries");
    c.cost = D3Def("Curator of Mysteries").params.cycling_cost.value();
    cyc.actions.push_back(c);
    CHECK(cycconserve::EotDeferrableCycle(cyc, s, /*mana=*/1));
    CHECK_FALSE(cycconserve::EotDeferrableCycle(cyc, s, /*mana=*/2));   // a {1} left could cast a drawn Ponder
    TurnSolver::Plan nodrop = cyc;
    nodrop.land_decided = false;
    nodrop.land_to_play.clear();
    CHECK_FALSE(cycconserve::EotDeferrableCycle(nodrop, s, 1));   // a drawn land could still be the drop
    GameState nrep = s;
    nrep.deck_has_cycle_draw_replacement = false;
    CHECK_FALSE(cycconserve::EotDeferrableCycle(cyc, nrep, 1));
    TurnSolver::Plan ponder;
    ponder.land_decided = true;
    ponder.land_to_play = "Island";
    Action p;
    p.kind = Action::Kind::CastFromHand;
    p.card_name = InternedName("Ponder");
    ponder.actions.push_back(p);
    CHECK_FALSE(cycconserve::EotDeferrableCycle(ponder, s, 1));
    // The set 11 vote: 0 Ponder, 1 land (absent past the bound), 2 the cycle (the pick), 3 pass.
    const std::vector<std::vector<int>> v = {
        { 6, kNw, 8, 8, 8, 7, 7, kNw },
        { 6, kNw, 7, -1, -1, -1, -1, -1 },
        { 5, kNw, 8, 7, 7, 7, 9, kNw },
        { 6, kNw, 8, kNw, 7, 10, kNw, kNw },
    };
    const std::vector<char> dfr = { 0, 0, 1, 0 };
    CHECK(cycconserve::EotCycleRival(v, 2, dfr, {}, kMax) == 0);
    CHECK(cycconserve::EotCycleRival(v, 0, dfr, {}, kMax) == -1);   // the pick holds no deferrable cycle
    // A pick consistently better than every equal-wins rival keeps its cycle.
    const std::vector<std::vector<int>> w = { { 6, 6, 6 }, { 5, 5, 6 } };
    CHECK(cycconserve::EotCycleRival(w, 1, { 0, 1 }, {}, kMax) == -1);
    CHECK_FALSE(cycconserve::EotCycleLastOn());   // DEFAULT OFF (a USER-owned tie order)
}
