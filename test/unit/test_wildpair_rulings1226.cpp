// Wild Pair: the USER rulings of 2026-12-26 (docs/design/analysis-Wild Pair.md, "USER rulings of 2026-12-26").
//   Q4 (discard buckets): "Yes, I would keep Dreadnought first as it is easiest to cast and still has 12 power. Probably
//   keep Hunted Horror over Rhonas unless the mana for Hunted Horror is a problem in the hand. Storage land in hand should
//   count as a different amount of mana depending on how far we are away from playing things. Late the storage land
//   provides very little. I agree that the preference applies always, but delays should be taken into account for cards
//   like Lotus Bloom, Storage lands and even depletion lands. Slower lands that produce more are not always better."
//   Q6 (cast order): "That sounds fine, though we should also add activated abilities like Griselbrand's to the list as
//   well." Drafted-order rule: "we should make the order full with one item per line. I don't like unlisted orders because
//   they act different based on hand order. Can you make that a rule for any orders that are drafted?"
// Every expectation is derived by hand in the comments from WildPairProvider's rules (DecisionProviders.cpp).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsW26()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition* DefW26(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return d;
}

GameState MakeW26(const std::vector<std::string>& hand, const std::vector<std::string>& board)
{
    EnsureCardsW26();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    int num = 1;
    for (const std::string& n : hand)
    {
        DefW26(n);
        Card c;
        c.m_name = n;
        c.RehashName();
        c.m_number = num++;
        s.players[0].hand.push_back(c);
    }
    for (const std::string& n : board)
    {
        Permanent p;
        p.card              = DefW26(n)->card;
        p.card.m_number     = num++;
        p.controller_index  = 0;
        p.owner_index       = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    }
    return s;
}

int PosW26(const GameState& s, int hand_index)
{
    const std::vector<int> order = WildPairProvider::BucketShedOrder(s);
    const auto it = std::find(order.begin(), order.end(), hand_index);
    REQUIRE(it != order.end());
    return static_cast<int>(it - order.begin());
}

const char* kWP     = "Wild Pair";
const char* kDread  = "Phyrexian Dreadnought";
const char* kHorror = "Hunted Horror";
const char* kRhonas = "Rhonas the Indomitable";
const char* kWood   = "Hickory Woodlot";      // G, depletion 2, enters tapped
const char* kBog    = "Peat Bog";             // B, depletion 2, enters tapped
const char* kFarm   = "Remote Farm";          // W, depletion 2, enters tapped
const char* kRush   = "Rushwood Grove";       // G storage, enters tapped
const char* kHollow = "Hollow Trees";         // G storage, enters tapped
const char* kHangar = "Subterranean Hangar";  // B storage, enters tapped
const char* kTomb   = "Ancient Tomb";         // C 2, untapped
const char* kGem    = "Gemstone Mine";        // any colour 1, untapped
const char* kTendo  = "Tendo Ice Bridge";     // any colour 1, untapped
const char* kBloom  = "Lotus Bloom";          // suspend 3, then 3 of one colour
}   // namespace

// ---- Q4 (d): the delay model -------------------------------------------------------------------------------------------

TEST_CASE("Wild Pair 12-26 delay model: each source's mana t turns after it is played")
{
    EnsureCardsW26();
    // Untapped lands: their amount at once.
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kTomb), 0) == 2);
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kGem), 0) == 1);
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kTendo), 0) == 1);
    // Depletion lands enter tapped: 0 the turn they are played, 2 from the next.
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kWood), 0) == 0);
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kWood), 1) == 2);
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kWood), 4) == 2);
    // Storage lands: enter tapped, bank one counter per idle turn -> max(0, t - 1).
    for (const char* st : { kRush, kHollow, kHangar })
    {
        CHECK_MESSAGE(WildPairProvider::SourceYieldAt(DefW26(st), 0) == 0, st);
        CHECK_MESSAGE(WildPairProvider::SourceYieldAt(DefW26(st), 1) == 0, st);
        CHECK_MESSAGE(WildPairProvider::SourceYieldAt(DefW26(st), 2) == 1, st);
        CHECK_MESSAGE(WildPairProvider::SourceYieldAt(DefW26(st), 4) == 3, st);
    }
    // Lotus Bloom from hand: suspended 3, so 3 only from t = 3.
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kBloom), 2) == 0);
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kBloom), 3) == 3);
    // Not a source.
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kWP), 4) == 0);
    CHECK(WildPairProvider::SourceYieldAt(DefW26(kRhonas), 4) == 0);
}

TEST_CASE("Wild Pair 12-26 delay model: an untapped 1-mana land beats an enters-tapped 2-mana land near the 6-mana turn, not far from it")
{
    // NEAR: board Ancient Tomb + Woodlot + Gemstone = 5 next turn; hand Tendo makes 6 next turn -> kstar = 0. The hand
    // Woodlot gives 0 then (enters tapped), Tendo 1: Tendo fills the quota and the Woodlot is the overflow, shed first.
    const GameState near_board = MakeW26({kWP, kDread, kRhonas, kWood, kTendo}, {kTomb, kWood, kGem});
    CHECK(WildPairProvider::ManaHorizon(near_board) == 0);
    CHECK(PosW26(near_board, 3) < PosW26(near_board, 4));
    // FAR: board Gemstone only (1); hand Woodlot + Tendo reach 4 at most -> kstar = 4 (the cap). Woodlot 2 > Tendo 1.
    const GameState far_board = MakeW26({kWP, kDread, kRhonas, kWood, kTendo}, {kGem});
    CHECK(WildPairProvider::ManaHorizon(far_board) == 4);
    CHECK(PosW26(far_board, 3) > PosW26(far_board, 4));
}

TEST_CASE("Wild Pair 12-26 delay model: Lotus Bloom counts only when the 6-mana turn is three or more turns out")
{
    // NEAR: board 5 (Tomb, Woodlot, Gemstone) + Tendo = 6 next turn -> kstar 0: the Bloom (0 by then) is the overflow and
    // the first discard.
    const GameState near_board = MakeW26({kWP, kDread, kRhonas, kBloom, kTendo}, {kTomb, kWood, kGem});
    CHECK(WildPairProvider::ManaHorizon(near_board) == 0);
    CHECK(WildPairProvider::BucketShedOrder(near_board).front() == 3);
    // FAR: empty board; Tendo 1, Woodlot (slot 0) 2 -> 3 by next + 1, and only the Bloom's arrival makes 6 at next + 3:
    // kstar 3. The Bloom (3) is the best source, then the Woodlot (2), then Tendo (1).
    const GameState far_board = MakeW26({kWP, kDread, kRhonas, kBloom, kWood, kTendo}, {});
    CHECK(WildPairProvider::ManaHorizon(far_board) == 3);
    CHECK(PosW26(far_board, 3) > PosW26(far_board, 4));
    CHECK(PosW26(far_board, 4) > PosW26(far_board, 5));
}

// ---- Q4 (c): a storage land is worth more the farther the hand is from its plays ------------------------------------

TEST_CASE("Wild Pair 12-26 storage land: kept over a depletion land far from the 6-mana turn, shed first near it")
{
    // FAR: empty board, hand Rushwood + Woodlot + Tendo: at most 5 by next + 3 (storage slot 0 = 2, Woodlot 2, Tendo 1),
    // so kstar = 4, where Rushwood gives 3 > Woodlot 2 > Tendo 1.
    const GameState far_board = MakeW26({kWP, kDread, kRhonas, kRush, kWood, kTendo}, {});
    CHECK(WildPairProvider::ManaHorizon(far_board) == 4);
    CHECK(PosW26(far_board, 3) > PosW26(far_board, 4));
    CHECK(PosW26(far_board, 4) > PosW26(far_board, 5));
    // NEAR ("late the storage land provides very little"): board Tomb + Farm + Woodlot = 6 next turn -> kstar 0. Rushwood
    // gives 0 now and 0 the turn after, Woodlot 0 then 2, Tendo 1: Rushwood is the first land shed, then the Woodlot.
    const GameState near_board = MakeW26({kWP, kDread, kRhonas, kRush, kWood, kTendo}, {kTomb, kFarm, kWood});
    CHECK(WildPairProvider::ManaHorizon(near_board) == 0);
    CHECK(PosW26(near_board, 3) == 0);
    CHECK(PosW26(near_board, 3) < PosW26(near_board, 4));
    CHECK(PosW26(near_board, 4) < PosW26(near_board, 5));
}

// ---- Q4 (a)/(b): Dreadnought first; Hunted Horror over Rhonas unless Horror's mana is a problem ------------------------

TEST_CASE("Wild Pair 12-26 entrants: Hunted Horror over Rhonas unless the hand cannot make BB by turn next + 2")
{
    // Peat Bog makes BB from next + 1: no problem -> Dreadnought + Hunted Horror kept, Rhonas is the extra entrant.
    const GameState ok = MakeW26({kWP, kDread, kHorror, kRhonas, kWood, kBog, kRush}, {});
    CHECK_FALSE(WildPairProvider::HorrorManaProblem(ok));
    CHECK(PosW26(ok, 3) < PosW26(ok, 2));
    CHECK(PosW26(ok, 2) < PosW26(ok, 1));   // Dreadnought the most protected entrant
    // No black source at all, and Woodlot makes Rhonas's G: the problem -> Dreadnought + Rhonas kept, Horror extra.
    const GameState bad = MakeW26({kWP, kDread, kHorror, kRhonas, kWood, kRush, kFarm}, {});
    CHECK(WildPairProvider::HorrorManaProblem(bad));
    CHECK(PosW26(bad, 2) < PosW26(bad, 3));
    CHECK(PosW26(bad, 3) < PosW26(bad, 1));   // Dreadnought still first
    // Gemstone Mine + Tendo Ice Bridge: one black each -> 2, no problem. Gemstone alone: 1, a problem.
    CHECK_FALSE(WildPairProvider::HorrorManaProblem(MakeW26({kWP, kDread, kHorror, kRhonas, kWood, kGem, kTendo}, {})));
    CHECK(WildPairProvider::HorrorManaProblem(MakeW26({kWP, kDread, kHorror, kRhonas, kWood, kGem}, {})));
    // The delay counts: a Subterranean Hangar (black storage) dropped next turn makes only 1 by next + 2 -> a problem; a
    // Peat Bog already on the battlefield makes 2 -> none.
    CHECK(WildPairProvider::HorrorManaProblem(MakeW26({kWP, kDread, kHorror, kRhonas, kWood, kHangar}, {})));
    CHECK_FALSE(WildPairProvider::HorrorManaProblem(MakeW26({kWP, kDread, kHorror, kRhonas, kWood, kRush}, {kBog})));
    // Both colours missing (only Remote Farm): Rhonas's mana is no better, so the default order stands (Horror kept).
    const GameState both = MakeW26({kWP, kDread, kHorror, kRhonas, kFarm}, {});
    CHECK(WildPairProvider::HorrorManaProblem(both));
    CHECK(PosW26(both, 3) < PosW26(both, 2));
}

// ---- the drafted-order rule: every item its own rank, no ties, nothing unlisted ---------------------------------------

TEST_CASE("Wild Pair 12-26 orders: every nonland card of the decklist has its own explicit cast rank")
{
    EnsureCardsW26();
    std::ifstream in(ResolveHeuristicDefaultsPath("decks/Wild Pair/Wild Pair.cod"));
    REQUIRE(in.good());
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::regex card_re("<card number=\"[0-9]+\" name=\"([^\"]+)\"");
    WildPairProvider wp;
    const GameState s = MakeW26({}, {});
    std::set<int> ranks;
    int nonland = 0;
    for (auto it = std::sregex_iterator(text.begin(), text.end(), card_re); it != std::sregex_iterator(); ++it)
    {
        const std::string name = (*it)[1].str();
        const CardDefinition* d = DefW26(name);
        if (d->card.IsLand()) { continue; }
        ++nonland;
        const int r = wp.CastOrderRank(s, *d);
        CHECK_MESSAGE(ranks.insert(r).second, "shared cast rank: ", name);
        // Explicit, never an off-list fallthrough (accelerant 5, creature 105, other 200+).
        CHECK_MESSAGE((r != 5 && r != 105 && r < 200), "off-list rank for a list card: ", name);
        const char* tier = wp.CastOrderTierName(r);
        REQUIRE_MESSAGE(tier != nullptr, name);
        CHECK_MESSAGE(std::string(tier).find("OFF-LIST") == std::string::npos, name);
    }
    CHECK(nonland == 14);
}

TEST_CASE("Wild Pair 12-26 orders: the activations -- Sterling Grove, then Rhonas's pump, then Griselbrand's draw last")
{
    EnsureCardsW26();
    if (!WildPairProvider::ActOrderOn()) { return; }   // MTG_WILDPAIR_ACT_ORDER=0 in this environment
    WildPairProvider wp;
    const GameState s = MakeW26({}, {});
    const int grove = wp.ActivationOrderRank(s, *DefW26("Sterling Grove"));
    const int rhonas = wp.ActivationOrderRank(s, *DefW26(kRhonas));
    const int gris = wp.ActivationOrderRank(s, *DefW26("Griselbrand"));
    const int off = wp.ActivationOrderRank(s, *DefW26("Kessig Wolf Run"));   // an off-list activation
    CHECK(grove != 0);
    CHECK(grove < rhonas);
    CHECK(rhonas < gris);
    CHECK(off > rhonas);
    CHECK(off < gris);   // the draw stays last
    const std::set<int> distinct = { grove, rhonas, gris, off };
    CHECK(distinct.size() == 4);
}
