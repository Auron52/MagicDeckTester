// s10fix-cyclone (set10 review, 2026-12-31; logs/duel/s10fix-cyclone.md).
//   item 1: the end-of-turn fetch crack that shuffles away a KNOWN library order is scored over several library samples
//           (DuelRunner.cpp SearchFetchCrack / EotKnownSamples; duel::BoundaryBestOverSamples, duel::LibraryOrderKnown;
//           MTG_DUEL_EOT_KNOWN_SAMPLES, DEFAULT ON).
//   item 2: a vote candidate whose root plan dropped a declared cast is not played while a clean candidate exists
//           (AIEngine.cpp NC-K vote; nck::DroppingFilter; MTG_NCK_DROPPING_NOT_PLAYED, DEFAULT ON).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <string>
#include <vector>

namespace
{
Card S10Card(const std::string& name, int number)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

duel::BoundaryKey S10Key(long long board, long long life, long long res = 0)
{
    duel::BoundaryKey k;
    k.leaf.tier = 2;
    k.leaf.clock = -2;
    k.leaf.board = board;
    k.leaf.life = life;
    k.res = res;
    return k;
}
}   // namespace

TEST_CASE("s10fix-cyclone item 1: one sample is exactly BoundaryBest")
{
    using duel::BoundaryKey;
    const BoundaryKey a = S10Key(28, -18), b = S10Key(28, -17), c = S10Key(20, -17);
    const std::vector<std::vector<BoundaryKey>> combos = { { a, b, c }, { b, a, c }, { a, a }, { c, a, b }, { a } };
    for (const auto& one : combos)
    { CHECK(duel::BoundaryBestOverSamples({ one }) == duel::BoundaryBest(one)); }
    CHECK(duel::BoundaryBestOverSamples({}) == 0);
}

TEST_CASE("s10fix-cyclone item 1: a crack that wins one lucky shuffle does not beat a known top that wins every sample")
{
    using duel::BoundaryKey;
    // S10__MBurn__Cyclone__01 seq 92-94, shaped: HOLD (candidate 0) keeps Emrakul second from the top, so every sample
    // walks into it (board 28, resources 20) and pays Street Wraith's 2 life (life -18). The CRACK shuffles: on one sample
    // the walk still finds an Emrakul and the extra land saves a life (-17: strictly better than hold, the single-sample
    // verdict that cracked); on the others it hits Ulamog CH / a Curator (smaller board and resources: worse).
    const BoundaryKey hold = S10Key(28, -18, 20);
    const BoundaryKey lucky = S10Key(28, -17, 20);
    const BoundaryKey miss = S10Key(18, -17, 15);
    CHECK(duel::BoundaryBest({ hold, lucky, lucky }) == 1);   // the old single sample: the crack
    const std::vector<std::vector<BoundaryKey>> ks = {
        { hold, lucky, lucky }, { hold, miss, miss }, { hold, miss, lucky }, { hold, miss, miss } };
    CHECK(duel::BoundaryBestOverSamples(ks) == 0);             // hold
    CHECK(duel::EotCrackPickOf(duel::BoundaryBestOverSamples(ks), 2, true) == 2);   // 2 == n_targets: hold on
    // The crack strictly better on MOST samples is still chosen (it stays a searched candidate).
    const std::vector<std::vector<BoundaryKey>> most = { { hold, lucky }, { hold, lucky }, { hold, miss } };
    CHECK(duel::BoundaryBestOverSamples(most) == 1);
    // An even split is a tie: hold (scored first) keeps it.
    const std::vector<std::vector<BoundaryKey>> even = { { hold, lucky }, { hold, miss } };
    CHECK(duel::BoundaryBestOverSamples(even) == 0);
}

TEST_CASE("s10fix-cyclone item 1: samples alive, then summed wins, decide before the per-sample comparison")
{
    using duel::BoundaryKey;
    BoundaryKey dead = S10Key(99, 99);
    dead.alive = 0;
    const BoundaryKey live = S10Key(0, 0);
    // The crack (1) is far better on two samples but dead on the third: fewer samples alive loses.
    CHECK(duel::BoundaryBestOverSamples({ { live, S10Key(50, 5) }, { live, S10Key(50, 5) }, { live, dead } }) == 0);
    BoundaryKey win = live;
    win.won = 1;
    // Same samples alive: more summed wins (earlier wins) first, whatever the leaves.
    CHECK(duel::BoundaryBestOverSamples({ { S10Key(9, 9), win }, { S10Key(9, 9), live } }) == 1);
}

TEST_CASE("s10fix-cyclone item 1: LibraryOrderKnown reads the owner's placements, and a shuffle forgets them")
{
    std::vector<Card> v;
    for (int i = 0; i < 6; ++i) { v.push_back(S10Card("Island", 1000 + i)); }
    Library lib;
    lib.assign(v.begin(), v.end());
    CHECK_FALSE(duel::LibraryOrderKnown(lib));                    // nothing placed: a shuffle loses nothing we know
    lib.insert(lib.begin(), S10Card("Emrakul, the Aeons Torn", 2000));   // a put-back: the owner placed it on top
    CHECK(duel::LibraryOrderKnown(lib));
    lib.Shuffle(7);
    CHECK_FALSE(duel::LibraryOrderKnown(lib));
    lib.push_back(S10Card("Island", 3000));                       // a placed bottom block (a scry / the walk's bottom)
    CHECK(duel::LibraryOrderKnown(lib));
}

TEST_CASE("s10fix-cyclone item 2: a dropping vote candidate is not played while a clean one exists")
{
    CHECK(nck::DroppingFilter({ 1, 0, 0 }) == std::vector<std::size_t>{ 1, 2 });
    CHECK(nck::DroppingFilter({ 0, 1, 0, 1 }) == std::vector<std::size_t>{ 0, 2 });
    CHECK(nck::DroppingFilter({ 1, 1 }) == std::vector<std::size_t>{ 0, 1 });   // nothing clean: unchanged
    CHECK(nck::DroppingFilter({ 0 }) == std::vector<std::size_t>{ 0 });
    CHECK(nck::DroppingFilter({}).empty());
}
