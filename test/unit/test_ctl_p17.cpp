// P17 (control decks, 2026-12-25): OUR UPKEEP TRIGGERS, THEIR SEARCHED ORDER (CR 603.3b) AND PARADOX HAZE'S ADDITIONAL
// UPKEEP STEP -- Ivory Tower, Venser's Journal, Land Tax, The One Ring, Well of Lost Dreams, Paradox Haze (P14's
// ExtraUpkeepStepsFor). These pin:
//   * the Defense of the Heart axis has no ordinal cap any more: ordinals past the packed pin's four ride the extension
//     (GameState::scripted_doth_put_ext) and the boundary fan crosses them all;
//   * the trigger set resolves in the canonical order (Land Tax, then the gains by ascending offset; the Ring's loss
//     last) with NO decision unless a Well of Lost Dreams is out and 2+ kinds remain, where the order is one searched
//     "which kind next" ordinal per position;
//   * Land Tax: the intervening if, the maximal pick, the decline (no search, no shuffle);
//   * Well's X: 0..min(gained, payable generic, library), one ordinal, X = 0 only when nothing is payable takes none;
//   * The One Ring: burden counter then that many draws; the upkeep loss after the gains;
//   * Paradox Haze: the additional step re-runs the set, its decisions CONTINUING the first step's ordinal stream, the
//     rollout and the executor agreeing;
//   * byte-identity: no P17 card -> no decision bound, no state change.
// Every TEST_CASE name starts "P17 " (filter: -tc='P17*').
#include <doctest/doctest.h>
#include "mtg_test_seam.h"
#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/KeepModel.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace
{

void EnsureCardsP17()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP17(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP17(const std::string& name, int number)
{
    Card c = DefP17(name).card;
    c.m_number = number;
    return c;
}

// A NAME-ONLY placeholder, the way real play builds library cards.
Card PhP17(const std::string& name, int number)
{
    (void)DefP17(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

Permanent& PutP17(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardP17(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// Turn 4, our upkeep about to resolve: 20 life each, the stamps P17 needs, `hand` uncastable cards (Paradox Haze, no
// mana), a library of ten Swamps.
GameState BaseP17(int hand)
{
    EnsureCardsP17();
    GameState s;
    s.active_player_index   = 0;
    s.turn_number           = 4;
    s.phase                 = Phase::PreCombatMain;
    s.players[0].life       = 20;
    s.players[1].life       = 20;
    s.deck_has_sac_tutor    = true;
    s.deck_has_player_auras = true;
    for (int k = 0; k < hand; ++k) { s.players[0].hand.push_back(CardP17("Paradox Haze", 500 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PhP17("Swamp", 900 + k)); }
    return s;
}

// The cursor PerformUpkeepSacTutor would hand on: the pin's `n` ranks (the extension past four).
DothUpkeepCursor CursorP17(const std::vector<int>& ranks)
{
    DothUpkeepCursor cur;
    if (!ranks.empty())
    {
        const int n = static_cast<int>(ranks.size());
        std::vector<int> r4 = ranks;
        r4.resize(static_cast<std::size_t>(std::max(n, kDothPinMaxOrd)), 0);
        cur.pin = DothPinPack(std::min(n, kDothPinMaxOrd), r4.data());
        cur.ext = DothExtPack(n, ranks);
    }
    return cur;
}

int TappedP17(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.tapped) { ++n; } }
    return n;
}

const Permanent* FindP17(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

struct ArmP17
{
    int slot;
    ArmP17(int sl, int v) : slot(sl) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmP17() { heurarm::t_arm[slot] = -1; }
};

}   // namespace

TEST_CASE("P17 cards: the parameters parse")
{
    EnsureCardsP17();
    CHECK(DefP17("Ivory Tower").params.upkeep_lifegain_per_hand_card == 1);
    CHECK(DefP17("Ivory Tower").params.upkeep_lifegain_hand_offset == 4);
    CHECK(DefP17("Venser's Journal").params.upkeep_lifegain_per_hand_card == 1);
    CHECK(DefP17("Venser's Journal").params.upkeep_lifegain_hand_offset == 0);
    CHECK(DefP17("Venser's Journal").params.no_max_hand_size);
    CHECK(DefP17("Land Tax").params.upkeep_land_tax_basics == 3);
    const CardParams& ring = DefP17("The One Ring").params;
    CHECK(ring.tap_draw_burden);
    CHECK(ring.upkeep_life_loss_per_burden);
    CHECK(ring.etb_cast_player_protection_everything);
    CHECK(ring.tap_draw_cost.has_value());
    CHECK(DefP17("Well of Lost Dreams").params.lifegain_pay_x_draw);
    (void)DefP17("Scroll Rack");   // present (deferred: no parameters)
}

TEST_CASE("P17 the deck stamp: a P17 card arms the upkeep axis gate; a plain list does not")
{
    EnsureCardsP17();
    Decklist plain;
    for (int k = 0; k < 20; ++k) { plain.mainboard.push_back(CardP17("Swamp", 1 + k)); }
    GameState a;
    GoldFishRunner::StampDeckTraits(a, plain);
    CHECK_FALSE(a.deck_has_sac_tutor);
    for (const char* n : { "Ivory Tower", "Venser's Journal", "Land Tax", "The One Ring", "Well of Lost Dreams" })
    {
        Decklist d = plain;
        d.mainboard.push_back(CardP17(n, 60));
        GameState b;
        GoldFishRunner::StampDeckTraits(b, d);
        CHECK_MESSAGE(b.deck_has_sac_tutor, n);
    }
}

TEST_CASE("P17 the axis extension: ranks past the packed four read back; the cursor reads and covers them")
{
    const std::vector<int> ranks = { 1, 0, 2, 1, 3, 4 };
    const int pin = DothPinPack(kDothPinMaxOrd, ranks.data());
    const std::vector<std::uint8_t> ext = DothExtPack(6, ranks);
    REQUIRE(ext.size() == 2);
    CHECK(DothCoverTotal(pin, ext) == 6);
    for (int j = 0; j < 6; ++j) { CHECK(DothRankAt(pin, ext, j) == ranks[static_cast<std::size_t>(j)]); }
    CHECK(DothRankAt(pin, ext, 6) == 0);
    // A short pin never reads an extension.
    const int short_pin = DothPinPack(2, ranks.data());
    CHECK(DothCoverTotal(short_pin, ext) == 2);
    CHECK(DothRankAt(short_pin, ext, 4) == 0);
    // An empty extension for a <= 4 rank list.
    CHECK(DothExtPack(4, ranks).empty());
    DothUpkeepCursor cur = CursorP17(ranks);
    cur.ord = 5;
    CHECK(cur.Rank() == 4);
    CHECK(cur.Covered());
    cur.ord = 6;
    CHECK_FALSE(cur.Covered());
}

TEST_CASE("P17 byte-identity: no P17 card -> no decision bound, no state change")
{
    GameState s = BaseP17(7);
    PutP17(s, "Swamp", 700);
    PutP17(s, "Plains", 710, 1);
    PutP17(s, "Plains", 711, 1);
    CHECK(P17UpkeepDecisionBound(s) == 0);
    CHECK(UpkeepSacTutorsOnBattlefield(s) == 0);
    GameState t = s;
    DothUpkeepCursor cur;
    PerformP17UpkeepTriggers(t, cur);
    PerformP17AdditionalUpkeepSteps(t, 0, cur);
    CHECK(cur.ord == 0);
    CHECK(t.players[0].life == s.players[0].life);
    CHECK(t.players[0].hand.size() == s.players[0].hand.size());
    REQUIRE(t.players[0].library.size() == s.players[0].library.size());
    for (std::size_t i = 0; i < t.players[0].library.size(); ++i)
    { CHECK(t.players[0].library[i].m_number == s.players[0].library[i].m_number); }
    // Without the stamp a P17 card is not counted either (the gate's caller returns first).
    GameState u = BaseP17(7);
    PutP17(u, "Ivory Tower", 20);
    u.deck_has_sac_tutor = false;
    CHECK(UpkeepSacTutorsOnBattlefield(u) == 0);
}

TEST_CASE("P17 Ivory Tower / Venser's Journal: X read from the hand; X <= 0 is no event; no decision")
{
    {
        GameState s = BaseP17(7);
        PutP17(s, "Ivory Tower", 20);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 23);
        CHECK(cur.ord == 0);
    }
    {
        GameState s = BaseP17(4);
        PutP17(s, "Ivory Tower", 20);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 20);
    }
    {
        GameState s = BaseP17(5);
        PutP17(s, "Venser's Journal", 21);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 25);
    }
    {
        // Two kinds, no Well: the canonical order, no decision (the gains commute).
        GameState s = BaseP17(6);
        PutP17(s, "Ivory Tower", 20);
        PutP17(s, "Venser's Journal", 21);
        DothProbeScope probe;
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 20 + 2 + 6);
        CHECK(cur.ord == 0);
        CHECK(probe.Read().n == 0);
    }
    {
        // An opponent's Tower never triggers in our upkeep.
        GameState s = BaseP17(7);
        PutP17(s, "Ivory Tower", 20, 1);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 20);
        CHECK(s.players[1].life == 20);
    }
}

TEST_CASE("P17 Land Tax: the intervening if; the maximal pick; the decline searches nothing and keeps the order")
{
    auto board = [](int their_lands)
    {
        GameState s = BaseP17(3);
        s.players[0].library = Library{};   // Library has no clear()
        for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(PhP17("Plains", 900 + k)); }
        for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(PhP17("Swamp", 910 + k)); }
        PutP17(s, "Land Tax", 20);
        PutP17(s, "Swamp", 700);
        for (int k = 0; k < their_lands; ++k) { PutP17(s, "Plains", 720 + k, 1); }
        return s;
    };
    {
        // Equal land counts: the condition fails -- nothing, no decision.
        GameState s = board(1);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].hand.size() == 3);
        CHECK(cur.ord == 0);
    }
    const GameState b = board(3);
    LandSearchSpec spec;
    spec.count = 3; spec.basic_only = true; spec.to_hand = 3; spec.optional = true;
    const int n = static_cast<int>(LandSearchPicksMemo(b, 0, spec).size());
    REQUIRE(n >= 1);
    {
        // The menu: every maximal pick, then the decline (learned by the probe).
        GameState s = b;
        DothProbeScope probe;
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(probe.Read().n == 1);
        CHECK(probe.Read().SizeAt(0) == n + 1);
        CHECK(cur.ord == 1);
        // Unpinned = entry 0, the provider's first pick: three basics to hand.
        CHECK(s.players[0].hand.size() == 6);
        CHECK(s.players[0].library.size() == 7);
    }
    {
        GameState s = b;
        DothUpkeepCursor cur = CursorP17({ n });   // the decline
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].hand.size() == 3);
        REQUIRE(s.players[0].library.size() == b.players[0].library.size());
        for (std::size_t i = 0; i < s.players[0].library.size(); ++i)
        { CHECK(s.players[0].library[i].m_number == b.players[0].library[i].m_number); }
    }
}

TEST_CASE("P17 The One Ring: burden counter then that many draws; the upkeep loss after the gains")
{
    {
        GameState s = BaseP17(0);
        const int ring = PutP17(s, "The One Ring", 30).card.m_number;
        for (int k = 1; k <= 3; ++k)
        {
            const std::size_t hand0 = s.players[0].hand.size();
            for (Permanent& p : s.battlefield) { if (p.card.m_number == ring) { p.tapped = false; } }   // untapped again
            ApplyPermAbility(s, 0, ring, PermAbilityMode::TapDraw);
            CHECK(FindP17(s, ring)->charge_counters == k);
            CHECK(s.players[0].hand.size() == hand0 + static_cast<std::size_t>(k));
        }
    }
    {
        // Life 1, two burden counters, Tower gaining 3: the gain resolves first -- we survive at 2.
        GameState s = BaseP17(7);
        s.players[0].life = 1;
        PutP17(s, "The One Ring", 30).charge_counters = 2;
        PutP17(s, "Ivory Tower", 20);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 2);
        CHECK(cur.ord == 0);
    }
    {
        // No burden counter: no loss.
        GameState s = BaseP17(0);
        PutP17(s, "The One Ring", 30);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].life == 20);
    }
}

TEST_CASE("P17 Well of Lost Dreams: X in cap..0 (cap = min(gained, payable, library)), one ordinal; no mana, no ordinal")
{
    auto board = []
    {
        GameState s = BaseP17(7);
        PutP17(s, "Ivory Tower", 20);
        PutP17(s, "Well of Lost Dreams", 21);
        PutP17(s, "Swamp", 700);
        PutP17(s, "Swamp", 701);
        return s;
    };
    {
        GameState s = board();
        DothProbeScope probe;
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(probe.Read().n == 1);
        CHECK(probe.Read().SizeAt(0) == 3);   // X = 2, 1, 0
    }
    for (int r = 0; r < 3; ++r)
    {
        GameState s = board();
        DothUpkeepCursor cur = CursorP17({ r });
        PerformP17UpkeepTriggers(s, cur);
        const int x = 2 - r;
        CHECK(s.players[0].life == 23);
        CHECK(s.players[0].hand.size() == static_cast<std::size_t>(7 + x));
        CHECK(s.players[0].library.size() == static_cast<std::size_t>(10 - x));
        CHECK(TappedP17(s) == x);
        CHECK(cur.ord == 1);
    }
    {
        // No mana: X = 0 is the only option -- no decision.
        GameState s = BaseP17(7);
        PutP17(s, "Ivory Tower", 20);
        PutP17(s, "Well of Lost Dreams", 21);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(cur.ord == 0);
        CHECK(s.players[0].hand.size() == 7);
    }
}

TEST_CASE("P17 no-greedy: a Well X menu past 128 entries is decided in digits, so every X is reachable")
{
    CHECK(WellXDigits(1) == 1);
    CHECK(WellXDigits(kWellXDigitWidth) == 1);       // every real menu: one ordinal, byte-identical
    CHECK(WellXDigits(kWellXDigitWidth + 1) == 2);
    // 130 untapped Swamps, a 140-card library, 200 life gained: cap = 130, the menu X = 130 .. 0 has 131 entries. One
    // ordinal (7-bit rank) used to clamp ranks 128..130 onto rank 127 (X = 3): X = 2, 1, 0 were unfindable.
    auto board = []
    {
        GameState s = BaseP17(7);
        PutP17(s, "Well of Lost Dreams", 21);
        for (int k = 0; k < 130; ++k) { PutP17(s, "Swamp", 2000 + k); }
        for (int k = 0; k < 130; ++k) { s.players[0].library.push_back(PhP17("Swamp", 3000 + k)); }
        return s;
    };
    {
        GameState s = board();
        DothProbeScope probe;
        DothUpkeepCursor cur;
        bool paid = false;
        P17ResolveWellTriggers(s, cur, 200, paid);
        CHECK(probe.Read().n == 2);
        CHECK(probe.Read().SizeAt(0) == 2);      // the high digit: block 0 (X 130..3) or block 1 (X 2..0)
        CHECK(probe.Read().SizeAt(1) == 128);    // the low digit inside block 0
        CHECK(cur.ord == 2);
    }
    struct Want { int hi, lo, x; };
    for (const Want w : { Want{ 0, 0, 130 }, Want{ 0, 127, 3 }, Want{ 1, 0, 2 }, Want{ 1, 2, 0 } })
    {
        GameState s = board();
        DothUpkeepCursor cur = CursorP17({ w.hi, w.lo });
        bool paid = false;
        P17ResolveWellTriggers(s, cur, 200, paid);
        CHECK(cur.ord == 2);
        CHECK(s.players[0].hand.size() == static_cast<std::size_t>(7 + w.x));
        CHECK(TappedP17(s) == w.x);
        CHECK(paid == (w.x > 0));
    }
}

TEST_CASE("P17 the order axis: searched only with a Well and 2+ kinds; each order reachable")
{
    // Land Tax + Ivory Tower + Well, no mana of ours (Well's X never a decision), the opponent on more lands.
    auto board = []
    {
        GameState s = BaseP17(7);
        s.players[0].library = Library{};   // Library has no clear()
        for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PhP17("Plains", 900 + k)); }
        PutP17(s, "Land Tax", 20);
        PutP17(s, "Ivory Tower", 21);
        PutP17(s, "Well of Lost Dreams", 22);
        for (int k = 0; k < 3; ++k) { PutP17(s, "Plains", 720 + k, 1); }
        return s;
    };
    {
        GameState s = board();
        DothProbeScope probe;
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        REQUIRE(probe.Read().n == 2);
        CHECK(probe.Read().SizeAt(0) == 2);   // which kind first: Land Tax, Tower
        CHECK(cur.ord == 2);                  // the order, then Land Tax's pick (the last kind takes no order ordinal)
    }
    {
        // Rank 0 (canonical): Land Tax first -- three Plains to hand, then the Tower reads 10 cards: +6.
        GameState s = board();
        DothUpkeepCursor cur = CursorP17({ 0, 0 });
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].hand.size() == 10);
        CHECK(s.players[0].life == 26);
    }
    {
        // Rank 1: the Tower first (+3 off 7 cards), then Land Tax.
        GameState s = board();
        DothUpkeepCursor cur = CursorP17({ 1, 0 });
        PerformP17UpkeepTriggers(s, cur);
        CHECK(s.players[0].hand.size() == 10);
        CHECK(s.players[0].life == 23);
    }
    {
        // One kind with a Well: no order ordinal.
        GameState s = BaseP17(7);
        PutP17(s, "Ivory Tower", 20);
        PutP17(s, "Ivory Tower", 21);
        PutP17(s, "Well of Lost Dreams", 22);
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(s, cur);
        CHECK(cur.ord == 0);
        CHECK(s.players[0].life == 26);
    }
}

TEST_CASE("P17 Paradox Haze: the additional step re-runs the set and continues the ordinal stream")
{
    GameState s = BaseP17(7);
    PutP17(s, "Ivory Tower", 20);
    PutP17(s, "Well of Lost Dreams", 21);
    for (int k = 0; k < 4; ++k) { PutP17(s, "Swamp", 700 + k); }
    PutP17(s, "Paradox Haze", 800).chosen_player = 0;
    REQUIRE(ExtraUpkeepStepsFor(s, 0) == 1);
    // Step 1: gain 3, X menu 3..0, rank 3 = X 0. Step 2: gain 3, rank 0 = X 3.
    DothUpkeepCursor cur = CursorP17({ 3, 0 });
    PerformP17UpkeepTriggers(s, cur);
    CHECK(cur.ord == 1);
    CHECK(s.players[0].hand.size() == 7);
    PerformP17AdditionalUpkeepSteps(s, ExtraUpkeepStepsFor(s, 0), cur);
    CHECK(cur.ord == 2);
    CHECK(s.players[0].life == 26);
    CHECK(s.players[0].hand.size() == 10);
    CHECK(TappedP17(s) == 3);
}

TEST_CASE("P17 Paradox Haze: the rollout's and the executor's upkeep agree (two steps, two gains)")
{
    // End of turn 3: Ivory Tower and a Paradox Haze on us, seven uncastable cards, no lands.
    GameState board = BaseP17(7);
    board.turn_number = 3;
    PutP17(board, "Ivory Tower", 20);
    PutP17(board, "Paradox Haze", 800).chosen_player = 0;
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(ro.players[0].life == 26);
    GameState ex = board;
    ex.turn_number = 4;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
    CHECK(ex.players[0].life == 26);
}

TEST_CASE("P17 the boundary fan crosses every ordinal, past the old four-ordinal cap")
{
    ArmP17 on(heurarm::DOTH_AXIS, 1);
    // Tower + Journal + Well, no mana: one order ordinal (2 wide) per upkeep step; four Hazes = five steps = 32 lines.
    GameState board = BaseP17(7);
    board.turn_number = 3;
    PutP17(board, "Ivory Tower", 20);
    PutP17(board, "Venser's Journal", 21);
    PutP17(board, "Well of Lost Dreams", 22);
    for (int k = 0; k < 4; ++k) { PutP17(board, "Paradox Haze", 800 + k).chosen_player = 0; }
    REQUIRE(UpkeepSacTutorsOnBattlefield(board) >= 5);
    const std::vector<int> pins = TurnSolver::DothBoundaryPinsForTest(board);
    CHECK(pins.size() == 32);
    for (int pin : pins)
    {
        REQUIRE(pin >= 0);
        CHECK(DothPinCover(pin) == kDothPinMaxOrd);
    }
    // One Haze: two ordinals, four lines.
    GameState one = BaseP17(7);
    one.turn_number = 3;
    PutP17(one, "Ivory Tower", 20);
    PutP17(one, "Venser's Journal", 21);
    PutP17(one, "Well of Lost Dreams", 22);
    PutP17(one, "Paradox Haze", 800).chosen_player = 0;
    CHECK(TurnSolver::DothBoundaryPinsForTest(one).size() == 4);
}

namespace
{
// A definition-less X/X creature body (P2's test shape).
Permanent& BodyP17(GameState& s, int controller, int pw, int number)
{
    Card c;
    c.m_name = std::to_string(pw) + "/" + std::to_string(pw) + " Creature";
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
}   // namespace

TEST_CASE("P17 Porphyry Nodes (P2's destroy, wired here): the upkeep destroys the least power; a tie is one ordinal")
{
    GameState s = BaseP17(0);
    PutP17(s, "Porphyry Nodes", 20);
    BodyP17(s, 0, 3, 201);
    BodyP17(s, 1, 1, 100201);
    BodyP17(s, 1, 2, 100202);
    CHECK(P17UpkeepDecisionBound(s) == 1);
    {
        GameState a = s;
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(a, cur);
        CHECK(FindP17(a, 100201) == nullptr);
        CHECK(FindP17(a, 100202) != nullptr);
        CHECK(FindP17(a, 201) != nullptr);
        CHECK(cur.ord == 0);   // one class: no decision
    }
    BodyP17(s, 0, 1, 202);    // ours, also power 1: a second tied class
    const std::vector<int> reps = LeastPowerDestroyClasses(s);
    REQUIRE(reps.size() == 2);
    {
        GameState a = s;
        DothProbeScope probe;
        DothUpkeepCursor cur;
        PerformP17UpkeepTriggers(a, cur);
        CHECK(probe.Read().n == 1);
        CHECK(probe.Read().SizeAt(0) == 2);
    }
    for (int r = 0; r < 2; ++r)
    {
        GameState a = s;
        DothUpkeepCursor cur = CursorP17({ r });
        PerformP17UpkeepTriggers(a, cur);
        CHECK(FindP17(a, reps[static_cast<std::size_t>(r)]) == nullptr);
        CHECK(FindP17(a, reps[static_cast<std::size_t>(1 - r)]) != nullptr);
        CHECK(cur.ord == 1);
    }
}

// ---- No-greedy closure (2026-12-25): the Defense of the Heart put menu has no 128-entry cut ---------------------------
TEST_CASE("P17 no-greedy: a Defense of the Heart put menu past 128 entries is decided in digits, every list reachable")
{
    // Twelve distinct creature names, one copy each: the default menu is the provider's pick, the empty list, 12 single
    // lists and 12 x 11 ordered pairs = 146 entries. SacTutorPutOptions used to stop at 128 and DothUpkeepPutList read
    // one 7-bit ordinal: the last 18 lists were unfindable at any budget.
    const char* names[12] = { "Diregraf Ghoul", "Undead Warchief", "Gray Merchant of Asphodel", "Lord of the Undead",
                              "Death Baron", "Dread Wanderer", "Cemetery Reaper", "Fleshbag Marauder",
                              "Merfolk Sovereign", "Silvergill Douser", "Tidal Warrior", "Seahunter" };
    auto board = [&]
    {
        GameState s = BaseP17(0);
        s.players[0].library = Library{};
        for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(PhP17(names[k], 3000 + k)); }
        PutP17(s, "Defense of the Heart", 20);
        for (int k = 0; k < 3; ++k) { PutP17(s, "Diregraf Ghoul", 100100 + k, 1); }   // the opponent's three creatures
        return s;
    };
    const GameState s0 = board();
    const std::vector<std::vector<std::string>> menu
        = ResolveProvider(s0).SacTutorPutOptions(s0, 0, DefP17("Defense of the Heart").params, 2);
    REQUIRE(menu.size() > static_cast<std::size_t>(kWellXDigitWidth));
    CHECK(UpkeepSacTutorsOnBattlefield(s0) >= 2);        // the fan's liveness bound counts both digits
    {
        GameState t = board();
        DothProbeScope probe;
        PerformUpkeepSacTutor(t);
        CHECK(probe.Read().n == 2);
        CHECK(probe.Read().SizeAt(0) == 2);              // the high digit: block 0 (ranks 0..127) or block 1
        CHECK(probe.Read().SizeAt(1) == kWellXDigitWidth);
    }
    // The menu past rank 0 is ORDERED by the provider's drain score, best first (SacTutorPutOptions' stable_sort), so
    // the empty list (score 0; every library creature here has power >= 1) is the LAST entry, not the second. Every
    // rank R is pinned in two digits: R / 128 then R % 128. The LAST list (the empty one: nothing enters) and the last
    // NON-EMPTY list (each named creature enters once) -- both past the old 128-entry cut.
    auto pin_rank = [&](GameState& t, int rank)
    {
        const int r[4] = { rank / kWellXDigitWidth, rank % kWellXDigitWidth, 0, 0 };
        t.scripted_doth_put = DothPinPack(2, r);
    };
    auto own_creatures = [](const GameState& t)
    {
        int n = 0;
        for (const Permanent& p : t.battlefield) { if (p.controller_index == 0 && p.card.IsCreature()) { ++n; } }
        return n;
    };
    {
        GameState t = board();
        pin_rank(t, static_cast<int>(menu.size()) - 1);
        PerformUpkeepSacTutor(t);
        CHECK(menu.back().empty());
        CHECK(own_creatures(t) == 0);
    }
    int last_listed = static_cast<int>(menu.size()) - 1;
    while (last_listed > 0 && menu[static_cast<std::size_t>(last_listed)].empty()) { --last_listed; }
    REQUIRE(last_listed >= kWellXDigitWidth);
    {
        GameState t = board();
        pin_rank(t, last_listed);
        PerformUpkeepSacTutor(t);
        const std::vector<std::string>& want = menu[static_cast<std::size_t>(last_listed)];
        REQUIRE_FALSE(want.empty());
        CHECK(own_creatures(t) == static_cast<int>(want.size()));
        for (const std::string& nm : want)
        {
            int on_bf = 0;
            for (const Permanent& p : t.battlefield)
            { if (p.controller_index == 0 && p.card.m_name.str() == nm) { ++on_bf; } }
            CHECK(on_bf == 1);
        }
    }
    // A menu of 128 or fewer entries stays ONE ordinal (byte-identical): eleven names -> 2 + 121 = 123 entries.
    {
        GameState t = board();
        t.players[0].library = Library{};
        for (int k = 0; k < 11; ++k) { t.players[0].library.push_back(PhP17(names[k], 3000 + k)); }
        DothProbeScope probe;
        PerformUpkeepSacTutor(t);
        CHECK(probe.Read().n == 1);
    }
}
