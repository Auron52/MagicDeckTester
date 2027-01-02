// idea-mburn (docs/design/duel-idea-mburn.md): Midrange Burn duel audit items coded on wip/idea-mburn.
//   W1. MTG_DUEL_WINDOW_LANDFALL_HOLD (DEFAULT OFF, lossy): opresp::LandfallWindowCastAdmitted -- a landfall burn spell
//       (Searing Blaze: 1 + 1, or 3 + 3 after our land drop) is offered to an ENGINE responder in a window of the other
//       side's turn only when its base mode kills now (face lethal, creature target dies now) or the landfall mode is live.
//   R1. MTG_PHASE_REENTRY_NOPROG_STOP (DEFAULT ON, sound fold): execdrop::PhaseReentryRepeats -- GameEngine::MainPhase ends
//       the phase when a pass realised nothing (equal ProgressStamps), drew nothing unknown and asks only for a breakpoint
//       re-solve (set11: 54-61 identical votes per Midrange Burn END_TURN step with Light Up the Stage cards staged).
#include <doctest/doctest.h>

#include "ai/ExecDropResolve.h"
#include "ai/duel/OpponentResponses.h"
#include "core/GameState.h"
#include "cards/CardDatabase.h"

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
