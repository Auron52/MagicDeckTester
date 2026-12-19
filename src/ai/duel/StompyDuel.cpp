#include "StompyDuel.h"
#include "../HeuristicArm.h"   // heurarm::t_job_name (the ST3 trace names its batch job)
#include "../../core/EnvFlags.h"
#include <cstdio>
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

// ST3 (draft rule, a TEMPORARY A/B lever for the USER's review; MTG_DUEL_STOMPY_ST3, DEFAULT OFF). The USER-authored
// tutor ranking collapses Worldly Tutor / Natural Order to the earliest-lethal pick alone when its swing read is
// certain, and that read assumes no blockers (the goldfish premise DuelBase already rejected for the board-lethal
// short-circuit). With the lever on, the read is NOT certain while the opponent controls an untapped creature
// (animated permanents included: Opalescence bodies) or a Parallax Wave holding a fade counter (it can exile an
// attacker per counter), and the tutor offers its ordinary contender list instead (the lethal pick still first).
// MTG_DUEL_STOMPY_ST3_TRACE=1: one stderr line per contested certain read (diagnostic only).
bool StompyDuel::TutorKillContested(const GameState& s, int controller) const
{
    static const bool s_on = EnvOn("MTG_DUEL_STOMPY_ST3");
    if (!s_on) { return false; }
    int blockers = 0, waves = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == controller) { continue; }
        if ((q.card.IsCreature() || q.is_animated) && !q.tapped) { ++blockers; }
        if (q.fade_counters > 0)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
            if (d != nullptr && d->params.fade_exile_target_creature) { ++waves; }
        }
    }
    const bool contested = blockers > 0 || waves > 0;
    static const bool s_trace = EnvOn("MTG_DUEL_STOMPY_ST3_TRACE");
    if (s_trace && contested)
    {
        std::fprintf(stderr, "[st3] job=%s T%d blockers=%d waves=%d oppL=%d\n",
                     heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-", s.turn_number, blockers, waves,
                     s.players[static_cast<std::size_t>(1 - controller)].life);
    }
    return contested;
}
