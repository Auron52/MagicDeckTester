// Equivalence discovery's probe games must be LEGAL deals of the decklist (src/analyzer/EquivProbe.h).
// USER 2026-12-08: "There should be no games where you draw a second copy. If one is in our hand there
// must be none in the deck."
//
// Discovery used to put each candidate into base6 WITHOUT touching the library, so a 1-of (Boseiju, Who
// Endures) was played with a second copy in the library and every 4-of as a 5-of, while the test slot's
// own card vanished from the deck. These cases rebuild discovery's probe templates for Keep Mana exactly
// as DiscoverEquivalence does (SetupGame at equiv_seed + 11,000,000 + i, draw 7, drop slot 0) and check,
// for every probe and every distinct card:
//   * hand + library is exactly the decklist (no card has more copies than the list holds);
//   * the slot's original card is back in the library (or in the hand when it IS the candidate), at the
//     position the candidate's copy left, and no other library position moved;
//   * a candidate whose every copy is already in base6 has no legal game: N/A, never a rollout;
// and that the signature distance ignores N/A cells instead of reading the sentinel as a win turn.
#include <doctest/doctest.h>

#include "analyzer/EquivProbe.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsElp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

std::map<std::string, int> Counts(const std::vector<Card>& cards)
{
    std::map<std::string, int> m;
    for (const Card& c : cards) { ++m[c.m_name.str()]; }
    return m;
}
}  // namespace

TEST_CASE("equivalence probes: every (probe, candidate) game is a legal deal of the decklist")
{
    EnsureCardsElp();
    const Decklist deck = DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Keep Mana/Keep Mana.cod"));
    const std::map<std::string, int> list = Counts(deck.mainboard);
    REQUIRE(list.at("Boseiju, Who Endures") == 1);
    REQUIRE(list.at("Forest") == 9);

    const int      probes   = 400;
    const uint64_t seed_off = 20260701ULL + 11'000'000ULL;   // discovery's equiv_seed + its offset
    int legal = 0, na = 0, natural = 0, boseiju_na = 0;
    for (int i = 0; i < probes; ++i)
    {
        GameState tpl = GoldFishRunner::SetupGame(deck, seed_off + static_cast<uint64_t>(i));
        std::vector<Card> seven;
        tpl.ActivePlayer().library.DrawN(7, seven);
        const Card slot = seven[0];
        const std::vector<Card> base6(seven.begin() + 1, seven.end());
        const std::map<std::string, int> base6_counts = Counts(base6);

        for (const auto& [cand, copies] : list)
        {
            Library lib = tpl.ActivePlayer().library;
            std::vector<Card> hand;
            const bool ok = equivprobe::PlaceCandidate(base6, slot, cand, hand, lib);
            if (!ok)
            {
                // Impossible only when every copy already sits in base6 (and the slot is not one).
                CHECK(slot.m_name.str() != cand);
                CHECK(base6_counts.count(cand) == 1);
                CHECK(base6_counts.at(cand) == copies);
                CHECK(hand.empty());                                   // nothing built, so nothing to roll
                CHECK(lib.size() == tpl.ActivePlayer().library.size());
                ++na;
                if (cand == "Boseiju, Who Endures") { ++boseiju_na; }
                continue;
            }
            ++legal;
            REQUIRE(hand.size() == 7);
            CHECK(hand.back().m_name.str() == cand);
            // hand + library == the decklist, card for card: never a copy the list does not hold.
            std::vector<Card> all = hand;
            for (std::size_t j = 0; j < lib.size(); ++j) { all.push_back(lib.RawAt(j)); }
            CHECK(all.size() == deck.mainboard.size());
            CHECK(Counts(all) == list);
            std::set<int> numbers;
            for (const Card& c : all) { numbers.insert(c.m_number); }
            CHECK(numbers.size() == all.size());                       // every physical card once
            CHECK(numbers.count(slot.m_number) == 1);                  // the slot card is not lost

            // At most ONE library position differs from the template, and it now holds the slot card.
            const Library& orig = tpl.ActivePlayer().library;
            REQUIRE(lib.size() == orig.size());
            int moved = 0;
            for (std::size_t j = 0; j < lib.size(); ++j)
            {
                if (lib.RawAt(j).m_number == orig.RawAt(j).m_number) { continue; }
                ++moved;
                CHECK(lib.RawAt(j).m_number == slot.m_number);
                CHECK(orig.RawAt(j).m_number == hand.back().m_number);  // the candidate's own copy
            }
            if (slot.m_name.str() == cand) { CHECK(moved == 0); CHECK(hand.back().m_number == slot.m_number); ++natural; }
            else                           { CHECK(moved == 1); }
        }
    }
    MESSAGE("legal=" << legal << " natural=" << natural << " na=" << na << " boseiju_na=" << boseiju_na);
    CHECK(natural == probes);       // exactly one candidate per probe is the slot's own card
    CHECK(boseiju_na > 0);          // the 1-of in base6 really does occur, and is N/A there
}

TEST_CASE("equivalence probes: the deepest library copy is the one taken")
{
    EnsureCardsElp();
    const Decklist deck = DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Keep Mana/Keep Mana.cod"));
    GameState tpl = GoldFishRunner::SetupGame(deck, 20260701ULL + 11'000'000ULL);
    std::vector<Card> seven;
    tpl.ActivePlayer().library.DrawN(7, seven);
    const Card slot = seven[0];
    const std::vector<Card> base6(seven.begin() + 1, seven.end());
    const std::string cand = slot.m_name.str() == "Forest" ? "Horizon Stone" : "Forest";
    Library lib = tpl.ActivePlayer().library;
    std::size_t deepest = lib.size();
    for (std::size_t j = 0; j < lib.size(); ++j) { if (lib.RawAt(j).m_name.str() == cand) { deepest = j; } }
    REQUIRE(deepest < lib.size());
    std::vector<Card> hand;
    REQUIRE(equivprobe::PlaceCandidate(base6, slot, cand, hand, lib));
    CHECK(lib.RawAt(deepest).m_number == slot.m_number);
}

TEST_CASE("equivalence probes: an N/A cell is excluded from every signature comparison")
{
    using equivprobe::kSigNA;
    using equivprobe::SigDistance;
    // Identical wherever both are defined -> distance 0, however different the N/A cells' neighbours.
    CHECK(SigDistance({ 3, kSigNA, 4, 5 }, { 3, 9, 4, kSigNA }) == doctest::Approx(0.0));
    // The mean is over COMMON defined probes only (2 of them here), not over all four.
    CHECK(SigDistance({ 3, kSigNA, 4, 6 }, { 4, 2, 4, 6 }) == doctest::Approx(1.0 / 3.0));
    // Read as a win turn, the sentinel would have contributed |(-1) - 9| = 10.
    CHECK(SigDistance({ kSigNA, 5 }, { 9, 5 }) == doctest::Approx(0.0));
    // No common defined probe is no evidence: never a merge.
    CHECK(SigDistance({ kSigNA, 5 }, { 4, kSigNA }) > 1e8);
    // A class signature fills its representative's N/A probes from the other members.
    const std::vector<int> a = { kSigNA, 3, kSigNA }, b = { 4, 9, kSigNA };
    CHECK(equivprobe::ClassSignature({ &a, &b }) == std::vector<int>{ 4, 3, kSigNA });
}
