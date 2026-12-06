// WP16 (docs/design/duel-audit-round2.md): the Giants / Stompy / Landfall Elementals duel classes' USER-ruled changes.
//   R2-62 ruling 5  Giants: Pyroclasm is not the first cleanup shed "if the opponent has small creatures" (Q6 default:
//                   an opposing creature with toughness <= 2 on the battlefield OR the profile's small_creatures bit).
//   R2-63 ruling 7  Stompy: Vaultborn Tyrant joins the Natural Order / Worldly Tutor contenders vs exile_removal.
//   R2-58 ruling 10 LFE: Flamekin Harbinger offers Fury vs small creatures, Foundation Breaker vs relies_on_art_ench.
// Each case also pins the goldfish provider's answer, and that the duel class equals it when its condition is false.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/GiantsDuel.h"
#include "ai/duel/LandfallElementalsDuel.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/StompyDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void EnsureCardsW16()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card PhW16(const std::string& name, int number)
{
    REQUIRE_MESSAGE(CardDatabase::Instance().Lookup(name) != nullptr, "card not in cards.json: ", name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

void PutW16(GameState& s, const std::string& name, int controller, int& num)
{
    Permanent p;
    p.card              = CardDatabase::Instance().Lookup(name)->card;
    p.card.m_number     = num++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

GameState MakeW16(const std::vector<std::string>& hand, const std::vector<std::string>& own_board,
                  const std::vector<std::string>& opp_board, const char* deck_for_library = nullptr)
{
    EnsureCardsW16();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    int num = 1;
    for (const std::string& n : hand) { s.players[0].hand.push_back(PhW16(n, num++)); }
    if (deck_for_library != nullptr)
    {
        const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(deck_for_library));
        for (const Card& c : deck.mainboard) { Card k = c; k.m_number = num++; s.players[0].library.push_back(k); }
    }
    for (const std::string& n : own_board) { PutW16(s, n, 0, num); }
    for (const std::string& n : opp_board) { PutW16(s, n, 1, num); }
    s.players[0].lands_played_this_turn = 1;
    s.players[0].life = 20;
    s.players[1].life = 20;
    return s;
}

std::vector<int> Without(std::vector<int> v, int x) { v.erase(std::remove(v.begin(), v.end(), x), v.end()); return v; }
bool Has(const std::vector<std::string>& v, const char* x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

TEST_CASE("WP16 R2-62: Giants keeps Pyroclasm out of the first shed vs small creatures (board OR profile)")
{
    // Five Giants (quota 2 + a soft 3rd): two are spare (S5). Goldfish: Pyroclasm (index 7) is S0, the first shed.
    const std::vector<std::string> hand = { "Mountain", "Mountain", "Inferno Titan", "Surtland Flinger",
                                            "Borderland Behemoth", "Tectonic Giant", "Hamletback Goliath", "Pyroclasm" };
    const int py = 7;
    duelprov::OpponentProfile none;            // no small_creatures bit
    duelprov::OpponentProfile small; small.small_creatures = true;
    const GiantsDuel duel_none(none);
    const GiantsDuel duel_small(small);

    const GameState empty = MakeW16(hand, { "Mountain", "Mountain" }, {});
    const std::vector<int> gold = GiantsProvider().CleanupDiscardCandidates(empty, nullptr);
    REQUIRE(gold.size() == hand.size());
    CHECK(gold.front() == py);
    // No opposing creature and no profile bit: the goldfish order exactly.
    CHECK(duel_none.CleanupDiscardCandidates(empty, nullptr) == gold);
    // A big opposing creature only (toughness 3+): still a blank.
    const GameState big = MakeW16(hand, { "Mountain", "Mountain" }, { "Terastodon", "Craterhoof Behemoth" });
    CHECK(duel_none.CleanupDiscardCandidates(big, nullptr) == GiantsProvider().CleanupDiscardCandidates(big, nullptr));

    auto check_live = [&](const GameState& s, const GiantsDuel& d)
    {
        const std::vector<int> g = GiantsProvider().CleanupDiscardCandidates(s, nullptr);
        const std::vector<int> o = d.CleanupDiscardCandidates(s, nullptr);
        REQUIRE(o.size() == g.size());
        CHECK(g.front() == py);
        const auto pos = std::find(o.begin(), o.end(), py) - o.begin();
        MESSAGE("Pyroclasm shed position ", pos);
        CHECK(pos >= 1);                         // after the spare Giants (S5), before the keep ladder
        for (std::ptrdiff_t k = 0; k < pos; ++k)
        { CHECK(CardDatabase::Instance().Lookup(s.players[0].hand[static_cast<std::size_t>(o[k])].m_name)->card.IsCreature()); }
        CHECK(Without(o, py) == Without(g, py));  // nothing else moves
    };
    // An opposing 1/1 on the battlefield (board reading).
    check_live(MakeW16(hand, { "Mountain", "Mountain" }, { "Llanowar Elves" }), duel_none);
    // The profile bit alone (deck reading).
    check_live(empty, duel_small);
    // The mulligan key carries the profile.
    CHECK(duel_small.DuelMulliganKey() == "duel:GiantsDuel|opp=2");
}

TEST_CASE("WP16 R2-63: Stompy's Natural Order / Worldly Tutor contenders add Vaultborn Tyrant vs exile removal")
{
    const char* deck = "decks/Stompy Surprise/Stompy Surprise.cod";
    // Two elves, the opponent at 20: no lethal computable, so the contenders are the top three threats.
    const GameState s = MakeW16({ "Natural Order", "Worldly Tutor" }, { "Forest", "Forest", "Llanowar Elves",
                                                                        "Elvish Mystic" }, {}, deck);
    const CardParams& no = CardDatabase::Instance().Lookup("Natural Order")->params;
    const CardParams& wt = CardDatabase::Instance().Lookup("Worldly Tutor")->params;
    duelprov::OpponentProfile plain;
    duelprov::OpponentProfile exile; exile.exile_removal = true;
    const StompyDuel d_plain(plain), d_exile(exile);
    auto drop = [](std::vector<std::string> v)
    { v.erase(std::remove(v.begin(), v.end(), std::string("Vaultborn Tyrant")), v.end()); return v; };
    for (const CardParams* pp : { &no, &wt })
    {
        const std::vector<std::string> gold = StompyProvider().TutorCandidates(s, 0, *pp);
        CAPTURE(gold.size());
        // Natural Order's goldfish doctrine never offers Vaultborn; Worldly Tutor's earliest-arrival ranking may
        // already (a 7-drop arrives before the 8+ drops), in which case nothing is added.
        if (pp == &no) { CHECK(!Has(gold, "Vaultborn Tyrant")); }
        CHECK(d_plain.TutorCandidates(s, 0, *pp) == gold);
        const std::vector<std::string> o = d_exile.TutorCandidates(s, 0, *pp);
        CHECK(Has(o, "Vaultborn Tyrant"));
        CHECK(o.size() == drop(gold).size() + 1);
        CHECK(drop(o) == drop(gold));            // nothing else moves
    }
    CHECK(d_exile.DuelMulliganKey() == "duel:StompyDuel|opp=4");
}

TEST_CASE("WP16 R2-58: Flamekin Harbinger offers Fury vs small creatures and Foundation Breaker vs art/ench reliance")
{
    const char* deck = "decks/Landfall Elementals/Landfall Elementals.cod";
    const CardParams& harb = CardDatabase::Instance().Lookup("Flamekin Harbinger")->params;
    const GameState s = MakeW16({ "Flamekin Harbinger" }, { "Mountain", "Forest" }, {}, deck);
    const std::vector<std::string> gold = LandfallElementalsProvider().TutorCandidates(s, 0, harb);
    CHECK(!Has(gold, "Fury"));
    CHECK(!Has(gold, "Foundation Breaker"));

    duelprov::OpponentProfile plain;
    duelprov::OpponentProfile ae; ae.relies_on_art_ench = true;
    duelprov::OpponentProfile sm; sm.small_creatures = true;
    CHECK(LandfallElementalsDuel(plain).TutorCandidates(s, 0, harb) == gold);

    std::vector<std::string> want_ae = gold; want_ae.push_back("Foundation Breaker");
    CHECK(LandfallElementalsDuel(ae).TutorCandidates(s, 0, harb) == want_ae);

    const std::vector<std::string> o_sm = LandfallElementalsDuel(sm).TutorCandidates(s, 0, harb);
    CHECK(Has(o_sm, "Fury"));
    CHECK(!Has(o_sm, "Foundation Breaker"));
    CHECK(o_sm.size() == gold.size() + 1);

    // An opposing 1/1 on the battlefield reads as "plays small creatures" too (the Q6 reading).
    const GameState s1 = MakeW16({ "Flamekin Harbinger" }, { "Mountain", "Forest" }, { "Llanowar Elves" }, deck);
    const std::vector<std::string> o_b = LandfallElementalsDuel(ae).TutorCandidates(s1, 0, harb);
    CHECK(Has(o_b, "Fury"));
    CHECK(Has(o_b, "Foundation Breaker"));

    // Only the Harbinger's Elemental tutor is widened (another tutor kind passes through untouched).
    const CardParams& wt = CardDatabase::Instance().Lookup("Worldly Tutor")->params;
    CHECK(LandfallElementalsDuel(ae).TutorCandidates(s, 0, wt) == LandfallElementalsProvider().TutorCandidates(s, 0, wt));
    CHECK(LandfallElementalsDuel(ae).DuelMulliganKey() == "duel:LandfallElementalsDuel|opp=1");
}

TEST_CASE("WP16 Q6 ruling: Giants casts Pyroclasm only when it opens a kill (second copy / burn in hand count)")
{
    EnsureCardsW16();
    const CardDefinition& py = *CardDatabase::Instance().Lookup("Pyroclasm");
    const CardDefinition& ti = *CardDatabase::Instance().Lookup("Inferno Titan");
    const GiantsDuel duel(duelprov::OpponentProfile{});
    auto offered = [&](const std::vector<std::string>& hand, const std::vector<std::string>& opp)
    { return duel.OffersCastNow(MakeW16(hand, { "Mountain", "Mountain" }, opp), 0, py); };
    // No opposing creature, or only big ones: not offered.
    CHECK_FALSE(offered({ "Pyroclasm" }, {}));
    CHECK_FALSE(offered({ "Pyroclasm" }, { "Terastodon" }));
    // An opposing 1/1: offered.
    CHECK(offered({ "Pyroclasm" }, { "Llanowar Elves", "Terastodon" }));
    // A 3-4 toughness creature: only with the second Pyroclasm in hand (4 damage to each).
    CHECK(offered({ "Pyroclasm" }, { "Elvish Archdruid" }));   // a 2/2
    const char* four = "Tectonic Giant";   // 3/4
    REQUIRE(CardDatabase::Instance().Lookup(four)->card.m_toughness.value_or(0) == 4);
    CHECK_FALSE(offered({ "Pyroclasm" }, { four }));
    CHECK(offered({ "Pyroclasm", "Pyroclasm" }, { four }));
    // Or a Bolt that completes the kill (2 + 3 >= 4), but not past it (Terastodon 9/9).
    CHECK(offered({ "Pyroclasm", "Lightning Bolt" }, { four }));
    CHECK_FALSE(offered({ "Pyroclasm", "Lightning Bolt" }, { "Terastodon" }));
    // Any other card, and the goldfish provider: untouched.
    CHECK(duel.OffersCastNow(MakeW16({ "Inferno Titan" }, {}, {}), 0, ti));
    CHECK(GiantsProvider().OffersCastNow(MakeW16({ "Pyroclasm" }, {}, {}), 0, py));
}
