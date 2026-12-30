// Recursion (2026-12-25): the graveyard-ORDER foundation for Krovikan Horror ("if this card is in your graveyard with a
// creature card directly above it"). Keys, the order-observability test, the arrangement enumeration, the ordered
// put-back discard, and the proof that the canonical arrangement is NOT dominant (so it may only ORDER a searched axis).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/GraveyardOrder.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& RgDef(const std::string& name)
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
int g_nrg = 100;
Card RgCard(const std::string& name)
{
    if (g_nrg >= 990) { g_nrg = 100; }
    Card c = RgDef(name).card;
    c.m_number = g_nrg++;
    return c;
}
GameState RgBoard(const std::vector<std::string>& gy, std::uint32_t readers)
{
    g_nrg = 100;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.step = Step::Untap;
    s.game_seed = 777;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (const std::string& n : gy) { s.players[0].graveyard.push_back(RgCard(n)); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(RgCard("Mountain")); }
    s.deck_gy_readers = readers;
    return s;
}
const char* kH = "Krovikan Horror";
const char* kS = "Squee, Goblin Nabob";
const char* kM = "Mountain";
const char* kL = "Faithless Looting";
} // namespace

TEST_CASE("Graveyard order: the reader bit comes from the param, and the deck bool from the bit")
{
    Decklist with_horror;
    with_horror.mainboard.push_back(RgDef(kH).card);
    with_horror.mainboard.push_back(RgDef(kM).card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(with_horror) & GyR_GraveyardOrder) != 0);
    CHECK((GoldFishRunner::DeckGraveyardReaders(with_horror) & GyR_CreatureNames) != 0);
    Decklist without;
    without.mainboard.push_back(RgDef(kS).card);
    without.mainboard.push_back(RgDef(kL).card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(without) & GyR_GraveyardOrder) == 0);
    GameState a, b;
    GoldFishRunner::StampDeckTraits(a, with_horror);
    GoldFishRunner::StampDeckTraits(b, without);
    CHECK(a.deck_reads_gy_order);
    CHECK_FALSE(b.deck_reads_gy_order);
}

TEST_CASE("Graveyard order: the same multiset in another order keys apart only with the bit and a reader present")
{
    const std::uint32_t on = GyR_GraveyardOrder | GyR_CreatureNames | GyR_RetraceNames;
    const std::uint32_t off = GyR_CreatureNames | GyR_RetraceNames;
    auto sim = [](const GameState& s) { return TurnSolver::SimKeyDigestForTest(s); };
    auto dom = [](const GameState& s) { return dominance::Build(s, DefaultProvider()).exact; };
    // [Horror, Squee] returns the Horror at the end step; [Squee, Horror] does not.
    const GameState hs_on = RgBoard({ kM, kH, kS }, on), sh_on = RgBoard({ kM, kS, kH }, on);
    CHECK(sim(hs_on) != sim(sh_on));
    CHECK(dom(hs_on) != dom(sh_on));
    // Bit clear: byte-identical to the order-blind key.
    const GameState hs_off = RgBoard({ kM, kH, kS }, off), sh_off = RgBoard({ kM, kS, kH }, off);
    CHECK(sim(hs_off) == sim(sh_off));
    CHECK(dom(hs_off) == dom(sh_off));
    // Bit set but NO reader in the graveyard: nothing is folded, so the key equals the bit-clear one's shape.
    const GameState a = RgBoard({ kM, kS, kL }, on), b = RgBoard({ kL, kS, kM }, on);
    CHECK(sim(a) == sim(b));
    CHECK(dom(a) == dom(b));
    // Below the LOWEST reader the order is not future-determining (the suffix fold starts at the reader).
    const GameState p1 = RgBoard({ kM, kS, kH, kS }, on), p2 = RgBoard({ kS, kM, kH, kS }, on);
    CHECK(sim(p1) == sim(p2));
    CHECK(dom(p1) == dom(p2));
    // Above it, it is.
    const GameState q1 = RgBoard({ kH, kM, kS }, on), q2 = RgBoard({ kH, kS, kM }, on);
    CHECK(sim(q1) != sim(q2));
    CHECK(dom(q1) != dom(q2));
}

TEST_CASE("Graveyard order: a creature card DIRECTLY above, tokens skipped")
{
    GameState s = RgBoard({ kH, kS }, GyR_GraveyardOrder);
    CHECK(gyorder::CreatureCardDirectlyAbove(s.players[0].graveyard, 0));
    s = RgBoard({ kH, kM, kS }, GyR_GraveyardOrder);
    CHECK_FALSE(gyorder::CreatureCardDirectlyAbove(s.players[0].graveyard, 0));
    s = RgBoard({ kS, kH }, GyR_GraveyardOrder);
    CHECK_FALSE(gyorder::CreatureCardDirectlyAbove(s.players[0].graveyard, 1));   // nothing above: open
    s = RgBoard({ kH, kS }, GyR_GraveyardOrder);
    Card tok = RgDef(kM).card;
    tok.m_number = Card::kFirstTokenNumber + 5;   // a token is not a card (CR 111.7)
    s.players[0].graveyard.insert(s.players[0].graveyard.begin() + 1, tok);
    CHECK(gyorder::CreatureCardDirectlyAbove(s.players[0].graveyard, 0));
    CHECK(gyorder::LowestReaderIndex(s.players[0].graveyard) == 0);
}

TEST_CASE("Graveyard order: observability of a simultaneous batch and its class-distinct arrangements")
{
    // No reader anywhere: unobservable (any order reaches the same future).
    GameState s = RgBoard({ kM, kS, kL }, GyR_GraveyardOrder);
    CHECK_FALSE(gyorder::BatchOrderObservable(s.players[0].graveyard, 1));
    // A reader in the batch: observable.
    s = RgBoard({ kM, kH, kS }, GyR_GraveyardOrder);
    CHECK(gyorder::BatchOrderObservable(s.players[0].graveyard, 1));
    // A reader below, sealed by a separator (Mountain never leaves and is not a creature): unobservable.
    s = RgBoard({ kH, kM, kS, kL }, GyR_GraveyardOrder);
    CHECK_FALSE(gyorder::BatchOrderObservable(s.players[0].graveyard, 2));
    // A reader below covered only by a card that can leave (a flashback Looting): observable.
    s = RgBoard({ kH, kL, kS, kM }, GyR_GraveyardOrder);
    CHECK(gyorder::BatchOrderObservable(s.players[0].graveyard, 2));
    // Two separators in a batch are one class: a batch of {Mountain, Mountain} has one order.
    s = RgBoard({ kH, kM, kM }, GyR_GraveyardOrder);
    CHECK_FALSE(gyorder::BatchOrderObservable(s.players[0].graveyard, 1));
    // Arrangements: {Horror, Squee, Mountain} -> 3! = 6 distinct; {Squee, Squee, Horror} -> 3; code order first.
    std::vector<Card> b = { RgCard(kH), RgCard(kS), RgCard(kM) };
    std::vector<std::vector<int>> arr = gyorder::Arrangements(b);
    CHECK(arr.size() == 6u);
    CHECK(arr.front() == std::vector<int>({ 0, 1, 2 }));
    b = { RgCard(kS), RgCard(kS), RgCard(kH) };
    arr = gyorder::Arrangements(b);
    CHECK(arr.size() == 3u);
    std::set<std::vector<int>> distinct(arr.begin(), arr.end());
    CHECK(distinct.size() == 3u);
    // Mountain and a spent non-flashback sorcery are the same separator class.
    b = { RgCard(kM), RgCard("Lava Spike"), RgCard(kH) };
    CHECK(gyorder::Arrangements(b).size() == 3u);
}

// THE EXHAUSTIVE SMALL-CASE CHECK the integration brief asked for: is the canonical arrangement DOMINANT, i.e. for
// every old graveyard G, batch B and future script, does no other arrangement return more Horrors at the end step? The
// abstract model: classes H (reader), C (creature that stays), F (noncreature that can leave: flashback), N (separator).
// A script is a sequence of ops before the end step: "flash back the F at position i" or "append a C" (a later creature
// arrival this turn). Score = number of H with a creature card directly above at the end step. Enumerates |G| <= 2,
// |B| = 2, scripts of length <= 2. The canonical order is NOT dominant (a counterexample exists), so it may only ORDER a
// searched axis or serve a provider-owned site (the cleanup), never prune a searched order. The counterexample found by
// hand: G = [H, F], B = {H, N} with NO later creature arrival available this turn: canonical [N, H] keeps the new H
// open (useless without a creature to cover it), and flashing back F then exposes the old H to N (dead); [H, N] makes
// the old H return. (With a creature arrival available the two tie in this model -- the canonical order's bet.)
namespace
{
enum Cls { H = 0, C = 1, F = 2, N = 3 };
int Score(const std::vector<int>& g)
{
    int n = 0;
    for (std::size_t i = 0; i < g.size(); ++i)
    { if (g[i] == H && i + 1 < g.size() && (g[i + 1] == H || g[i + 1] == C)) { ++n; } }
    return n;
}
std::vector<int> Canon(const std::vector<int>& g, std::vector<int> b)
{
    const bool open = !g.empty() && g.back() == H;
    bool creature = false;
    for (int x : b) { if (x == C) { creature = true; } }
    std::vector<int> r, cr, rest;
    for (int x : b) { (x == H ? r : x == C ? cr : rest).push_back(x); }
    std::vector<int> out;
    if (open || creature) { out = r; out.insert(out.end(), cr.begin(), cr.end()); out.insert(out.end(), rest.begin(), rest.end()); }
    else { out = rest; out.insert(out.end(), r.begin(), r.end()); }
    return out;
}
// Best score any script of length <= depth reaches from g (the future is OURS to choose). `allow_c`: whether a later
// creature arrival is available this turn at all (board-dependent: a creature to sacrifice, discard or legend-rule).
int BestFuture(const std::vector<int>& g, int depth, bool allow_c)
{
    int best = Score(g);
    if (depth == 0) { return best; }
    for (std::size_t i = 0; i < g.size(); ++i)
    {
        if (g[i] != F) { continue; }
        std::vector<int> h = g; h.erase(h.begin() + static_cast<std::ptrdiff_t>(i));
        best = std::max(best, BestFuture(h, depth - 1, allow_c));
    }
    if (!allow_c) { return best; }
    std::vector<int> h = g; h.push_back(C);
    best = std::max(best, BestFuture(h, depth - 1, allow_c));
    return best;
}
} // namespace

TEST_CASE("Graveyard order: the canonical arrangement is NOT dominant (exhaustive small cases)")
{
    int counterexamples = 0;
    bool hand_case = false;
    for (int glen = 0; glen <= 2; ++glen)
    {
        const int gcount = glen == 0 ? 1 : glen == 1 ? 4 : 16;
        for (int gi = 0; gi < gcount; ++gi)
        {
            std::vector<int> g;
            for (int k = 0, v = gi; k < glen; ++k, v /= 4) { g.push_back(v % 4); }
            for (int b0 = 0; b0 < 4; ++b0)
            {
                for (int b1 = b0; b1 < 4; ++b1)
                {
                    const std::vector<int> b = { b0, b1 };
                    std::vector<int> canon = g;
                    const std::vector<int> cb = Canon(g, b);
                    canon.insert(canon.end(), cb.begin(), cb.end());
                    std::vector<int> alt = g;
                    alt.push_back(cb[1]); alt.push_back(cb[0]);
                    for (int depth = 0; depth <= 2; ++depth)
                    for (int ac = 0; ac <= 1; ++ac)
                    {
                        if (BestFuture(alt, depth, ac != 0) > BestFuture(canon, depth, ac != 0))
                        {
                            ++counterexamples;
                            if (g == std::vector<int>({ H, F }) && cb == std::vector<int>({ N, H })) { hand_case = true; }
                        }
                    }
                }
            }
        }
    }
    CHECK(counterexamples > 0);
    CHECK(hand_case);
}

TEST_CASE("Graveyard order: the provider's default arrangement is the canonical one, applied in place")
{
    // Open Horror on top + batch {Mountain, Squee}: canonical puts the creature first (covers the Horror).
    GameState s = RgBoard({ kH, kM, kS }, GyR_GraveyardOrder);
    s.deck_reads_gy_order = true;
    const std::vector<int> perm = DefaultProvider().GraveyardArrangement(s, s.players[0].graveyard, 1);
    CHECK(perm == std::vector<int>({ 1, 0 }));
    gyorder::ApplyArrangement(s.players[0].graveyard, 1, perm);
    CHECK(gyorder::CreatureCardDirectlyAbove(s.players[0].graveyard, 0));
    // A provider-arranged event (the cleanup) rearranges on close; an ordinary one keeps the code order.
    GameState t = RgBoard({ kH }, GyR_GraveyardOrder);
    t.deck_reads_gy_order = true;
    {
        GyShuffleBatch batch(t);
        t.players[0].graveyard.push_back(RgCard(kM));
        t.players[0].graveyard.push_back(RgCard(kS));
    }
    CHECK(t.players[0].graveyard[1].m_name.str() == kM);   // code order stands
    GameState u = RgBoard({ kH }, GyR_GraveyardOrder);
    u.deck_reads_gy_order = true;
    {
        GyArrangeByProvider by_provider;
        GyShuffleBatch batch(u);
        u.players[0].graveyard.push_back(RgCard(kM));
        u.players[0].graveyard.push_back(RgCard(kS));
    }
    CHECK(u.players[0].graveyard[1].m_name.str() == kS);   // canonical: the creature covers the Horror
}

TEST_CASE("Graveyard order: OrderSuffixByNumbers puts a discard batch into the selected order")
{
    GameState s = RgBoard({ kM, kS, kH }, GyR_GraveyardOrder);
    const int squee = s.players[0].graveyard[1].m_number, horror = s.players[0].graveyard[2].m_number;
    gyorder::OrderSuffixByNumbers(s.players[0].graveyard, 1, { horror, squee });
    CHECK(s.players[0].graveyard[1].m_number == horror);
    CHECK(s.players[0].graveyard[2].m_number == squee);
    // A suffix that does not hold exactly those cards is left alone.
    gyorder::OrderSuffixByNumbers(s.players[0].graveyard, 1, { squee });
    CHECK(s.players[0].graveyard[1].m_number == horror);
}
