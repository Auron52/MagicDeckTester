// idea-mburn (docs/design/duel-idea-mburn.md): Midrange Burn duel audit items coded on wip/idea-mburn.
//   W1. MTG_DUEL_WINDOW_LANDFALL_HOLD (DEFAULT OFF, lossy): opresp::LandfallWindowCastAdmitted -- a landfall burn spell
//       (Searing Blaze: 1 + 1, or 3 + 3 after our land drop) is offered to an ENGINE responder in a window of the other
//       side's turn only when its base mode kills now (face lethal, creature target dies now) or the landfall mode is live.
#include <doctest/doctest.h>

#include "ai/duel/OpponentResponses.h"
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
