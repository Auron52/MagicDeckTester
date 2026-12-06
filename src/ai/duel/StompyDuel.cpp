#include "StompyDuel.h"
// Stompy Surprise duel overrides (see StompyDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* StompyDuel::DuelName() const { return "StompyDuel"; }

std::string StompyDuel::DuelMulliganKey() const
{
    return DuelBase<StompyProvider>::DuelMulliganKey() + "|" + Opp().Key();
}

// R2-63 / USER ruling 7: Vaultborn joins the Natural Order / Worldly Tutor contenders against a removal-heavy opponent,
// "especially the type that exiles" -- the profile's exile_removal bit (EE: Oblivion Ring, Parallax Wave). Else
// unchanged ("Otherwise you probably want the immediate threat").
bool StompyDuel::TutorOffersRefillBody() const { return Opp().exile_removal; }
