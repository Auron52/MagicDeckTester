// S8FIX LAZYFC (logs/duel/s8fix-lazyfc.md; duel/DuelChannel.h ForecastLazy; MTG_FCAST_LAZY, DEFAULT ON): each of the K
// main development forecasts is played on its FIRST READ instead of before the turn; the dealt hand stays up front. A
// sound fold: every read sees exactly the forecast the up-front route computes, and an unread one is never played.
// These tests pin (1) the lazy state's mechanics (once, any thread, copies share it, the read mark in both positions),
// (2) the lookahead hook (it asks for the content only on a turn that reads it, with outcomes equal to the up-front
// forecast's), and (3) MakeForecast's two routes giving the same forecast on a real deck (game, dealt hand,
// counterfactual set, a counterfactual's game), the deferred one first read on another thread.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace duel
{
Forecast DuelMakeForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& yst, const PublicView& xv,
                                 int base_turn, int turns, std::uint64_t seed, int gi, bool with_alt, int sample, bool lazy,
                                 long long* lazy_cpu_us);   // DuelRunner.cpp
std::string DuelForecastFingerprintForTest(const std::vector<ForecastTurn>& f);   // DuelRunner.cpp
}

namespace
{
constexpr int kPLz = duel::kProjBase;

void EnsureCardsLoadedLz()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Permanent& PutLz(GameState& s, const std::string& name, int number, CardType type)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(type);
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState FreshLz()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int FindLz(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

duel::ForecastTurn TurnLz(const duel::PublicView& end, int burn)
{
    duel::ForecastTurn ft;
    ft.end = end;
    ft.burn = burn;
    return ft;
}

// A hand-built forecast of the opponent's board (Forest #20, engine #9): three turns burning 2 each, a counterfactual
// without the engine (burns 0) and a land counterfactual (burns 0), each counting its games in `games`.
struct LzFixture
{
    duel::PublicView v;
    duel::Forecast fc;
    std::shared_ptr<std::atomic<int>> games = std::make_shared<std::atomic<int>>(0);
};
std::unique_ptr<LzFixture> MakeLzFixture()
{
    auto f = std::make_unique<LzFixture>();
    GameState now = FreshLz();
    PutLz(now, "Forest", 20, CardType::Land);
    PutLz(now, "Engine", 9, CardType::Enchantment);
    f->v = duel::Snapshot(now);
    f->fc.base_turn = 3;
    f->fc.horizon = 3;
    for (const duel::PubPerm& pp : f->v.perms) { f->fc.start.push_back(pp.perm.card.m_number); }
    f->fc.turns = { TurnLz(f->v, 2), TurnLz(f->v, 2), TurnLz(f->v, 2) };
    GameState g = now;
    g.battlefield.erase(g.battlefield.begin() + FindLz(g, 9));
    const duel::PublicView end = duel::Snapshot(g);
    std::shared_ptr<std::atomic<int>> games = f->games;
    f->fc.alt.push_back(duel::ForecastAlt::MakeLazy(kPLz + 9, [games, end]
    {
        ++*games;
        return std::vector<duel::ForecastTurn>{ TurnLz(end, 0), TurnLz(end, 0), TurnLz(end, 0) };
    }));
    f->fc.start_lands = { kPLz + 20 };
    auto ra = std::make_shared<duel::ForecastRemovalAlt>();
    const duel::PublicView v = f->v;
    ra->make = [games, v](const std::vector<duel::ForecastRemoval>&)
    {
        ++*games;
        return std::vector<duel::ForecastTurn>{ TurnLz(v, 0), TurnLz(v, 0), TurnLz(v, 0) };
    };
    f->fc.removal = ra;
    return f;
}

// The deferred form of `content` (MakeForecast's lever-on shape): a stub with base_turn / horizon / start and the dealt
// hand, whose make copies `content` into the body and counts its plays in `played`.
duel::Forecast DeferLz(duel::Forecast content, std::shared_ptr<std::atomic<int>> played)
{
    duel::Forecast stub;
    stub.base_turn = content.base_turn;
    stub.horizon = content.horizon;
    stub.start = content.start;
    stub.det_hand_on = content.det_hand_on;
    stub.det_hand = content.det_hand;
    stub.det_hidden = content.det_hidden;
    stub.det_hand_dealt = content.det_hand_dealt;
    auto c = std::make_shared<duel::Forecast>(std::move(content));
    stub.lazy = std::make_shared<duel::ForecastLazy>();
    stub.lazy->deferred = true;
    stub.lazy->make = [c, played](duel::Forecast& body)
    {
        ++*played;
        body = *c;
    };
    return stub;
}

struct OutcomeLz
{
    bool alive = false;
    int life = 0;
    std::vector<int> bf;
    bool operator==(const OutcomeLz& o) const { return alive == o.alive && life == o.life && bf == o.bf; }
};
OutcomeLz RunHookLz(const duel::Forecast* fc, GameState a)
{
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = fc;
    OutcomeLz o;
    o.alive = duel::LookaheadOpponentCombat(a);
    o.life = a.players[0].life;
    for (const Permanent& p : a.battlefield) { o.bf.push_back(p.card.m_number); }
    std::sort(o.bf.begin(), o.bf.end());
    duel::t_lookahead = duel::LookaheadCfg{};
    return o;
}
// Our state at the opponent's notional turn k, with `gone` of its permanents destroyed by our line.
GameState LineLz(const duel::PublicView& v, const std::vector<int>& gone, int k)
{
    GameState a = FreshLz();
    a.players[0].life = 10;
    duel::Project(a, v);
    for (int n : gone)
    {
        const int i = FindLz(a, kPLz + n);
        REQUIRE(i >= 0);
        a.players[1].graveyard.push_back(a.battlefield[static_cast<std::size_t>(i)].card);
        a.battlefield.erase(a.battlefield.begin() + i);
    }
    a.turn_number = 3 + k - 1;
    return a;
}

struct ArmScopeLz
{
    heurarm::Slot slot;
    std::int8_t saved;
    ArmScopeLz(heurarm::Slot s, int v) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = static_cast<std::int8_t>(v); }
    ~ArmScopeLz() { heurarm::t_arm[slot] = saved; }
};

std::vector<std::string> CardKeysLz(const std::vector<Card>& z)
{
    std::vector<std::string> out;
    for (const Card& c : z) { out.push_back(std::to_string(c.m_number) + ":" + c.m_name.str()); }
    return out;
}
std::vector<int> AltNumsLz(const duel::Forecast& f)
{
    std::vector<int> out;
    for (const duel::ForecastAlt& fa : f.alt) { out.push_back(fa.num); }
    return out;
}
}  // namespace

TEST_CASE("S8FIX LAZYFC: a deferred forecast is played once, on its first Body(), from any thread; copies share it")
{
    auto played = std::make_shared<std::atomic<int>>(0);
    duel::Forecast content;
    content.base_turn = 4;
    content.horizon = 3;
    content.turns.resize(3);
    content.turns[1].burn = 7;
    duel::Forecast f = DeferLz(content, played);
    CHECK(!f.Played());
    CHECK(f.turns.empty());   // the stub holds no game
    CHECK(!f.lazy->read.load());
    // Four threads ask at once: one game, every reader gets the same finished body.
    std::vector<const duel::Forecast*> got(4, nullptr);
    std::vector<std::thread> ts;
    for (int i = 0; i < 4; ++i) { ts.emplace_back([&, i] { got[static_cast<std::size_t>(i)] = &f.Body(); }); }
    for (std::thread& t : ts) { t.join(); }
    CHECK(played->load() == 1);
    for (const duel::Forecast* g : got)
    {
        CHECK(g == &f.lazy->body);
        CHECK(g->turns.size() == 3);
        CHECK(g->turns[1].burn == 7);
    }
    CHECK(f.Played());
    CHECK(&f.Content() == &f.lazy->body);
    CHECK(f.lazy->read.load());
    // A copy of the stub (fck's vector moves / copies) shares the lazy state: never a second game.
    const duel::Forecast copy = f;
    CHECK(&copy.Body() == &f.lazy->body);
    CHECK(played->load() == 1);
    // The up-front position (MTG_FCAST_LAZY=0): the stub IS the content, Body() only marks the read.
    duel::Forecast eager = content;
    eager.lazy = std::make_shared<duel::ForecastLazy>();
    CHECK(eager.Played());
    CHECK(!eager.lazy->read.load());
    CHECK(&eager.Body() == &eager);
    CHECK(&eager.Content() == &eager);
    CHECK(eager.lazy->read.load());
    // A hand-built forecast (no lazy state): Body() is the forecast itself.
    duel::Forecast hand = content;
    CHECK(hand.Played());
    CHECK(&hand.Body() == &hand);
}

TEST_CASE("S8FIX LAZYFC: the lookahead hook plays a deferred forecast only on a turn that reads it; outcomes equal")
{
    EnsureCardsLoadedLz();
    for (const int k : { 1, 2, 3, 4, 6 })
    {
        for (const int gone : { 0, 9, 20 })
        {
            CAPTURE(k);
            CAPTURE(gone);
            const std::vector<int> g = gone == 0 ? std::vector<int>{} : std::vector<int>{ gone };
            auto e = MakeLzFixture();   // up front (a hand-built forecast is its own content)
            auto l = MakeLzFixture();
            auto played = std::make_shared<std::atomic<int>>(0);
            const duel::Forecast lf = DeferLz(l->fc, played);
            const OutcomeLz oe = RunHookLz(&e->fc, LineLz(e->v, g, k));
            const OutcomeLz ol = RunHookLz(&lf, LineLz(l->v, g, k));
            CHECK(oe == ol);                      // the same result whichever route holds the forecast
            CHECK(e->games->load() == l->games->load());   // ...and the same counterfactual games played
            CHECK(played->load() == (k <= 3 ? 1 : 0));    // beyond the horizon nothing reads it (S1 on)
            CHECK(lf.lazy->read.load() == (k <= 3));
            if (k <= 3) { CHECK(oe.life == 10 - (gone == 0 ? 2 : 0)); }   // the read turn's burn (0 once removed)
        }
    }
    // With the S1 fold off (MTG_FCAST_SOUND_FOLDS=0) a turn beyond the horizon still selects a source, so it reads the
    // content: the deferred forecast is played there, with the same outcome.
    {
        ArmScopeLz arm(heurarm::FCAST_SOUND_FOLDS, 0);
        auto e = MakeLzFixture();
        auto l = MakeLzFixture();
        auto played = std::make_shared<std::atomic<int>>(0);
        const duel::Forecast lf = DeferLz(l->fc, played);
        CHECK(RunHookLz(&e->fc, LineLz(e->v, { 9 }, 5)) == RunHookLz(&lf, LineLz(l->v, { 9 }, 5)));
        CHECK(played->load() == 1);
    }
    // A returned-counter chain on the line reads the content at any k (the P1 charge must not move).
    {
        auto l = MakeLzFixture();
        auto played = std::make_shared<std::atomic<int>>(0);
        const duel::Forecast lf = DeferLz(l->fc, played);
        GameState a = LineLz(l->v, {}, 5);
        a.duel_fc_ctr = { -1, duel::PackStrike(1, 0, 1) };
        (void)RunHookLz(&lf, a);
        CHECK(played->load() == 1);
    }
}

TEST_CASE("S8FIX LAZYFC: MakeForecast deferred equals MakeForecast up front (Stompy, samples 0 and 3, counterfactuals)")
{
    EnsureCardsLoadedLz();
    const Decklist stompy = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    constexpr int kGi = 13;
    duel::SideConfig y;
    y.name = "B";
    y.deck = &stompy;
    y.profile = std::make_shared<MulliganProfile>(MulliganProfile::DefaultProfile());
    y.depth = 2;
    y.budget_ms = 20;
    y.seed = 91;
    y.game_index = kGi;
    y.nc = true;
    y.nc_known = true;
    y.develop = false;
    y.race = true;
    AIEngine ai(*y.profile, y.depth, y.budget_ms);
    GameState st = GoldFishRunner::SetupGame(stompy, y.seed, kGi);
    GoldFishRunner::PopulateOpponentSpawns(st, kGi);
    {
        GameEngine eng(ai);
        eng.BeginDuelGame(st, 15);
    }
    duel::PrepareDuelState(st);
    st.turn_number = 5;
    // Its board: four Forests (land counterfactuals), Sol Ring and Call of the Wild (removal counterfactuals).
    for (int n = 0; n < 4; ++n)
    {
        Permanent p;
        p.card = CardDatabase::Instance().Lookup("Forest")->card;
        p.card.m_number = 900 + n;
        p.controller_index = p.owner_index = 0;
        st.battlefield.push_back(p);
    }
    for (const auto& [name, num] : { std::pair<const char*, int>{ "Sol Ring", 930 }, { "Call of the Wild", 931 } })
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = num;
        p.controller_index = p.owner_index = 0;
        st.battlefield.push_back(p);
    }
    GameState xst = FreshLz();   // the forecaster: an empty board at 20 life
    const duel::PublicView xv = duel::Snapshot(xst);
    for (const int sample : { 0, 3 })
    {
        CAPTURE(sample);
        long long cpu_e = 0, cpu_l = 0;
        const duel::Forecast e = duel::DuelMakeForecastForTest(y, ai, st, xv, 6, 2, 4242, kGi, /*with_alt=*/true, sample,
                                                               /*lazy=*/false, &cpu_e);
        const duel::Forecast l = duel::DuelMakeForecastForTest(y, ai, st, xv, 6, 2, 4242, kGi, /*with_alt=*/true, sample,
                                                               /*lazy=*/true, &cpu_l);
        REQUIRE(e.lazy);
        REQUIRE(l.lazy);
        CHECK(!e.lazy->deferred);
        CHECK(e.Played());
        CHECK(l.lazy->deferred);
        CHECK(!l.Played());       // nothing played yet
        CHECK(cpu_l == 0);        // ...so nothing booked
        // The stub's up-front part equals the up-front forecast's.
        CHECK(l.base_turn == e.base_turn);
        CHECK(l.horizon == e.horizon);
        CHECK(l.start == e.start);
        CHECK(CardKeysLz(l.det_hand) == CardKeysLz(e.det_hand));
        CHECK(l.det_hidden == e.det_hidden);
        CHECK(l.det_hand_on == e.det_hand_on);
        CHECK(l.det_hand_dealt == e.det_hand_dealt);
        CHECK(!l.det_hand.empty());
        // First read on another thread (a scratch copy's lookahead can be the first reader).
        const duel::Forecast* b = nullptr;
        std::thread t([&] { b = &l.Body(); });
        t.join();
        REQUIRE(b != nullptr);
        CHECK(l.Played());
        CHECK(b->lazy == nullptr);
        CHECK(!e.turns.empty());
        CHECK(duel::DuelForecastFingerprintForTest(b->turns) == duel::DuelForecastFingerprintForTest(e.turns));
        CHECK(CardKeysLz(b->det_hand) == CardKeysLz(l.det_hand));   // the game dealt the hand the stub recorded
        CHECK(b->det_hidden == l.det_hidden);
        CHECK(b->det_hand_on == l.det_hand_on);
        CHECK(AltNumsLz(*b) == AltNumsLz(e));
        CHECK(b->start_lands == e.start_lands);
        CHECK(!e.start_lands.empty());
        CHECK(static_cast<bool>(b->removal) == static_cast<bool>(e.removal));
        CHECK(static_cast<bool>(b->ctr) == static_cast<bool>(e.ctr));
        CHECK(cpu_l == l.lazy->cpu_us);   // the deferred game's CPU went to the reader's dev CPU, once
        (void)l.Body();
        CHECK(cpu_l == l.lazy->cpu_us);
        // A counterfactual's game (removal of Sol Ring) is the same on both routes.
        if (sample == 0)
        {
            REQUIRE(!e.alt.empty());
            CHECK(duel::DuelForecastFingerprintForTest(b->alt.front().Turns())
                  == duel::DuelForecastFingerprintForTest(e.alt.front().Turns()));
        }
    }
}
