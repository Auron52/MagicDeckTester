#pragma once
// CONTROL-SCORING STAGE 2: THE EXECUTOR-SIDE SCHEDULE LOG (docs/design/control-inject-harness.md section 11 is the
// interface spec; the design is docs/design/control-mode-stage2-report.md section 3). DEFAULT OFF: inert unless a
// --batch job carries "ctrl_log_cards" ({"<card name>": ["<kind>", ...]}). With it absent nothing below is armed,
// every gate is one thread_local pointer compare, and play is byte-identical. With it present play is STILL
// byte-identical (V2): every function here only READS the game state and writes stderr.
//
// What it logs: one `[ctrl-sched]` stderr line per event of a LISTED card in the REAL game -- an instant or sorcery
// resolving, a permanent entering / leaving the battlefield (presence intervals, closed at game end), a permanent's
// activated ability. The engine does no classification and makes no decision; which cards matter and what their
// events mean is the Python side's (scripts/control_card_class.py, scripts/control_replay.py).
//
// THE REAL-GAME GATE: the hooks fire only on the GameState object the batch runner installed (an address compare),
// with g_real_resolution set and no tap speculation in progress. The search, rollouts and mulligan / bottoming
// trials all run on copies of the state, so none of them can log, whichever code path they share with the executor.
#include <string>
#include <vector>

struct GameState;

namespace ctrlsched
{
// Non-null only while an armed job's real game runs on this thread (Install .. Clear).
extern thread_local const GameState* t_real;

// The cheap gate every hook site tests first. True only for the installed real-game state object.
inline bool On(const GameState& s) { return t_real == &s; }

// Installed by the batch worker just before RunGame, cleared after FinishGame. `cards` = the job's listed names.
// An empty list arms nothing.
void Install(const std::vector<std::string>& cards, const char* job, int gi, long long seed, const GameState& state);
void Clear();

// Diff the listed permanents on the battlefield against the last sync: emit `leave` for every tracked one that is
// gone and `enter` for every new one. Called at the executor's checkpoints (every stack resolution, every turn step,
// the opponent's turn) and before any resolve / activate line, so lines come out in game order.
void Sync(const GameState& s);

// The passive opponent's notional turn is running (GameEngine's opponent_turn): events get side=opp.
struct OppTurnScope
{
    const GameState* st   = nullptr;
    bool             prev = false;
    explicit OppTurnScope(const GameState& s);
    ~OppTurnScope();
};

// An instant / sorcery stack entry of a listed card is about to resolve (GameEngine::ResolveStack). Begin snapshots
// the state; End (after EffectHandler::Resolve) emits the `resolve` line with what it hit, then syncs.
// Returns a token (-1 = not logged).
int  ResolveBegin(const GameState& s, const std::string& card, int number, int controller);
void ResolveEnd(const GameState& s, int token);

// A permanent's activated ability (ApplyPermAbility, both worlds; inert unless On). Parallax Wave's fade-counter
// exile is logged by OnFadeExile instead (its opponent's-end-step loop does not go through ApplyPermAbility).
struct ActivateScope
{
    const GameState* s     = nullptr;
    int              token = -1;
    ActivateScope(const GameState& st, int controller, int source_id, int mode)
    { if (On(st)) { s = &st; token = ActivateBegin(st, controller, source_id, mode); } }
    ~ActivateScope() { if (s != nullptr && token >= 0) { ActivateEnd(*s, token); } }
    static int  ActivateBegin(const GameState& s, int controller, int source_id, int mode);
    static void ActivateEnd(const GameState& s, int token);
};

// One Parallax Wave fade-counter exile (SpellEffects FadeExilePermanent), before the exile. The cost (the counter)
// has been paid. `linked`: the card returns when the Wave leaves.
void OnFadeExile(const GameState& s, int controller, int source_number, int target_number, bool linked);

// The game is over: a final sync, then a `leave ... detail=why:game_end` for every listed permanent still on the
// battlefield, so every presence interval is closed.
void FinishGame(const GameState& s);

// Unit tests: capture lines here instead of stderr (nullptr = stderr).
void SetSinkForTest(std::vector<std::string>* sink);
}  // namespace ctrlsched
