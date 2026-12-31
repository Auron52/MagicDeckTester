// addcf-bound (logs/duel/addcf-bound.md): bounding the addition counterfactual (MTG_DUEL_FC_ADD_CF, s9fix-cycgap Gap B).
//   1. MTG_DUEL_FC_ADD_BLIND (DEFAULT ON, a sound identity fold): an addition the forecast side provably cannot see -- its
//      projection is vanilla and duel_add_inert (FcAddInert), and the forecast side's whole list is on the reviewed blind
//      list with no type-static source on its board (FcAddBlindPremise) -- is left out of the set.
//   2. MTG_DUEL_FC_ADD_CF_CHARGE (DEFAULT OFF, a re-price inert at an unlimited budget): a read whose set holds an addition
//      is charged like FCOST R1 (CfRead::add -> ChargeForecastCf's `add`).
//   3. MTG_DUEL_FC_ADD_CF_AFFORD (int13i-split; DEFAULT OFF, a re-price inert at an unlimited budget): an addition read is
//      admitted only when the reading decision can pay for its game (FcAddAffordAdmits).
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelSpeed.h"

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedAddcf()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

constexpr int kPC = duel::kProjBase;

GameState FreshAddcf()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

// One of OUR real permanents in a line's state (player 0 = us there).
Permanent& PutOwnA(GameState& s, const std::string& name, int number, bool entered_this_turn = true)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = entered_this_turn;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A forecast-side permanent as a line's state holds it (a projection: player 1, kProjBase + its number).
void PutTheirs(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardOf(name, kPC + number);
    p.card.m_name = name + " (opp)";
    p.card.RehashName();
    p.controller_index = 1;
    p.owner_index = 1;
    p.def_absent = true;
    s.battlefield.push_back(p);
}

std::vector<Card> ListOf(const std::vector<std::string>& names)
{
    std::vector<Card> out;
    int n = 1;
    for (const std::string& nm : names) { out.push_back(CardOf(nm, n++)); }
    return out;
}

const std::vector<std::string> kBurnList = {
    "Lightning Bolt", "Chain Lightning", "Searing Blaze", "Rift Bolt", "Skewer the Critics", "Monastery Swiftspear",
    "Price of Progress", "Mountain", "Fireblast", "Chandra's Incinerator", "Fiery Islet", "Chandra, Torch of Defiance",
    "Magma Jet", "Grim Lavamancer", "Light Up the Stage" };

struct BlindFixture
{
    duel::Forecast fc;
    std::shared_ptr<duel::ForecastRemovalAlt> ra;
    std::vector<std::vector<duel::ForecastRemoval>> calls;
};

std::unique_ptr<BlindFixture> MakeBlindFixture(bool blind)
{
    auto f = std::make_unique<BlindFixture>();
    f->fc.base_turn = 3;
    duel::ForecastTurn ft;
    ft.burn = 0;
    f->fc.turns = { ft, ft, ft };
    f->fc.start_ours = { kPC + 5 };
    f->fc.start_ours_on = true;
    f->ra = std::make_shared<duel::ForecastRemovalAlt>();
    f->ra->add_blind = blind;
    BlindFixture* fx = f.get();
    f->ra->make = [fx](const std::vector<duel::ForecastRemoval>& removed)
    {
        fx->calls.push_back(removed);
        duel::ForecastTurn t;
        t.burn = 7;   // marks "a counterfactual game was read"
        return std::vector<duel::ForecastTurn>{ t, t, t };
    };
    f->fc.removal = f->ra;
    return f;
}

int AddEntries(const std::vector<duel::ForecastRemoval>& set)
{
    int n = 0;
    for (const duel::ForecastRemoval& r : set) { n += r.dest == 8 ? 1 : 0; }
    return n;
}

struct ArmForce
{
    heurarm::Slot slot;
    ArmForce(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmForce() { heurarm::t_arm[slot] = -1; }
};
}  // namespace

TEST_CASE("addcf-bound: the levers' slots and defaults")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_FC_ADD_BLIND") == heurarm::DUEL_FC_ADD_BLIND);
    CHECK(heurarm::SlotOf("MTG_DUEL_FC_ADD_CF_CHARGE") == heurarm::DUEL_FC_ADD_CF_CHARGE);
    if (std::getenv("MTG_DUEL_FC_ADD_BLIND") == nullptr) { CHECK(duel::FcAddBlindOn()); }              // DEFAULT ON
    if (std::getenv("MTG_DUEL_FC_ADD_CF_CHARGE") == nullptr) { CHECK(!duel::FcAddCfChargeOn()); }      // DEFAULT OFF
}

TEST_CASE("addcf-bound: the addition-inert byte is derived from the reviewed parameter keys")
{
    EnsureCardsLoadedAddcf();
    auto inert = [](const char* n)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        REQUIRE(d != nullptr);
        return d->duel_add_inert;
    };
    for (const char* n : { "Exploration", "Sterling Grove", "Enchantress's Presence", "Sol Ring", "Call of the Wild",
                           "Unpredictable Cyclone", "Lightning Greaves", "Oblivion Ring", "Deeproot Pilgrimage" })
    {
        INFO(n);
        CHECK(inert(n));
    }
    // A Wave's fade counters, a type static, a Vial's charge counters (the ambush model): never.
    for (const char* n : { "Parallax Wave", "Opalescence", "Enchanted Evening", "Aether Vial" })
    {
        INFO(n);
        CHECK(!inert(n));
    }
}

TEST_CASE("addcf-bound: an addition is inert only when its projection is vanilla and carries nothing another state reads")
{
    EnsureCardsLoadedAddcf();
    GameState s = FreshAddcf();
    auto check = [&](const Permanent& p) { return duel::FcAddInert(p, duel::SnapshotPerm(s, p, 0).perm); };
    CHECK(check(PutOwnA(s, "Exploration", 7)));
    CHECK(check(PutOwnA(s, "Sol Ring", 8)));
    {
        Permanent& t = PutOwnA(s, "Sol Ring", 9);
        t.tapped = true;   // its tap state: a vanilla artifact nobody there can target
        CHECK(check(t));
    }
    CHECK(!check(PutOwnA(s, "Parallax Wave", 10)));   // fade counters, the prefix reader
    CHECK(!check(PutOwnA(s, "Opalescence", 11)));     // a cross-side type static keeps its definition there
    CHECK(!check(PutOwnA(s, "Aether Vial", 12)));     // not duel_add_inert
    {
        Permanent& a = PutOwnA(s, "Exploration", 13);
        a.is_animated = true;   // a creature there (our Opalescence): it fights in the lookahead's combat
        CHECK(!check(a));
    }
    {
        Permanent& t = PutOwnA(s, "Exploration", 14);
        t.is_token = true;
        CHECK(!check(t));
    }
}

TEST_CASE("addcf-bound: the forecast side's blind premise fails closed")
{
    EnsureCardsLoadedAddcf();
    const std::vector<Card> burn = ListOf(kBurnList);
    auto y_state = []
    {
        GameState y = FreshAddcf();   // the forecast side's state: player 0 = it, player 1 = us
        Permanent m;
        m.card = CardOf("Mountain", 1);
        m.controller_index = 0;
        m.owner_index = 0;
        y.battlefield.push_back(m);
        Permanent e;
        e.card = CardOf("Exploration", kPC + 5);
        e.card.m_name = "Exploration (opp)";
        e.card.RehashName();
        e.controller_index = 1;
        e.owner_index = 1;
        e.def_absent = true;
        y.battlefield.push_back(e);
        return y;
    };
    CHECK(duel::FcAddBlindPremise(y_state(), &burn, nullptr));
    CHECK(!duel::FcAddBlindPremise(y_state(), nullptr, nullptr));   // the list is not known
    {
        std::vector<Card> withTera = burn;
        withTera.push_back(CardOf("Terastodon", 99));   // destroys noncreature permanents
        CHECK(!duel::FcAddBlindPremise(y_state(), &withTera, nullptr));
    }
    {
        std::vector<Card> side = ListOf({ "Force of Vigor" });   // a sideboard card counts too
        CHECK(!duel::FcAddBlindPremise(y_state(), &burn, &side));
    }
    {
        GameState y = y_state();
        y.battlefield.back().def_absent = false;   // a projection of ours that keeps a definition (a twin, a cross-side card)
        CHECK(!duel::FcAddBlindPremise(y, &burn, nullptr));
    }
    {
        GameState y = y_state();
        Permanent o;
        o.card = CardOf("Opalescence", kPC + 6);   // our type static, crossed with its definition
        o.controller_index = 1;
        o.owner_index = 1;
        y.battlefield.push_back(o);
        CHECK(!duel::FcAddBlindPremise(y, &burn, nullptr));
    }
    {
        GameState y = y_state();
        y.battlefield.front().card.m_ts_mask = 1;   // a type-statics mark on its board
        CHECK(!duel::FcAddBlindPremise(y, &burn, nullptr));
    }
    {
        GameState y = y_state();
        Permanent t;
        t.card = CardOf("Terastodon", 50);   // a permanent of its own that is not on the list
        t.controller_index = 0;
        t.owner_index = 0;
        y.battlefield.push_back(t);
        CHECK(!duel::FcAddBlindPremise(y, &burn, nullptr));
    }
}

TEST_CASE("addcf-bound: the blind fold drops invisible additions and keeps the rest")
{
    EnsureCardsLoadedAddcf();
    {
        // Blind: an Exploration cast this turn reads the forecast itself, playing nothing.
        auto f = MakeBlindFixture(true);
        GameState a = FreshAddcf();
        PutOwnA(a, "Exploration", 7);
        duel::CfRead rd;
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, &rd) == nullptr);
        CHECK(f->calls.empty());
        CHECK(f->ra->add_folded.load() == 1);
        // The lever off (the identity check's control arm): replayed as before.
        {
            ArmForce off(heurarm::DUEL_FC_ADD_BLIND, 0);
            const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, f->fc, nullptr, &rd);
            REQUIRE(got != nullptr);
            CHECK(got->front().burn == 7);
            REQUIRE(f->calls.size() == 1);
            CHECK(AddEntries(f->calls[0]) == 1);
            CHECK(rd.add);
        }
    }
    {
        // Not blind (the forecast side could see it): replayed.
        auto f = MakeBlindFixture(false);
        GameState a = FreshAddcf();
        PutOwnA(a, "Exploration", 7);
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 1);
        CHECK(f->ra->add_folded.load() == 0);
    }
    {
        // Blind, with a Parallax Wave too: the Wave stays, alone in the set.
        auto f = MakeBlindFixture(true);
        GameState a = FreshAddcf();
        PutOwnA(a, "Exploration", 7);
        PutOwnA(a, "Parallax Wave", 8);
        duel::CfRead rd;
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, &rd) != nullptr);
        REQUIRE(f->calls.size() == 1);
        REQUIRE(f->calls[0].size() == 1);
        CHECK(f->calls[0][0].num == kPC + 8);
        CHECK(f->calls[0][0].dest == 8);
        REQUIRE(f->calls[0][0].add != nullptr);
        CHECK(f->calls[0][0].add->card.m_name.str() == "Parallax Wave (opp)");
        CHECK(rd.add);
        // The same line with a second, different invisible addition reads the same game (one key).
        GameState b = a;
        PutOwnA(b, "Sol Ring", 9);
        CHECK(duel::RemovalCounterfactual(b, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 1);
    }
    {
        // Blind, with an Opalescence: it keeps its definition there and would animate the rest, so nothing is dropped.
        auto f = MakeBlindFixture(true);
        GameState a = FreshAddcf();
        PutOwnA(a, "Exploration", 7);
        PutOwnA(a, "Opalescence", 8);
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) != nullptr);
        REQUIRE(f->calls.size() == 1);
        CHECK(AddEntries(f->calls[0]) == 2);
        CHECK(f->ra->add_folded.load() == 0);
    }
    {
        // Blind, and the line also removed one of the forecast side's noncreature starting permanents: it read the
        // REMOVAL SET game with the addition, so it reads that set's game without it (never ForecastAlt's single).
        auto f = MakeBlindFixture(true);
        duel::ForecastTurn alt_t;
        alt_t.burn = 3;
        f->fc.alt.push_back(duel::ForecastAlt{ kPC + 40, { alt_t, alt_t, alt_t } });
        GameState a = FreshAddcf();
        PutOwnA(a, "Exploration", 7);   // and their #40 is not on the line's board: removed
        duel::CfRead rd;
        const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, f->fc, nullptr, &rd);
        REQUIRE(got != nullptr);
        CHECK(got->front().burn == 7);
        REQUIRE(f->calls.size() == 1);
        REQUIRE(f->calls[0].size() == 1);
        CHECK(f->calls[0][0].num == kPC + 40);
        CHECK(f->calls[0][0].dest != 8);
        CHECK(!rd.add);   // no addition in the read set
        // With #40 still there, nothing was removed: the forecast itself.
        GameState b = a;
        PutTheirs(b, "Utopia Sprawl", 40);
        CHECK(duel::RemovalCounterfactual(b, f->fc, nullptr, nullptr) == nullptr);
        CHECK(f->calls.size() == 1);
    }
}

TEST_CASE("addcf-bound: the addition charge is inert without a finite decision budget")
{
    int id = 0;
    {
        ArmForce on(heurarm::DUEL_FC_ADD_CF_CHARGE, 1);
        CHECK(duel::FcAddCfChargeOn());
        // Outside a decision frame (and at an unlimited budget) TurnSolver::DecisionBudget() is null: nothing is charged.
        CHECK(duel::ChargeForecastCf(&id, 1000, true) == 0);
    }
    CHECK(duel::ChargeForecastCf(&id, 1000, true) == 0);    // off
    CHECK(duel::ChargeForecastCf(&id, 1000, false) == 0);   // not an addition read, R1 off
}

// int13i-split (MTG_DUEL_FC_ADD_CF_AFFORD, DuelChannel.h FcAddAffordOn): the affordability admission of an addition read.
TEST_CASE("int13i-split: the AFFORD lever's slot and default")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_FC_ADD_CF_AFFORD") == heurarm::DUEL_FC_ADD_CF_AFFORD);
    if (std::getenv("MTG_DUEL_FC_ADD_CF_AFFORD") == nullptr) { CHECK(!duel::FcAddAffordOn()); }   // DEFAULT OFF
    ArmForce on(heurarm::DUEL_FC_ADD_CF_AFFORD, 1);
    CHECK(duel::FcAddAffordOn());
}

TEST_CASE("int13i-split: an addition game is admitted only when the decision can pay for it")
{
    // Unlimited (or no decision frame): always admitted, whatever the price -- the lever is inert there.
    CHECK(duel::FcAddAffordAdmits(nullptr, false, 1000000));
    SearchBudget unlimited = SearchBudget::FromVirtualMs(0);
    CHECK(duel::FcAddAffordAdmits(&unlimited, false, 1000000));
    // A finite decision budget (5 virtual ms = 4,500 units): the price must fit what is left.
    SearchBudget b = SearchBudget::FromVirtualMs(5);
    CHECK(duel::FcAddAffordAdmits(&b, false, 4500));
    CHECK(!duel::FcAddAffordAdmits(&b, false, 4501));
    CHECK(!duel::FcAddAffordAdmits(&b, false, 338210));   // the Cyclone forecast game of the unit-test repro
    // A game this decision already paid for is read again for free; no estimate (a hand-built forecast) never refuses.
    CHECK(duel::FcAddAffordAdmits(&b, true, 338210));
    CHECK(duel::FcAddAffordAdmits(&b, false, 0));
    // A larger budget admits it: the lever only re-prices a finite budget.
    SearchBudget big = SearchBudget::FromVirtualMs(1000);
    CHECK(duel::FcAddAffordAdmits(&big, false, 338210));
}

TEST_CASE("int13i-split: with no finite decision budget the AFFORD lever reads every addition game as with it off")
{
    EnsureCardsLoadedAddcf();
    auto f = MakeBlindFixture(false);
    f->ra->base_units = 1000000;   // far above any decision budget
    GameState a = FreshAddcf();
    PutOwnA(a, "Exploration", 7);
    ArmForce on(heurarm::DUEL_FC_ADD_CF_AFFORD, 1);
    duel::CfRead rd;
    // No decision frame is open here (TurnSolver::DecisionBudget() is null, as at an unlimited budget): admitted.
    const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, f->fc, nullptr, &rd);
    REQUIRE(got != nullptr);
    CHECK(got->front().burn == 7);
    REQUIRE(f->calls.size() == 1);
    CHECK(AddEntries(f->calls[0]) == 1);
    CHECK(rd.add);
    CHECK(f->ra->add_refused.load() == 0);
    // ...and charged nothing there.
    CHECK(duel::ChargeForecastCf(rd.id, 1000, true) == 0);
}

// duel-speed (src/duel/DuelSpeed.h): MTG_FCAST_AFFORD's admission and pay-on-play charge, and P6's overrun base. Each is
// inert at an unlimited budget (or with no decision frame) and only re-prices a finite one.
TEST_CASE("duel-speed: a counterfactual game not yet played is admitted only when the decision can pay for it")
{
    CHECK(duel::FcastAffordAdmits(nullptr, false, 1000000));   // no decision frame / unlimited: inert
    SearchBudget unlimited = SearchBudget::FromVirtualMs(0);
    CHECK(duel::FcastAffordAdmits(&unlimited, false, 1000000));
    SearchBudget b = SearchBudget::FromVirtualMs(5);   // 4,500 units; MTG_FCAST_CPU_PRICE off (x1)
    CHECK(duel::FcastAffordAdmits(&b, false, 4500));
    CHECK(!duel::FcastAffordAdmits(&b, false, 4501));
    CHECK(duel::FcastAffordAdmits(&b, true, 1000000));    // already played: reads free
    CHECK(duel::FcastAffordAdmits(&b, false, 0));         // no estimate: never refuses
    SearchBudget big = SearchBudget::FromVirtualMs(2000);
    CHECK(duel::FcastAffordAdmits(&big, false, 1000000));  // a larger budget admits it
}

TEST_CASE("duel-speed: the pay-on-play charge moves only a finite budget")
{
    CHECK(duel::FcastAffordCharge(nullptr, 1000) == 0);
    SearchBudget unlimited = SearchBudget::FromVirtualMs(0);
    CHECK(duel::FcastAffordCharge(&unlimited, 1000) == 0);
    CHECK(unlimited.Used() == 0);
    SearchBudget b = SearchBudget::FromVirtualMs(5);
    const long long u0 = b.Used();
    CHECK(duel::FcastAffordCharge(&b, 1000) == 1000);      // MTG_FCAST_CPU_PRICE off: the game's own units
    CHECK(b.Used() - u0 == 1000);
    CHECK(duel::FcastAffordCharge(&b, 0) == 0);
}

TEST_CASE("duel-speed P6: the re-score's overrun base applies only inside its scope and never to an unlimited budget")
{
    SearchBudget b(72000);
    CHECK(duelspeed::OverrunBase(b) == 72000);
    {
        duelspeed::OverrunBaseScope s(18000);
        CHECK(duelspeed::OverrunBase(b) == 18000);
        SearchBudget small(9000);
        CHECK(duelspeed::OverrunBase(small) == 9000);       // a smaller budget keeps its own
        SearchBudget unlimited = SearchBudget::FromVirtualMs(0);
        CHECK(duelspeed::OverrunBase(unlimited) == unlimited.EffectiveLimit());
        duelspeed::OverrunBaseScope off(0);                  // a zero scope leaves the enclosing base
        CHECK(duelspeed::OverrunBase(b) == 18000);
    }
    CHECK(duelspeed::OverrunBase(b) == 72000);
}

// duel-speed: MTG_NCK_VOTE_POOL (src/duel/DuelSpeed.h duelspeed::VotePool / VoteSearchScope / CapPriced). Off, or at an
// unlimited budget, the pool is unarmed and every decision root keeps its own priced ceiling (byte-identical); armed, each
// vote search is cut at its fair share and the vote's priced work is bounded by the pool plus one floor per search.
TEST_CASE("duel-speed vote pool: unarmed off and at an unlimited budget, and then inert")
{
    const duelspeed::VotePool off = duelspeed::VotePool::Make(false, 18000, 8, 0, 25, 25000);
    CHECK(!off.Armed());
    const duelspeed::VotePool unl = duelspeed::VotePool::Make(true, 0, 8, 0, 25, 25000);   // unlimited budget
    CHECK(!unl.Armed());
    CHECK(unl.Share(10) == 0);
    CHECK(unl.CanPay(1000000));
    CHECK(unl.Remaining() == LLONG_MAX);
    // Outside a vote search (and inside one whose pool is unarmed) a root's own ceiling is untouched.
    CHECK(duelspeed::t_vote_pr_end == 0);
    CHECK(duelspeed::CapPriced(0) == 0);
    CHECK(duelspeed::CapPriced(12345) == 12345);
    duelspeed::VotePool u2 = unl;
    {
        duelspeed::VoteSearchScope s(u2, 3);
        CHECK(duelspeed::t_vote_pr_end == 0);
        CHECK(duelspeed::CapPriced(0) == 0);
        CHECK(duelspeed::CapPriced(777) == 777);
        workctr::t_priced += 1000000000LL;   // any amount of work: nothing booked, nothing cut
        CHECK(!s.Cut());
    }
    CHECK(u2.spent == 0);
}

TEST_CASE("duel-speed vote pool: each search is cut at its fair share; the vote is bounded by the pool plus a floor each")
{
    // 18,000 units x 25,000 ns = one decision budget of 0.45 s priced; MULT 0 = 4 x K = 32 budgets; floor 25 %.
    duelspeed::VotePool p = duelspeed::VotePool::Make(true, 18000, 8, 0, 25, 25000);
    REQUIRE(p.Armed());
    CHECK(p.unit == 18000LL * 25000LL);
    CHECK(p.total == 32LL * p.unit);
    CHECK(p.floor == p.unit / 4);
    CHECK(p.Share(16) == p.total / 16);
    // 60 searches that would each spend 5 decision budgets (more than the whole pool / 60).
    const long long want = 5 * p.unit;
    long long sum = 0;
    const int n = 60;
    for (int i = 0; i < n; ++i)
    {
        duelspeed::VoteSearchScope s(p, n - i);
        const long long cap = duelspeed::CapPriced(0);   // what a root armed now would get
        CHECK(cap > 0);
        CHECK(cap <= std::max(p.floor, p.Remaining() / (n - i)));
        CHECK(duelspeed::CapPriced(cap / 2) == cap / 2);  // a tighter own ceiling is kept
        const long long spend = std::min(want, cap);      // the priced trip stops the search at its cap
        workctr::t_priced += spend;
        sum += spend;
        CHECK(s.Cut() == (spend >= cap));
    }
    CHECK(duelspeed::t_vote_pr_end == 0);
    CHECK(sum == p.spent);
    CHECK(sum <= p.total + static_cast<long long>(n) * p.floor);
    CHECK(!p.CanPay(1));
    // A larger budget gives every search proportionally more (a re-price, never a cut at the top of the range).
    const duelspeed::VotePool big = duelspeed::VotePool::Make(true, 180000, 8, 0, 25, 25000);
    CHECK(big.Share(16) == 10 * duelspeed::VotePool::Make(true, 18000, 8, 0, 25, 25000).Share(16));
}

TEST_CASE("duel-speed vote pool FIXED mode: one cap per phase, whatever order the phase's searches run in")
{
    duelspeed::VotePool p = duelspeed::VotePool::Make(true, 18000, 8, 0, 25, 25000, /*fixed_mode=*/true);
    REQUIRE(p.Armed());
    p.Phase(15);   // stage 1: worlds 1..7 + about 8 cells
    const long long cap = p.total / 15;
    CHECK(p.Share(1) == cap);
    CHECK(p.Share(15) == cap);
    // Searches of one phase spending unequal amounts: every later search still gets the same cap (the default mode's
    // share would have moved with each spend).
    for (int i = 0; i < 7; ++i)
    {
        duelspeed::VoteSearchScope s(p, 15 - i);
        CHECK(duelspeed::CapPriced(0) == cap);
        workctr::t_priced += (i % 2 == 0) ? cap : cap / 3;
    }
    // The monotone clock: a per-game cache clear (the world switch's) between searches does not lose the work.
    const long long before = duelspeed::PricedNow();
    duelspeed::NotePricedReset();
    workctr::t_priced = 0;
    CHECK(duelspeed::PricedNow() == before);
    {
        duelspeed::VoteSearchScope s(p, 1);
        workctr::t_priced += cap / 2;
        CHECK(s.Spent() == cap / 2);
        CHECK(!s.Cut());
    }
    // The next phase's cap comes from the pool left at its barrier: an order-independent sum.
    p.Phase(4);
    CHECK(p.Share(9) == std::max(p.floor, p.Remaining() / 4));
    // Optional searches are admitted up front.
    CHECK(p.Admissible(1) == p.Remaining() / p.unit);
    const duelspeed::VotePool d = duelspeed::VotePool::Make(true, 18000, 8, 0, 25, 25000);   // default mode
    CHECK(d.Admissible(1) == -1);
}

TEST_CASE("duel-speed vote pool: a nested search never loosens the enclosing cut")
{
    duelspeed::VotePool p = duelspeed::VotePool::Make(true, 18000, 8, 2, 25, 25000);   // 2 budgets
    duelspeed::VoteSearchScope outer(p, 4);   // share: 0.5 budget
    const long long end_outer = duelspeed::t_vote_pr_end;
    {
        duelspeed::VoteSearchScope inner(p, 1);   // would be 2 budgets alone
        CHECK(duelspeed::t_vote_pr_end == end_outer);
    }
    CHECK(duelspeed::t_vote_pr_end == end_outer);
}

TEST_CASE("duel-speed: the forecast pool's debit moves only an armed pool")
{
    const long long prev = duel::FcastPoolSwap(-1);
    duel::FcastPoolDebit(300);
    CHECK(duel::FcastPoolSwap(1000) == -1);   // unarmed: nothing debited
    duel::FcastPoolDebit(300);                 // MTG_FCAST_CPU_PRICE off: x1
    duel::FcastPoolDebit(0);
    CHECK(duel::FcastPoolSwap(100) == 700);
    duel::FcastPoolDebit(300);
    CHECK(duel::FcastPoolSwap(prev) == 0);    // never below zero
}

TEST_CASE("duel-speed5 window pool: a leaf's plies are capped at what the leaf has left, never below one decision budget")
{
    // Unarmed leaf: no cap at all (a root's own ceiling is untouched), nothing booked.
    duelspeed::WinLeaf off;
    {
        const duelspeed::WinLeafPlyScope s(&off);
        CHECK(duelspeed::t_win_pr_end == 0);
        CHECK(duelspeed::CapPriced(12345, 900) == 12345);
        CHECK(duelspeed::CapPriced(0, 900) == 0);
    }
    CHECK(off.spent == 0);
    // A window pool at a 100 ms budget (90,000 units): 32 budgets of priced work; unlimited => unarmed (inert).
    const duelspeed::VotePool unl = duelspeed::VotePool::Make(true, 0, 1, 32, 25, 25000);
    CHECK(!unl.Armed());
    const duelspeed::VotePool wp = duelspeed::VotePool::Make(true, 90000, 1, 32, 25, 25000);
    REQUIRE(wp.Armed());
    CHECK(wp.total == 32LL * 90000LL * 25000LL);
    // A leaf of 1 s priced; a forecast decision of 900 units (1 virtual ms) has a floor of 900 x 25,000 ns = 22.5 ms.
    duelspeed::WinLeaf leaf;
    leaf.cap = leaf.left = 1000000000LL;
    const long long floor = 900LL * 25000LL;
    {
        const duelspeed::WinLeafPlyScope ply(&leaf);
        CHECK(duelspeed::t_win_pr_end > 0);
        CHECK(duelspeed::CapPriced(5000000000LL, 900) == leaf.cap);     // the leaf's share caps a looser own ceiling
        CHECK(duelspeed::CapPriced(1000, 900) == 1000);                  // a tighter own ceiling is kept
        workctr::t_priced += 600000000LL;
        CHECK(duelspeed::CapPriced(5000000000LL, 900) == 400000000LL);  // what the leaf has left
    }
    CHECK(duelspeed::t_win_pr_end == 0);
    CHECK(leaf.spent == 600000000LL);
    CHECK(leaf.left == 400000000LL);
    {
        const duelspeed::WinLeafPlyScope ply(&leaf);   // the next ply (another thread in play) continues the leaf
        workctr::t_priced += 900000000LL;              // past the share
        CHECK(duelspeed::CapPriced(5000000000LL, 900) == floor);        // never below one decision budget
        CHECK(duelspeed::CapPriced(5000000000LL, 0) == 1);              // (no budget given: the vote's 1 ns rule)
    }
    CHECK(leaf.spent == 1500000000LL);
    CHECK(leaf.left == 0);
    // Outside any ply the vote's rule is unchanged.
    CHECK(duelspeed::CapPriced(777) == 777);
}
