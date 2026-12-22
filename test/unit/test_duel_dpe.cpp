// DIVERGENCE-POINT EVALUATION (src/duel/DuelDpe.h, docs/design/duel-dpe.md): the hidden-information re-draw and the
// snapshot / resume round trip through RunDuel's DPE control.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelDpe.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

std::vector<int> Nums(const std::vector<Card>& v)
{
    std::vector<int> o;
    for (const Card& c : v) { o.push_back(c.m_number); }
    return o;
}
std::vector<int> LibNums(const GameState& s)
{
    std::vector<int> o;
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { o.push_back(s.players[0].library.RawAt(i).m_number); }
    return o;
}
std::vector<int> Sorted(std::vector<int> v) { std::sort(v.begin(), v.end()); return v; }

const Decklist& Stompy()
{
    static const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    return d;
}
const Decklist& Goblins()
{
    static const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    return d;
}

// Reverse the library positions [from, size) in place: the same cards, another real order.
void ReverseFrom(GameState& s, std::size_t from)
{
    Library& lib = s.players[0].library;
    std::size_t i = from, j = lib.size();
    while (j > i + 1) { --j; std::swap(lib.RawAt(i), lib.RawAt(j)); ++i; }
}
}  // namespace

TEST_CASE("DPE re-draw: the decider keeps its hand, its kept top and its known positions; the rest is a seeded sample")
{
    EnsureCardsLoaded();
    const GameState s0 = GoldFishRunner::SetupGame(Stompy(), 11, 0);
    GameState s = s0;
    s.players[0].library.NoteKnownAt(3);   // e.g. a card it placed third from the top
    const GameState base = s;
    duel::dpe::RedrawDecider(s, duel::dpe::RedrawSeed(7, 0), /*keep_top=*/1);
    CHECK(Nums(s.players[0].hand) == Nums(base.players[0].hand));
    const std::vector<int> before = LibNums(base), after = LibNums(s);
    REQUIRE(after.size() == before.size());
    CHECK(Sorted(after) == Sorted(before));   // the same cards
    CHECK(after[0] == before[0]);             // the kept top (its draw)
    CHECK(after[3] == before[3]);             // the known position
    CHECK(after != before);                   // the unknown positions were re-drawn

    // Deterministic, and a function of WHICH cards are unknown, never of their real order: a state whose unknown
    // positions hold the same cards in another order gives the same sample (so the two arms, whose states are equal at
    // the snapshot, get the same one, and the sample cannot leak the real order).
    GameState s2 = base;
    duel::dpe::RedrawDecider(s2, duel::dpe::RedrawSeed(7, 0), 1);
    CHECK(LibNums(s2) == after);
    GameState s3 = base;
    std::swap(s3.players[0].library.RawAt(1), s3.players[0].library.RawAt(2));
    ReverseFrom(s3, 4);
    REQUIRE(LibNums(s3) != LibNums(base));
    duel::dpe::RedrawDecider(s3, duel::dpe::RedrawSeed(7, 0), 1);
    CHECK(LibNums(s3) == after);
    // Another re-draw number, another sample.
    GameState s4 = base;
    duel::dpe::RedrawDecider(s4, duel::dpe::RedrawSeed(8, 0), 1);
    CHECK(LibNums(s4) != after);
}

TEST_CASE("DPE re-draw: the other side keeps its public hand cards and hand size; its hidden cards are re-dealt")
{
    EnsureCardsLoaded();
    GameState s = GoldFishRunner::SetupGame(Goblins(), 21, 0);
    // SetupGame may mulligan this seed to fewer than three cards on another platform.
    // Move cards from the same hidden library into hand so the fixture always has
    // two hidden cards and one public card to exercise the re-deal.
    while (s.players[0].hand.size() < 3 && !s.players[0].library.empty())
    { s.players[0].hand.push_back(s.players[0].library.DrawTop()); }
    REQUIRE(s.players[0].hand.size() >= 3);
    s.players[0].hand[1].m_public_known = true;   // a card that entered the hand publicly
    s.players[0].library.RawAt(0).m_public_known = true;   // a publicly revealed top
    const GameState base = s;
    duel::dpe::RedrawOther(s, duel::dpe::RedrawSeed(3, 1));
    REQUIRE(s.players[0].hand.size() == base.players[0].hand.size());
    CHECK(s.players[0].hand[1].m_number == base.players[0].hand[1].m_number);
    CHECK(s.players[0].library.RawAt(0).m_number == base.players[0].library.RawAt(0).m_number);
    std::vector<int> all0 = Nums(base.players[0].hand), all1 = Nums(s.players[0].hand);
    for (int n : LibNums(base)) { all0.push_back(n); }
    for (int n : LibNums(s)) { all1.push_back(n); }
    CHECK(Sorted(all0) == Sorted(all1));      // the same cards between hand and library
    CHECK(Nums(s.players[0].hand) != Nums(base.players[0].hand));   // the hidden hand was re-dealt

    // Deterministic and independent of the real arrangement of the hidden cards.
    GameState s2 = base;
    duel::dpe::RedrawOther(s2, duel::dpe::RedrawSeed(3, 1));
    CHECK(Nums(s2.players[0].hand) == Nums(s.players[0].hand));
    CHECK(LibNums(s2) == LibNums(s));
    GameState s3 = base;
    std::swap(s3.players[0].hand[0], s3.players[0].library.RawAt(5));   // a hidden hand card and a hidden library card
    ReverseFrom(s3, 1);
    duel::dpe::RedrawOther(s3, duel::dpe::RedrawSeed(3, 1));
    CHECK(Nums(s3.players[0].hand) == Nums(s.players[0].hand));
    CHECK(LibNums(s3) == LibNums(s));
}

TEST_CASE("DPE round trip: the snapshot replays the recorded prefix, a re-draw is deterministic, and the arm stops on "
          "the same position")
{
    EnsureCardsLoaded();
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto cfg = [&]
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &Stompy(); c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 100;
        c.b.name = "B"; c.b.deck = &Goblins(); c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 201;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-dpe";
        return c;
    };
    const duel::DuelResult plain = duel::RunDuel(cfg());
    REQUIRE(plain.round >= 3);

    // The DPE control with no re-draw and no continuation plays the recorded game (byte-identical).
    duel::DpeCtl c0;
    c0.half = 2;
    duel::DuelConfig k0 = cfg();
    k0.dpe = &c0;
    const duel::DuelResult r0 = duel::RunDuel(k0);
    CHECK(r0.a_digest == plain.a_digest);
    CHECK(r0.b_digest == plain.b_digest);
    CHECK(r0.winner == plain.winner);
    CHECK(r0.round == plain.round);
    REQUIRE(r0.dpe_reached);
    CHECK(r0.dpe_drawn == r0.dpe_pre);   // nothing re-drawn

    // A re-drawn continuation: its prefix is the recorded one (the same position at the snapshot), the re-draw moved
    // hidden cards, and the run is deterministic.
    duel::DpeCtl c1 = c0;
    c1.redraw = 5;
    c1.keep_top = 1;
    duel::DuelConfig k1 = cfg();
    k1.dpe = &c1;
    const duel::DuelResult r1 = duel::RunDuel(k1);
    const duel::DuelResult r1b = duel::RunDuel(k1);
    REQUIRE(r1.dpe_reached);
    CHECK(r1.dpe_pre == r0.dpe_pre);
    CHECK(r1.dpe_drawn != r1.dpe_pre);
    CHECK(r1b.dpe_drawn == r1.dpe_drawn);
    CHECK(r1b.dpe_after == r1.dpe_after);
    CHECK(r1b.a_digest == r1.a_digest);
    CHECK(r1b.b_digest == r1.b_digest);
    CHECK(r1b.winner == r1.winner);

    // The decider's side B: another sample of the same snapshot.
    duel::DpeCtl c2 = c1;
    c2.decider = 1;
    duel::DuelConfig k2 = cfg();
    k2.dpe = &c2;
    const duel::DuelResult r2 = duel::RunDuel(k2);
    CHECK(r2.dpe_pre == r0.dpe_pre);
    CHECK(r2.dpe_drawn != r1.dpe_drawn);

    // A continuation whose levers equal the arm's changes nothing.
    const duel::DuelConfig same = cfg();
    duel::DpeCtl c3 = c1;
    c3.cont = &same;
    duel::DuelConfig k3 = cfg();
    k3.dpe = &c3;
    const duel::DuelResult r3 = duel::RunDuel(k3);
    CHECK(r3.a_digest == r1.a_digest);
    CHECK(r3.b_digest == r1.b_digest);

    // The shortcut: the "other arm" (here the same one) stops at the start of the next half-turn on the same position.
    duel::DpeCtl c4 = c1;
    c4.stop_digest = r1.dpe_after;
    duel::DuelConfig k4 = cfg();
    k4.dpe = &c4;
    const duel::DuelResult r4 = duel::RunDuel(k4);
    if (r1.round > r1.dpe_round || r1.winner == 0)
    {
        CHECK(r4.dpe_stopped);
        CHECK(r4.dpe_after == r1.dpe_after);
    }
}
