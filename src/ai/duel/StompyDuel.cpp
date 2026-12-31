#include "StompyDuel.h"
#include "../HeuristicArm.h"   // heurarm::t_job_name (the ST3 trace names its batch job)
#include "../../core/EnvFlags.h"
#include "DeckPrunes.h"
#include <cstdio>
// Stompy Surprise duel overrides (see StompyDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* StompyDuel::DuelName() const { return "StompyDuel"; }

std::string StompyDuel::DuelMulliganKey() const
{
    return DuelBase<StompyProvider>::DuelMulliganKey() + "|" + Opp().Key();
}

// prunes-deck item 8: the shortlist over the contender list (DeckPrunes.h states the conditions and the floor).
std::vector<std::string> StompyDuel::TutorCandidates(const GameState& s, int controller, const CardParams& pp) const
{
    std::vector<std::string> base = DuelBase<StompyProvider>::TutorCandidates(s, controller, pp);
    if (!deckprune::StompyTutorShortlistOn() || HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor)
        || !(pp.tutor_to_top || pp.tutor_to_battlefield_single) || base.size() <= 1)
    { return base; }
    const std::vector<std::string> all = GenericProvider::TutorCandidates(s, controller, pp);
    return deckprune::StompyTutorShortlist(s, controller, Opp(), base, all, pp.tutor_to_battlefield_single);
}

// R2-63 / USER ruling 7: Vaultborn joins the Natural Order / Worldly Tutor contenders against a removal-heavy opponent,
// "especially the type that exiles" -- the profile's exile_removal bit (EE: Oblivion Ring, Parallax Wave). Else
// unchanged ("Otherwise you probably want the immediate threat").
bool StompyDuel::TutorOffersRefillBody() const { return Opp().exile_removal; }

// R2-34 / USER ruling 6: Ghalta can hold creatures through a known sweeper.
// Goldfish and opponents without that profile bit retain the put-all line.
bool StompyDuel::OffersPutSubset(const GameState&, int, const CardDefinition& def) const
{ return def.params.etb_put_creature_cards_from_hand && Opp().has_sweepers; }

// ST3 (USER-approved 2026-12-20: "with 1v1 we do need different heuristics for things like the stompy 'lethal' case.
// That isn't to say we don't go for it in a good number of cases, though."; and: "we need to consider all removal,
// counterspells etc., not even just Parallax Wave"). The USER-authored tutor ranking collapses Worldly Tutor / Natural
// Order to the earliest-lethal pick alone when its swing read is certain, and that read assumes nothing stands in the
// way (the goldfish premise DuelBase already rejected for the board-lethal short-circuit). In a duel the read is NOT
// certain, and the tutor offers its ordinary contender list instead (the lethal pick still first, so the search goes
// for it whenever it holds up), when the opponent:
//   * controls a creature that can block the swing (animated permanents included: Opalescence bodies). This turn's
//     swing (kill_in_turns == 0) meets the UNTAPPED ones; a later swing meets every one (they untap first);
//   * controls a Parallax Wave holding a fade counter (it exiles an attacker per counter);
//   * plays interaction (OpponentProfile::has_interaction: counterspells, removal of any kind, sweepers, flash
//     creatures) and can still use it before the swing: a later swing always (the opponent gets a turn and a draw),
//     this turn's only while the opponent holds a card.
// OWED: an attack restriction (Ensnaring Bridge, USER 2026-12-20: "With that out you likely cannot attack at all with
// Craterhoof or pumped creatures"; Moat, Propaganda ...) must contest the read too. No card in cards.json restricts
// attacks today; whoever implements one adds it here and to the swing formula.
// MTG_DUEL_STOMPY_ST3_TRACE=1: one stderr line per contested certain read (diagnostic only).
bool StompyDuel::TutorKillContested(const GameState& s, int controller, int kill_in_turns) const
{
    int blockers = 0, waves = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == controller) { continue; }
        if ((q.card.IsCreature() || q.is_animated) && (!q.tapped || kill_in_turns > 0)) { ++blockers; }
        if (q.fade_counters > 0)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
            if (d != nullptr && d->params.fade_exile_target_creature) { ++waves; }
        }
    }
    const Player& opp = s.players[static_cast<std::size_t>(1 - controller)];
    const bool answer = Opp().has_interaction && (kill_in_turns > 0 || !opp.hand.empty());
    const bool contested = blockers > 0 || waves > 0 || answer;
    static const bool s_trace = EnvOn("MTG_DUEL_STOMPY_ST3_TRACE");
    if (s_trace && contested)
    {
        std::fprintf(stderr, "[st3] job=%s T%d kill+%d blockers=%d waves=%d answer=%d oppL=%d\n",
                     heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-", s.turn_number, kill_in_turns,
                     blockers, waves, answer ? 1 : 0, opp.life);
    }
    return contested;
}
