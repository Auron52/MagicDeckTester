// TELEPATHY ("Your opponents play with their hands revealed."; src/cards/RevealedHands.h, docs/design/duel-nc.md 7.8).
// USER 2026-12-11 (Q6): "they should match when all information is known. A good test could be for both players start
// with a copy of Telepahthy out. (which makes the opponents hand be visible)", and on the NC model: "what we see from
// discard or other things that reveal the opponents hand should be remembered and not resampled".
//
//   * The static is read off cards.json (opponents_play_with_hands_revealed) for the real card and for the other side's
//     projection of it (same name), and only for the OTHER players of its controller.
//   * Under the NC determinisation with public knowledge (t_nc_canon + t_nc_known), a revealed hand stays whole and in
//     order in every joint sample; only the library is sampled. nc_known off (the A/B control arm) ignores it.
//   * A card seen while revealed is marked (MarkRevealedHand) and stays known after the reveal ends.
//   * The E8 library view (HiddenLibrary) of a revealed hand is the library alone: no hand card is drawn into it.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "cards/RevealedHands.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void EnsureCardsTp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardTp(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c     = d->card;
    c.m_number = number;
    return c;
}

Permanent PermTp(const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = CardTp(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    return p;
}

std::vector<int> HandNums(const GameState& s, int pl)
{
    std::vector<int> v;
    for (const Card& c : s.players[static_cast<std::size_t>(pl)].hand) { v.push_back(c.m_number); }
    return v;
}
std::vector<int> LibNums(const GameState& s, int pl)
{
    std::vector<int> v;
    const Library& lib = s.players[static_cast<std::size_t>(pl)].library;
    for (std::size_t i = 0; i < lib.size(); ++i) { v.push_back(lib.RawAt(i).m_number); }
    return v;
}
std::vector<int> Sorted(std::vector<int> v) { std::sort(v.begin(), v.end()); return v; }

// Player 1 holds 7 of a 40-card hidden pool; player 0 controls a Telepathy when `telepathy`.
GameState RevealState(bool telepathy)
{
    EnsureCardsTp();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    static const char* kNames[] = { "Forest", "Mountain", "Lightning Bolt", "Llanowar Elves" };
    std::vector<Card> pool;
    for (int i = 0; i < 40; ++i) { pool.push_back(CardTp(kNames[i % 4], 2000 + i)); }
    Player& o = s.players[1];
    for (int i = 0; i < 7; ++i) { o.hand.push_back(pool[static_cast<std::size_t>(i)]); }
    o.library.assign(pool.begin() + 7, pool.end());
    if (telepathy) { s.battlefield.push_back(PermTp("Telepathy", 900, 0)); }
    return s;
}

// The other side's Telepathy as a side's duel state really holds it: the owner's permanent through Snapshot (which
// renames every non-cross-side card "<name> (opp)" and renumbers it kProjBase + n), controller 1 here.
Permanent ProjectedTelepathy()
{
    EnsureCardsTp();
    GameState owner;
    owner.active_player_index = 0;
    owner.battlefield.push_back(PermTp("Telepathy", 900, 0));
    const duel::PublicView v = duel::Snapshot(owner);
    REQUIRE(v.perms.size() == 1u);
    Permanent p = v.perms[0].perm;
    p.controller_index = 1;
    p.owner_index = 1;
    return p;
}

struct NcScope
{
    bool canon, known;
    explicit NcScope(bool k) : canon(duel::t_nc_canon), known(duel::t_nc_known) { duel::t_nc_canon = true; duel::t_nc_known = k; }
    ~NcScope() { duel::t_nc_canon = canon; duel::t_nc_known = known; }
};
}   // namespace

TEST_CASE("Telepathy: the static is read for the card and its projection, and reveals only the opponents' hands")
{
    EnsureCardsTp();
    const CardDefinition* d = CardDatabase::Instance().Lookup("Telepathy");
    REQUIRE(d != nullptr);
    CHECK(d->card.m_mana_cost.ManaValue() == 1);
    CHECK(d->card.IsEnchantment());
    CHECK(revealed_hands::Any());
    CHECK(revealed_hands::RevealsOpponentHands(CardTp("Telepathy", 900)));
    CHECK_FALSE(revealed_hands::RevealsOpponentHands(CardTp("Forest", 1)));

    GameState s = RevealState(true);
    CHECK(duel::HandRevealed(s, 1));         // player 0's Telepathy: its opponent's hand is revealed
    CHECK_FALSE(duel::HandRevealed(s, 0));   // ...never its controller's own
    // The other side's PROJECTION of a Telepathy (controller 1 in this side's state, "Telepathy (opp)") reveals this
    // side's hand. (The first build read the bare name only, so the projection revealed nothing.)
    const Permanent proj = ProjectedTelepathy();
    CHECK(proj.card.m_name.str() == "Telepathy (opp)");
    CHECK(revealed_hands::RevealsOpponentHands(proj.card));
    GameState t = RevealState(false);
    t.battlefield.push_back(proj);
    CHECK(duel::HandRevealed(t, 0));
    CHECK_FALSE(duel::HandRevealed(t, 1));
    CHECK_FALSE(duel::HandRevealed(RevealState(false), 1));
}

TEST_CASE("Telepathy: a revealed hand stays whole in every joint sample; only the library is sampled")
{
    const GameState base = RevealState(true);
    const std::vector<int> hand0 = HandNums(base, 1);
    {
        NcScope nc(/*known=*/true);
        std::vector<std::vector<int>> libs;
        for (int k = 0; k < 4; ++k)
        {
            for (std::uint64_t seed : { 5ull, 77ull, 901ull })
            {
                GameState sk = base;
                duel::DeterminiseSample(sk, 1, seed, k);
                CHECK(HandNums(sk, 1) == hand0);                                // the real hand, in its order
                CHECK(Sorted(LibNums(sk, 1)) == Sorted(LibNums(base, 1)));      // the library multiset
                libs.push_back(LibNums(sk, 1));
            }
        }
        // The library order is still a sample (the owner's real order is never read).
        CHECK(std::any_of(libs.begin(), libs.end(), [&](const std::vector<int>& l) { return l != LibNums(base, 1); }));
    }
    {
        // nc_known off (the A/B control arm): the 996f4817c determinisation, which resamples the hand.
        NcScope nc(/*known=*/false);
        int same = 0;
        for (std::uint64_t seed = 1; seed <= 30; ++seed)
        {
            GameState sk = base;
            duel::Determinise(sk, 1, seed);
            same += HandNums(sk, 1) == hand0 ? 1 : 0;
        }
        CHECK(same < 30);
    }
    {
        // Without a Telepathy the hand is hidden: resampled as before.
        NcScope nc(/*known=*/true);
        const GameState plain = RevealState(false);
        int same = 0;
        for (std::uint64_t seed = 1; seed <= 30; ++seed)
        {
            GameState sk = plain;
            duel::Determinise(sk, 1, seed);
            same += HandNums(sk, 1) == HandNums(plain, 1) ? 1 : 0;
        }
        CHECK(same < 30);
    }
}

TEST_CASE("Telepathy: cards seen while revealed stay known after the reveal ends; later draws do not")
{
    GameState s = RevealState(true);
    const std::vector<int> seen = HandNums(s, 1);
    duel::MarkRevealedHand(s, 1);
    for (const Card& c : s.players[1].hand) { CHECK(bool(c.m_public_known)); }
    duel::MarkRevealedHand(s, 0);   // player 0's hand is not revealed: nothing marked
    // Telepathy leaves; the owner then draws a card nobody saw.
    s.battlefield.clear();
    Card drawn = s.players[1].library.RawAt(0);
    s.players[1].library.erase(s.players[1].library.begin());
    s.players[1].hand.push_back(drawn);
    NcScope nc(/*known=*/true);
    int drawn_kept = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed)
    {
        GameState sk = s;
        duel::Determinise(sk, 1, seed);
        const std::vector<int> h = HandNums(sk, 1);
        CHECK(h.size() == 8u);
        CHECK(std::vector<int>(h.begin(), h.begin() + 7) == seen);   // the seen cards, kept
        drawn_kept += h.back() == drawn.m_number ? 1 : 0;
    }
    CHECK(drawn_kept < 30);   // the unseen draw is sampled
}

TEST_CASE("Telepathy: the library view of a revealed hand holds the library alone")
{
    EnsureCardsTp();
    GameState s;   // the OWNER's state: its hand revealed by the other side's projected Telepathy
    std::vector<Card> pool;
    for (int i = 0; i < 20; ++i) { pool.push_back(CardTp(i % 2 ? "Forest" : "Lightning Bolt", 10 + i)); }
    for (int i = 0; i < 5; ++i) { s.players[0].hand.push_back(pool[static_cast<std::size_t>(i)]); }
    s.players[0].library.assign(pool.begin() + 5, pool.end());
    s.battlefield.push_back(ProjectedTelepathy());
    std::vector<int> lib;
    for (int i = 5; i < 20; ++i) { lib.push_back(duel::kProjBase + 10 + i); }
    auto view = [&](std::uint64_t seed)
    {
        std::vector<int> v;
        for (const Card& c : duel::HiddenLibrary(s, seed)) { v.push_back(c.m_number); }
        return Sorted(v);
    };
    {
        NcScope nc(/*known=*/true);
        for (std::uint64_t seed : { 3ull, 44ull, 555ull }) { CHECK(view(seed) == lib); }
    }
    {
        // Off: the pooled hand + library, the hand's share drawn off (a hand card can be in the view).
        NcScope nc(/*known=*/false);
        int exact = 0;
        for (std::uint64_t seed = 1; seed <= 30; ++seed) { exact += view(seed) == lib ? 1 : 0; }
        CHECK(exact < 30);
    }
}
