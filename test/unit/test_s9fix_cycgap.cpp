// s9fix-cycgap (logs/duel/s9fix-cycgap.md): Unpredictable Cyclone's own decisions against Enchanted Evening.
//   1. MTG_DUEL_FC_ADD_CF (Gap B, DEFAULT ON, a model completeness fix): a lookahead line that ADDED one of our
//      permanents since the forecast (ours, nontoken, nonland, printed noncreature, not an Aura) reads the forecast
//      replayed with it projected onto the forecast side's board from the round it entered (RemovalCounterfactual's
//      dest-8 entries, InsertForecastAdditions), so the other side's own engine may answer it.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"

#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedCycgap()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

constexpr int kPC = duel::kProjBase;

GameState FreshCycgap()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// One of OUR real permanents (its definition kept), by printed card.
Permanent& PutOwn(GameState& s, const std::string& name, int number, bool entered_this_turn = true)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = entered_this_turn;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

struct AddFixture
{
    duel::Forecast fc;
    std::shared_ptr<duel::ForecastRemovalAlt> ra;
    std::vector<std::vector<duel::ForecastRemoval>> calls;
};

std::unique_ptr<AddFixture> MakeAddFixture()
{
    auto f = std::make_unique<AddFixture>();
    f->fc.base_turn = 3;
    duel::ForecastTurn ft;
    ft.burn = 0;
    f->fc.turns = { ft, ft, ft };
    f->fc.start_ours = { kPC + 5 };   // our permanent #5 was on the board the forecast was made against
    f->fc.start_ours_on = true;
    f->ra = std::make_shared<duel::ForecastRemovalAlt>();
    AddFixture* fx = f.get();
    f->ra->make = [fx](const std::vector<duel::ForecastRemoval>& removed)
    {
        fx->calls.push_back(removed);
        duel::ForecastTurn t;
        t.burn = 7;   // marks "the counterfactual was read"
        return std::vector<duel::ForecastTurn>{ t, t, t };
    };
    f->fc.removal = f->ra;
    return f;
}
}  // namespace

TEST_CASE("s9fix-cycgap item 1: the addition counterfactual's slot and default")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_FC_ADD_CF") == heurarm::DUEL_FC_ADD_CF);
    CHECK(duel::FcAddCfOn());   // DEFAULT ON (the test environment sets no MTG_DUEL_FC_ADD_CF)
}

TEST_CASE("s9fix-cycgap item 1: which of our permanents an addition read covers")
{
    EnsureCardsLoadedCycgap();
    GameState s = FreshCycgap();
    CHECK(duel::FcAddEligible(PutOwn(s, "Unpredictable Cyclone", 7)));   // an enchantment: yes
    CHECK(!duel::FcAddEligible(PutOwn(s, "Street Wraith", 8)));          // a creature: its combat is the lookahead's own
    CHECK(!duel::FcAddEligible(PutOwn(s, "Island", 9)));                  // a land: no
    CHECK(!duel::FcAddEligible(PutOwn(s, "Utopia Sprawl", 10)));          // an Aura: it goes with its host
    {
        Permanent& t = PutOwn(s, "Unpredictable Cyclone", 11);
        t.is_token = true;
        CHECK(!duel::FcAddEligible(t));                                    // a token: no
    }
    {
        Permanent& o = PutOwn(s, "Unpredictable Cyclone", 12);
        o.controller_index = 1;
        CHECK(!duel::FcAddEligible(o));                                    // not ours
    }
    {
        // Animated by a type static (Opalescence): still PRINTED noncreature, so covered.
        Permanent& a = PutOwn(s, "Unpredictable Cyclone", 13);
        a.card.AddType(CardType::Creature);
        a.card.m_power = 5;
        a.card.m_toughness = 5;
        CHECK(duel::FcAddEligible(a));
    }
}

TEST_CASE("s9fix-cycgap item 1: a line that cast Unpredictable Cyclone reads the forecast replayed with it")
{
    EnsureCardsLoadedCycgap();
    auto f = MakeAddFixture();
    {
        // Nothing added (our #5 was there already): exactly the forecast, nothing played.
        GameState a = FreshCycgap();
        PutOwn(a, "Unpredictable Cyclone", 5, /*entered_this_turn=*/false);
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) == nullptr);
        CHECK(f->calls.empty());
    }
    {
        // A creature added (Curator cast): not covered, nothing played.
        GameState a = FreshCycgap();
        PutOwn(a, "Curator of Mysteries", 6);
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) == nullptr);
        CHECK(f->calls.empty());
    }
    GameState a = FreshCycgap();
    PutOwn(a, "Unpredictable Cyclone", 7);   // cast this turn (round k = 1)
    {
        std::vector<int> nums = { 99 };
        const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, f->fc, &nums, nullptr);
        REQUIRE(got != nullptr);
        CHECK(got->front().burn == 7);
        CHECK(nums.empty());   // an addition is not a removal (the hook's first-round board is unchanged)
        REQUIRE(f->calls.size() == 1);
        REQUIRE(f->calls[0].size() == 1);
        const duel::ForecastRemoval& r = f->calls[0][0];
        CHECK(r.num == kPC + 7);
        CHECK(r.dest == 8);
        CHECK(r.at == 1);
        REQUIRE(r.add != nullptr);
        CHECK(r.add->controller_index == 1);   // the forecast side's opponent there
        CHECK(r.add->card.m_number == kPC + 7);
        CHECK(r.add->card.m_name.str() == "Unpredictable Cyclone (opp)");
        CHECK(r.add->card.HasType(CardType::Enchantment));
        CHECK((r.pos >> 24) == 1);
        CHECK((r.pos & 0xFFFFFF) == duel::FcAddKey(*r.add));
    }
    {
        // The same line again (another rollout reaching the same board): the cached game.
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 1);
        CHECK(f->ra->made.load() == 1);
    }
    {
        // A different projection (tapped) is a different key: its own game, so a cached game is a pure function of its key.
        GameState b = a;
        b.battlefield.back().tapped = true;
        CHECK(duel::RemovalCounterfactual(b, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 2);
    }
    {
        // Round 2: cast in the turn just played -> it enters at round 2; cast earlier -> round 1 (the first game).
        GameState c = a;
        c.turn_number = 4;
        CHECK(duel::RemovalCounterfactual(c, f->fc, nullptr, nullptr) != nullptr);
        REQUIRE(f->calls.size() == 3);
        CHECK(f->calls[2][0].at == 2);
        GameState d = a;
        d.turn_number = 4;
        d.battlefield.back().entered_this_turn = false;
        CHECK(duel::RemovalCounterfactual(d, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 3);   // the round-1 game, cached
    }
    {
        // Without the record (a hand-built forecast, or develop_alt off): no addition read.
        f->fc.start_ours_on = false;
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) == nullptr);
        f->fc.start_ours_on = true;
    }
}

TEST_CASE("s9fix-cycgap item 1: additions enter the forecast side's board at their round")
{
    EnsureCardsLoadedCycgap();
    GameState src = FreshCycgap();
    const Permanent& cyc = PutOwn(src, "Unpredictable Cyclone", 7);
    const duel::PubPerm pp = duel::SnapshotPerm(src, cyc, 0);
    std::vector<duel::ForecastRemoval> adds(2);
    adds[0].num = kPC + 7;
    adds[0].dest = 8;
    adds[0].at = 1;
    adds[0].add = std::make_shared<const Permanent>(pp.perm);
    Permanent second = pp.perm;
    second.card.m_number = kPC + 8;
    adds[1].num = kPC + 8;
    adds[1].dest = 8;
    adds[1].at = 2;
    adds[1].add = std::make_shared<const Permanent>(second);
    GameState y = FreshCycgap();   // the forecast side's state: player 0 = it, player 1 = us
    CHECK(duel::InsertForecastAdditions(y, adds, 1) == 1);
    CHECK(y.battlefield.size() == 1);
    CHECK(y.battlefield[0].controller_index == 1);
    CHECK(y.battlefield[0].card.m_number == kPC + 7);
    CHECK(duel::InsertForecastAdditions(y, adds, 1) == 0);   // already there: never twice
    CHECK(duel::InsertForecastAdditions(y, adds, 2) == 1);
    CHECK(y.battlefield.size() == 2);
    CHECK(duel::InsertForecastAdditions(y, adds, 3) == 0);
    // A board / hand removal entry is never inserted.
    std::vector<duel::ForecastRemoval> other(1);
    other[0].num = kPC + 9;
    other[0].dest = 0;
    other[0].add = std::make_shared<const Permanent>(second);
    CHECK(duel::InsertForecastAdditions(y, other, 1) == 0);
}
