#pragma once
// PROTOTYPE A IN PLAY (the mana-payment redesign spike's in-play measurement; docs/design/mana-proto-a-report.md,
// "In-play measurement"). EXPERIMENTAL, DEFAULT OFF.
//
// MTG_MANA_SOLVER_PLAY=1: the resource-time solver (prototype A) answers the enumerator's per-subset mana gate
// (Site::Gate, EnumeratePlansCore) and Solve::consider's twin chain (Site::Consider) IN PLAY, instead of today's
// approximations (flat pool, colour models, the filter / sequential rescues). Asked FIRST: a Payable verdict admits
// the subset and skips every mana check of the chain; an Unpayable verdict refuses it; Unmodeled / Capped (no
// verdict) leaves the chain to answer exactly as today. The engine's own applier still pays every line (Stage 1).
//
// MTG_MANA_SOLVER_PLAY_AUDIT=1 (diagnostic, with the lever on): every answered query is ALSO checked with the
// engine's own apply of the line on an isolated copy (the H4 checker, engine payments) -- the DOWNSTREAM WASTE
// (a line A admitted that the applier then drops) -- and, for a dropped line, A's certificate is replayed (would
// Stage 2, paying by the certificate, realise it?). For a refusal, whether the engine's apply realises the line
// (a line A refuses that today's applier pays). Recorded only; play is the same as the lever's without the audit.
//
// Per game, with the lever on, one `[mana-play] ...` stderr line (BatchRunner, via shadow::GameEnd).
#include "Shadow.h"

namespace manasolve
{
namespace play
{

bool On();          // MTG_MANA_SOLVER_PLAY (default OFF)
bool AuditOn();     // MTG_MANA_SOLVER_PLAY_AUDIT (default OFF; meaningful only with On())

// Ask A about the subset `sel` of `acts` on `st` (in the order the site treats as given). `plan_land`: the line is
// "the undecided plan's greedy pre-combat land drop + subset" (Solve::consider's R4 board). Returns 1 = Payable,
// 0 = Unpayable, -1 = no verdict (the caller's own chain answers). Never re-entered from inside a shadow.
int Ask(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
        bool plan_land);

// Per-game counters (called from shadow::GameBegin / GameEnd).
void GameBegin();
// The game's result, before GameEnd (BatchRunner): its win turn, global game index, and a fingerprint of the final
// state (turn, lives, every zone's names) -- two arms whose fingerprints and win turns match played the same game.
void NoteResult(const GameState& end, int win_turn, int global_gi);
void GameEnd(const char* job, int gi, unsigned long long seed);

}  // namespace play
}  // namespace manasolve
