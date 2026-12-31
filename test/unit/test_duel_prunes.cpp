// duel-prunes (logs/duel/duel-prunes.md): the duel's sound folds and the budget-bind record.
//   item 3: the one-declaration block fold (MTG_DUEL_BLOCK_ONE_FOLD) -- a block search with one legal declaration answers
//           without scoring it, and returns what scoring returns;
//   item 5: the [budget-bind] record's pool counter books a candidate pool a finite budget cut.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/MulliganProfileIO.h"
#include "ai/BudgetBindLog.h"
#include "core/GameEngine.h"
#include "deck/DeckLoader.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelPruneStats.h"

#include <string>
#include <vector>

namespace ctrlblock { std::vector<int> AttackerClasses(const GameState& s, const std::vector<int>& atk_idx); }   // Blocking.cpp

namespace duel
{
Forecast DuelMakeForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& yst, const PublicView& xv,
                                 int base_turn, int turns, std::uint64_t seed, int gi, bool with_alt, int sample, bool lazy,
                                 long long* lazy_cpu_us);   // DuelRunner.cpp
std::string DuelForecastFingerprintForTest(const std::vector<ForecastTurn>& f);   // DuelRunner.cpp
}

namespace
{
void LoadDp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState FreshDp()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    duel::PrepareDuelState(s);
    return s;
}

void BodyDp(GameState& s, const std::string& name, int number, int power, int toughness,
            std::initializer_list<Keyword> kws = {})
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    for (Keyword k : kws) { p.card.AddKeyword(k); }
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

int FindDp(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// Two 2/2 flyers attack into two ground 3/3s: no legal block exists, so the enumeration holds "no block" only.
struct NoBlock
{
    GameState a = FreshDp();
    std::vector<int> atk;
    NoBlock()
    {
        GameState m = FreshDp();
        BodyDp(a, "Bird A", 1, 2, 2, { Keyword::Flying });
        BodyDp(a, "Bird B", 2, 2, 2, { Keyword::Flying });
        BodyDp(m, "Bear A", 10, 3, 3);
        BodyDp(m, "Bear B", 11, 3, 3);
        duel::Project(a, duel::Snapshot(m));
        atk = { FindDp(a, 1), FindDp(a, 2) };
    }
};
}  // namespace

TEST_CASE("duel prunes item 3: a block search with one legal declaration returns it without scoring")
{
    LoadDp();
    NoBlock c;
    int total = 0;
    const std::vector<ctrlblock::Plan> all = ctrlblock::EnumerateDeclarations(c.a, c.atk, ctrlblock::kEnumerateCountLimit,
                                                                              &total);
    REQUIRE(total == 1);
    REQUIRE(all.size() == 1);
    for (const std::vector<int>& v : all[0].by_atk) { REQUIRE(v.empty()); }

    // Folded (no score requested): the fold's counter moves, the stats are the scoring loop's (cands 1, chosen 0).
    const long long before = duelprune::Stats().block_one.load();
    duel::BlockSearchStats bs;
    const ctrlblock::Plan folded = duel::SearchBlocks(c.a, c.atk, 0, 2, /*unlimited=*/false, nullptr, &bs);
    CHECK(duelprune::Stats().block_one.load() == before + 1);
    CHECK(bs.cands == 1);
    CHECK(bs.chosen == 0);
    REQUIRE(folded.by_atk.size() == 2);
    for (const std::vector<int>& v : folded.by_atk) { CHECK(v.empty()); }

    // Scored (the caller reads the score): no fold, and the same declaration.
    duel::LeafScore sc;
    duel::BlockSearchStats bs2;
    const ctrlblock::Plan scored = duel::SearchBlocks(c.a, c.atk, 0, 2, false, nullptr, &bs2, nullptr, &sc);
    CHECK(duelprune::Stats().block_one.load() == before + 1);
    CHECK(bs2.cands == 1);
    CHECK(bs2.chosen == 0);
    CHECK(scored.by_atk == folded.by_atk);
}

TEST_CASE("duel prunes item 5: the block search books a candidate pool a finite budget cut, never an unlimited one")
{
    LoadDp();
    // Four attackers into three interchangeable 4/4s and a fourth 4/4: 175 distinct declarations (> kEnumerateCap).
    GameState a = FreshDp();
    GameState m = FreshDp();
    BodyDp(a, "Ghalta", 1, 12, 12, { Keyword::Trample });
    BodyDp(a, "Hoof", 2, 5, 5);
    BodyDp(a, "Priest", 3, 2, 2);
    BodyDp(a, "Llanowar", 4, 2, 2);
    for (int k = 0; k < 3; ++k) { BodyDp(m, "Mistbinder", 10 + k, 4, 4); }
    BodyDp(m, "Trickster", 13, 4, 4);
    m.players[0].life = 8;
    duel::Project(a, duel::Snapshot(m));
    const std::vector<int> atk = { FindDp(a, 1), FindDp(a, 2), FindDp(a, 3), FindDp(a, 4) };
    const unsigned long long p0 = bindlog::t_pool;
    (void)duel::SearchBlocks(a, atk, 0, 4, /*unlimited=*/true);
    CHECK(bindlog::t_pool == p0);
    (void)duel::SearchBlocks(a, atk, 0, 4, /*unlimited=*/false);
    CHECK(bindlog::t_pool == p0 + 1);
}

TEST_CASE("duel prunes item 1: a forecast game's first rounds do not depend on how many rounds follow; an at-2 set plays 2")
{
    LoadDp();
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
    for (int n = 0; n < 4; ++n)
    {
        Permanent p;
        p.card = CardDatabase::Instance().Lookup("Forest")->card;
        p.card.m_number = 900 + n;
        p.controller_index = p.owner_index = 0;
        st.battlefield.push_back(p);
    }
    GameState xst = FreshDp();   // the forecaster's opponent: an empty board at 20 life
    const duel::PublicView xv = duel::Snapshot(xst);
    // THE PREMISE: the same game played for 2 rounds is the 3-round game's first 2 rounds, byte for byte.
    const duel::Forecast f3 = duel::DuelMakeForecastForTest(y, ai, st, xv, 6, 3, 4242, kGi, /*with_alt=*/true, 0,
                                                            /*lazy=*/false, nullptr);
    const duel::Forecast f2 = duel::DuelMakeForecastForTest(y, ai, st, xv, 6, 2, 4242, kGi, /*with_alt=*/true, 0,
                                                            /*lazy=*/false, nullptr);
    REQUIRE(f3.turns.size() >= 2);
    const std::vector<duel::ForecastTurn> head(f3.turns.begin(), f3.turns.begin() + 2);
    CHECK(duel::DuelForecastFingerprintForTest(f2.turns) == duel::DuelForecastFingerprintForTest(head));

    // THE FOLD: a set whose addition enters at round 2 is read only at crossing 2, so its game is played for 2 rounds;
    // an at-1 addition's set keeps the whole horizon.
    REQUIRE(f3.removal != nullptr);
    REQUIRE(f3.removal->make_u);
    Permanent ring;
    ring.card = CardDatabase::Instance().Lookup("Sol Ring")->card;
    ring.card.m_number = duel::kProjBase + 777;
    ring.controller_index = 1;
    ring.owner_index = 1;
    ring.def_absent = true;
    auto add_at = [&](int at)
    {
        duel::ForecastRemoval r;
        r.num = ring.card.m_number;
        r.dest = 8;
        r.at = at;
        r.pos = at << 24;
        r.add = std::make_shared<const Permanent>(ring);
        return std::vector<duel::ForecastRemoval>{ r };
    };
    long long u2 = 0, u1 = 0;
    const std::vector<duel::ForecastTurn> g2 = f3.removal->make_u(add_at(2), &u2);
    const std::vector<duel::ForecastTurn> g1 = f3.removal->make_u(add_at(1), &u1);
    CHECK(g2.size() <= 2);
    CHECK(g1.size() == f3.turns.size());
    // Round 1 of the at-2 set is the main game's round 1 (the addition is not there yet).
    REQUIRE(!g2.empty());
    CHECK(duel::DuelForecastFingerprintForTest({ g2[0] }) == duel::DuelForecastFingerprintForTest({ f3.turns[0] }));
}

TEST_CASE("duel prunes item 2: the Wave search scores one exile subset per multiset of interchangeable attackers")
{
    LoadDp();
    GameState a = FreshDp();
    GameState m = FreshDp();
    BodyDp(a, "Ogre", 1, 3, 3);
    BodyDp(a, "Elf", 2, 1, 1);
    BodyDp(a, "Elf", 3, 1, 1);
    BodyDp(a, "Elf", 4, 1, 1);
    m.players[0].life = 3;                 // only exiling the Ogre and one Elf survives the 6 damage
    duel::Project(a, duel::Snapshot(m));   // the defender: no creatures
    const std::vector<int> atk = { FindDp(a, 1), FindDp(a, 2), FindDp(a, 3), FindDp(a, 4) };
    const std::vector<int> cls = ctrlblock::AttackerClasses(a, atk);
    REQUIRE(cls.size() == 4);
    CHECK(cls[0] == 0);
    CHECK(cls[1] == 1);
    CHECK(cls[2] == 1);
    CHECK(cls[3] == 1);
    const long long before = duelprune::Stats().wave_twin.load();
    const duel::WaveChoice wc = duel::SearchWaveBlocks(a, atk, 0, 4, /*wave_left=*/2, /*unlimited=*/true, nullptr,
                                                       /*real_exile=*/false);
    // Unfolded: 1 + 4 + 6 = 11 subsets of at most two exiles. Folded: {}, {Ogre}, {Elf}, {Ogre, Elf}, {Elf, Elf}.
    CHECK(wc.subsets == 5);
    CHECK(duelprune::Stats().wave_twin.load() == before + 6);
    // The canonical representative is the lexicographically earliest duplicate: the first Elf in attack order.
    REQUIRE(wc.exile.size() == 2);
    CHECK(wc.exile[0] == 1);
    CHECK(wc.exile[1] == 2);
}
