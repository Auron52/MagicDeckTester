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

bool On();          // MODE 1: MTG_MANA_SOLVER_PLAY on and MTG_MANA_SOLVER_AUGMENT off (default OFF)
bool AugmentOn();   // AUGMENT: MTG_MANA_SOLVER_AUGMENT (default OFF)
bool AuditOn();     // MTG_MANA_SOLVER_PLAY_AUDIT (default OFF; meaningful only with On() or AugmentOn())

// Ask A about the subset `sel` of `acts` on `st` (in the order the site treats as given). `plan_land`: the line is
// "the undecided plan's greedy pre-combat land drop + subset" (Solve::consider's R4 board). Returns 1 = Payable,
// 0 = Unpayable, -1 = no verdict (the caller's own chain answers). Never re-entered from inside a shadow.
int Ask(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
        bool plan_land);
// AUGMENT (MTG_MANA_SOLVER_AUGMENT=1, USER 2026-12-10: "it is more 'find additional payable lines'"): today's chain
// answers first; it calls this ONLY where it refuses the subset. true = A pays the line (the caller admits it and
// skips its remaining mana checks); false = the refusal stands (A's Unpayable or no answer never overrides the
// chain). Inside A: the order-free bound (one flow), the direct route (one flow per order: the plan's, then the
// engine rule's reorders), then the extension (the choice DFS; MTG_MANA_SOLVER_AUGMENT_EXT, default OFF since session 7). Never an
// order search. Per game the [mana-play] line carries the funnel (asks, memo, bound, direct, rule, ext, refused).
bool AugmentAdmits(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
                   bool plan_land);

// AUGMENT'S CACHE SCOPE (session 7). One per enumeration of a fixed (state, cands) -- EnumeratePlansCore's gate and
// Solve's consider open one beside their paymemo::Scope. Augment's prefilter data (and the fast probe's pieces) are keyed by the
// scope's id (a per-thread counter, never reused), so they are exact by construction: within a scope the board and the
// candidate list cannot change. (Session 6 keyed them by a hash of the board and the candidates, which missed the hand's
// contents: two lookahead boards with the same battlefield and hand SIZE shared one prefilter entry, and the plan land
// drop was priced off the wrong hand -- the "unsound" prefilter refusals MTG_AUGMENT_PREFILTER_CHECK found.) An ask
// outside any scope skips the fast paths. Costs one thread-local increment when augment is off; play is unchanged.
struct AugScope
{
    AugScope();
    ~AugScope();
    AugScope(const AugScope&) = delete;
    AugScope& operator=(const AugScope&) = delete;
    unsigned long long saved = 0;
    bool active = false;
};

// THE FALLBACK PAYER (session 8; MTG_MANA_FALLBACK_PAY, EXPERIMENTAL, DEFAULT OFF; per-job heurarm). A cast's payment
// site calls this ONLY after the engine's own payment failed (the cast would be dropped): A is asked for the one-step
// line [a] on `st` as it stands, and on Payable its certificate is served through a SAFE hook (manaoracle::RealPayScope:
// an entry is used only while it fits, else the board is put back) while `pay` (the site's own payment call) runs once
// more. Returns pay's result; false (nothing changed) when A refuses, has no certificate, or its payment does not fit.
// Two sites: the search's apply (ApplyPlanDirect's apply_one) and the executor (AIEngine::CastSpellFromHand). Never on a
// board an oracle / certificate hook is scripting (manaoracle::t_hook set), never inside A's own work.
bool FallbackOn();       // MTG_MANA_FALLBACK_PAY (per-job heurarm)
bool FallbackActive();   // the lever, or the audit's forced replay (MTG_MANA_SOLVER_PLAY_AUDIT)
bool FallbackPay(GameState& st, const Action& a, const std::function<bool()>& pay);

// AUGMENT'S CONSIDER BOARD (session 8). Solve::consider's line is "the undecided plan's greedy pre-combat drop +
// subset"; the drop depends on the subset only through the provider's hold count (GreedyLandDropsHeld), so within
// one AugScope the landed board is a function of that count: cached per (scope, hold), with its own fast-probe data.

// Per-game counters (called from shadow::GameBegin / GameEnd).
void GameBegin();
// The game's result, before GameEnd (BatchRunner): its win turn, global game index, and a fingerprint of the final
// state (turn, lives, every zone's names) -- two arms whose fingerprints and win turns match played the same game.
void NoteResult(const GameState& end, int win_turn, int global_gi);
void GameEnd(const char* job, int gi, unsigned long long seed);

}  // namespace play
}  // namespace manasolve
