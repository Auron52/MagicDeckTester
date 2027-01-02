// s12fix-cyc (logs/duel/s12fix-cyc.md): set11 FIX-QUEUE items 19, 21 and 23.
//   * item 1 (#19, S10r__Cyclone__EE__00 seq 19): the sound bound's leader is a candidate the dropping filter plays
//     (NcK.h LeadEligible / BoundLeader / KeepClean, MTG_NCK_BOUND_CLEAN_LEAD).
//   * item 3 (#21, S11__Cyclone__EE__00 seq 89-94): the surplus-Cyclone take-and-Remand prune's predicate
//     (CycloneDuel::SurplusCycloneHit; the lever MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE is OFF).
//   * item 5 (#23, S11__Cyclone__EE__01 seq 89-96): the defender's sampled-hand Force of Vigor at a replaced cycle
//     (DuelDefenderModel.cpp ApplyDefenderHandForceAtCycle, MTG_DUEL_DEF_HAND_CYCLE_FOV).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/CycloneDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace dueldef
{
// Defined in ai/DuelDefenderModel.cpp (declared there in TurnSolver.cpp too; DuelDefenderModel.h is kept untouched).
int ApplyDefenderHandForceAtCycle(GameState& s, const CardDefinition& cycled);
int DefenderHandForceCasts(const std::vector<Card>& hand, int untapped_lands, const CardDefinition** fov_out);
}

namespace
{
constexpr int kMax = 15;
constexpr int kNw = kMax + 1;

const CardDefinition& CDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CCard(const std::string& name, int number)
{
    Card c = CDef(name).card;
    c.m_number = number;
    return c;
}
void CPut(GameState& s, const std::string& name, int number, int controller, bool tapped = false)
{
    Permanent p;
    p.card = CCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
bool Has(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

std::vector<Card> g_hand;
const std::vector<Card>* TestHand(const GameState&) { return g_hand.empty() ? nullptr : &g_hand; }
struct HandHook
{
    duelhook::DefenderHandFn old = duelhook::g_defender_hand;
    explicit HandHook(std::vector<Card> h) { g_hand = std::move(h); duelhook::g_defender_hand = &TestHand; }
    ~HandHook() { duelhook::g_defender_hand = old; g_hand.clear(); }
};
// Cyclone's turn 6: our Unpredictable Cyclone (#30) and four Islands; the defender (EE) holds `def_lands` Forests, untapped.
GameState CycBoard(int def_lands)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 11;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.duel_hex_search = true;
    s.deck_has_cycle_draw_replacement = true;
    CPut(s, "Unpredictable Cyclone", 30, 0);
    for (int k = 0; k < 4; ++k) { CPut(s, "Island", 40 + k, 0); }
    for (int k = 0; k < def_lands; ++k) { CPut(s, "Forest", GameState::kDuelProjectionBase + 10 + k, 1); }
    return s;
}
}  // namespace

TEST_CASE("s12fix-cyc item 1: a dropping candidate never leads the sound bound (S10r__Cyclone__EE__00 seq 19)")
{
    // Armed (the dropping filter is on, a real duel turn): a known dropping line is not eligible; no line yet, or clean, is.
    CHECK_FALSE(nck::LeadEligible(true, true, 1));
    CHECK(nck::LeadEligible(true, true, 0));
    CHECK(nck::LeadEligible(true, false, 1));    // no line known yet: nothing to say
    CHECK(nck::LeadEligible(true, true, -1));    // unmeasured
    CHECK(nck::LeadEligible(false, true, 1));    // not armed: the old rule

    // Seq 19's shape: cand 0 {Myriad + Song + Ponder} and cand 2 {Blood Crypt + Song + Ponder} were proposed by most worlds
    // and drop the Song; cand 1 {land=Myriad}, cand 3 <pass>, cand 4 {land=Blood Crypt} are clean.
    const std::vector<int> known_n{ 5, 1, 2, 0, 0 };
    const std::vector<char> elig{ 0, 1, 0, 1, 1 };
    CHECK(nck::BoundLeader(known_n, elig, 0, 5) == 1);          // the most-known CLEAN candidate leads
    CHECK(nck::BoundLeader(known_n, { 1, 1, 1, 1, 1 }, 0, 5) == 0);   // every one eligible: the old most-known choice
    CHECK(nck::BoundLeader(known_n, { 0, 0, 0, 0, 0 }, 0, 5) == 0);   // none eligible: the old choice too
    CHECK(nck::BoundLeader({ 0, 3, 3 }, { 1, 1, 1 }, 0, 3) == 1);     // a tie: the lower index
    CHECK(nck::BoundLeader({ 9, 0, 1 }, { 1, 1, 1 }, 1, 3) == 2);     // only [from, n)

    // With cand 1 (7/8) as the leader, the land-only cand 4 is no longer cut against an 8/8 dropping plan: the bound
    // compares it with 7/8 (a best case of 8/8 beats it), so it is scored in full.
    const nck::Agg lead = nck::Aggregate({ 9, 5, 4, 4, 4, kNw, 4, 4 }, kMax);
    const std::vector<int> v4{ 6, 5, kNw, 5, kNw, kNw, kNw, kNw };
    const std::vector<char> k4{ 1, 1, 0, 0, 0, 0, 0, 0 };
    CHECK_FALSE(nck::CannotBeat(lead, v4, k4, 2, kMax));
    const nck::Agg drop_lead = nck::Aggregate({ 9, 5, 4, 4, 4, 3, 4, 4 }, kMax);   // the 8/8 dropping leader of set11
    const std::vector<int> v1{ 6, 5, kNw, kNw, kNw, kNw, kNw, kNw };
    const std::vector<char> k1{ 1, 1, 1, 0, 0, 0, 0, 0 };               // a no-win already known on world 2
    CHECK(nck::CannotBeat(drop_lead, v1, k1, 2, kMax));                 // what cut cand 1 before the fix

    // The re-score's kept set drops the dropping candidates only while a clean one is kept.
    std::vector<char> keep{ 1, 1, 1, 1, 0 };
    nck::KeepClean(keep, { 1, 0, 1, 0, 0 });
    CHECK(keep == std::vector<char>{ 0, 1, 0, 1, 0 });
    std::vector<char> keep2{ 1, 0, 1 };
    nck::KeepClean(keep2, { 1, 0, 1 });   // no clean candidate kept: unchanged (DroppingFilter keeps all then)
    CHECK(keep2 == std::vector<char>{ 1, 0, 1 });
}

TEST_CASE("s12fix-cyc item 3: a surplus Cyclone hit is one a replacer on our battlefield makes redundant")
{
    GameState s = CycBoard(0);
    CHECK(CycloneDuel::SurplusCycloneHit(s, 0, CDef("Unpredictable Cyclone")));
    CHECK_FALSE(CycloneDuel::SurplusCycloneHit(s, 0, CDef("Curator of Mysteries")));   // not a Cyclone
    CHECK_FALSE(CycloneDuel::SurplusCycloneHit(s, 1, CDef("Unpredictable Cyclone")));  // the other side has none out
    GameState t = CycBoard(0);
    t.battlefield.erase(t.battlefield.begin());   // no Cyclone out: the hit is the only one
    CHECK_FALSE(CycloneDuel::SurplusCycloneHit(t, 0, CDef("Unpredictable Cyclone")));
}

TEST_CASE("s12fix-cyc item 5: the defender's sampled Force of Vigor answers a replaced cycle (S11__Cyclone__EE__01 seq 96)")
{
    const CardDefinition& wraith = CDef("Street Wraith");
    // Force of Vigor + a green card to pitch: the Cyclone is destroyed before the replacement, so the cycle just draws.
    {
        GameState s = CycBoard(0);
        HandHook hook({ CCard("Force of Vigor", 100), CCard("Calming Verse", 101) });
        REQUIRE(CycleDrawReplacer(s, 0, wraith) != nullptr);
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 1);
        CHECK_FALSE(Has(s, 30));
        CHECK(CycleDrawReplacer(s, 0, wraith) == nullptr);
    }
    // Paid with mana: four untapped lands of the defender.
    {
        GameState s = CycBoard(4);
        HandHook hook({ CCard("Force of Vigor", 100) });
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 1);
        CHECK_FALSE(Has(s, 30));
    }
    // No pitch card and three lands: no answer.
    {
        GameState s = CycBoard(3);
        HandHook hook({ CCard("Force of Vigor", 100) });
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 0);
        CHECK(Has(s, 30));
    }
    // A tapped-out defender cannot pay with mana either.
    {
        GameState s = CycBoard(0);
        for (int k = 0; k < 4; ++k) { CPut(s, "Forest", GameState::kDuelProjectionBase + 20 + k, 1, /*tapped=*/true); }
        HandHook hook({ CCard("Force of Vigor", 100) });
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 0);
    }
    // A cycled LAND draws normally (no replacement): nothing to answer.
    {
        GameState s = CycBoard(0);
        HandHook hook({ CCard("Force of Vigor", 100), CCard("Calming Verse", 101) });
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, CDef("Xander's Lounge")) == 0);
        CHECK(Has(s, 30));
    }
    // Not a duel side's search state, or no sampled hand on this thread: unchanged.
    {
        GameState s = CycBoard(0);
        s.duel_hex_search = false;
        HandHook hook({ CCard("Force of Vigor", 100), CCard("Calming Verse", 101) });
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 0);
    }
    {
        GameState s = CycBoard(0);
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 0);
        CHECK(Has(s, 30));
    }
    // Two Cyclones out, one Force: both are destroyed (up to two targets per Force).
    {
        GameState s = CycBoard(0);
        CPut(s, "Unpredictable Cyclone", 31, 0);
        HandHook hook({ CCard("Force of Vigor", 100), CCard("Calming Verse", 101) });
        CHECK(dueldef::ApplyDefenderHandForceAtCycle(s, wraith) == 2);
        CHECK(CycleDrawReplacer(s, 0, wraith) == nullptr);
    }
    // The cast count (shared with the combat window's rule): mana first, then pitches.
    {
        const CardDefinition* fov = nullptr;
        CHECK(dueldef::DefenderHandForceCasts({ CCard("Force of Vigor", 1), CCard("Force of Vigor", 2) }, 0, &fov) == 1);
        CHECK(fov != nullptr);
        // Four lands pay ONE Force ({2}{G}{G}, MV 4); the other needs another green card to pitch, and there is none
        // (the paid one is on the stack, not in hand). Eight lands pay both.
        CHECK(dueldef::DefenderHandForceCasts({ CCard("Force of Vigor", 1), CCard("Force of Vigor", 2) }, 4, &fov) == 1);
        CHECK(dueldef::DefenderHandForceCasts({ CCard("Force of Vigor", 1), CCard("Force of Vigor", 2) }, 8, &fov) == 2);
        CHECK(dueldef::DefenderHandForceCasts({ CCard("Force of Vigor", 1), CCard("Force of Vigor", 2),
                                                CCard("Calming Verse", 3) }, 4, &fov) == 2);   // paid + pitch the Verse
        CHECK(dueldef::DefenderHandForceCasts({ CCard("Calming Verse", 1) }, 8, &fov) == 0);
    }
}
