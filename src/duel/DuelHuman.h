#pragma once
// HUMAN DUEL SIDE (docs/design/duel-references.md 5.1, stage 1c). A duel side whose decisions come from a person (the
// play viewer, through the --claude-play protocol) instead of its search. Its OWN turns run its AIEngine with the
// claude-play choosers installed on its thread (InstallOnThread), exactly as a goldfish claude-play game. The decisions
// it makes on the OTHER side's turn -- blocks, its Parallax Wave's exiles, Force of Vigor, the Vexing Devil choice,
// the end-of-turn fetch crack, the Wave + Opalescence sweep window, the WP10 response windows -- are hooks the duel
// driver answers with a search for an engine side; for a human side each one becomes an Ask: the driver builds the
// menu (the same candidates the search would consider, "pass" always among them) and the human picks one.
//
// Null on every engine side (SideConfig::human), so an engine-vs-engine duel never reaches any of this. Built
// in-process first (the opponent is the same binary on its own side thread); the two-process split (stage 1b) moves the
// opponent into an opponent-server process and leaves this interface where it is: it is the EE process's half.
#include <string>
#include <utility>
#include <vector>

class AIEngine;
struct GameState;
struct PlayEvent;

namespace duel
{
struct Given;   // DuelChannel.h: a side's projection baseline

struct HumanOption
{
    std::string label;          // what the viewer shows
    std::vector<int> cards;     // the card numbers it involves (for the viewer to highlight); empty = none
};

struct HumanAsk
{
    // duel_block | duel_wave | duel_fov | duel_fov_second | duel_fov_pitch | duel_devil | duel_fetch_crack |
    // duel_sweep | duel_window | duel_answer (the human ACTIVE side's answer to the engine's response, USER Q5)
    const char* type = "";
    std::string prompt;
    std::vector<HumanOption> options;   // index 0 is "pass" / "no" / "hold" wherever doing nothing is legal (always)
    int default_index = 0;              // the frame's heuristic_default (always 0: the do-nothing option)
    // The state the decision is made in when it is NOT the human side's own (the attacker's real state during its
    // combat): the frame shows its PUBLIC part only (battlefield, graveyard, exile, life, hand and library SIZES).
    const GameState* active = nullptr;
    std::string extra_json;             // extra frame keys, already JSON ("\"k\": v" pairs joined by ", "), or empty
};

class HumanSide
{
public:
    virtual ~HumanSide() = default;
    // On the side's own thread, after its AIEngine is built and before its mulligan: install the claude-play choosers
    // (thread_local hooks + the engine's external choosers) and mark the thread as the human-play thread.
    virtual void InstallOnThread(AIEngine& ai, GameState& own) = 0;
    // The two real states, once both sides are set up (the frames read the opponent's PUBLIC zones from `opp`, only
    // while its thread is idle -- the duel's turns strictly alternate).
    virtual void Bind(const GameState* own, const GameState* opp) = 0;
    // One decision. Returns the picked option index (0 <= i < options.size()). May block on the viewer.
    virtual int Ask(const HumanAsk& a) = 0;
    // A committed response belongs in the human side's play history regardless of which thread
    // resolved it. Both in-process and split routes deliver their response events here.
    virtual void RecordEvents(const std::vector<PlayEvent>&) {}
    // DUEL SWEEP 8 (current frames): the half-turn being played. `act` is the ACTIVE side's real state -- the only one
    // the turn mutates; it holds the other side as projections -- and `given` its projection baseline (Project's
    // return). Both null between halves, when each real state is current for its own side. The duel driver calls it
    // when a half starts (after Project) and ends (before Diff); the frames read the idle side through it.
    virtual void HalfLive(const GameState* act, const Given* given) { (void)act; (void)given; }
    // DUEL SWEEP 9 (public log): a public event of the OTHER side's turn that no zone change shows (a spell cast, an
    // attack), seen in its real state `live`. Goes to the frames' public turn log and the duel result's opponent_log.
    virtual void NotePublic(const GameState& live, const std::string& line) { (void)live; (void)line; }
};

// A HUMAN defender's annihilator sacrifices (CR 702.86a: the defending player chooses them) in `s`, where it is player
// `defender`. Controls N or fewer permanents: every one of them, and NO frame (there is no choice). Otherwise one
// `duel_annihilator` frame per sacrifice over the permanents it has not yet picked. The result is DISTINCT card numbers,
// min(N, permanents) of them. (Sweep 2 Stompy N1: the all-of-them branch left the pool full, so the frames still came,
// counted "left" wrongly, and recorded every victim twice.)
std::vector<int> HumanAnnihilatorPicks(HumanSide& human, const GameState& s, int defender, int n);
// W3-ZN: a HUMAN defender's choice outside combat (core/DuelHooks.h t_defender_pick; `kind` = duelhook::DefenderPick):
// EdictCreatures = the creatures it sacrifices (Portal to Phyrexia), GraveyardExile = the graveyard cards it exiles
// (Relic of Progenitus). As HumanAnnihilatorPicks: n or fewer candidates = all of them and no frame; otherwise one
// frame ("duel_edict" / "duel_graveyard_exile") per pick over what is left. DISTINCT card numbers in `s`.
std::vector<int> HumanDefenderPicks(HumanSide& human, const GameState& s, int defender, int kind, int n);

// DISPLAY ONLY (duel Claude-play sweep 2: Merfolk G1-F2 / EE N4). A combat Wave exile in a duel window spends the
// responder's counter in the responder's books (RespCtx::wave_ex), not on its projection in the active side's real
// state, so a frame drawn mid-half showed the Wave with the counters it had when the half began. When `act` is the
// active side's real state of a response context on this thread and a human is on either end, `out` gets each of the
// responder's live Waves as (its own card number, counters left now) and the call returns true. Never read by play.
bool HumanLiveWaveCounters(const GameState& act, std::vector<std::pair<int, int>>& out);

// A HUMAN side's attack declaration in its own real state `s` (duel Claude-play sweep 2: Cyclone N3, MBurn flag 3). One
// `duel_attack` frame per creature that can attack (CanAttackFull), in battlefield order: option 0 "Don't attack",
// 1 "Attack the opponent", then one "Attack <planeswalker>" per planeswalker the opponent controls (CR 508.1b). The
// frame's default is the engine's own declaration `natural` (card numbers; with the walker its combat suffix names).
// Returns (attacker card number, attacked planeswalker card number or 0 = the player) per chosen attacker.
std::vector<std::pair<int, int>> HumanAttackDeclaration(HumanSide& human, const GameState& s, const std::vector<int>& natural);
// Installs (h != null) or clears the human attack declaration (duelhook::t_human_attack) on THIS thread, for the real
// state `own` only. DuelRunner calls it on a human side's own thread, right after HumanSide::InstallOnThread.
void InstallHumanAttack(HumanSide* h, const GameState* own);
}  // namespace duel
