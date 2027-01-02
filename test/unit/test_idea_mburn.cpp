// idea-mburn (docs/design/duel-idea-mburn.md): Midrange Burn duel audit items coded on wip/idea-mburn.
//   W1. MTG_DUEL_WINDOW_LANDFALL_HOLD (DEFAULT OFF, lossy): opresp::LandfallWindowCastAdmitted -- a landfall burn spell
//       (Searing Blaze: 1 + 1, or 3 + 3 after our land drop) is offered to an ENGINE responder in a window of the other
//       side's turn only when its base mode kills now (face lethal, creature target dies now) or the landfall mode is live.
//   R1. MTG_PHASE_REENTRY_NOPROG_STOP (DEFAULT ON, sound fold): execdrop::PhaseReentryRepeats -- GameEngine::MainPhase ends
//       the phase when a pass realised nothing (equal ProgressStamps), drew nothing unknown and asks only for a breakpoint
//       re-solve (set11: 54-61 identical votes per Midrange Burn END_TURN step with Light Up the Stage cards staged).
//   A.  MTG_DUEL_WINDOW_OWN_TURN_FULL (DEFAULT OFF, budget re-price): duelspeed::FovOwnTurnMs -- the window scorer's first
//       own forecast turn (y1) at the responder's play budget instead of the window price.
//   B.  MTG_SWL_NOWIN_LAND_KEEP (DEFAULT OFF, exact-tie order): nck::RootLandsLost / NoWinLandKeepOrder -- among SWL root
//       rows tied on every key with no win inside the horizon, fewer battlefield lands lost ranks first.
#include <doctest/doctest.h>

#include "ai/ExecDropResolve.h"
#include "ai/NcK.h"
#include "ai/duel/OpponentResponses.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "cards/CardDatabase.h"
#include "duel/DuelSpeed.h"

#include <string>

namespace
{
void LoadCardsIdeaMburn()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardIM(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void PermIM(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = CardIM(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}
// Removes our permanent with per-copy number `num` from the battlefield and returns its card.
Card TakeIM(GameState& s, int num, int owner)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].owner_index == owner && s.battlefield[i].card.m_number == num)
        {
            Card c = s.battlefield[i].card;
            s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
            return c;
        }
    }
    FAIL("permanent not found");
    return Card{};
}
}  // namespace

TEST_CASE("idea-mburn W1: a landfall card's off-turn cast is admitted only when it kills now")
{
    // Searing Blaze's shape: base 1, landfall 3.
    CHECK_FALSE(opresp::LandfallWindowCastAdmitted(3, 1, /*live=*/false, /*face_lethal=*/false, /*kills=*/false));  // the chip
    CHECK(opresp::LandfallWindowCastAdmitted(3, 1, false, false, /*kills=*/true));   // X/1, damaged X/3, Image copy, blocked
    CHECK(opresp::LandfallWindowCastAdmitted(3, 1, false, /*face_lethal=*/true, false));   // X at 1
    CHECK(opresp::LandfallWindowCastAdmitted(3, 1, /*live=*/true, false, false));   // a land entered for us this turn
    // A card with no landfall upgrade is never restricted (Lightning Bolt, Magma Jet, Fireblast: landfall_damage 0).
    CHECK(opresp::LandfallWindowCastAdmitted(0, 3, false, false, false));
    CHECK(opresp::LandfallWindowCastAdmitted(2, 2, false, false, false));   // an "upgrade" that is no upgrade
}

TEST_CASE("idea-mburn W1: Searing Blaze's card data is the shape the restriction keys on")
{
    LoadCardsIdeaMburn();
    const CardDefinition* d = CardDatabase::Instance().Lookup("Searing Blaze");
    REQUIRE(d != nullptr);
    CHECK(d->params.landfall_damage > d->params.damage);   // 3 > 1: restricted off-turn unless it kills now
    CHECK(d->card.IsInstant());
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    CHECK(opresp::LandfallWindowCastAdmitted(bolt->params.landfall_damage, bolt->params.damage, false, false, false));
}

TEST_CASE("idea-mburn R1: a breakpoint-only re-entry after a pass that realised nothing repeats the decision")
{
    using execdrop::PhaseReentryRepeats;
    const std::uint64_t a = 0x1234, b = 0x5678;
    CHECK(PhaseReentryRepeats(/*bp=*/true, /*other=*/false, /*draws=*/0, /*human=*/false, a, a));   // the set11 loop: stop
    CHECK_FALSE(PhaseReentryRepeats(true, false, 0, false, a, b));    // the pass moved the board: re-search
    CHECK_FALSE(PhaseReentryRepeats(true, false, 1, false, a, a));    // an unknown draw is new information
    CHECK_FALSE(PhaseReentryRepeats(true, true, 0, false, a, a));     // a window / drop / seed re-solve: the next search differs
    CHECK_FALSE(PhaseReentryRepeats(true, false, 0, true, a, a));     // a human chooser may choose differently
    CHECK_FALSE(PhaseReentryRepeats(false, false, 0, false, a, a));   // no breakpoint request: nothing to stop
}

TEST_CASE("idea-mburn R1: the stamp the backstop compares is unchanged by a pass that does nothing")
{
    GameState s;
    s.active_player_index = 1;
    s.turn_number = 4;
    const std::uint64_t before = execdrop::ProgressStamp(s, false);
    GameState same = s;   // a <pass>: nothing realised on the real board
    CHECK(execdrop::ProgressStamp(same, false) == before);
    GameState cast = s;
    cast.spells_cast_this_turn += 1;   // a staged Bolt cast: progress, the re-entry must run
    CHECK(execdrop::ProgressStamp(cast, false) != before);
}

TEST_CASE("idea-mburn A: the window's own-turn price lifts y1 to the play budget only on the lever")
{
    using duelspeed::FovOwnTurnMs;
    // The set11 shape: model budget 20 (the window price under MTG_DUEL_FOV_MODEL_PRICE), play budget 100.
    CHECK(FovOwnTurnMs(/*on=*/false, 20, 100) == 20);   // off: the window price, exactly as before
    CHECK(FovOwnTurnMs(true, 20, 100) == 100);           // on: y1 at the play budget
    // The old split price (MTG_DUEL_FOV_MODEL_PRICE=0): 1-12 virtual ms per decision.
    CHECK(FovOwnTurnMs(false, 3, 100) == 3);
    CHECK(FovOwnTurnMs(true, 3, 100) == 100);
    // Monotone: never below the window price (a model budget above the play budget keeps the model budget).
    CHECK(FovOwnTurnMs(true, 150, 100) == 150);
    // Inert at an unlimited window (0: already searched without a price) and for an unlimited side (play budget 0).
    CHECK(FovOwnTurnMs(true, 0, 100) == 0);
    CHECK(FovOwnTurnMs(true, 20, 0) == 20);
}

TEST_CASE("idea-mburn B: the land-keep order acts only on exact no-win ties and only on the lever")
{
    using nck::NoWinLandKeepOrder;
    CHECK(NoWinLandKeepOrder(/*on=*/true, /*no_win=*/true, 0, 2) < 0);    // the candidate kept both Mountains: it ranks first
    CHECK(NoWinLandKeepOrder(true, true, 2, 0) > 0);                       // the best kept them: it stays
    CHECK(NoWinLandKeepOrder(true, true, 1, 1) == 0);                      // equal losses: plan.value decides, as before
    CHECK(NoWinLandKeepOrder(/*on=*/false, true, 0, 2) == 0);              // off: no order at all
    CHECK(NoWinLandKeepOrder(true, /*no_win=*/false, 0, 2) == 0);          // a win row: never this key (PoP + Fireblast lethal)
}

TEST_CASE("idea-mburn B: RootLandsLost counts battlefield lands sacrificed, not fetch cracks, bounces or land drops")
{
    LoadCardsIdeaMburn();
    GameState before;
    before.active_player_index = 0;
    before.turn_number = 3;
    PermIM(before, "Mountain", 1, 0);
    PermIM(before, "Mountain", 2, 0);
    PermIM(before, "Fiery Islet", 3, 0);
    PermIM(before, "Wooded Foothills", 4, 0);
    PermIM(before, "Mountain", 1, 1);   // the opponent's copy number 1: never ours
    CHECK(nck::RootLandsLost(before, before, 0) == 0);   // a <pass> / land-only plan

    // Fireblast's alternative cost: both Mountains to our graveyard.
    GameState fb = before;
    fb.players[0].graveyard.push_back(TakeIM(fb, 1, 0));
    fb.players[0].graveyard.push_back(TakeIM(fb, 2, 0));
    CHECK(nck::RootLandsLost(before, fb, 0) == 2);

    // Fiery Islet's sacrifice-draw: one land lost.
    GameState islet = before;
    islet.players[0].graveyard.push_back(TakeIM(islet, 3, 0));
    CHECK(nck::RootLandsLost(before, islet, 0) == 1);

    // A fetch crack trades the fetch for a land: not a loss.
    GameState fetch = before;
    fetch.players[0].graveyard.push_back(TakeIM(fetch, 4, 0));
    PermIM(fetch, "Mountain", 9, 0);
    CHECK(nck::RootLandsLost(before, fetch, 0) == 0);

    // A land returned to hand (a Karoo's bounce) is not a loss; a land played this turn never was on the root battlefield.
    GameState bounce = before;
    bounce.players[0].hand.push_back(TakeIM(bounce, 2, 0));
    PermIM(bounce, "Mountain", 10, 0);
    CHECK(nck::RootLandsLost(before, bounce, 0) == 0);

    // An exiled land counts (a Wave-style exile of our own land during our turn).
    GameState ex = before;
    ex.exile.push_back(TakeIM(ex, 1, 0));
    CHECK(nck::RootLandsLost(before, ex, 0) == 1);

    // The opponent losing its land is not our loss.
    GameState opp = before;
    opp.players[1].graveyard.push_back(TakeIM(opp, 1, 1));
    CHECK(nck::RootLandsLost(before, opp, 0) == 0);
}
