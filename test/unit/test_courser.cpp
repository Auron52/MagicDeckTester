// Unit tests for Courser of Kruphix's two static clauses (2026-10-15): "Play with the top card of your
// library revealed" and "You may play lands from the top of your library" -- the library TOP as a
// second SOURCE for the turn's land drop (Plan::land_from_top). Design:
// logs/landfall_drafts/_courser_design.md; contract: docs/design/landfall-trigger-infrastructure.md.
//
// What is guarded, and why each failure would be SILENT:
//  1. THE SHARED PREDICATES (TopLandPlayStaticSource / PlayableTopLandNumber / LibraryTopVisible):
//     one definition both worlds read. A top that is not a land, a Courser that is not OURS, an
//     empty library and a cleared deck constant must all read "no top land".
//  2. THE SHARED BODY (PlayLandFromLibraryTop): the top card leaves the LIBRARY (not the hand), it is
//     the turn's land drop (not an extra one), it is not a draw, and the landfall dispatch fires
//     (Courser's own lifegain) -- exactly as for a hand land.
//  3. NEVER A SUBSTITUTE: PlayLandByName / the executor refuse a top play whose top is not that land,
//     instead of quietly playing a hand copy (the auras-gi20 divergence class).
//  4. BRANCHED, NEVER FOLDED: with a Forest in hand AND a Forest on top, the enumeration offers BOTH
//     (a top play keeps the hand copy and advances the library); applying the top plan leaves the hand
//     Forest in hand.
//  5. THE GREEDY SITES (GreedyLandChoice -- d0 runner, beyond-horizon playout): the top is a candidate
//     in the same passes and wins a same-pass tie (provider default), and with no playable top the
//     pick is the hand ranker's, unchanged.
//  6. THE BREAKPOINT PREDICATE (TopLandNewlyPlayable): a NEW playable top with the drop open and not
//     reserved -- and nothing else.
//  7. COMPOSITION with the landfall land-after-casts axis: "cast Rampaging Baloths, THEN play the TOP
//     Forest" is enumerated and, applied, makes the Beast and plays the top card.
//  8. MAIN 2: a top that was already a playable land as main 1 began counts as "held".
#include <doctest/doctest.h>

#include "ai/LandPlay.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "mtg_test_seam.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsLoadedCk()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefCk(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState FreshCk()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}

int PutCk(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card              = DefCk(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Card CardCk(const std::string& name, int number)
{
    Card c = DefCk(name).card;
    c.m_number = number;
    return c;
}

// The library, top first.
void LibraryCk(GameState& s, const std::vector<std::pair<std::string, int>>& top_first)
{
    for (const auto& e : top_first) { s.players[0].library.push_back(CardCk(e.first, e.second)); }
}

int CountNamedCk(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { ++n; } }
    return n;
}

int HandCountCk(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

constexpr const char* kCourserCk = "Courser of Kruphix";

}   // namespace

TEST_CASE("Courser of Kruphix: both static clauses are params, and the body is a 2/4 for {1}{G}{G}")
{
    EnsureCardsLoadedCk();
    const CardDefinition& d = DefCk(kCourserCk);
    CHECK(d.params.library_top_revealed);
    CHECK(d.params.play_lands_from_library_top);
    CHECK(d.params.landfall_lifegain == 1);
    CHECK(d.card.m_power.value_or(-1) == 2);
    CHECK(d.card.m_toughness.value_or(-1) == 4);
    CHECK(d.card.m_mana_cost.ManaValue() == 3);
}

TEST_CASE("Library top predicates: a land on top under OUR Courser, and nothing else")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, "Forest", 10);
    LibraryCk(s, { { "Mountain", 7 }, { "Forest", 8 } });
    // No Courser: nothing is playable from the top, nothing is visible.
    CHECK(TopLandPlayStaticSource(s) == nullptr);
    CHECK(PlayableTopLandNumber(s) == 0);
    CHECK_FALSE(LibraryTopVisible(s));
    // An OPPONENT's Courser does nothing for us.
    PutCk(s, kCourserCk, 90, /*controller=*/1);
    CHECK(PlayableTopLandNumber(s) == 0);
    CHECK_FALSE(LibraryTopVisible(s));
    // Our Courser: the top Mountain is playable and visible.
    PutCk(s, kCourserCk, 3);
    CHECK(TopLandPlayStaticSource(s) != nullptr);
    CHECK(PlayableTopLandNumber(s) == 7);
    CHECK(LibraryTopVisible(s));
    // A non-land on top: visible, not playable.
    GameState t = s;
    t.players[0].library.DrawTop();
    t.players[0].library.DrawTop();
    t.players[0].library.push_back(CardCk("Lightning Bolt", 9));
    CHECK(PlayableTopLandNumber(t) == 0);
    CHECK(LibraryTopVisible(t));
    // The deck constant gates the walk: cleared, nothing is playable (a deck with no Courser).
    GameState u = s;
    u.deck_has_top_land_play = false;
    CHECK(PlayableTopLandNumber(u) == 0);
    // An empty library.
    GameState v = FreshCk();
    PutCk(v, kCourserCk, 3);
    CHECK(PlayableTopLandNumber(v) == 0);
}

TEST_CASE("PlayLandFromLibraryTop: the top leaves the LIBRARY as the turn's drop, fires landfall, is no draw")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, kCourserCk, 3);
    PutCk(s, "Forest", 10);
    s.players[0].hand.push_back(CardCk("Forest", 20));
    LibraryCk(s, { { "Mountain", 7 }, { "Forest", 8 } });
    const std::size_t lib_before = s.players[0].library.size();
    LandPlayOptions o;
    REQUIRE(PlayLandFromLibraryTop(s, DefCk("Mountain"), o));
    CHECK(s.players[0].library.size() == lib_before - 1);
    CHECK(s.players[0].library.front().m_number == 8);         // the next card is the new top
    CHECK(HandCountCk(s, "Forest") == 1);                        // the hand is untouched
    CHECK(s.players[0].lands_played_this_turn == 1);             // it IS the land drop
    CHECK(s.players[0].cards_drawn_this_turn == 0);              // and it is NOT a draw
    CHECK(s.players[0].life == 21);                              // Courser's own landfall lifegain
    bool on_bf = false;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == 7) { on_bf = true; } }
    CHECK(on_bf);
}

TEST_CASE("Top-land play never substitutes a hand copy: a top that is not that land plays NOTHING")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, kCourserCk, 3);
    PutCk(s, "Forest", 10);
    s.players[0].hand.push_back(CardCk("Forest", 20));
    LibraryCk(s, { { "Mountain", 7 } });
    // Ask the rollout's applier (through a top-sourced plan) for a top FOREST: the top is a Mountain.
    TurnSolver::Plan p;
    p.land_decided  = true;
    p.land_to_play  = "Forest";
    p.land_from_top = true;
    GameState t = s;
    TurnSolver::ApplyPlan(t, p, true);
    CHECK(t.players[0].lands_played_this_turn == 0);   // refused...
    CHECK(HandCountCk(t, "Forest") == 1);              // ...and the hand Forest was NOT played instead
    CHECK(t.players[0].library.size() == 1);
    // The same plan naming the Mountain plays it from the top.
    p.land_to_play = "Mountain";
    GameState u = s;
    TurnSolver::ApplyPlan(u, p, true);
    CHECK(u.players[0].lands_played_this_turn == 1);
    CHECK(u.players[0].library.empty());
    CHECK(HandCountCk(u, "Forest") == 1);
}

TEST_CASE("Enumeration: a top Forest and a hand Forest are BOTH offered -- branched, never folded")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, kCourserCk, 3);
    for (int i = 0; i < 3; ++i) { PutCk(s, "Forest", 10 + i); }
    s.players[0].hand.push_back(CardCk("Forest", 20));
    LibraryCk(s, { { "Forest", 7 }, { "Mountain", 8 } });
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* top_plan = nullptr;
    bool hand_plan = false;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.land_to_play != "Forest") { continue; }
        if (p.land_from_top) { if (top_plan == nullptr) { top_plan = &p; } }
        else                 { hand_plan = true; }
    }
    CHECK(hand_plan);
    REQUIRE(top_plan != nullptr);
    GameState t = s;
    TurnSolver::ApplyPlan(t, *top_plan, true);
    CHECK(HandCountCk(t, "Forest") == 1);                        // the hand copy is kept
    CHECK(t.players[0].library.front().m_number == 8);           // the top Forest was played
    CHECK(CountNamedCk(t, "Forest") == 4);
}

TEST_CASE("Enumeration: no Courser -> no top-sourced plan (every other deck is unchanged)")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    for (int i = 0; i < 3; ++i) { PutCk(s, "Forest", 10 + i); }
    s.players[0].hand.push_back(CardCk("Forest", 20));
    LibraryCk(s, { { "Forest", 7 } });
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { CHECK_FALSE(p.land_from_top); }
}

TEST_CASE("GreedyLandChoice: the top is a candidate in the same passes and wins a same-pass tie")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, kCourserCk, 3);
    PutCk(s, "Forest", 10);
    s.players[0].hand.push_back(CardCk("Forest", 20));
    LibraryCk(s, { { "Forest", 7 } });
    const GreedyLandPick gp = GreedyLandChoice(s);
    CHECK(gp.from_top);                                          // same pass, provider default: top first
    // With no playable top the pick is exactly the hand ranker's.
    GameState t = s;
    t.players[0].library.DrawTop();
    t.players[0].library.push_back(CardCk("Lightning Bolt", 9));
    const GreedyLandPick hp = GreedyLandChoice(t);
    CHECK_FALSE(hp.from_top);
    CHECK(hp.hand_index == GreedyLandChoiceIndex(t));
    // A better PASS beats the tie rule: an untapped hand land over a tapped top land.
    GameState u = FreshCk();
    PutCk(u, kCourserCk, 3);
    PutCk(u, "Forest", 10);
    u.players[0].hand.push_back(CardCk("Forest", 20));
    LibraryCk(u, { { "Gruul Turf", 7 } });                      // enters tapped
    const GreedyLandPick up = GreedyLandChoice(u);
    CHECK_FALSE(up.from_top);
    CHECK(up.hand_index == 0);
}

TEST_CASE("TopLandNewlyPlayable: a NEW playable top with the drop open and not reserved")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, "Forest", 10);
    LibraryCk(s, { { "Mountain", 7 } });
    const int before = PlayableTopLandNumber(s);                 // no Courser: 0
    CHECK(before == 0);
    PutCk(s, kCourserCk, 3);                                     // Courser enters
    CHECK(TurnSolver::TopLandNewlyPlayable(before, s, false));   // the top Mountain is new
    CHECK_FALSE(TurnSolver::TopLandNewlyPlayable(7, s, false));  // ...but not if it was already the top
    CHECK_FALSE(TurnSolver::TopLandNewlyPlayable(before, s, true));   // a reserved drop
    GameState t = s;
    t.players[0].lands_played_this_turn = 1;                     // the drop is used
    CHECK_FALSE(TurnSolver::TopLandNewlyPlayable(before, t, false));
    GameState u = s;
    u.deck_has_top_land_play = false;                            // the deck constant
    CHECK_FALSE(TurnSolver::TopLandNewlyPlayable(before, u, false));
}

TEST_CASE("Composition: 'cast Rampaging Baloths, THEN play the TOP Forest' is enumerated and makes the Beast")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, kCourserCk, 3);
    for (int i = 0; i < 6; ++i) { PutCk(s, "Forest", 10 + i); }
    s.players[0].hand.push_back(CardCk("Rampaging Baloths", 1));
    LibraryCk(s, { { "Forest", 7 }, { "Mountain", 8 } });
    const TurnSolver::Plan* after_top = nullptr;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        bool baloths = false;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Rampaging Baloths") { baloths = true; } }
        if (baloths && p.land_slot == TurnSolver::kLandSlotAfterCasts && p.land_from_top && p.land_to_play == "Forest")
        { after_top = &p; break; }
    }
    REQUIRE(after_top != nullptr);
    GameState t = s;
    TurnSolver::ApplyPlan(t, *after_top, true);
    CHECK(CountNamedCk(t, "4/4 Beast Token") == 1);              // the top land entered after Baloths
    CHECK(t.players[0].library.front().m_number == 8);           // and it came off the top
    CHECK(t.players[0].lands_played_this_turn == 1);
}

TEST_CASE("Main 2: a top that was already a playable land as main 1 began is 'held'")
{
    EnsureCardsLoadedCk();
    GameState s = FreshCk();
    PutCk(s, kCourserCk, 3);
    PutCk(s, "Forest", 10);
    LibraryCk(s, { { "Mountain", 7 } });
    s.StampMain1Hand(PlayableTopLandNumber(s));
    CHECK(s.HeldSinceMain1(s.players[0].library.front()));
    GameState t = s;
    t.StampMain1Hand(0);                                         // no playable top at main 1
    CHECK_FALSE(t.HeldSinceMain1(t.players[0].library.front()));
}


// The full card intentionally remains absent from cards.json until the casting
// host emits/transports every spell variant. This fixture exercises its shared
// static permission foundation, never pretends a helper is an executed cast.
namespace
{
constexpr const char* kMultiversePermissionFixture = "Multiverse permission fixture";
Card MultiversePermissionCard(int number)
{
    EnsureCardsLoadedCk();
    static const bool registered = []
    {
        const CardDefinition base = DefCk("Defense of the Heart");
        CardDatabase::Instance().Register(kMultiversePermissionFixture, [base]
        {
            CardDefinition d = base;
            d.card.m_name = kMultiversePermissionFixture;
            d.card.RehashName();
            d.params = CardParams{};
            d.params.library_top_look = true;
            d.params.play_lands_from_library_top = true;
            d.params.free_hand_or_top_cast_once_own_turn = true;
            return d;
        });
        return true;
    }();
    REQUIRE(registered);
    Card c = CardDatabase::Instance().Lookup(kMultiversePermissionFixture)->card;
    c.m_number = number;
    return c;
}
GameState MultiversePermissionBoard()
{
    GameState s = FreshCk();
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    Permanent p;
    p.card = MultiversePermissionCard(70);
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    LibraryCk(s, {{"Forest", 40}, {"Island", 41}, {"Mountain", 42}});
    return s;
}
}

TEST_CASE("Multiverse permission: private top look is known to its controller without a public reveal")
{
    GameState s = MultiversePermissionBoard();
    CHECK(LibraryTopLookable(s));
    CHECK_FALSE(LibraryTopVisible(s));
    CHECK(s.players[0].library.KnownTopMask() == 0u);
    NoteVisibleLibraryTop(s);
    CHECK((s.players[0].library.KnownTopMask() & 1u) != 0u);
    CHECK(s.players[0].hand.empty());
    CHECK(s.players[0].cards_drawn_this_turn == 0);
    GameState actual = MultiversePermissionBoard();
    int unknown_draws = 0;
    {
        Library::UnknownDrawScope watch(actual.players[0].library, unknown_draws);
        REQUIRE(AttemptDrawIntoHand(actual, 0, HandEntryReason::Draw).drew);
    }
    CHECK(unknown_draws == 0); // continuously lookable is known without a placed-card mask

    s.battlefield[0].controller_index = 1;
    CHECK_FALSE(LibraryTopLookable(s));
    CHECK(PlayableTopLandNumber(s) == 0);
    s.phased_out_permanents = s.battlefield;
    s.battlefield.clear();
    s.phased_out_permanents[0].controller_index = 0;
    CHECK_FALSE(LibraryTopLookable(s));
}

TEST_CASE("Multiverse permission: every physical source remains selectable and carries its own use through control changes")
{
    GameState s = MultiversePermissionBoard();
    Permanent second = s.battlefield[0];
    second.card.m_number = 71;
    s.battlefield.push_back(second);
    const std::vector<int> both{70, 71};
    CHECK(FreeHandOrTopCastSourceNumbers(s) == both);
    s.battlefield[0].multiverse_free_cast_used = true; // model a successfully completed cast, not a payment API
    CHECK(FreeHandOrTopCastSourceNumbers(s) == std::vector<int>{71});
    s.battlefield[0].controller_index = 1;
    s.battlefield[0].controller_index = 0;
    CHECK(FreeHandOrTopCastSourceIndex(s, 70) == -1);
    s.battlefield[1].pay_sac_eaten = true;
    CHECK(FreeHandOrTopCastSourceNumbers(s).empty());
    s.battlefield[1].pay_sac_eaten = false;
    s.battlefield[1].controller_index = 1;
    CHECK(FreeHandOrTopCastSourceNumbers(s).empty());
    s.active_player_index = 1; // now that controller's turn: still one unused physical source
    CHECK(FreeHandOrTopCastSourceNumbers(s) == std::vector<int>{71});

    // Copying a state retains the used flag; a real zone transition constructs a
    // fresh Permanent, whose default is unused even for the same physical Card.
    const GameState copy = s;
    CHECK(static_cast<bool>(copy.battlefield[0].multiverse_free_cast_used));
    Permanent reentered;
    reentered.card = s.battlefield[0].card;
    CHECK_FALSE(static_cast<bool>(reentered.multiverse_free_cast_used));
}

TEST_CASE("Multiverse permission: used state separates exact search keys, physical removal choices and dominance")
{
    GameState available = MultiversePermissionBoard();
    GameState used = available;
    used.battlefield[0].multiverse_free_cast_used = true;
    CHECK(available.battlefield[0] != used.battlefield[0]);
    CHECK(TurnSolver::DedupKeyOf(available) != TurnSolver::DedupKeyOf(used));
    CHECK(TurnSolver::MidTurnStateKeyOf(available) != TurnSolver::MidTurnStateKeyOf(used));
    CHECK(RemovalSelfTargetFoldKey(available, available.battlefield[0])
        != RemovalSelfTargetFoldKey(used, used.battlefield[0]));
    std::uint64_t fold = 0;
    CHECK_FALSE(LandfallTargetFoldKey(used, used.battlefield[0], fold));
    available.phase = used.phase = Phase::Beginning;
    available.step = used.step = Step::Untap;
    const auto a = dominance::Build(available, DefaultProvider());
    const auto b = dominance::Build(used, DefaultProvider());
    REQUIRE(a.comparable);
    REQUIRE(b.comparable);
    REQUIRE(a.ours.size() == 1);
    REQUIRE(b.ours.size() == 1);
    CHECK(a.ours[0].match != b.ours[0].match);
    CHECK_FALSE(dominance::Covers(a, b));
    CHECK_FALSE(dominance::Covers(b, a));

    available.phased_out_permanents = available.battlefield;
    used.phased_out_permanents = used.battlefield;
    available.battlefield.clear();
    used.battlefield.clear();
    CHECK(TurnSolver::DedupKeyOf(available) != TurnSolver::DedupKeyOf(used));
    CHECK(dominance::Build(available, DefaultProvider()).exact
        != dominance::Build(used, DefaultProvider()).exact);
}

TEST_CASE("Multiverse permission: private top lands use the ordinary searched and executor land drop")
{
    GameState base = MultiversePermissionBoard();
    base.players[0].hand.push_back(CardCk("Forest", 43));
    const auto plans = TurnSolver::EnumerateMainPlans(base, true);
    auto top = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return p.land_from_top && p.land_to_play == "Forest" && p.actions.empty(); });
    REQUIRE(top != plans.end());
    GameState roll = base;
    TurnSolver::ApplyPlan(roll, *top, true);
    CHECK(roll.players[0].lands_played_this_turn == 1);
    CHECK(roll.players[0].hand.size() == 1u);
    CHECK(roll.players[0].hand[0].m_number == 43);
    CHECK(roll.players[0].library.front().m_number == 41);
    CHECK(roll.players[0].cards_drawn_this_turn == 0);
    CHECK(roll.players[0].life == 20);
    CHECK_FALSE(static_cast<bool>(roll.battlefield[0].multiverse_free_cast_used));

    // With no hand land the real executor must use exactly the same private top.
    GameState exec = base;
    exec.players[0].hand.clear();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    REQUIRE(MtgTestSeam::TryPlayLand(ai, exec));
    CHECK(exec.players[0].lands_played_this_turn == 1);
    CHECK(exec.players[0].library.front().m_number == 41);
    CHECK(exec.players[0].cards_drawn_this_turn == 0);
    CHECK_FALSE(static_cast<bool>(exec.battlefield[0].multiverse_free_cast_used));
    CHECK_FALSE(MtgTestSeam::TryPlayLand(ai, exec));
}

TEST_CASE("Multiverse permission: both turn hosts reset all physical and phased-out objects")
{
    GameState base = MultiversePermissionBoard();
    base.battlefield[0].multiverse_free_cast_used = true;
    Permanent opponent = base.battlefield[0];
    opponent.card.m_number = 71;
    opponent.controller_index = 1;
    base.battlefield.push_back(opponent);
    Permanent phased = base.battlefield[0];
    phased.card.m_number = 72;
    base.phased_out_permanents.push_back(phased);
    for (int i = 0; i < 12; ++i)
    {
        base.players[0].library.push_back(CardCk("Island", 100 + i));
        base.players[1].library.push_back(CardCk("Island", 200 + i));
    }
    base.phase = Phase::Ending;
    base.step = Step::End;
    GameState roll = base;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    GameState exec = base;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(ai);
    MtgTestSeam::GeUntapStep(ge, exec);
    for (const GameState* s : {&roll, &exec})
    {
        for (const Permanent& p : s->battlefield) { CHECK_FALSE(static_cast<bool>(p.multiverse_free_cast_used)); }
        for (const Permanent& p : s->phased_out_permanents) { CHECK_FALSE(static_cast<bool>(p.multiverse_free_cast_used)); }
    }
}

namespace
{
constexpr const char* kPaidTopFixture = "Paid top spell permission fixture";
Card PaidTopPermissionCard(int number)
{
    EnsureCardsLoadedCk();
    static const bool registered = []
    {
        const CardDefinition base = DefCk("Defense of the Heart");
        CardDatabase::Instance().Register(kPaidTopFixture, [base]
        {
            CardDefinition d = base;
            d.card.m_name = kPaidTopFixture;
            d.card.RehashName();
            d.params = CardParams{};
            d.params.library_top_look = true;
            d.params.cast_spells_from_library_top = true;
            return d;
        });
        return true;
    }();
    REQUIRE(registered);
    Card c = CardDatabase::Instance().Lookup(kPaidTopFixture)->card;
    c.m_number = number;
    return c;
}
GameState PaidTopBoard()
{
    GameState s = FreshCk();
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    Permanent p;
    p.card = PaidTopPermissionCard(70);
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    // Avoid mana-source policy influencing a variant-transport test.
    s.floating_mana.white = 12;
    s.floating_mana.blue = 12;
    s.floating_mana.black = 12;
    s.floating_mana.red = 12;
    s.floating_mana.green = 12;
    s.floating_mana.colorless = 12;
    return s;
}
std::vector<Action> PaidTopActions(const GameState& s, const std::string& name, bool top)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name == name && a.cast_from_top == top) { out.push_back(a); } }
    return out;
}
void PaidTopResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
GameState PaidTopExecute(GameState s, const TurnSolver::Plan& p)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    eng.TakeTurn(s, true, PaidTopResolveAll);
    return s;
}
}

TEST_CASE("Paid top source: X, multikicker and entwine use the ordinary full variant emitter")
{
    for (const std::string name : {"Walking Ballista", "Joraga Warcaller", "Tooth and Nail"})
    {
        INFO(name);
        GameState hand = PaidTopBoard();
        hand.players[0].hand.push_back(CardCk(name, 40));
        LibraryCk(hand, {{"Forest", 41}});
        GameState top = PaidTopBoard();
        LibraryCk(top, {{name, 40}, {"Forest", 41}});
        const auto h = PaidTopActions(hand, name, false);
        const auto t = PaidTopActions(top, name, true);
        REQUIRE_FALSE(h.empty());
        REQUIRE(h.size() == t.size());
        for (std::size_t i = 0; i < h.size(); ++i)
        {
            CHECK(t[i].cast_card_number == 40);
            CHECK(t[i].hand_index == -1);
            CHECK(CastRiders::Of(t[i]).cast_card_number == 40);
            Action normalized = t[i];
            normalized.cast_from_top = false;
            normalized.cast_card_number = 0;
            normalized.hand_index = h[i].hand_index;
            CHECK(normalized == h[i]);
        }
        CHECK(top.players[0].hand.empty());
        CHECK(top.players[0].library.front().m_number == 40);
        CHECK(top.players[0].cards_drawn_this_turn == 0);
    }
}

TEST_CASE("Paid top source: splice counts all revealable hand copies instead of excluding a nonexistent hand base")
{
    GameState s = PaidTopBoard();
    s.players[0].hand.push_back(CardCk("Desperate Ritual", 50));
    LibraryCk(s, {{"Desperate Ritual", 40}, {"Forest", 41}});
    const auto top = PaidTopActions(s, "Desperate Ritual", true);
    REQUIRE_FALSE(top.empty());
    bool bare = false, splice = false;
    for (const Action& a : top) { bare |= a.splice_count == 0; splice |= a.splice_count == 1; }
    CHECK(bare);
    CHECK(splice);
}

TEST_CASE("Paid top source: both worlds cast the exact top and retain a same-name hand copy")
{
    GameState s = PaidTopBoard();
    s.players[0].hand.push_back(CardCk("Lightning Bolt", 50));
    LibraryCk(s, {{"Lightning Bolt", 40}, {"Forest", 41}});
    const auto top = PaidTopActions(s, "Lightning Bolt", true);
    REQUIRE_FALSE(top.empty());
    TurnSolver::Plan p;
    p.actions.push_back(top.front());
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, p, true);
    const GameState exec = PaidTopExecute(s, p);
    for (const GameState* g : {static_cast<const GameState*>(&roll), &exec})
    {
        REQUIRE(g->players[0].library.size() == 1u);
        CHECK(g->players[0].library.front().m_number == 41);
        REQUIRE(g->players[0].hand.size() == 1u);
        CHECK(g->players[0].hand.front().m_number == 50);
        CHECK(g->players[0].cards_drawn_this_turn == 0);
        CHECK(g->spells_cast_this_turn == s.spells_cast_this_turn + 1);
        CHECK_FALSE(static_cast<bool>(g->battlefield[0].multiverse_free_cast_used));
    }

    // Replacing the visible top with another physical copy of the same name
    // invalidates this action. Neither world may silently substitute that copy.
    GameState stale = s;
    stale.players[0].library.front().m_number = 42;
    GameState stale_roll = stale;
    TurnSolver::ApplyPlan(stale_roll, p, true);
    const GameState stale_exec = PaidTopExecute(stale, p);
    for (const GameState* g : {static_cast<const GameState*>(&stale_roll), &stale_exec})
    {
        CHECK(g->players[0].library.front().m_number == 42);
        CHECK(g->players[0].hand.front().m_number == 50);
        CHECK(g->spells_cast_this_turn == stale.spells_cast_this_turn);
    }
}

TEST_CASE("Paid top source: physical new-option snapshots and permission ownership remain exact")
{
    GameState s = PaidTopBoard();
    LibraryCk(s, {{"Lightning Bolt", 40}, {"Forest", 41}});
    CHECK(PlayableTopSpellNumber(s) == 40);
    CHECK(TopSpellNewlyPlayable(0, s));
    CHECK_FALSE(TopSpellNewlyPlayable(40, s));
    s.players[0].library.front().m_number = 42;
    CHECK(TopSpellNewlyPlayable(40, s));
    s.battlefield[0].controller_index = 1;
    CHECK_FALSE(HasTopSpellCastPermission(s));
    CHECK(PlayableTopSpellNumber(s) == 0);
    CHECK_FALSE(TopSpellNewlyPlayable(40, s));
    s.battlefield[0].controller_index = 0;
    s.battlefield[0].pay_sac_eaten = true;
    CHECK(PlayableTopSpellNumber(s) == 0);
    s.battlefield[0].pay_sac_eaten = false;
    s.players[0].library.DrawTop();
    CHECK(PlayableTopSpellNumber(s) == 0); // a land is never a spell
    CHECK(HasTopSpellCastPermission(s)); // but playing it can expose a spell later
}

TEST_CASE("Paid top source: hand-only free-cast banks exclude top and staged exile")
{
    for (bool yusri : {false, true})
    {
        GameState s = PaidTopBoard();
        s.free_casts_available = 2;
        s.yusri_free_cast_this_turn = yusri;
        s.players[0].hand.push_back(CardCk("Lightning Bolt", 50));
        Card staged = CardCk("Lightning Bolt", 51);
        staged.m_is_staged = true;
        staged.m_staged_expiry = s.turn_number;
        s.players[0].hand.push_back(staged);
        LibraryCk(s, {{"Lightning Bolt", 40}, {"Forest", 41}});
        int top_paid = 0, hand_free = 0, staged_paid = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name != "Lightning Bolt") { continue; }
            if (a.cast_from_top) { CHECK_FALSE(a.free_cast); ++top_paid; }
            if (a.hand_index == 0 && a.free_cast) { ++hand_free; }
            if (a.hand_index == 1) { CHECK_FALSE(a.free_cast); ++staged_paid; }
        }
        CHECK(top_paid > 0);
        CHECK(hand_free > 0);
        CHECK(staged_paid > 0);
    }
}

TEST_CASE("Paid top source: paid-exile adapters cannot borrow the next top or a hand free-cast bank")
{
    GameState s = PaidTopBoard();
    s.free_casts_available = 1;
    LibraryCk(s, {{"Desperate Ritual", 40}, {"Desperate Ritual", 41}, {"Forest", 42}});
    const auto options = CollectChandraPaidCastOptions(s, 0, CardCk("Desperate Ritual", 60));
    REQUIRE(options.size() == 1u);
    const Action direct = TurnSolver::ChandraNestedCastOption(options.front().encoded);
    CHECK(direct.card_name == "Desperate Ritual");
    CHECK(direct.splice_count == 0); // the exile candidate is not a revealable hand copy
    CHECK(direct.cost.ManaValue() == 2);

    const int ci = PutCk(s, "Chandra, Torch of Defiance", 80);
    s.battlefield[ci].loyalty = 4;
    int offered = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivateLoyalty || a.sac_source_id != 80
            || a.loyalty_ability != 0 || a.ponder_keep != 1) { continue; }
        const Action nested = TurnSolver::ChandraNestedCastOption(a.tutor_target.str());
        CHECK(nested.card_name == "Desperate Ritual");
        CHECK(nested.splice_count == 0);
        CHECK(nested.cost.ManaValue() == 2);
        ++offered;
    }
    CHECK(offered == 1);
    CHECK(s.players[0].hand.empty());
    CHECK(s.players[0].library.front().m_number == 40);
}

TEST_CASE("Paid top source: top splice survives production subset and group legality checks")
{
    GameState s = PaidTopBoard();
    s.players[0].hand.push_back(CardCk("Desperate Ritual", 50));
    Card staged = CardCk("Desperate Ritual", 51);
    staged.m_is_staged = true;
    staged.m_staged_expiry = s.turn_number;
    s.players[0].hand.push_back(staged);
    LibraryCk(s, {{"Desperate Ritual", 40}, {"Forest", 41}});
    for (const Action& a : PaidTopActions(s, "Desperate Ritual", true)) { CHECK(a.splice_count <= 1); }
    // Keep the enumeration fixture small: the staged copy above tests reveal counting,
    // then the two physical sources below exercise the real odometer and subset filters.
    s.players[0].hand.pop_back();
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* splice_plan = nullptr;
    std::string offered;
    for (const auto& p : plans)
    {
        offered += "[";
        for (const auto& a : p.actions)
        { offered += a.card_name.str() + (a.cast_from_top ? " top" : " hand") + " splice=" + std::to_string(a.splice_count) + ";"; }
        offered += "]";
        if (p.actions.size() == 1u && p.actions[0].cast_from_top && p.actions[0].splice_count == 1)
        { splice_plan = &p; break; }
    }
    INFO(offered);
    REQUIRE(splice_plan != nullptr);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *splice_plan, true);
    const GameState exec = PaidTopExecute(s, *splice_plan);
    for (const GameState* g : {static_cast<const GameState*>(&roll), &exec})
    {
        CHECK(g->spells_cast_this_turn == 1);
        REQUIRE(g->players[0].hand.size() == 1u);
        CHECK(g->players[0].hand[0].m_number == 50);
        REQUIRE(g->players[0].library.size() == 1u);
        CHECK(g->players[0].library.front().m_number == 41);
    }
}

namespace
{
class PaidTopPhaseProvider final : public GenericProvider
{
public:
    explicit PaidTopPhaseProvider(MainPhase phase) : phase_(phase) {}
    bool ClassifiesMainPhases() const override { return true; }
    bool SecondMainNeedsDeferredCast() const override { return true; }
    bool CondemnsPassedMainPhase() const override { return true; }
    bool DrawXCopyOffered(const GameState&, const CardDefinition&, int, bool) const override
    { return false; } // a hand-copy restriction must not govern the top source
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override
    { return phase_; }
private:
    MainPhase phase_;
};
struct PaidTopSearchedScope
{
    bool saved = g_searched_play;
    PaidTopSearchedScope() { TurnSolver::SetSearchedPlay(true); }
    ~PaidTopSearchedScope() { TurnSolver::SetSearchedPlay(saved); }
};
}

TEST_CASE("Paid top source: hand phase dominance cannot defer or condemn a visible top")
{
    PaidTopSearchedScope searched;
    const PaidTopPhaseProvider main2(DecisionProvider::MainPhase::Main2);
    const PaidTopPhaseProvider main1(DecisionProvider::MainPhase::Main1);
    GameState s = PaidTopBoard();
    s.uses_second_main = true;
    s.players[0].hand.push_back(CardCk("Lightning Bolt", 50));
    LibraryCk(s, {{"Lightning Bolt", 40}, {"Forest", 41}});
    s.m_provider = &main2;
    CHECK(PaidTopActions(s, "Lightning Bolt", false).empty());
    CHECK_FALSE(PaidTopActions(s, "Lightning Bolt", true).empty());
    s.phase = Phase::PostCombatMain;
    s.m_provider = &main1;
    bool top = false, hand = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, false))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name != "Lightning Bolt") { continue; }
        top |= a.cast_from_top;
        hand |= !a.cast_from_top;
    }
    CHECK(top);
    CHECK_FALSE(hand);
}

TEST_CASE("Paid top source: a searched continuation records and replays the next physical top")
{
    PaidTopSearchedScope searched;
    GameState s = PaidTopBoard();
    LibraryCk(s, {{"Lightning Bolt", 40}, {"Lightning Bolt", 41}, {"Forest", 42}});
    bool found = false;
    for (const auto& candidate : TurnSolver::EnumerateMainPlans(s, true))
    {
        int initial_top_casts = 0;
        for (const Action& a : candidate.actions) { if (a.cast_from_top) { ++initial_top_casts; } }
        CHECK(initial_top_casts <= 1); // variants of the current top share a family
        if (initial_top_casts != 1) { continue; }
        auto plan = candidate;
        GameState roll = s;
        TurnSolver::ApplyPlanWithRecordsForTest(roll, plan, true);
        if (roll.spells_cast_this_turn != 2) { continue; }
        const Action* next = nullptr;
        for (const Action& a : plan.breakpoint_actions)
        { if (a.kind == Action::Kind::CastFromHand && a.cast_from_top) { next = &a; break; } }
        REQUIRE(next != nullptr);
        CHECK(next->cast_card_number == 41);
        CHECK(next->hand_index == -1);
        const GameState exec = PaidTopExecute(s, plan);
        CHECK(exec.spells_cast_this_turn == roll.spells_cast_this_turn);
        CHECK(exec.Opponent().life == roll.Opponent().life);
        REQUIRE(exec.players[0].library.size() == 1u);
        CHECK(exec.players[0].library.front().m_number == 42);
        CHECK(exec.players[0].hand.empty());
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Paid top source: both cast hosts refuse spending a hand-only bank on a library card")
{
    GameState s = PaidTopBoard();
    LibraryCk(s, {{"Lightning Bolt", 40}, {"Forest", 41}});
    const auto options = PaidTopActions(s, "Lightning Bolt", true);
    REQUIRE_FALSE(options.empty());
    TurnSolver::Plan p;
    p.actions.push_back(options.front());
    p.actions[0].free_cast = true; // stale or forged hand-bank rider: host must validate source
    p.actions[0].cost = ManaCost{};
    s.floating_mana = ManaPool{};
    s.free_casts_available = 1;
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, p, true);
    const GameState exec = PaidTopExecute(s, p);
    for (const GameState* g : {static_cast<const GameState*>(&roll), &exec})
    {
        CHECK(g->spells_cast_this_turn == 0);
        CHECK(g->free_casts_available == 1);
        REQUIRE(g->players[0].library.size() == 2u);
        CHECK(g->players[0].library.front().m_number == 40);
    }
}

TEST_CASE("Paid top source: a hand-copy draw restriction cannot remove library-top draw variants")
{
    const PaidTopPhaseProvider provider(DecisionProvider::MainPhase::Main1);
    GameState s = PaidTopBoard();
    s.m_provider = &provider;
    s.players[0].hand.push_back(CardCk("Stroke of Genius", 50));
    LibraryCk(s, {{"Stroke of Genius", 40}, {"Forest", 41}});
    CHECK(PaidTopActions(s, "Stroke of Genius", false).empty());
    CHECK_FALSE(PaidTopActions(s, "Stroke of Genius", true).empty());
}

namespace
{
class PaidTopFirstFireblastPair final : public GenericProvider
{
public:
    void FireblastMountainPairCandidates(const GameState&, std::vector<std::pair<int, int>>& pairs) const override
    { if (pairs.size() > 1u) { pairs.resize(1); } }
};
}

TEST_CASE("Paid top source: Fireblast copy-pin dominance cannot substitute a hand cast for the top cast")
{
    const PaidTopFirstFireblastPair provider;
    GameState s = PaidTopBoard();
    s.m_provider = &provider;
    s.players[0].hand.push_back(CardCk("Fireblast", 50));
    LibraryCk(s, {{"Fireblast", 40}, {"Forest", 41}});
    for (int n = 10; n < 14; ++n) { PutCk(s, "Mountain", n); }
    const auto hand = PaidTopActions(s, "Fireblast", false);
    const auto top = PaidTopActions(s, "Fireblast", true);
    int hand_alts = 0, top_alts = 0;
    for (const Action& a : hand) { hand_alts += !a.tutor_target.empty(); }
    for (const Action& a : top) { top_alts += !a.tutor_target.empty(); }
    CHECK(hand_alts == 1);
    CHECK(top_alts == 6); // every physical pair, including the best and a disjoint pair
}

TEST_CASE("Paid top source: subtype permission checks the chosen Adventure spell in both hosts")
{
    GameState general = PaidTopBoard();
    const std::string name = "Paid top Merfolk Adventure fixture";
    const CardDefinition base = DefCk("Brightcap Badger");
    CardDatabase::Instance().Register(name, [base, name]
    {
        CardDefinition d = base;
        d.card.m_name = name;
        d.card.RehashName();
        d.card.m_subtypes.push_back("Merfolk");
        return d;
    });
    LibraryCk(general, {{name, 40}, {"Forest", 41}});
    const auto all = PaidTopActions(general, name, true);
    const Action* adventure = nullptr;
    for (const Action& a : all) { if (a.adventure) { adventure = &a; break; } }
    REQUIRE(adventure != nullptr);
    GameState mihail = general;
    mihail.battlefield.clear();
    PutCk(mihail, "Emperor Mihail II", 70);
    const auto restricted = PaidTopActions(mihail, name, true);
    REQUIRE_FALSE(restricted.empty());
    for (const Action& a : restricted) { CHECK_FALSE(a.adventure); }
    TurnSolver::Plan p;
    p.actions.push_back(*adventure); // permission narrowed since the plan was made
    GameState roll = mihail;
    TurnSolver::ApplyPlan(roll, p, true);
    const GameState exec = PaidTopExecute(mihail, p);
    for (const GameState* g : {static_cast<const GameState*>(&roll), &exec})
    {
        CHECK(g->spells_cast_this_turn == 0);
        CHECK(g->players[0].library.front().m_number == 40);
        CHECK(g->floating_mana.Total() == mihail.floating_mana.Total());
    }
}
