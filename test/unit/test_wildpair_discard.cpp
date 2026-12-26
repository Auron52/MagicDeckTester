// Wild Pair: the cleanup-discard BUCKETS (MTG_WILDPAIR_BUCKET_DISCARD, USER ruling 2026-12-25 + three addenda, DEFAULT
// ON). Pins: =0 is the generic ranking byte-for-byte; ON returns ONE index (the shed order's front); extra Wild Pairs shed
// first (hand + battlefield quota 1); with no Wild Pair one tutor is kept as the stand-in (Enlightened Tutor over Sterling
// Grove; a Sterling Grove on the battlefield already is one); two entrants are kept over the mana overflow, single-mana
// lands shed first; the expensive Wild Pair targets shed first in the old proposal's order, one castable next turn after
// the mana overflow; the multi-mana addendum; the colour addenda (a missing pip outranks yield; black only with a kept
// Hunted Horror). Every expectation is derived by hand in the comments from DecisionProviders.cpp's rules.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
void EnsureCardsWpd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card PhWpd(const std::string& name, int number)
{
    REQUIRE_MESSAGE(CardDatabase::Instance().Lookup(name) != nullptr, "card not in cards.json: ", name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

GameState MakeWpd(const std::vector<std::string>& hand, const std::vector<std::string>& board)
{
    EnsureCardsWpd();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    int num = 1;
    for (const std::string& n : hand) { s.players[0].hand.push_back(PhWpd(n, num++)); }
    for (const std::string& n : board)
    {
        Permanent p;
        p.card              = CardDatabase::Instance().Lookup(n)->card;
        p.card.m_number     = num++;
        p.controller_index  = 0;
        p.owner_index       = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    }
    return s;
}

std::vector<int> Wpd(const GameState& s, int arm)
{
    heurarm::t_arm[heurarm::WILDPAIR_BUCKET_DISCARD] = static_cast<std::int8_t>(arm);
    std::vector<int> v = WildPairProvider().CleanupDiscardCandidates(s, nullptr);
    heurarm::t_arm[heurarm::WILDPAIR_BUCKET_DISCARD] = -1;
    return v;
}

std::vector<std::string> ShedWpd(const GameState& s)
{
    std::vector<std::string> out;
    for (int i : WildPairProvider::BucketShedOrder(s))
    { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}

// The shed position of the hand card at `hand_index` (smaller = shed earlier).
int PosWpd(const GameState& s, int hand_index)
{
    const std::vector<int> order = WildPairProvider::BucketShedOrder(s);
    const auto it = std::find(order.begin(), order.end(), hand_index);
    REQUIRE(it != order.end());
    return static_cast<int>(it - order.begin());
}

void CheckPermutationWpd(const GameState& s)
{
    std::vector<int> sorted = WildPairProvider::BucketShedOrder(s);
    std::sort(sorted.begin(), sorted.end());
    std::vector<int> want;
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i) { want.push_back(i); }
    CHECK(sorted == want);
}

const char* kWP     = "Wild Pair";
const char* kDread  = "Phyrexian Dreadnought";
const char* kHorror = "Hunted Horror";
const char* kRhonas = "Rhonas the Indomitable";
const char* kGris   = "Griselbrand";
const char* kIona   = "Iona, Shield of Emeria";
const char* kArb    = "Arbiter of Knollridge";
const char* kET     = "Enlightened Tutor";
const char* kGrove  = "Sterling Grove";
const char* kWood   = "Hickory Woodlot";   // G, 2 (depletion)
const char* kBog    = "Peat Bog";          // B, 2 (depletion)
const char* kFarm   = "Remote Farm";       // W, 2 (depletion)
const char* kRush   = "Rushwood Grove";    // G storage (2 from hand)
const char* kHollow = "Hollow Trees";      // G storage (2 from hand)
const char* kTomb   = "Ancient Tomb";      // C, 2
const char* kGem    = "Gemstone Mine";     // any colour, 1
const char* kTendo  = "Tendo Ice Bridge";  // any colour, 1
}   // namespace

TEST_CASE("Wild Pair discard buckets: =0 is the generic ranking byte-for-byte; unset is ON; ON returns ONE index")
{
    const GameState s = MakeWpd({kWP, kWP, kDread, kHorror, kGris, kWood, kBog, kRush}, {});
    const std::vector<int> gen = GenericProvider().CleanupDiscardCandidates(s, nullptr);
    CHECK(Wpd(s, 0) == gen);
    const char* env = std::getenv("MTG_WILDPAIR_BUCKET_DISCARD");
    if (env == nullptr || std::string(env) != "0") { CHECK(Wpd(s, -1) == Wpd(s, 1)); }
    const std::vector<int> on = Wpd(s, 1);
    REQUIRE(on.size() == 1);
    CHECK(on.front() == WildPairProvider::BucketShedOrder(s).front());
    CheckPermutationWpd(s);
    // Prefix stability is declared false only while the buckets are on.
    heurarm::t_arm[heurarm::WILDPAIR_BUCKET_DISCARD] = 1;
    CHECK_FALSE(WildPairProvider().CleanupDiscardShedStable());
    heurarm::t_arm[heurarm::WILDPAIR_BUCKET_DISCARD] = 0;
    CHECK(WildPairProvider().CleanupDiscardShedStable());
    heurarm::t_arm[heurarm::WILDPAIR_BUCKET_DISCARD] = -1;
}

TEST_CASE("Wild Pair discard buckets: two Wild Pairs -- the extra copy is the first discard; one on board makes every hand copy extra")
{
    // Hand quota 1: the second hand copy (index 1) sheds first; the first (index 0) is the most protected card.
    const GameState s = MakeWpd({kWP, kWP, kDread, kHorror, kWood, kBog, kRush, kTomb}, {});
    const std::vector<int> order = WildPairProvider::BucketShedOrder(s);
    CHECK(order.front() == 1);
    CHECK(order.back() == 0);
    CheckPermutationWpd(s);

    // A Wild Pair on the battlefield fills the quota: the hand copy goes first.
    const GameState t = MakeWpd({kDread, kHorror, kWood, kBog, kRush, kTomb, kFarm, kWP}, {kWP, kWood});
    CHECK(ShedWpd(t).front() == kWP);
    REQUIRE(Wpd(t, 1).size() == 1);
    CHECK(Wpd(t, 1).front() == 7);
}

TEST_CASE("Wild Pair discard buckets: no Wild Pair -- one tutor is the stand-in, the other tutors shed first")
{
    // Tutors by stand-in preference: Enlightened Tutor (cost 1) x2, Sterling Grove (2 + its {1}). Stand-in = the first
    // Enlightened Tutor (index 0); extras shed reversed: Sterling Grove, then the second Enlightened Tutor. Mana (need:
    // Wild Pair GG, Enlightened Tutor W, Hunted Horror BB) is all quota: Woodlot, Peat Bog, Rushwood reach only 6.
    const GameState s = MakeWpd({kET, kET, kGrove, kDread, kHorror, kWood, kBog, kRush}, {});
    const std::vector<std::string> names = ShedWpd(s);
    CHECK(names[0] == kGrove);
    CHECK(names[1] == kET);
    CHECK(WildPairProvider::BucketShedOrder(s).back() == 0);
    CheckPermutationWpd(s);

    // A Sterling Grove on the battlefield already is the stand-in: the Enlightened Tutor in hand is extra.
    const GameState t = MakeWpd({kET, kDread, kHorror, kWood, kBog, kRush, kTomb, kFarm}, {kGrove});
    CHECK(ShedWpd(t).front() == kET);
}

TEST_CASE("Wild Pair discard buckets: three entrants + seven lands -- two entrants kept, single-mana lands shed first, the third entrant over the mana overflow")
{
    // Need: Wild Pair GG (none on board), Hunted Horror BB. Entrants kept: Dreadnought, Hunted Horror; Rhonas is extra.
    // Mana pick: Woodlot (covers GG), Peat Bog (covers BB), Rushwood (yield 2, green is used) -> 6 = the quota. Overflow in
    // pick order: Ancient Tomb, Remote Farm (yield 2), Gemstone Mine, Tendo Ice Bridge (yield 1) -> shed reversed.
    const GameState s = MakeWpd({kDread, kHorror, kRhonas, kWood, kBog, kGem, kTendo, kTomb, kRush, kFarm}, {});
    // 2026-12-26 delay model: board 0, so the 6-mana turn is next + 2 (two depletion lands dropped first + Ancient Tomb):
    // kstar = 2, where Rushwood Grove (storage) is worth max(0, 2 - 1) = 1. Pick: Woodlot (GG), Peat Bog (BB), Remote Farm
    // (2 now, keep order before Ancient Tomb), Ancient Tomb (2) -> the scheduled hand reaches 6 at kstar; Rushwood (1 at
    // kstar, 2 the turn after) beats Gemstone / Tendo (1, 1) on the next-turn key; Gemstone before Tendo (keep order).
    const std::vector<std::string> names = ShedWpd(s);
    REQUIRE(names.size() == 10);
    CHECK(names[0] == kTendo);
    CHECK(names[1] == kGem);
    CHECK(names[2] == kRush);     // a storage land two turns from the 6-mana turn gives 1
    CHECK(names[3] == kRhonas);   // the third entrant outlives the mana overflow
    CHECK(names[4] == kTomb);
    CHECK(names[5] == kFarm);
    CHECK(names[8] == kHorror);
    CHECK(names[9] == kDread);    // "usually Dreadnought": the most protected entrant
    CheckPermutationWpd(s);
}

TEST_CASE("Wild Pair discard buckets: expensive overflow -- shed first in the old order; one castable next turn waits behind the mana overflow")
{
    // Board: Remote Farm + Gemstone Mine = 3 mana (W 3, every other colour 1). Best hand land drop 2 -> 5 next turn: no
    // expensive card is castable. Old order: Arbiter, Iona, ..., Griselbrand.
    const GameState s = MakeWpd({kWP, kDread, kHorror, kGris, kIona, kArb, kWood, kBog}, {kFarm, kGem});
    const std::vector<std::string> names = ShedWpd(s);
    CHECK(names[0] == kArb);
    CHECK(names[1] == kIona);
    CHECK(names[2] == kGris);
    CheckPermutationWpd(s);

    // Board: 2 Peat Bog + 2 Hickory Woodlot = 8 mana, black capacity 4: Griselbrand ({4}{B}{B}{B}{B}) is castable next turn
    // (8 <= 8 + Gemstone's 1) and waits behind the mana overflow (the board alone meets the quota); Arbiter (W, no white
    // source) is not, and sheds first. 2026-12-26 delay model: kstar = 0 (the board makes 6 next turn), where the
    // enters-tapped Woodlot gives 0 -- it sheds before the untapped Gemstone Mine / Tendo Ice Bridge (Tendo first: keep
    // order).
    const GameState t = MakeWpd({kWP, kDread, kHorror, kGris, kArb, kWood, kGem, kTendo}, {kBog, kBog, kWood, kWood});
    CHECK(WildPairProvider::ManaHorizon(t) == 0);
    const std::vector<std::string> tn = ShedWpd(t);
    CHECK(tn[0] == kArb);
    CHECK(tn[1] == kWood);
    CHECK(tn[2] == kTendo);
    CHECK(tn[3] == kGem);
    CHECK(tn[4] == kGris);
}

TEST_CASE("Wild Pair discard buckets: tight mana keeps the multi-mana sources (USER addendum: \"keep more multi mana sources\")")
{
    // Need: Wild Pair GG, Rhonas G. Rushwood covers GG; then the 2-mana Ancient Tomb and Remote Farm reach exactly 6 (tight).
    // The single-mana Gemstone Mine and Tendo Ice Bridge -- although each makes green -- are the overflow and shed first.
    const GameState s = MakeWpd({kWP, kDread, kRhonas, kTomb, kFarm, kGem, kTendo, kRush}, {});
    const std::vector<std::string> names = ShedWpd(s);
    CHECK(names[0] == kTendo);
    CHECK(names[1] == kGem);
    CHECK(PosWpd(s, 3) > PosWpd(s, 5));   // Ancient Tomb outlives Gemstone Mine
    CHECK(PosWpd(s, 4) > PosWpd(s, 6));   // Remote Farm outlives Tendo Ice Bridge
}

TEST_CASE("Wild Pair discard buckets: colours -- black is kept only with a kept Hunted Horror; a missing pip outranks yield")
{
    // (a) Hunted Horror kept -> need BB: Peat Bog covers it and is in the quota, outliving the spare Hollow Trees / Farm.
    const GameState a = MakeWpd({kWP, kDread, kHorror, kWood, kBog, kRush, kHollow, kFarm}, {});
    CHECK(PosWpd(a, 4) > PosWpd(a, 6));
    CHECK(PosWpd(a, 4) > PosWpd(a, 7));

    // (b) No Hunted Horror (Rhonas instead) -> no black need: Peat Bog is a spare non-green source and sheds before every
    // green one ("we might be able to drop black if our sources do not include Hunted Horror").
    const GameState b = MakeWpd({kWP, kDread, kRhonas, kWood, kBog, kRush, kHollow, kFarm}, {});
    CHECK(PosWpd(b, 4) < PosWpd(b, 3));
    CHECK(PosWpd(b, 4) < PosWpd(b, 5));
    CHECK(PosWpd(b, 4) < PosWpd(b, 6));

    // (c) A missing pip outranks yield: board Ancient Tomb + Remote Farm + Woodlot (6 mana, green covered, no black). Hand
    // Gemstone Mine (1, any colour) covers a black pip for the kept Hunted Horror, so it outlives the 2-mana colourless
    // Ancient Tomb, the white Remote Farm and the spare green Hollow Trees.
    const GameState c = MakeWpd({kWP, kDread, kHorror, kGem, kTomb, kFarm, kHollow, kGris}, {kTomb, kFarm, kWood});
    CHECK(PosWpd(c, 3) > PosWpd(c, 4));
    CHECK(PosWpd(c, 3) > PosWpd(c, 5));
    CHECK(PosWpd(c, 3) > PosWpd(c, 6));
    CHECK(ShedWpd(c).front() == kGris);   // {B}{B}{B}{B} with no black source: not castable next turn
}
