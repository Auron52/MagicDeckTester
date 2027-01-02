#include "GameEngine.h"
#include "OpponentDeck.h"
#include "EffectHandler.h"
#include "SpellEffects.h"
#include "ControlInject.h"     // ctrl_inject / ctrl_record batch fields (default off; docs/design/control-inject-harness.md)
#include "ControlSched.h"      // ctrl_log_cards: the [ctrl-sched] schedule log (read-only; default off; same doc, section 11)
#include "FreeTurns.h"         // MTG_FREE_TURNS: the end-of-opponent-turn lock check (lockstep twin in TurnSolver)
#include "../ai/AIEngine.h"
#include "../ai/Combat.h"
#include "../ai/Blocking.h"   // DuelForceScope (duel mode only; inert elsewhere)
#include "DuelHooks.h"         // the duel's race-aware lookahead (null outside a duel side thread)
#include "DuelResponseHooks.h" // the duel response window (null outside a duel side thread)
#include "DuelCensus.h"        // WP-S0: the duel priority-point census (logging only; null outside a duel turn)
#include "../ai/EngineFlags.h"   // M2FixpointEnabled (the second-main fixpoint re-entry loop)
#include "../ai/DecisionProviders.h"   // M2FixModeFor -- the per-deck fixpoint resolver
#include "../ai/ManaPayment.h"  // upkeep instant tutor affordability
#include "../ai/TurnSolver.h"   // EquipmentEtbDrawFires (the log's draw reporter, below)
#include "../ai/UpkeepWindow.h"   // P21: the own-upkeep instant window
#include "../ai/GameWorkMeter.h"
#include "../ai/ExecDropResolve.h"   // idea-mburn R1: the phase re-entry backstop (PhaseReentryRepeats)
#include "../ai/EscStats.h"     // t_job / t_gi: the batch job a bottom trial belongs to (MTG_BOTTOM_TRIAL_TRACE)
#include "../cards/CardDatabase.h"
#include <algorithm>
#include <iostream>   // MTG_FB_TRACE diagnostic
#include <optional>

GameEngine::GameEngine(AIEngine& ai) : m_ai(ai) {}

void GameEngine::SetLogger(GameLogger* logger)
{
    m_logger = logger;
    m_ai.SetLogger(logger);
}

// ---- Helper: collect board state for logging ----

// The revealed library top for the phase snapshot (Courser of Kruphix; GameLogger::CommitPhase's
// `library_top`): its card number while LibraryTopVisible, else 0 -- so the field is absent from every
// other deck's log. RawAt, not front(): this is the LOG reading a card the rules already reveal, not a
// decision reading the library, so it must not register as an index-carry read.
static int PhaseLibraryTop(const GameState& state)
{
    const Player& ap = state.ActivePlayer();
    if (ap.library.empty() || !LibraryTopVisible(state)) { return 0; }
    return ap.library.RawAt(0).m_number;
}

static void CollectBoardState(const GameState& state,
                               std::vector<GameLogger::PermSnapshot>& battlefield_out,
                               std::vector<int>& hand_out,
                               std::vector<GameLogger::PermSnapshot>& opp_battlefield_out,
                               std::vector<int>& graveyard_out,
                               std::vector<int>& staged_out)
{
    const Player& ap = state.ActivePlayer();
    for (const Permanent& p : state.battlefield)
    {
        GameLogger::PermSnapshot snap;
        snap.card_num  = p.card.m_number;
        snap.card_name = p.card.m_name;
        snap.tapped    = p.tapped;
        snap.is_land   = p.card.IsLand();   // REAL type, so the viewer never name-guesses zones
        // Attachment (Equipment host / enchanted creature) for viewer rendering.
        snap.attached_to = (p.equipped_to != 0) ? p.equipped_to : p.aura_attached_to;

        // Surface counters as viewer badges (depletion on Saprazzan Skerry, charge on Aether Vial,
        // verse on Aria of Flame, +1/+1, etc.).
        for (const Counter& c : p.counters)
        {
            const char* kind = c.type == Counter::Type::PlusOnePlusOne   ? "+1/+1"
                             : c.type == Counter::Type::MinusOneMinusOne ? "-1/-1"
                             : c.type == Counter::Type::Loyalty          ? "loyalty"
                             : c.type == Counter::Type::Poison           ? "poison"
                             : c.type == Counter::Type::Depletion        ? "depletion"
                             :                                             "counter";
            if (c.count != 0) { snap.counters.push_back({ kind, c.count }); }
        }
        if (p.charge_counters != 0)
        { const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
          snap.counters.push_back({ d && d->params.mana_counters_are_mining ? "mining" : "charge",
                                    p.charge_counters }); }
        if (p.verse_counters  != 0) { snap.counters.push_back({ "verse",  p.verse_counters  }); }
        if (p.storage_counters != 0) { snap.counters.push_back({ "storage", p.storage_counters }); }
        // Spore / quest counters -- see the matching note in main.cpp's board serializer: a human
        // reads a Fungus board by these two numbers, so they must reach the viewer.
        if (p.spore_counters != 0) { snap.counters.push_back({ "spore", p.spore_counters }); }
        if (p.quest_counters != 0) { snap.counters.push_back({ "quest", p.quest_counters }); }
        if (p.time_counters  != 0) { snap.counters.push_back({ "time",  p.time_counters  }); }   // vanishing
        if (p.oil_counters != 0)   { snap.counters.push_back({ "oil", p.oil_counters }); }   // Migloz (Beasts E)

        if (p.controller_index == state.active_player_index) { battlefield_out.push_back(std::move(snap)); }
        else { opp_battlefield_out.push_back(std::move(snap)); }  // Forbidden Orchard tokens / spawns
    }
    for (const Card& c : ap.hand)
    {
        hand_out.push_back(c.m_number);
        if (c.m_is_staged) { staged_out.push_back(c.m_number); }  // exiled-but-playable (Light Up etc.)
    }
    // Autonomous play parks unspent impulse-exile cards outside hand between
    // decision passes. Show those unexpired cards in the same viewer hand/staged
    // snapshots as the human path, which keeps them marked in hand. The zones are
    // disjoint by MergeStagedIntoHand / ReturnStagedFromHand.
    for (const StagedCard& sc : ap.staged_cards)
    {
        if (sc.expiry_turn < state.TurnSeq()) { continue; }
        hand_out.push_back(sc.card.m_number);
        staged_out.push_back(sc.card.m_number);
    }
    for (const Card& c : ap.graveyard)
    {
        graveyard_out.push_back(c.m_number);
    }
}

// DUEL REPLAY DETAIL (GameLogger::BeginOffPhase; LOG ONLY): the upkeep as an "UPKEEP" off-phase on a logger the duel
// replay recorder marked, so what happens there -- an upkeep Worldly Tutor's cast, a Sterling Grove activation, a
// suspended Rift Bolt cast as its last time counter comes off -- is recorded instead of dropped by the phase guard.
// Nothing under it is folded into the digest, and on every other logger (goldfish, untraced duels, digest-only)
// BeginOffPhase declines, so this is a no-op there.
struct UpkeepOffPhase
{
    GameLogger* lg;
    const GameState& st;
    bool open;
    UpkeepOffPhase(GameLogger* l, const GameState& s)
        : lg(l), st(s), open(l != nullptr && l->BeginOffPhase(s.turn_number, "UPKEEP")) {}
    ~UpkeepOffPhase()
    {
        if (!open || !lg->InOffPhase()) { return; }
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(st, bf, hand, obf, gy, staged);
        lg->EndOffPhase(st.ActivePlayer().life, st.Opponent().life, bf, hand, obf, gy, staged);
    }
    UpkeepOffPhase(const UpkeepOffPhase&) = delete;
    UpkeepOffPhase& operator=(const UpkeepOffPhase&) = delete;
};

// ============================================================
// Public API
// ============================================================

int GameEngine::RunGame(GameState& state, int max_turns)
{
    // Capture scry/dig reveals during this real game's resolution. The search/rollout
    // pauses this (RevealLogPause) so only actual game reveals are logged. Restored at
    // scope exit so a thread reused across games never leaks a stale logger.
    struct RevealScope {
        GameLogger* prev;
        RevealScope(GameLogger* l) : prev(g_reveal_logger) { g_reveal_logger = l; }
        ~RevealScope() { g_reveal_logger = prev; }
    } reveal_scope(m_logger);

    m_ai.HandleMulligan(state, max_turns);

    if (m_logger)
    {
        const Player& ap = state.ActivePlayer();
        std::vector<int> nums;
        std::vector<std::string> names;
        for (const Card& c : ap.hand)
        {
            nums.push_back(c.m_number);
            names.push_back(c.m_name);
        }
        m_logger->LogOpeningHand(nums, names);
    }

    int win_turn = PlayOut(state, max_turns);
    // A voided game has no result to report or to learn from, so OnGameEnd is skipped too -- it
    // drives the fidelity oracle, which would otherwise be taught from a truncated game.
    if (gamework::Abandoned()) { return kAbandoned; }
    m_ai.OnGameEnd(state, win_turn);
    return win_turn;
}

void GameEngine::BeginDuelGame(GameState& state, int max_turns)
{
    struct RevealScope {
        GameLogger* prev;
        explicit RevealScope(GameLogger* l) : prev(g_reveal_logger) { g_reveal_logger = l; }
        ~RevealScope() { g_reveal_logger = prev; }
    } reveal_scope(m_logger);
    m_ai.HandleMulligan(state, max_turns);
    if (m_logger)
    {
        const Player& ap = state.ActivePlayer();
        std::vector<int> nums;
        std::vector<std::string> names;
        for (const Card& c : ap.hand) { nums.push_back(c.m_number); names.push_back(c.m_name); }
        m_logger->LogOpeningHand(nums, names);
    }
    m_ai.SetMaxTurns(max_turns);
}

void GameEngine::RunDuelTurn(GameState& state)
{
    // The reveal logger, as RunGame scopes it for the whole game: this real turn's reveals are logged.
    struct RevealScope {
        GameLogger* prev;
        explicit RevealScope(GameLogger* l) : prev(g_reveal_logger) { g_reveal_logger = l; }
        ~RevealScope() { g_reveal_logger = prev; }
    } reveal_scope(m_logger);
    // NON-CLAIRVOYANT DUELS (SideConfig::nc -> the blind search on this side's thread): a reveal this turn (a scry, a
    // look-take dig, a looked-at land, a put-back / Ponder) is decided at the reveal by a search, wherever it happens.
    AIEngine::BlindRealTurnScope blind_choosers(m_ai);
    RunTurn(state);
    // nckeep (duel-nc.md 7.9.6; duelhook::t_track_keep only): a turn of this side that ended with no land played.
    NoteTurnEndLandMiss(state.players[static_cast<std::size_t>(state.active_player_index)]);
    // idea-worlds A (docs/design/duel-idea-worlds.md; duelhook::t_track_unspent only, MTG_DUEL_NC_UNSPENT): the mana this
    // side's untapped sources could still produce at its turn end, the evidence for the unspent-mana factor.
    if (duelhook::t_track_unspent)
    {
        NoteTurnEndUnspent(state.players[static_cast<std::size_t>(state.active_player_index)],
                           AvailableManaPool(state).Total());
    }
}

int GameEngine::PlayOut(GameState& state, int max_turns)
{
    return PlayOutFrom(state, max_turns, ResumeAt::NewTurn);
}

int GameEngine::PlayOutFrom(GameState& state, int max_turns, ResumeAt from)
{
    m_ai.SetMaxTurns(max_turns);
    // MTG_BOTTOM_TRIAL_TRACE: per-turn work units of a bottom trial (diagnostic; reads only).
    struct TrialTrace
    {
        long long id; const GameState& st; int stop; std::vector<long long> u; int res = 0;
        TrialTrace(long long i, const GameState& s, int sa) : id(i), st(s), stop(sa) {}
        ~TrialTrace()
        {
            if (id == 0) { return; }
            std::string o = "[btrial] seed=" + std::to_string(st.game_seed) + " id=" + std::to_string(id)
                          + " stop=" + std::to_string(stop) + " res=" + std::to_string(res)
                          + " turn=" + std::to_string(st.turn_number)
                          + " job=" + (escstats::t_job ? escstats::t_job : "-") + " gi=" + std::to_string(escstats::t_gi)
                          + " u=";
            for (std::size_t k = 0; k < u.size(); ++k) { o += (k ? "," : "") + std::to_string(u[k]); }
            std::fprintf(stderr, "%s\n", o.c_str());
        }
    } ttrace(t_bottom_trial_trace, state, m_stop_after_turn);
    t_bottom_trial_trace = 0;
    auto tnote = [&](int r) { ttrace.res = r; return r; };
    if (ttrace.id) { ttrace.u.push_back(gamework::t_used); }
    m_regular_first_state = nullptr;   // MTG_DUEL_GAINED_EXTRA_ROUND: never carried in from another playout
    // Finish the turn already in progress before the normal fresh-turn loop takes over.
    if (from != ResumeAt::NewTurn)
    {
        RunTurnFrom(state, from);
        if (CheckWinCondition(state))       { return state.turn_number; }
        if (state.ActivePlayer().HasLost() && !PlayerCantLoseGameNow(state, state.active_player_index)) { return -1; }
    }
    // An extra turn owed at the end of round max_turns is still played (it is part of that round:
    // USER 2026-10-26, extra turns do not count toward the turn count). `pending_extra_turns` is 0 for
    // every deck without an extra-turn card, so the guard is the old one there.
    // A FREE turn owed at the end of round max_turns is part of that round too (pending_free_turn; false
    // while MTG_FREE_TURNS is off).
    while (state.turn_number < max_turns || state.pending_extra_turns > 0
           || state.pending_opponent_extra_turns > 0 || state.pending_free_turn)
    {
        if (state.player_lost_on_draw) { return -1; }
        // Extra-turn chain backstop (GameState::TurnSeqCapped; inert unless an extra turn was taken).
        if (state.TurnSeqCapped(max_turns)) { return tnote(-1); }
        // SetStopAfterTurn, in ROUNDS: the game stops once round `stop` is over. An extra turn still owed
        // in round `stop` is PART of that round (extra turns do not count toward the turn count), so it is
        // played: a win there scores `stop` -- a tie of the incumbent the bottom pick reads (AIEngine::
        // BottomCards' `allowed`), or under the strict order (stop = best - 1) a strict improvement. Stopping
        // before it scored such a candidate as unwon (Cyclone seed 1710206 gi205: the bottom-Gyre trial
        // won in the extra turn of Emrakul's cast trigger, round 5, and was cut -- T5 -> T6).
        if (m_stop_after_turn > 0
            && (state.turn_number > m_stop_after_turn
                || (state.turn_number == m_stop_after_turn
                    && state.pending_extra_turns == 0
                    && state.pending_opponent_extra_turns == 0
                    && !state.pending_free_turn)))
        { return tnote(-1); }
        // Stop playing a game that has already been voided. The search bails out of its recursion as
        // soon as the meter trips (SearchBudget::Overrun), but the game itself would otherwise keep
        // running turns on rolled-back lines -- cheap per turn, yet unbounded in count, and every one
        // of them is work spent on a result that will be discarded.
        if (gamework::Abandoned()) { return GameEngine::kAbandoned; }
        // MTG_DUEL_GAINED_EXTRA_ROUND: an extra turn gained during the opponent's turn follows our NEXT round, so it is
        // not part of this one -- past the last round (or the stop round) the game is over, as for an ordinary turn.
        if (m_regular_first_state == &state && state.NextExtraTurnIsOurs()
            && (state.turn_number >= max_turns || (m_stop_after_turn > 0 && state.turn_number >= m_stop_after_turn)))
        { return tnote(-1); }
        RunTurn(state);
        if (ttrace.id) { ttrace.u.push_back(gamework::t_used); }
        // Check opponent loss first: if we dealt lethal and also triggered ourselves to
        // death in the same turn, the win still counts.
        if (CheckWinCondition(state)) { return tnote(state.turn_number); }
        if (state.ActivePlayer().HasLost() && !PlayerCantLoseGameNow(state, state.active_player_index))
        { return tnote(-1); }   // P3: suspended under "can't lose the game this turn" (re-checked next turn)
        // The search refuted every line through max_turns (see GameState::proven_no_win). Not while a
        // control-injection benefit the search cannot see is still to come (an exiled card due back, a tax due to
        // end): the proof was made without it. Inert (false) for every game without ctrl_inject.
        if (state.proven_no_win && ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject()
            && ctrlinject::BenefitPending(state))
        { state.proven_no_win = false; }
        if (state.proven_no_win) { return tnote(-1); }
    }
    return tnote(-1);
}

// ============================================================
// Turn structure
// ============================================================

void GameEngine::RunTurn(GameState& state)
{
    RunTurnFrom(state, ResumeAt::NewTurn);
}

// One turn, entered at `from`. NewTurn is the whole turn (the only entry the real game uses);
// every later entry finishes a turn a rollout was launched part-way through. The step order and
// the early-outs are identical either way -- this is a resume point, not a variant turn.
// Diagnostic only (MTG_PD_STATS=1): count an own death and, for the REAL game, name its turn, so a
// sweep can say how often the executor actually killed us -- the batch's [win] line reads -1 for a
// death and for an ordinary no-win alike. No behaviour.
static void NoteOwnDeath(const GameState& state)
{
    PdStats::Count(PdStats::OwnDeath);
    // g_real_resolution: GameEngine also plays the mulligan-bottoming TRIAL playouts
    // (AIEngine::RolloutWinTurn), whose deaths are hypothetical -- print only the real game's.
    if (PdStats::Enabled() && g_real_resolution)
    {
        // The job's per-slot lever overrides (-1 unset / 0 / 1), so a pooled A/B can attribute a
        // death to its arm: the same seed runs in every arm.
        std::string arm;
        for (int i = heurarm::PD_SECOND_MAIN; i < heurarm::COUNT; ++i)
        { arm += std::to_string(static_cast<int>(heurarm::t_arm[static_cast<std::size_t>(i)])) + ","; }
        std::fprintf(stderr, "[pd-own-death] seed=%llu turn=%d life=%d decked=%d arm=%s\n",
                     static_cast<unsigned long long>(state.game_seed), state.turn_number,
                     state.ActivePlayer().life, state.player_lost_on_draw ? 1 : 0, arm.c_str());
    }
}

// The passive opponent's creatures scheduled for this round (UntapStep's site, and a control-injection `skip`
// round's: the opponent's side of the round still happens when the goldfisher's turn does not).
static void MaterializeOpponentSpawns(GameState& state)
{
    // Materialise any passive opponent creatures scheduled for this turn.
    // Spawns are keyed on the ROUND and arrive at the regular turn's untap only: an extra turn is not
    // a new round (the schedule would otherwise fire twice). Lockstep twin: the rollout's spawn site.
    int opp_index = 1 - state.active_player_index;
    // The schedule keys on the RAW round (GameState::RawRound; == turn_number unless a FREE turn was taken):
    // the opponent took its turns, locked or not, so a free turn is a new raw round and its spawns arrive.
    // The spawn land requirement (freeturn::SpawnMayAppear; MTG_OPP_SPAWN_NEEDS_LAND, USER 2026-11-22): with no land
    // on the opponent's side no token appears. Inert unless the free-turn rule is armed for this deck or the flag is
    // =1. Lockstep twin: the rollout's spawn site.
    if (state.opponent_spawns && !state.in_extra_turn && freeturn::SpawnMayAppear(state))
    for (const OpponentSpawn& spawn : *state.opponent_spawns)
    {
        if (spawn.turn != state.RawRound()) { continue; }

        Card token;
        token.m_name      = std::to_string(spawn.power) + "/"
                          + std::to_string(spawn.toughness) + " Creature";
        token.RehashName();
        token.AddType(CardType::Creature);
        token.m_power     = spawn.power;
        token.m_toughness = spawn.toughness;
        token.m_number    = state.next_opp_spawn_number++;   // stable per-copy id (GameState.h)

        Permanent perm;
        perm.card             = token;
        perm.controller_index = opp_index;
        perm.owner_index      = opp_index;
        // entered_this_turn = false: passive creatures are treated as already present,
        // not subject to summoning sickness (irrelevant since they never attack).
        state.battlefield.push_back(perm);
        // Enter-watchers (Suture Priest / Wardens): a scheduled opponent spawn IS a creature
        // entering under the opponent's control. This site does not run the universal enter
        // cascade, so fire the watchers directly (mirrors the rollout's spawn site, lockstep).
        FireCreatureEnterWatchers(state, opp_index,
                                  static_cast<int>(state.battlefield.size()) - 1);
        // E45 / P27: a spawn is a creature entering under the opponent's control -- an exchange entrant, the passive
        // opponent the chooser (lockstep with the rollout's spawn site). Re-found by number inside; stamp-gated.
        FireExchangeWatchersFor(state, token.m_number);
    }
}

// THE PASSIVE OPPONENT'S END-STEP HALF (both callers: RunTurnFrom's opponent_turn, after the opponent's land drop; and the
// duel driver's RunDeferredOpponentEndStep, at the end of the other side's real turn -- WP9, G5). Lockstep twin: the end
// of SimulateEndAndStartNextTurn's opponent_turn, in the same order. `wave_sweep` false = the duel driver's searched
// "hold" at this end step; every other caller passes true (USER ruling 7, the deck default).
static void OpponentEndStepHalf(GameState& state, bool wave_sweep)
{
    // ...and Maze's End's off-main WIN after a Burgeoning put on their turn (F1 defect 4; rollout twin).
    TryOffMainAltWinActivation(state);
    // Parallax Wave + Opalescence at the OPPONENT's end step (USER ruling 7, the deck default; lock cluster step 4):
    // every targetable opponent creature exiled for good through the self-exile loop, before the rest of the
    // end-step window and so before the lock check below. Deck-gated (deck_has_wave_opal_sweep). Rollout twin.
    if (wave_sweep) { PerformWaveOpalSweep(state); }
    // Sire of Insanity at the OPPONENT's notional end step ("each end step"): after their draw.
    // Our hand is empty by then in this pool (our own end step discarded it), so it is faithful and
    // inert; the opponent discards a dealt hand. Lockstep twin in the rollout; deck-gated.
    freeturn::NoteSireBeforeDiscard(state);   // MTG_FREE_TURN_SIRE_FAIR: the hand Sire meets (rollout twin)
    PerformEndStepDiscardHands(state, state.active_player_index);
    // MORPH at the opponent's end step: its self-sacrifice sweep (inert -- a face-up Firecat died at ours),
    // then the searched flip window (the plan's pin, the human's `face_up` prompt, or beyond the horizon the
    // provider's front). Lockstep twin: SimulateEndAndStartNextTurn's opponent_turn. Deck-gated.
    PerformEndStepSelfSacrifices(state);
    // W1-7: the end-step self-bounce core (S4) at the OPPONENT's end step: Glitterfang ("each") whoever controls it, and a
    // "controller" bouncer (Fleeting Effigy / Reinforced Ronin) that player 1 controls, to its OWNER's hand. Rollout twin:
    // SimulateEndAndStartNextTurn's opponent_turn, same position. Deck-gated (deck_has_endstep_self_sac).
    PerformEndStepSelfBounces(state, 1 - state.active_player_index);
    PerformEndStepDelayedBattlefieldReturns(state);   // W1-7 S5: Norin's return at the opponent's end step (rollout twin)
    // ...and Soulstoke's delayed "sacrifice it at the beginning of the next end step" for a body a previous
    // opponent-end-step window put (only an opponent EXTRA turn reaches one; our own end step swept every other).
    // The window below (flips, then Soulstoke puts) runs after it, so ITS puts meet our end step. Deck-gated.
    if (state.deck_has_eot_tap_put) { PerformEndStepDelayedSacrifices(state); }
    // E46 (control batch 5): "at the beginning of the next end step" delayed returns armed during the opponent's turn
    // come back at THEIR end step (Ilharg's Permanent::return_at_end_step; whoever controls the body, to its owner's
    // hand). Latent for every existing deck: Ilharg arms it only on our turn and our own end step sweeps it, so the
    // walk finds no bit here. One bit test per permanent. Rollout twin: SimulateEndAndStartNextTurn's opponent_turn.
    PerformEndStepDelayedReturns(state);
    PerformOpponentEndStepFaceUp(state);
    // The passive opponent's cleanup discard; Tourach, Dread Cantor counts it (rollout twin: opponent_turn).
    FireOpponentDiscardWatchers(state, 1, opponentdeck::EndOfTurnCleanup(state));
    DayNightTurnBoundary(state);
}

void GameEngine::RunDeferredOpponentEndStep(GameState& state, bool wave_sweep)
{
    struct RevealScope {
        GameLogger* prev;
        explicit RevealScope(GameLogger* l) : prev(g_reveal_logger) { g_reveal_logger = l; }
        ~RevealScope() { g_reveal_logger = prev; }
    } reveal_scope(m_logger);
    OpponentEndStepHalf(state, wave_sweep);
    // The pins this end step consumes (morph / Soulstoke) expire here, as RunTurnFrom expires them after an undeferred one.
    state.scripted_eot_face_up = -1;
}

void GameEngine::RunTurnFrom(GameState& state, ResumeAt from)
{
    const int at = static_cast<int>(from);
    // The passive opponent's turn, run after ours below. Defined up front so a control-injection `skip` round
    // (core/ControlInject.h) can jump past the goldfisher's whole turn straight to it; a lambda definition has
    // no side effects, so where it sits changes nothing else.
    auto opponent_turn = [&]()
    {
        // Their notional turn starts: under a per-turn draw cap every player's draw count restarts
        // (core/DrawCap.h). Deck-gated no-op elsewhere. Lockstep twin in the other world's opponent_turn.
        drawcap::TurnBoundary(state);
        state.ephara_creature_entered_last_turn = state.ephara_creature_entered_this_turn;
        state.ephara_creature_entered_this_turn = false;
        state.compressed_opponent_upkeep = true;
        PerformMogisOpponentUpkeep(state);
        if (OpponentHasLost(state)) { state.compressed_opponent_upkeep = false; return; }
        PerformEpharaUpkeep(state);
        state.compressed_opponent_upkeep = false;
        if (state.player_lost_on_draw) { return; }
        // Asylum Visitor at THE OPPONENT'S upkeep (Vampires A1), which precedes their notional draw below.
        // A no-op unless the opponent was dealt a hand and holds none. Lockstep twin: the rollout's.
        if (!PerformOpponentUpkeepHellbentDraw(state)) { MarkLostOnDraw(state); }
        // P26: our Curses on the opponent fire at THEIR upkeep (Curse of Thirst / Cruel Reality / Curse of Surveillance /
        // Curse of Unbinding), before their notional draw. On a duel side's REAL state only the ones whose process this
        // is resolve (Surveillance: ours; the rest resolve in the enchanted side's own upkeep) -- EpuResolvesHere.
        // A no-op for every deck without a player Aura. Lockstep twin: SimulateEndAndStartNextTurn's opponent_turn.
        PerformOpponentUpkeepCurses(state);
        if (OpponentHasLost(state) || state.player_lost_on_draw) { return; }
        // The passive opponent's notional draw for THEIR turn, which falls between ours (see
        // core/OpponentDeck.h for why here, and why that makes a deck-out's win turn OUR turn).
        // No-op for every deck that was not dealt an opponent library. Lockstep with the rollout's
        // TurnSolver::SimulateEndAndStartNextTurn.
        opponentdeck::EndOfTurnDraw(state);
        if (!state.opponent_decked) { DrawHowlingMineCards(state, 1 - state.active_player_index); }
        if (!state.opponent_decked) { ResolvePassiveOpponentLandTurn(state); }
        // DUEL (docs/design/duel-s1-plan.md 6.1): inside a duel side's LOOKAHEAD (a rollout on this engine; never the
        // real game, whose opponent attacks in its own state), the projected opponent attacks. Null everywhere else.
        // Lockstep twin: SimulateEndAndStartNextTurn's opponent_turn.
        if (duelhook::t_opp_combat != nullptr && m_ai.InRolloutForCtrlInject() && !duelhook::t_opp_combat(state))
        { return; }
        // WP9 (G5): on a duel side's real state the opponent's turn is REAL and is played in its own state after this
        // returns; its end step comes after it. The end-step half below is owed to the driver (RunDeferredOpponentEndStep).
        if (m_duel_real_side && !m_ai.InRolloutForCtrlInject()) { ++m_deferred_opp_end_steps; return; }
        OpponentEndStepHalf(state, /*wave_sweep=*/true);
    };
    // ...and the CONTROL-EFFECT INJECTION's record of it (ctrl_record's opp_turn_life / kill_on_opp_turn; record
    // only, inert unless the job set ctrl_inject / ctrl_record): what the opponent's own turn did to its life, and
    // whether it lost there. Both call sites below go through this.
    auto opponent_turn_recorded = [&]()
    {
        const bool rec = ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject();
        const int  life0 = rec ? state.Opponent().life : 0;
        const bool lost0 = rec && OpponentHasLost(state);
        {
            // ctrl_log_cards (core/ControlSched.h): this turn's events are side=opp. Inert unless armed (real state).
            ctrlsched::OppTurnScope _ctrl_sched(state);
            opponent_turn();
        }
        if (rec) { ctrlinject::OnOpponentTurn(state, life0, lost0); }
    };
    // ctrl_log_cards (core/ControlSched.h): the schedule log's checkpoints between the steps of our turn, so a listed
    // permanent's enter / leave is stamped with the step's round. Read-only; inert unless a job armed it.
    auto sched_sync = [&]() { if (ctrlsched::On(state) && !m_ai.InRolloutForCtrlInject()) { ctrlsched::Sync(state); } };
    // MTG_FREE_TURN_REACH_AUDIT: the opponent's hand as OUR turn starts (empty unless the audit is on; no behaviour).
    std::vector<int> reach_hand_at_start;
    bool ctrl_skipped = false;   // a control-injection `skip` took this round's goldfisher turn
    if (from == ResumeAt::NewTurn)
    {
        // On the draw, their first turn precedes ours. They skip that draw,
        // but play a land and may crack a fetch while our instants are live.
        if (state.turn_number == 0 && state.opponent_plays_lands && !state.on_the_play)
        {
            ResolvePassiveOpponentLandTurn(state);
            state.opponent_searched_library_this_turn = false;
        }
        reach_hand_at_start = freeturn::ReachAuditHandAtTurnStart(state);   // after the opponent's turn-0 drop
        AIEngine::LandDrawCensusBeginTurn();   // MTG_LANDDRAW_CENSUS (diagnostic only; no-op unless set)
        // ++turn_number, or (a pending extra turn) ++extra_turns_taken with the round unchanged.
        // Lockstep twin: SimulateEndAndStartNextTurn. Identical to ++turn_number for every other deck.
        // An extra turn gained during the opponent's turn just played (MTG_DUEL_GAINED_EXTRA_ROUND, set below at the
        // end of the previous call) follows this ordinary new round instead.
        const bool regular_first = m_regular_first_state == &state && state.NextExtraTurnIsOurs();
        m_regular_first_state = nullptr;
        state.AdvanceTurnCounter(regular_first);
        // play-event turn_seq stamp (GameLogger.h): turns taken beyond the round, extra AND free turns.
        g_play_extra_turns_taken = state.extra_turns_taken + state.free_turns_taken;
        freeturn::EmitFreeTurnEvent(state);   // a no-op unless this turn is a free turn (MTG_FREE_TURNS)
        if (state.in_extra_turn)
        {
            EmitPlayEvent(state.turn_number, "extra_turn",
                          "\xE2\x8F\xB3 Extra turn begins (turn " + std::to_string(state.turn_number)
                          + ", extra " + std::to_string(static_cast<int>(state.extra_turns_taken)) + ")");
        }
        // CONTROL-EFFECT INJECTION (core/ControlInject.h): inert unless a batch job set ctrl_inject / ctrl_record.
        // The REAL game only (never a mulligan trial or rollout on this engine), at the first turn of each new
        // round. A change makes every queued plan stale: the committed line is dropped and the turn re-searched.
        // A `skip` round is an opponent's extra turn: the goldfisher takes no part of it, and the opponent's own
        // turn of that round still follows (ctrl_skipped_round below).
        if (ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject() && !state.InSameRoundTurn())
        {
            const ctrlinject::RoundStart rs = ctrlinject::OnRoundStart(state);
            if (rs.changed) { m_ai.DropCommittedLineForCtrlInject(); }
            if (rs.skip)
            {
                // The opponent's scheduled creatures of this round still arrive (they are its side of the
                // round, not part of our turn); Forbidden Orchard's Spirits do not (no Orchard was tapped).
                MaterializeOpponentSpawns(state);
                TypeStaticsSbaCheckpoint(state);
                ctrl_skipped = true;
                goto ctrl_skipped_round;
            }
        }
        UntapStep(state);
        // ...and a `tap` effect (a land tapped down at upkeep) after the untap step, before the upkeep.
        if (ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject() && !state.InSameRoundTurn()
            && ctrlinject::OnAfterUntap(state))
        { m_ai.DropCommittedLineForCtrlInject(); }
        {
            const UpkeepOffPhase upkeep_log(m_logger, state);   // DUEL REPLAY DETAIL (log only)
            UpkeepStep(state);   // includes UpkeepTail
        }
        sched_sync();
    }
    else if (at <= static_cast<int>(ResumeAt::UpkeepTail))
    {
        // Resumed from inside the Vial charge loop: finish the upkeep the caller interrupted.
        const UpkeepOffPhase upkeep_log(m_logger, state);   // DUEL REPLAY DETAIL (log only)
        UpkeepTail(state);
    }
    if (duelhook::TurnOver()) { return; }
    if (at <= static_cast<int>(ResumeAt::Draw))
    {
        DrawStep(state);
        if (state.player_lost_on_draw) { return; }
        sched_sync();
        // DUEL WINDOW, DRAW STEP (core/DuelResponseHooks.h, WP10d; null outside a duel side's real turn): after the draw,
        // before the first main phase (CR 504.2), where the other side acts before any sorcery-speed spell of ours.
        duelcensus::Note(state, duelcensus::Ev::Draw);   // WP-S0 census (logging only)
        if (duelhook::t_priority != nullptr)
        {
            duelhook::PrioritySite site;
            site.window = duelhook::Window::DrawStep;
            if (duelhook::t_priority(state, site)) { m_ai.DropCommittedLineForCtrlInject(); }
            if (duelhook::TurnOver()) { return; }   // the response ended the game (CR 704.5a)
        }
    }
    if (at <= static_cast<int>(ResumeAt::Main1)) { MainPhase(state, /*is_pre_combat=*/true); sched_sync(); }
    // A duel window whose response ended the game (core/DuelResponseHooks.h TurnOver, CR 704.5a): the turn stops at
    // each step boundary below. False in every game in which no duel response was taken.
    if (duelhook::TurnOver()) { return; }
    // A main phase that killed the opponent ends the game here (CR 704.5a / 104.3a), exactly like
    // the post-combat check below. Without it a main-1 kill (Walking Ballista pings, a Heliod loop)
    // still played combat: the win turn was unchanged, but the final life totals were wrong and the
    // viewer asked the human for lifelink-trigger Heliod targets in a game that was already over
    // (LifegainHeliodCombo claude-play sweep, seeds 95004/95010/95013/95016/95017/95019). Checked
    // before own death: opp-loss wins even if we also died. Lockstep twin: SimulateToEndImpl.
    if (CheckWinCondition(state)) { return; }
    // OWN DEATH (own_death_live decks only -- Prevent Damage, or MTG_OWN_DEATH_ALL): a main phase
    // that killed us ends the game here (CR 704.5a), before combat could gain the life back
    // (a lifelinking Faithmender) or deal the opponent a now-meaningless lethal. PlayOutFrom then
    // reads HasLost and returns the loss. The rollout's twin is in SimulateToEndImpl.
    if (state.own_death_live && !CheckWinCondition(state) && SelfHasLost(state))
    { NoteOwnDeath(state); return; }
    if (at <= static_cast<int>(ResumeAt::Combat))
    {
        // Moraug, Fury of Akoum: the additional combats main 1's landfalls queued come FIRST, each untapping
        // our creatures at its beginning; the regular combat after them does not untap (Scryfall ruling
        // 2020-09-25). No main phase between them. Lockstep with TurnSolver's SimulateCombat wrapper.
        // CONTROL-EFFECT INJECTION (core/ControlInject.h): the beginning-of-combat point, before attackers are
        // declared -- an `at=combat` board effect, a live `wave` (an instant-speed exile of a creature that would
        // attack, e.g. one cast with haste in main 1). REAL game only; inert unless a job set ctrl_inject.
        if (ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject() && ctrlinject::OnBeginCombat(state))
        { m_ai.DropCommittedLineForCtrlInject(); }
        if (RunQueuedExtraCombats(state)) { return; }
        CombatPhase(state);
        sched_sync();
        if (duelhook::TurnOver()) { return; }
        // State-based action (CR 704.5a / 104.3a): a player at 0 or less life loses
        // immediately -- before its controller gets priority for the post-combat main. Without
        // this check the turn would continue and a post-combat lifegain could "un-kill" a dead
        // opponent (e.g. Swords to Plowshares' controller-lifegain rider once a Tainted Remedy
        // has left), pushing the realised win to a later turn than the search (which checks
        // opp.life <= 0 right after combat, SimulateToEndImpl) predicts. Mirrors the leaf so the
        // executor realises the win the search commits. Opp-loss wins even if we also died this
        // turn (CheckWinCondition is the opponent's loss; PlayOut handles our own loss after).
        if (CheckWinCondition(state)) { return; }
    }
    if (at <= static_cast<int>(ResumeAt::Main2)) { MainPhase(state, /*is_pre_combat=*/false); sched_sync(); }
    if (duelhook::TurnOver()) { return; }
    if (state.own_death_live && !CheckWinCondition(state) && SelfHasLost(state))
    { NoteOwnDeath(state); return; }
    // ...and the ones main 2 queued run after it, before the end step (no main phase follows them).
    if (RunQueuedExtraCombats(state)) { return; }
    // MTG_LANDDRAW_CENSUS (diagnostic only, a no-op unless set): did this turn's dig chain draw a
    // land with the drop open and end with the drop unused? Read before the end step changes nothing.
    AIEngine::LandDrawCensusEndTurn(state);
    // The executor's crossing node: a Profane Tutor fetch due at the next upkeep that the
    // committed line left unpinned is searched here, before the crossing (no-op for every other deck / rollouts).
    m_ai.DecideCrossingFetch(state);
    if (at <= static_cast<int>(ResumeAt::End))
    {
        EndStep(state);
        // DUEL RESPONSE WINDOW at the end step (core/DuelResponseHooks.h; null outside a duel side thread's real
        // turn): the other side may cast Force of Vigor. The queued plan is stale if it did.
        if (duelhook::t_end_step_response != nullptr && duelhook::t_end_step_response(state))
        { m_ai.DropCommittedLineForCtrlInject(); }
        // DUEL WINDOW, END STEP (core/DuelResponseHooks.h, WP10a): the generalised window, after the Force window.
        duelcensus::Note(state, duelcensus::Ev::EndStep);   // WP-S0 census (logging only)
        if (duelhook::t_priority != nullptr)
        {
            duelhook::PrioritySite site;
            site.window = duelhook::Window::EndStep;
            if (duelhook::t_priority(state, site)) { m_ai.DropCommittedLineForCtrlInject(); }
            if (duelhook::TurnOver()) { return; }   // the response ended the game (CR 704.5a): no cleanup step
        }
    }
    CleanupStep(state);
    sched_sync();
ctrl_skipped_round:
    state.boundary_dredge_active = true;
    state.scripted_boundary_dredge_cursor = 0;
    // EXTRA TURN NEXT (pending_extra_turns > 0): the opponent takes NO turn before it, so neither
    // their upkeep nor their notional draw happens (CR 500.7: the extra turn is taken directly after
    // this one). Lockstep twin: SimulateEndAndStartNextTurn. 0 for every deck without the card.
    while (state.NextExtraTurnIsOpponent() && !state.opponent_decked)
    {
        state.ConsumeOpponentExtraTurn();
        opponent_turn_recorded();
    }
    // FREE TURNS (MTG_FREE_TURNS; core/FreeTurns.h): the opponent's regular turn ended -- if it ended LOCKED,
    // our next turn keeps the round (pending_free_turn, consumed by AdvanceTurnCounter). Lockstep twin:
    // SimulateEndAndStartNextTurn. A no-op with the flag off.
    freeturn::ReachAuditHandAtTurnEnd(state, reach_hand_at_start);   // MTG_FREE_TURN_REACH_AUDIT (no behaviour)
    bool regular_first = false;   // MTG_DUEL_GAINED_EXTRA_ROUND (twin: SimulateEndAndStartNextTurn's)
    if (!state.NextExtraTurnIsOurs() && !state.opponent_decked)
    {
        const int reach_audit = freeturn::ReachAuditBefore(state);   // MTG_FREE_TURN_REACH_AUDIT (no behaviour)
        opponent_turn_recorded();
        freeturn::NoteOpponentTurnEnd(state);
        freeturn::ReachAuditAfter(state, reach_audit);
        // Only the duel lookahead's opponent turn (the hook runs in rollouts only) can gain us an extra turn.
        regular_first = duelhook::t_opp_combat != nullptr && m_ai.InRolloutForCtrlInject()
                        && state.NextExtraTurnIsOurs() && DuelGainedExtraRoundOn();
        if (regular_first) { m_regular_first_state = &state; }
    }
    // Heap Gate's last-chance Treasure (Maze's End P5, MTG_MAZE_HEAP_STRICT; a no-op unless the lever is on): the
    // last point before our untap step, after every off-main activation. Rollout twin, same position.
    PerformLastChanceTreasure(state);
    // A pin no opponent end step consumed (an extra turn of ours) expires here -- unless the end step is owed to the duel
    // driver (WP9), which consumes it there (RunDeferredOpponentEndStep). Goldfish never defers.
    if (m_deferred_opp_end_steps == 0) { state.scripted_eot_face_up = -1; }
    state.scripted_crossing_lands = -1;   // Manabond / Burgeoning pin (I3): consumed by this crossing, expires here
    state.scripted_opp_reaction.clear();  // W3-HOLD: the crossing's reaction pin (consumed by the duel hook), expires here
    state.ephara_creature_entered_last_turn = state.ephara_creature_entered_this_turn;
    state.ephara_creature_entered_this_turn = false;
    // DAY / NIGHT turn-based check (CR 726.3a) for the opponent's notional untap and our next one
    // (Brutal Cathar). Lockstep with SimulateEndAndStartNextTurn; no-op unless a daybound card set it.
    if (state.NextExtraTurnIsOurs() && !regular_first) { DayNightTurnBoundary(state); }   // the opponent's turn ran it
    // CONTROL-EFFECT INJECTION's per-round record (the damage curve): the state at the end of the round.
    if (ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject()) { ctrlinject::OnTurnEnd(state, ctrl_skipped); }
}

void GameEngine::UntapStep(GameState& state)
{
    state.phase = Phase::Beginning;
    state.step  = Step::Untap;
    state.opponent_lost_life_this_turn = false;
    // DUEL (WP8, R2-16): the other side's searches since our last turn count as this turn's (its turn is folded into
    // ours the way the goldfish opponent's land turn is). Always false outside a duel.
    state.opponent_searched_library_this_turn = state.duel_opp_searched;
    state.duel_opp_searched = false;
    state.players_cant_gain_life_this_turn = false;
    state.damage_cant_be_prevented_this_turn = false;
    state.turn_player_locks = 0;           // P3: Everybody Lives!'s this-turn locks (lockstep w/ SimulateEndAndStartNextTurn)
    state.turn_player_locks2 = 0;          // P24: Veil of Summer's uncounterable lock (lockstep w/ SimulateEndAndStartNextTurn)
    for (Player& pl : state.players)       // P24: Veil's per-turn records (lockstep w/ SimulateEndAndStartNextTurn)
    { pl.colors_cast_this_turn = 0; pl.hexproof_from_colors_this_turn = 0; }
    state.noncreature_cast_lock = false;   // Ranger-Captain's lock lasts one turn (WP10d; lockstep w/ TurnSolver)
    state.all_cast_lock_mask = 0;          // P11 cast lock (core/CastLock.h; lockstep w/ TurnSolver's turn advance)
    state.cant_attack_mask   = 0;          // P11 no-attack rider (kicked Orim's Chant / Oriss; same lockstep)
    state.creature_died_this_turn = false;   // morbid resets each turn (lockstep w/ SimulateEndAndStartNextTurn)
    state.permanent_left_under_control_this_turn = false;
    state.player_dealt_damage_this_turn = {};   // Needle Drop's damaged-this-turn (lockstep w/ SimulateEndAndStartNextTurn)
    state.combat_damage_prevented_this_turn = false;   // Kami of False Hope (lockstep w/ SimulateEndAndStartNextTurn)
    state.jaya_attack_mark = 0;   // CARDS4 Jaya -2: "this turn" (lockstep w/ SimulateEndAndStartNextTurn)
    ClearFlashbackGrants(state);   // P5 Snapcaster: "until end of turn" (CleanupStep clears it; lockstep twin below too)
    state.ripple_script = RippleScript{};    // the ripple chain script is turn-scoped (lockstep twin: SimulateEndAndStartNextTurn)
    state.noncombat_damage_received_this_turn = {};
    state.pending_incinerator_damage.clear();
    CrossManaBoundary(state, state.active_player_index);
    state.spells_cast_this_turn = 0;    // STORM counter resets each turn (lockstep w/ SimulateEndAndStartNextTurn); no-op for non-storm decks
    state.duel_exch_casts_this_turn = 0;   // S1 (duel-stage2-dragonstorm.md): the exchange's casts reset with it (same lockstep)
    state.mv_cast_this_turn     = 0;    // CFT damage accumulator resets with its pair
    DrainPendingZeroToughness(state);   // safety net: a 0/0 Walking Ballista entrant (lockstep w/ the rollout)
    DrainPendingSelfBounces(state);     // safety net: an off-cascade bounce (e.g. off-suspend Dragon) lands by turn start
    DrainPendingEtbBounces(state);      // safety net (Sea Creatures I4): an off-cascade Brinelin entry resolves by turn start
    DrainPendingLookTop(state);         // safety net (lockstep w/ SimulateEndAndStartNextTurn): a watcher-only entry's Risen Reef trigger
    DrainPendingSagaEnters(state);      // safety net (lockstep w/ SimulateEndAndStartNextTurn): Saga enters take their counter by turn start
    SweepOrphanedAuras(state);          // CR 704.5m SBA checkpoint (lockstep w/ SimulateEndAndStartNextTurn)
    TypeStaticsSbaCheckpoint(state);    // Enchanted Evening / Opalescence SBA safety net (lockstep w/ SimulateEndAndStartNextTurn)
    state.casts_remaining_this_turn = -1; // Irencrag "one more spell" budget clears each turn (see GameState); no-op for non-restrictor decks
    state.hand_size_at_combat   = -1;   // post-combat productivity markers are per turn (see GameState);
    state.battlefield_at_combat = -1;   // -1 = no combat yet this turn = "assume productive"
    state.scripted_cheat_choice = -1;   // searched Lackey put is per-turn (lockstep w/ SimulateEndAndStartNextTurn)
    state.scripted_prophets_sac.clear();
    state.scripted_prophets_sac_cursor = 0;
    state.scripted_combat_reflect.clear();   // searched combat-time reflection pins are per-turn (same lockstep)
    ExchangeTailTurnStart(state);            // P27-X gap 1: Confusion's exchange tail expiry (same lockstep)
    state.scripted_fling_victim = -1;   // searched Flinger victim is per-turn (same lockstep)
    state.eot_attack_draw_n = 0;        // Summon: Leviathan's until-EOT attack draws end with the turn (same lockstep)
    state.scripted_tectonic_mode = -1;  // searched Tectonic mode is per-turn (same lockstep)
    state.scripted_grace_choice = -1;   // searched Abiding Grace pin is per-turn (same lockstep)
    state.scripted_athreos_coin = -1;   // searched Shroud-Veiled end-step target is per-turn
    state.scripted_tectonic_keep = -1;  // ...and its mode-B keep pin (same lockstep)
    state.scripted_bruna_gather = -1;   // searched Bruna gather subset is per-turn (same lockstep)
    state.scripted_combat_aura_swap = -1;   // searched Arcanum Wings combat swap (same lockstep)
    state.scripted_combat_aura_swap_in = -1;   // ...and its fixed Aura (human deferred swap)
    state.scripted_attack_land_search = -1;    // searched Primeval Titan attack pick (same lockstep)
    state.scripted_early_ondemand_crack = false;
    state.pending_extra_combats = 0;   // Moraug: drained every turn; a turn boundary never carries one
    state.scripted_combat_land_search_crack = -1;   // ...and the in-combat Khalni crack (same lockstep)
    state.scripted_combat_landfall_target = -1;     // ...and the combat landfall-target rank (same lockstep)
    state.scripted_combat_transform = -1;           // ...and Bloodline Keeper's combat transform (same lockstep)
    state.scripted_militia_pride_pay = -1;
    state.scripted_mihail_pay_choice.Clear();
    state.scripted_mihail_trigger_ordinal = 0;
    state.scripted_attack_put = -1;     // Ilharg's searched attack put (same lockstep)
    // The turn's searched legend-rule keep ends; the NEXT-UPKEEP pin (Boars LK3) becomes the keep in force until the end
    // of the upkeep (LegendKeepCloseUpkeep, the end of UpkeepTail). Lockstep twin in SimulateEndAndStartNextTurn.
    LegendKeepOpenUpkeep(state);
    state.scripted_attack_attach = -1;  // searched Raubahn attack attach (same lockstep)
    state.scripted_attack_reanimate = -1;  // searched Thunderkin Awakener return (same lockstep)
    state.scripted_attack_choose_mode = -1;  // searched Elder Gargaroth mode (same lockstep)
    state.scripted_attack_destroy = -1;      // W1-7 searched Cityscape Leveler attack target (same lockstep)
    state.scripted_combat_dig = -1;     // searched Garruk's Harbinger dig rank (same lockstep)
    state.scripted_trigger_ext = -1;    // P1b destroy ordinals 1..4 + P18 Monument cleanup ranks (same lockstep)
    state.scripted_fb_hold = -1;        // searched banked-hold rank (MTG_FB_HOLD_SEARCHED; same lockstep)
    // (scripted_upkeep_land_search is NOT cleared here: it is read at the upkeep that follows.)
    Player& ap = state.ActivePlayer();
    ap.lands_played_this_turn    = 0;
    ap.bonus_land_drops_this_turn = StaticExtraLandDrops(state, state.active_player_index);   // Exploration (I3); 0 elsewhere
    // Backstop for the Niv loop's watermark, which resets just below: a draw no earlier flush saw
    // (none exists today) still resolves its triggers instead of being forgotten. Lockstep w/ the
    // rollout's reset. No-op without the loop.
    if (state.deck_has_draw_ping) { ResolveDrawTriggers(state); }
    ap.cards_drawn_this_turn     = 0;   // Fists of Flame drawn-count resets each turn (lockstep w/ SimulateEndAndStartNextTurn)
    ap.first_draw_card_number_this_turn = 0;
    drawcap::TurnBoundary(state);       // ...and, under a per-turn draw cap, the opponent's count too (same lockstep)
    ap.pending_miracle_card_number = 0;
    state.keranos_first_own_draw_seen = false;
    state.draw_trigger_mark      = 0;   // ...and the Niv draw-trigger watermark with it (same lockstep)
    ap.life_gained_this_turn     = 0;   // Fortifying Draught lifegain-count resets each turn (same lockstep)
    ap.cards_cycled_or_discarded_this_turn = 0;   // Hollow One cycle/discard count (same lockstep)
    ap.equip_activated_this_turn = false;         // Kili's waiver is per TURN (same lockstep)
    ap.land_entered_this_turn    = false;         // Rest for the Weary's landfall history (same lockstep)
    state.hedron_mill_trigger_ordinal = 0;
    // DESCEND's baseline (The Mycotyrant). A REBASE, not a reset to 0 -- descend is "this turn", so
    // the snapshot has to follow the graveyard rather than clear (same lockstep w/
    // SimulateEndAndStartNextTurn). It must be refreshed AFTER the previous turn's end step has
    // read it, which both sites satisfy: the executor's EndStep is a whole turn earlier, and the
    // rollout's twin runs PerformEndStepLifegainTokens before reaching this line.
    ap.gy_size_at_turn_start = static_cast<int>(ap.graveyard.size());
    RefreshDevotionCreatures(state);    // Heliod's devotion gate: per-turn correctness ceiling (lockstep w/ rollout)
    RefreshReconfigureCreatures(state);   // reconfigure (Lizard Blades): a departed host frees its piece -- RefreshReconfigureCreatures
    RefreshCityBlessing(state);         // ascend backstop for any non-cascade board change (lockstep w/ rollout)
    RefreshStoriedLatch(state);         // storied backstop, same contract (lockstep w/ rollout)
    // WP20 (duel tap model only; 0 elsewhere): the Orchards still untapped BEFORE this untap -- the ones that could
    // gift-tap at the end of the opponent's turn. Lockstep twin in SimulateEndAndStartNextTurn.
    const int duel_orchards_pre = DuelOrchardsUntapped(state, state.active_player_index);
    // Rimescale Dragon's static ("Creatures with ice counters on them don't untap during their
    // controllers' untap steps"). Two cheap gates before any lookup: only consulted when some
    // permanent actually has an ice counter AND a source with the param is out -- every other
    // deck pays one int-test per untap. Lockstep twin in SimulateEndAndStartNextTurn.
    bool ice_locks = false;
    {
        bool any_ice = false;
        for (const Permanent& p : state.battlefield)
        { if (p.ice_counters > 0) { any_ice = true; break; } }
        if (any_ice)
        {
            for (const Permanent& p : state.battlefield)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d && d->params.ice_counters_dont_untap) { ice_locks = true; break; }
            }
        }
    }
    for (Permanent& p : state.battlefield)
    {
        if (p.controller_index == state.active_player_index)
        {
            // The ice lock stops the UNTAP only; summoning sickness and per-turn flags still
            // clear (the permanent is not phased out, it just stays tapped).
            // EXERT (CR 701.38) consumes exactly one untap step, so the flag is CLEARED whether
            // or not it actually held anything tapped -- an exerted permanent that somehow untapped
            // by other means must not stay flagged. Checked alongside the Rimescale ice lock: both
            // are per-permanent reasons not to untap. Lockstep pair; see Permanent::skip_next_untap.
            // A main-2 Colossification tap that was responded to (etb_tap_pending) is realised
            // here first, so the untap below treats it exactly like a real tap (exert included).
            if (p.etb_tap_pending) { p.tapped = true; p.etb_tap_pending = false; }
            const bool exert_holds = p.skip_next_untap;
            p.skip_next_untap = false;
            if (!exert_holds && !(ice_locks && p.ice_counters > 0 && p.card.IsCreature())
                && !SkipsUntapStep(state, p))   // W1-2: Goblin Sharpshooter (lockstep pair)
            { p.tapped = false; }
            p.entered_this_turn = false;
            p.fresh_hold_exempt = false;   // meaningful only with entered_this_turn (Permanent.h)
            p.gained_control_this_turn = false;   // control-change sickness clears on YOUR untap (CR 302.6)
            p.storage_hold_this_turn = false;  // #6: the tap-vs-charge hold is a per-turn human choice
            p.colored_cast_lifegain_used_this_turn = false;   // Ancient Cornucopia once-each-turn
            p.lifegain_counters_used_this_turn = false;   // Nykthos Paragon once-each-turn (PER COPY)
            p.once_per_turn_used = false;                 // Stromkirk Condemned once-each-turn (PER COPY)
            p.SetMonumentModesChosen(0);                  // P18 Monument to Endurance modes (PER COPY)
            p.landfall_resolved_once  = false;            // Scythecat Cub's "second time this turn" (PER COPY)
            p.landfall_resolved_twice = false;
            p.SetAttacksThisTurn(0);                       // Moraug's per-turn attack count (PER COPY)
            p.storied_draw_used_this_turn      = false;   // Kili once-each-turn draw (PER COPY)
            p.loyalty_activated_this_turn = false;   // planeswalkers: one loyalty ability per turn
        }
    }
    // P16 Karn, the Great Creator +1 ("until your next turn"): the animation it gave ends as its controller's turn
    // begins (CR 611.2b), before anything in this turn can see it. Lockstep twin: the rollout's SimulateEndAndStartNextTurn untap. One bool test for every deck
    // without a type static (Karn's +1 stamps one: CtlLayerBits).
    if (state.deck_has_type_statics) { ExpireMvAnimations(state, state.active_player_index); }
    ExpireWalkerDeterrents(state, state.active_player_index);   // Gorgons: Vraska +1 ends (lockstep twin in the other world)
    // Maelstrom Archangel: an unspent banked free cast expires with the turn (lockstep with the
    // rollout's per-turn reset).
    state.free_casts_available = 0;

    MaterializeOpponentSpawns(state);

    // Forbidden Orchard: one opponent 1/1 Spirit per Orchard the active player controls this turn
    // (assume each is tapped for mana). Same point + order as the rollout (TurnSolver SimulateToEnd)
    // so the executor and the search stay in lockstep. On-play copies are handled in TryPlaySpecificLand.
    // WP20: on a duel side under the tap model, the end-of-opponent's-turn gift taps instead (SpellEffects.h).
    if (duelhook::t_orchard_tap) { SpawnDuelOrchardEndStepGifts(state, duel_orchards_pre); }
    else                         { SpawnForbiddenOrchardTokensTurnStart(state); }
    // ENCHANTED EVENING + OPALESCENCE: a spawn body (and an Orchard Spirit) is a definition-less token of mana value
    // 0 -- under both statics a 0/0 enchantment creature, dead to the toughness SBA as it appears (these sites push
    // directly, no enter cascade). Lockstep twin: the rollout's spawn site. A no-op without deck_has_type_statics.
    TypeStaticsSbaCheckpoint(state);
}

void GameEngine::UpkeepStep(GameState& state)
{
    state.step = Step::Upkeep;
    // Gorgons: Reaper of the Wilds' scries owed from the other side's duel turn (ResolvePendingDeathScries): those
    // triggers resolved during that turn, so they come before every upkeep trigger. A no-op without the debt. Lockstep
    // twin: SimulateEndAndStartNextTurn.
    ResolvePendingDeathScries(state);
    // Gorgons: Damia, Sage of Stone's refill to seven -- FIRST among our upkeep triggers (the controller's dominant
    // order: every later upkeep draw adds on top). Here at the top of UpkeepStep, so a ResumeAt::UpkeepTail resume never
    // re-runs it. A no-op without the param. Lockstep twin: SimulateEndAndStartNextTurn.
    if (!PerformUpkeepDrawToHandSize(state)) { MarkLostOnDraw(state); return; }
    PerformEpharaUpkeep(state);
    if (state.deck_has_turn_gods) { FlushKeranosTriggers(state); }
    if (state.player_lost_on_draw) { return; }

    // P25 Arcane Denial's DELAYED NEXT-UPKEEP DRAWS (ResolvePendingUpkeepDraws, SpellEffects.h): owed from the previous
    // turn, resolved at the top of the next upkeep, just before Asylum Visitor (our triggers, our order). The searched
    // "may draw" rank rides GameState::scripted_upkeep_may_draw. A no-op (and the pin stays -1) for every deck without
    // the card. Lockstep twin: SimulateEndAndStartNextTurn.
    if (!ResolvePendingUpkeepDraws(state)) { MarkLostOnDraw(state); }
    if (state.player_lost_on_draw) { return; }
    // Asylum Visitor (Vampires A1): FIRST among our upkeep triggers -- see PerformUpkeepHellbentDraw.
    // Here at the top of UpkeepStep, so a ResumeAt::UpkeepTail resume never re-runs it. An empty-library
    // draw loses exactly as the draw step's. Lockstep twin: SimulateEndAndStartNextTurn.
    if (!PerformUpkeepHellbentDraw(state)) { MarkLostOnDraw(state); }
    // W1-4: Squee's return + Phyrexian Arena's draw/loss, right after Visitor (lockstep twin: SimulateEndAndStartNextTurn).
    if (!state.player_lost_on_draw && !PerformUpkeepDrawLossAndSelfReturn(state)) { MarkLostOnDraw(state); }   // + P3 lock
    if (state.deck_has_turn_gods) { FlushKeranosTriggers(state); }

    // Suspend (Lotus Bloom): at the controller's upkeep, remove one time counter from each suspended
    // card and CAST off suspend any whose last counter is now gone (arrive_turn <= this turn). Runs
    // after UntapStep, so the arrived artifact is untapped and available this turn. Mirrors the rollout
    // (SimulateEndAndStartNextTurn) -> lockstep. No-op for every deck without a suspended card.
    // The executor's suspended-tutor RESOLUTION node: an uncovered search this upkeep meets
    // (a ripple free copy no crossing could foresee) is searched where it resolves. Installed for THIS state only
    // (every copy a search makes has another address); inert for every deck without a suspended tutor.
    {
        struct RealStutNodeScope
        {
            RealStutNodeFn fn; void* owner; const GameState* st;   // the enclosing game's (a bottom trial nests)
            RealLandNodeFn land_fn; void* land_owner; const GameState* land_st;
            RealReboundNodeFn rb_fn; void* rb_owner; const GameState* rb_st;   // REBOUND (Consuming Vapors)
            RealSuspendBurnNodeFn sb_fn; void* sb_owner; const GameState* sb_st;   // SUSPENDED BURN (Rift Bolt)
            RealStutNodeScope(AIEngine* ai, const GameState* s)
                : fn(t_real_stut_node), owner(t_real_stut_owner), st(t_real_stut_state),
                  land_fn(t_real_land_node), land_owner(t_real_land_owner), land_st(t_real_land_state),
                  rb_fn(t_real_rebound_node), rb_owner(t_real_rebound_owner), rb_st(t_real_rebound_state),
                  sb_fn(t_real_sburn_node), sb_owner(t_real_sburn_owner), sb_st(t_real_sburn_state)
            {
                t_real_stut_node = &AIEngine::RealStutNodeThunk; t_real_stut_owner = ai; t_real_stut_state = s;
                t_real_land_node = &AIEngine::RealLandNodeThunk; t_real_land_owner = ai; t_real_land_state = s;
                t_real_rebound_node = &AIEngine::RealReboundNodeThunk; t_real_rebound_owner = ai; t_real_rebound_state = s;
                t_real_sburn_node = &AIEngine::RealSuspendBurnNodeThunk; t_real_sburn_owner = ai; t_real_sburn_state = s;
            }
            ~RealStutNodeScope()
            {
                t_real_stut_node = fn; t_real_stut_owner = owner; t_real_stut_state = st;
                t_real_land_node = land_fn; t_real_land_owner = land_owner; t_real_land_state = land_st;
                t_real_rebound_node = rb_fn; t_real_rebound_owner = rb_owner; t_real_rebound_state = rb_st;
                t_real_sburn_node = sb_fn; t_real_sburn_owner = sb_owner; t_real_sburn_state = sb_st;
            }
        } _rsn(&m_ai, &state);
        ProcessSuspendArrivals(state, state.active_player_index);
    }

    // Aether Vial: add a charge counter each upkeep using an AI heuristic.
    // Stop adding when the counter count reaches the most common creature MV in hand,
    // so the Vial deploys creatures at maximum efficiency.
    for (Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index) { continue; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(p.card);
        if (!def || !def->params.upkeep_adds_charge) { continue; }

        // Vial-as-a-choice: the charge decision is delegated to the AI. Its default is the
        // same heuristic as before (charge up to the deck's dominant creature MV), so the
        // normal AI is byte-identical; an external controller (claude-play) can override.
        if (m_ai.DecideVialCharge(state, p)) { ++p.charge_counters; }
    }

    UpkeepTail(state);
}

// The rest of the upkeep, after the Vial charge loop. Its own function so a searched Vial charge
// can resume here (ResumeAt::UpkeepTail) instead of jumping to the draw and losing this turn's
// upkeep tokens / stack resolution. Called unconditionally by UpkeepStep -> byte-identical.
std::vector<std::pair<int, std::string>> GameEngine::UpkeepTutorOptions(const GameState& state)
{
    std::vector<std::pair<int, std::string>> out{{-1, {}}};  // hold
    std::vector<std::string> seen_sources;
    for (const Card& c : state.ActivePlayer().hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (!d || !d->card.IsInstant() || !d->params.tutor_to_top) { continue; }
        if (std::find(seen_sources.begin(), seen_sources.end(), c.m_name.str()) != seen_sources.end())
        { continue; }
        GameState trial = state;
        bool payable = false;
        {
            RevealLogPause pause;
            payable = TapForCostShared(trial, EffectiveSpellCost(*d, state, 1), /*for_creature=*/false,
                                       nullptr, /*honor_legacy_cco=*/true);
        }
        if (!payable) { continue; }
        seen_sources.push_back(c.m_name.str());
        const auto names = RankedTutorCandidates(ResolveProvider(state), state,
                                                   state.active_player_index, d->params);
        // Every name the provider's candidate rule returns (no tutor width -- the rule is the breadth).
        for (std::size_t i = 0; i < names.size(); ++i) { out.emplace_back(c.m_number, names[i]); }
    }
    // Sterling Grove ("{1}, Sacrifice this enchantment: search ... put that card on top"): the same
    // priority window, an ACTIVATION from the battlefield, so the tutored card is THIS turn's draw. The
    // option's int is the source PERMANENT's card number (disjoint from every hand number: m_number is
    // unique per card); AIEngine::CastUpkeepTutor dispatches on where that number is. One source per
    // NAME (two Groves are the same ability of identical cards: the window takes one activation).
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (!d || d->activated_tutor == nullptr || !d->params.sac_tutor_top_cost.has_value()) { continue; }
        if (std::find(seen_sources.begin(), seen_sources.end(), p.card.m_name.str()) != seen_sources.end())
        { continue; }
        GameState trial = state;
        bool payable = false;
        {
            RevealLogPause pause;
            payable = TapForCostShared(trial, EffectiveActivationCost(state, state.active_player_index, p.card,
                                                                      *d->params.sac_tutor_top_cost),
                                       /*for_creature=*/false, nullptr, /*honor_legacy_cco=*/true);
        }
        if (!payable) { continue; }
        seen_sources.push_back(p.card.m_name.str());
        const auto names = RankedTutorCandidates(ResolveProvider(state), state,
                                                 state.active_player_index, *d->activated_tutor);
        std::vector<std::string> uniq;
        for (const std::string& n : names)
        { if (std::find(uniq.begin(), uniq.end(), n) == uniq.end()) { uniq.push_back(n); } }
        for (const std::string& n : uniq) { out.emplace_back(p.card.m_number, n); }
    }
    return out;
}

bool GameEngine::CastUpkeepTutor(GameState& state, int hand_number, const std::string& target, bool clear_pool)
{
    // F9 (ee-census-losses): the upkeep has no logger phase open, so the activation was invisible in the trace (seen
    // only from the graveyard and the tapped land). Name the source before it leaves (a hand instant or a battlefield
    // Sterling Grove), and hold a log-only ABILITY entry for the next phase (GameLogger::NoteOffPhaseAbility).
    std::string src_name;
    bool from_hand = false;
    if (m_logger != nullptr)
    {
        for (const Card& c : state.ActivePlayer().hand)
        { if (c.m_number == hand_number) { src_name = c.m_name.str(); from_hand = true; break; } }
        for (std::size_t i = 0; src_name.empty() && i < state.battlefield.size(); ++i)
        { if (state.battlefield[i].card.m_number == hand_number) { src_name = state.battlefield[i].card.m_name.str(); } }
    }
    if (!m_ai.CastUpkeepTutor(state, hand_number, target)) { return false; }
    if (m_logger != nullptr)
    {
        m_logger->NoteOffPhaseAbility(hand_number, src_name,
                                      std::string(from_hand ? "cast at upkeep" : "activated at upkeep (sacrificed)")
                                      + ": tutor " + target + " to the top");
    }
    ResolveStack(state);
    if (clear_pool && UpkeepFloatClearEnabled())
    { CrossManaBoundary(state, state.active_player_index); }
    return true;
}

// ---- P21: THE OWN-UPKEEP INSTANT WINDOW (ai/UpkeepWindow.h) ------------------------------------------------------
namespace upkeepwin
{
bool Widened(int floated)
{
    // Wave 1: this step's cumulative upkeep floated mana. Wave 2 (MTG_UPKEEP_WINDOW_WAVE2, default OFF): every step.
    return floated > 0 || UpkeepWindowWave2Enabled();
}

std::vector<Option> Options(const GameState& state, bool widened)
{
    std::vector<Option> out(1);   // entry 0: Hold ("do nothing more", always offered)
    const auto tutors = GameEngine::UpkeepTutorOptions(state);
    for (std::size_t i = 1; i < tutors.size(); ++i)
    {
        Option o;
        o.kind   = Option::Kind::Tutor;
        o.number = tutors[i].first;
        o.target = tutors[i].second;
        out.push_back(std::move(o));
    }
    if (!widened) { return out; }
    // The instant casts: the main-phase enumeration's own CastFromHand actions (every fan it carries -- X, targets,
    // modes, kicker), restricted to plain hand casts of instants that are payable now (TurnSolver::UpkeepWindowCastActions).
    for (Action& a : TurnSolver::UpkeepWindowCastActions(state))
    {
        Option o;
        o.kind   = Option::Kind::Cast;
        o.action = std::move(a);
        out.push_back(std::move(o));
    }
    // Cycling from hand (an instant-speed activated ability, CR 702.29a), one option per NAME (two copies of a card
    // cycle identically: an identity fold). SCOPE (disclosed in Braid of Fire's bracket): the plain cycle only -- not a
    // typecycle (its searched find), not under a draw replacement (Unpredictable Cyclone's searched free cast) or a
    // discard-scry watcher (Curator's searched scry), not a madness card (its searched madness cast); those keep their
    // main-phase seeds.
    const int me = state.active_player_index;
    if (DiscardScryTriggers(state, me) == 0)
    {
        const ManaPool pool = AvailableManaPool(state);
        std::vector<std::string> seen;
        for (const Card& c : state.players[static_cast<std::size_t>(me)].hand)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || !d->params.cycling_cost.has_value() || !d->params.cycling_search_subtype.empty()
                || d->params.madness_cost.has_value() || CycleDrawReplacer(state, me, *d) != nullptr)
            { continue; }
            const std::string name = c.m_name.str();
            if (std::find(seen.begin(), seen.end(), name) != seen.end()) { continue; }
            seen.push_back(name);
            if (!CyclingPayable(state, me, *d, pool)) { continue; }
            Option o;
            o.kind = Option::Kind::Cycle;
            o.name = name;
            out.push_back(std::move(o));
        }
    }
    return out;
}

int PlayoutPick(const GameState& state, const std::vector<Option>& menu)
{
    const DecisionProvider& prov = ResolveProvider(state);
    int best = 0;
    long long best_score = 0;
    for (std::size_t i = 1; i < menu.size(); ++i)
    {
        const Option& o = menu[i];
        const long long sc = prov.UpkeepWindowPlayoutScore(
            state, static_cast<int>(o.kind), o.kind == Option::Kind::Cast ? &o.action : nullptr,
            o.kind == Option::Kind::Cycle ? o.name : o.target);
        if (sc > best_score) { best_score = sc; best = static_cast<int>(i); }
    }
    return best;
}

std::string Label(const GameState& state, const Option& o)
{
    switch (o.kind)
    {
        case Option::Kind::Hold: return "Hold (do nothing more)";
        case Option::Kind::Tutor:
        {
            std::string src;
            for (const Card& c : state.ActivePlayer().hand) { if (c.m_number == o.number) { src = c.m_name.str(); } }
            for (const Permanent& p : state.battlefield) { if (p.card.m_number == o.number) { src = p.card.m_name.str(); } }
            return src + " -> " + o.target;
        }
        case Option::Kind::Cast:
        {
            std::string l = "Cast " + o.action.card_name.str();
            if (o.action.chosen_x > 0) { l += " (X=" + std::to_string(o.action.chosen_x) + ")"; }
            if (o.action.kicked) { l += " (kicked)"; }
            return l;
        }
        case Option::Kind::Cycle: return "Cycle " + o.name;
    }
    return "?";
}
}   // namespace upkeepwin

bool GameEngine::CastUpkeepWindowOption(GameState& state, const upkeepwin::Option& option, bool defer_float_clear)
{
    switch (option.kind)
    {
        case upkeepwin::Option::Kind::Tutor:
            return CastUpkeepTutor(state, option.number, option.target, /*clear_pool=*/!defer_float_clear);
        case upkeepwin::Option::Kind::Cast:
        {
            // THE GENERIC INSTANT ROUTE (AIEngine::CastUpkeepWindowAction): the plan apply's cast with the action's riders,
            // so every instant resolver (W1-6's Impulse, Comet Storm, Revelation, Drown, Explosion) runs as in a main phase.
            if (!m_ai.CastUpkeepWindowAction(state, option.action)) { return false; }
            ResolveStack(state);
            if (!defer_float_clear && UpkeepFloatClearEnabled()) { CrossManaBoundary(state, state.active_player_index); }
            return true;
        }
        case upkeepwin::Option::Kind::Cycle:
        {
            if (!m_ai.CycleUpkeepWindowCard(state, option.name)) { return false; }
            ResolveStack(state);
            if (!defer_float_clear && UpkeepFloatClearEnabled()) { CrossManaBoundary(state, state.active_player_index); }
            return true;
        }
        case upkeepwin::Option::Kind::Hold:  break;
    }
    return false;
}

// An ordinal no pin covers (ai/UpkeepWindow.h, "AN UNCOVERED ORDINAL"). Only a WIDENED window reaches this.
static int UncoveredUpkeepWindowPick(GameState& state, const upkeepwin::Cursor& cur,
                                     const std::vector<upkeepwin::Option>& menu, bool probe_open)
{
    if (probe_open) { return 0; }   // the fan's discovery: this crossing is the searched Hold branch
    if (TurnSolver::InRolloutPlayout() || TurnSolver::InD0Runner()) { return upkeepwin::PlayoutPick(state, menu); }
    if (upkeepwin::t_real_node != nullptr && &state == upkeepwin::t_real_state)
    {
        const upkeepwin::RealNodeFn fn = upkeepwin::t_real_node;
        upkeepwin::t_real_node = nullptr;   // the node's own searches never re-enter it
        const int r = fn(upkeepwin::t_real_owner, state, cur, menu);
        upkeepwin::t_real_node = fn;
        if (r >= 0) { return r; }
        // No search runs for this engine (depth 0, a rollout or bottom-trial engine): the playout policy.
        upkeepwin::g_uncovered_real.fetch_add(1, std::memory_order_relaxed);
        return upkeepwin::PlayoutPick(state, menu);
    }
    // A constant-leaf edge inside a search (the fan is not live there): Hold, counted -- never a provider pick in the
    // window. A deeper pass searches the crossing.
    if (greedywindow::InWindow(0)) { upkeepwin::g_uncovered_in_window.fetch_add(1, std::memory_order_relaxed); }
    return 0;
}

// One upkeep STEP's window, both worlds.
//
// NOT WIDENED (every existing deck): today's tutor window exactly, in the first step only. The menu is built at the
// live state only when a pick or a width probe needs it (Options is a pure read, so skipping it is unobservable): the
// executor's old branch built it only for a pick > 0, the rollout's for a pick >= 0 or an open probe -- each
// reproduced exactly here (byte-identical refactor).
//
// WIDENED (this step's cumulative upkeep floated mana): a sequence of decisions on menus built at the live state, each
// priced through ChargeDecisionUnits, until Hold, a failed apply or a Hold-only menu; the pins are consumed ordinal by
// ordinal (cursor.first, then cursor.ext); the pool's clear waits for the step's end (cursor.spent).
void GameEngine::RunUpkeepWindowStep(GameState& state, upkeepwin::Cursor& cur)
{
    if (!upkeepwin::Widened(cur.floated))
    {
        if (cur.first_done) { return; }   // an additional (Paradox Haze) step: no window unless widened (the old scope)
        cur.first_done = true;
        cur.ord = 1;
        const int pick = cur.first;
        cur.first = -1;
        if (pick <= 0 && cur.width0_probe == nullptr) { return; }
        if (pick > 0 && cur.resolve_first) { cur.engine().ResolveStack(state); }   // upkeep triggers resolve first
        const std::vector<upkeepwin::Option> options = upkeepwin::Options(state);
        if (cur.width0_probe != nullptr) { *cur.width0_probe = static_cast<int>(options.size()); }
        if (pick > 0 && pick < static_cast<int>(options.size()))
        { cur.engine().CastUpkeepWindowOption(state, options[static_cast<std::size_t>(pick)], cur.floated > 0); }
        return;
    }
    cur.first_done = true;
    if (cur.resolve_first) { cur.engine().ResolveStack(state); }   // the step's triggers resolve before priority
    for (;;)
    {
        if (state.player_lost_on_draw) { return; }
        const std::vector<upkeepwin::Option> menu = upkeepwin::Options(state, /*widened=*/true);
        const int width = static_cast<int>(menu.size());
        if (cur.ord == 0 && cur.width0_probe != nullptr) { *cur.width0_probe = width; }
        if (width <= 1) { return; }   // only Hold: no decision, no ordinal
        // THE PRICE (completeness rule): a widened frame costs its width in decision units; inert at an unlimited budget
        // (nullptr), never a gate.
        TurnSolver::ChargeDecisionUnits(TurnSolver::DecisionBudget(), width);
        upkeepwin::g_frames.fetch_add(1, std::memory_order_relaxed);
        upkeepwin::g_frame_width.fetch_add(width, std::memory_order_relaxed);
        const int ord = cur.ord++;
        int  pick = -1;
        bool probe_open = false;
        if (ord == 0) { pick = cur.first; cur.first = -1; probe_open = cur.width0_probe != nullptr; }
        else
        {
            if (cur.ext_probe != nullptr) { cur.ext_probe->push_back(width); probe_open = true; }
            const std::size_t k = static_cast<std::size_t>(ord - 1);
            if (k < cur.ext.size()) { pick = static_cast<int>(cur.ext[k]); }
        }
        const bool human = g_play_tutor_chooser != nullptr;
        if (human)
        {
            // Human play: the window's own prompt (no pin is ever set under human play; HumanPlayActive keeps the fan off).
            std::vector<std::string> labels;
            for (std::size_t i = 1; i < menu.size(); ++i) { labels.push_back(upkeepwin::Label(state, menu[i])); }
            const int sel = (*g_play_tutor_chooser)(state, state.active_player_index, "Upkeep window (instant speed)",
                                                    labels, /*default: hold=*/-1, {});
            pick = (sel >= 0 && sel < static_cast<int>(labels.size())) ? sel + 1 : 0;
        }
        else if (pick < 0) { pick = UncoveredUpkeepWindowPick(state, cur, menu, probe_open); }
        if (pick <= 0 || pick >= width) { return; }   // Hold (an out-of-range rank holds, as the tutor window always did)
        bool ok = false;
        if (human && menu[static_cast<std::size_t>(pick)].kind == upkeepwin::Option::Kind::Tutor)
        {
            // The prompt already chose the target: suppress the cast's resolution-time repick (the tutor window's rule).
            auto* chooser = g_play_tutor_chooser;
            g_play_tutor_chooser = nullptr;
            ok = cur.engine().CastUpkeepWindowOption(state, menu[static_cast<std::size_t>(pick)], /*defer=*/true);
            g_play_tutor_chooser = chooser;
        }
        else { ok = cur.engine().CastUpkeepWindowOption(state, menu[static_cast<std::size_t>(pick)], /*defer=*/true); }
        if (!ok) { return; }   // a failed apply ends the window (both worlds alike)
        cur.spent = true;
    }
}

bool GameEngine::UpkeepWindowStepTail(GameState& state, void* ctx, int floated, int steps_left,
                                      const DothUpkeepCursor& p17)
{
    auto& cur = *static_cast<upkeepwin::Cursor*>(ctx);
    if (!upkeepwin::Widened(floated)) { return false; }
    cur.floated = floated;
    cur.haze_remaining = steps_left;
    cur.p17 = &p17;
    cur.spent = false;
    RunUpkeepWindowStep(state, cur);
    return cur.spent;
}

bool GameEngine::CastMiracleFromHand(GameState& state, int hand_number)
{
    if (!m_ai.CastMiracleFromHand(state, hand_number)) { return false; }
    ResolveStack(state);
    return true;
}

bool ResolvePendingMiracle(GameState& state, GameLogger* logger)
{
    Player& ap = state.ActivePlayer();
    const int number = ap.pending_miracle_card_number;
    if (number == 0) { return false; }
    ap.pending_miracle_card_number = 0;  // the offer is consumed even on decline
    const int choice = state.scripted_miracle_choice;
    state.scripted_miracle_choice = -1;
    auto it = std::find_if(ap.hand.begin(), ap.hand.end(), [number](const Card& c)
    { return c.m_number == number; });
    if (it == ap.hand.end()) { return false; }
    const CardDefinition* def = CardDatabase::Instance().LookupCached(*it);
    if (!def || !def->params.miracle_cost.has_value()) { return false; }
    const ManaCost cost = EffectiveSpellCostWithBase(*def, state, *def->params.miracle_cost);
    GameState trial = state;
    {
        RevealLogPause pause;
        if (!TapForCostShared(trial, cost, /*for_creature=*/false, nullptr,
                              /*honor_legacy_cco=*/true)) { return false; }
    }
    bool cast = choice != 0;  // autonomous depth-0 playout takes a payable extra turn
    if (g_play_free_cast_chooser)
    {
        const FreeCastPaidInfo paid{ cost.ToString(), "you", "take an extra turn" };
        const FreeCastPaidScope paid_scope(&paid);
        cast = (*g_play_free_cast_chooser)(state, state.active_player_index,
                                           def->card.m_name.str() + " (miracle)",
                                           std::vector<Card>{ *it }, cast ? 0 : -1,
                                           std::vector<std::string>{}) == 0;
    }
    if (!cast) { return false; }
    EmitReveal(state.turn_number, def->card.m_name.str() + " (miracle)",
               {number}, {def->card.m_name.str()}, {number}, {}, {"revealed"});
    AIEngine ai(MulliganProfile::DefaultProfile(), g_searched_play ? 1 : 0);
    GameEngine game(ai);
    if (logger) { game.SetLogger(logger); }
    return game.CastMiracleFromHand(state, number);
}

void GameEngine::UpkeepTail(GameState& state)
{
    // #6 Dwarven Hold (storage_charge_mode "upkeep_if_tapped"): its tap-vs-charge commitment is made at
    // the UNTAP/UPKEEP step -- BEFORE the draw -- because the literal card charges by being HELD TAPPED
    // through untap ("if tapped at upkeep, +1"). So the non-clairvoyant human must decide to hold (charge)
    // without seeing this turn's draw -- strictly less information than Mercadian Bazaar, whose "{T}: put a
    // counter" is an active post-draw main-phase tap (surfaced later, in AIEngine's pre-main consult).
    // A "hold" flags the land not-live for the turn (StorageSourceLive) so it is never tapped for mana ->
    // stays untapped -> banks its counter at end of turn. Human-play only (chooser null autonomously / in
    // rollout) -> byte-identical for the search and every non-storage deck.
    // The AUTONOMOUS answer is provider-owned, exactly as it now is for Mercadian Bazaar's
    // main-phase variant (AIEngine): base returns false = never hold = the historical behaviour, so
    // this stays byte-identical. Previously the whole block was gated on the chooser being non-null,
    // which meant the search and the autonomous engine could not represent holding EITHER storage
    // land -- the two were only superficially different, and were in fact identically un-hooked.
    //
    // The pre-draw/post-draw asymmetry described above is real but it is an INFORMATION difference,
    // so it only bites a NON-CLAIRVOYANT decider (a human, or the NC model). A clairvoyant search
    // sees this turn's draw either way, so both lands should be equally representable to it.
    //
    // ONE function for both worlds (SpellEffects.h PerformUpkeepStorageHolds): the rollout's
    // SimulateEndAndStartNextTurn asks the same question at the same point, so a provider that
    // overrides StorageLandHold cannot split the executor from the search.
    PerformUpkeepStorageHolds(state);
    // Triskaidekaphile's upkeep win (intervening if, CR 603.4). Lockstep twin in SimulateEndAndStartNextTurn.
    ResolveUpkeepWinExactHand(state);
    // P17 PARADOX HAZE: the additional upkeep steps this turn, SNAPSHOTTED at the beginning of the first upkeep (here:
    // nothing before this point can attach or remove a Haze) and run at the end of this step
    // (PerformP17AdditionalUpkeepSteps). 0 for every deck without a player Aura. Lockstep twin at the top of the
    // rollout's SimulateUpkeepAfterArrivals.
    const int p17_extra_steps = ExtraUpkeepStepsFor(state, state.active_player_index);
    DothUpkeepCursor p17_cursor;   // the upkeep axis's pin + running ordinal, carried into the additional steps

    // Emeria, the Sky Ruin: its intervening if and legal targets are fixed as the beginning-of-upkeep
    // triggers go on the stack -- BEFORE any of the upkeep triggers below resolves (CR 603.3d / 603.4).
    // Lockstep twin before the rollout's upkeep-token loop; empty for every deck without the card.
    const UpkeepGyReanimateSnapshot emeria_snapshot = SnapshotUpkeepGyReanimate(state);
    // Upkeep token creation (e.g. Thrumming Hivepool: create two 1/1 Sliver tokens).
    // Iterate over initial size only — tokens added here must not trigger their own upkeep.
    int bf_size = static_cast<int>(state.battlefield.size());
    for (int i = 0; i < bf_size; ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != state.active_player_index) { continue; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(p.card);
        if (!def) { continue; }
        // Fixed count (Thrumming Hivepool) or one per Equipment attached to THIS permanent
        // (Kemba, Kha Regent). Snapshot count + owner BEFORE creating: CreateToken push_backs
        // onto the battlefield, invalidating `p`. Mirrors TurnSolver (lockstep).
        int count = def->params.upkeep_creates_tokens;
        if (def->params.upkeep_tokens_per_equipment)
        { count += CountEquipmentAttachedTo(state, p.controller_index, p.card.m_number); }
        // Mycoloth: "create a 1/1 green Saproling token FOR EACH +1/+1 counter on this creature."
        // Reads the LIVE counter total, never a remembered devour count (WotC ruling: it does not
        // matter where the counters came from) -- which is also what makes Doubling Season's
        // doubling of the devour counters flow through to the token count for free.
        if (def->params.upkeep_tokens_per_plus_one_counter)
        { count += PlusCountersOn(p); }
        // W1-4 Assemble the Legion: "put a muster counter on this enchantment. Then create a token ... for each
        // muster counter" -- the put first (doubler-aware, Permanent::age_counters), then the live total. Lockstep
        // twin: TurnSolver's SimulateEndAndStartNextTurn upkeep-token loop. Param-gated.
        if (def->params.upkeep_muster_tokens)
        {
            Permanent& mp = state.battlefield[static_cast<std::size_t>(i)];
            PutAgeCounters(state, mp, 1);
            count += mp.age_counters;
        }
        if (count <= 0) { continue; }
        const int tok_p = def->params.upkeep_token_power;
        const int tok_t = def->params.upkeep_token_toughness;
        const std::vector<std::string> tok_subs = def->params.upkeep_token_subtypes;
        const std::string tok_col = def->params.upkeep_token_color;
        // Bulk (lockstep twin of TurnSolver's SimulateEndAndStartNextTurn upkeep block).
        const std::vector<std::string> tok_kw = def->params.upkeep_token_keywords;   // W1-4: Assemble's haste (empty elsewhere)
        CreateTokens(state, state.active_player_index, count, tok_p, tok_t, tok_subs, tok_col, tok_kw);
    }

    // Spore counters (the Thallid family), before the other upkeep triggers. Mirrors
    // TurnSolver::SimulateEndAndStartNextTurn (lockstep). Param-gated -> byte-identical elsewhere.
    PerformUpkeepSporeCounters(state);
    PerformUpkeepDoubleSelfCounters(state);   // Primordial Hydra (lockstep: SimulateEndAndStartNextTurn)
    // Fading (Saproling Burst): remove a fade counter, or sacrifice if you cannot -- and the LTB
    // then destroys every token it made. Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn.
    // DUEL REPLAY DETAIL (set7 review, EE-Merfolk game 6 seq 84-88; LOG ONLY): fading wrote no step, so a Parallax
    // Wave that lost its last counter vanished between two steps and the creatures it had exiled came back only as
    // a SYNC. Under the UPKEEP off-phase (a traced duel side only) each fade counter removed, each fading sacrifice
    // and each card that entered during fading (the Wave's linked exiles, ReturnExiledUntilLeaves) is recorded as an
    // ABILITY step. fold_digest=false inside a LogOnly scope, and nothing runs unless the off-phase is open, so the
    // digest and every goldfish / untraced game are unchanged.
    if (m_logger != nullptr && m_logger->InOffPhase())
    {
        struct FadeSrc { int num; std::string name; int counters; };
        std::vector<FadeSrc> fade_srcs;
        std::vector<int> bf_before;
        bf_before.reserve(state.battlefield.size());
        for (const Permanent& p : state.battlefield)
        {
            bf_before.push_back(p.card.m_number);
            if (p.controller_index != state.active_player_index || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr || d->params.fading_counters <= 0) { continue; }
            fade_srcs.push_back(FadeSrc{p.card.m_number, p.card.m_name.str(), p.fade_counters});
        }
        PerformUpkeepFading(state);
        if (!fade_srcs.empty())
        {
            const GameLogger::LogOnly no_fold(m_logger);
            std::string gone;   // the sacrificed sources, named on the returns their leave trigger made
            for (const FadeSrc& f : fade_srcs)
            {
                const Permanent* now = nullptr;
                for (const Permanent& p : state.battlefield)
                {
                    if (p.controller_index == state.active_player_index && p.card.m_number == f.num) { now = &p; break; }
                }
                if (now != nullptr)
                {
                    if (now->fade_counters < f.counters)
                    {
                        m_logger->LogAbility(f.num, f.name, "fading: remove a fade counter ("
                                             + std::to_string(now->fade_counters) + " left)", false);
                    }
                    continue;
                }
                m_logger->LogAbility(f.num, f.name, "fading: no fade counter left -- sacrificed", false);
                gone = gone.empty() ? f.name : gone + ", " + f.name;
            }
            for (const Permanent& p : state.battlefield)
            {
                if (std::find(bf_before.begin(), bf_before.end(), p.card.m_number) != bf_before.end()) { continue; }
                m_logger->LogAbility(p.card.m_number, p.card.m_name.str(),
                                     "returns to the battlefield (" + (gone.empty() ? std::string("fading") : gone)
                                     + " left)", false);
            }
        }
    }
    else
    {
        PerformUpkeepFading(state);
    }
    PerformUpkeepVanishing(state);   // Keldon Marauders (lockstep twin of the other upkeep site)
    // Abhorrent Overlord: "At the beginning of your upkeep, sacrifice a creature" -- the victim the
    // previous turn's plan pinned (Plan::demon_trigger_choice, high byte), consumed here whatever happens.
    // Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn; deck-gated -> inert elsewhere.
    PerformUpkeepSacrificeCreature(state);

    // Creature Giving upkeep triggers, in controller-optimal order: Varchild's War-Riders
    // cumulative-upkeep gifts FIRST (the fresh Survivors count toward DotH's >= 3), then the
    // Defense of the Heart sac-tutor check. Mirrors the rollout's identical block in
    // TurnSolver::SimulateEndAndStartNextTurn (lockstep); param-gated -> byte-identical elsewhere.
    // P21: Braid of Fire's payment returns the mana it floated (0 for every other deck) -- the window's admission and
    // the end-of-step clear (E34) key on it.
    const int upkeep_floated = PerformUpkeepCumulativeGifts(state);
    p17_cursor.defer_float_clear = upkeep_floated > 0;   // E34: Well's payment clear waits for the step's end
    // Defense of the Heart: resolves the searched put list the previous turn's plan pinned
    // (GameState::scripted_doth_put, MTG_DOTH_AXIS) through the same function the rollout uses, and
    // consumes the pin whatever it finds. The flag only feeds the MTG_DOTH_AXIS_STATS census.
    PerformUpkeepSacTutor(state, nullptr, m_ai.SearchesTurnsForCensus(), &p17_cursor);
    PerformUpkeepSlumber(state);   // Marit Lage's Slumber (lockstep twin in SimulateEndAndStartNextTurn)
    // Emeria, the Sky Ruin's intervening-if return (consumes the previous turn's searched pin), against
    // the triggers and targets fixed at the top of this upkeep (emeria_snapshot). Lockstep twin in
    // SimulateEndAndStartNextTurn; gated on deck_has_upkeep_reanimate -> inert elsewhere.
    PerformUpkeepGyReanimate(state, emeria_snapshot);
    // Mirri's Guile: arrange the top 3 at upkeep (before the draw). Lockstep in both worlds.
    PerformUpkeepReorder(state);
    // Herald's Horn's look-at-top "may" (Boars I1): folded take, else the searched pin. Lockstep twin.
    PerformUpkeepHornReveal(state);
    // Delver of Secrets' look / reveal / transform (the fold in PerformUpkeepRevealTransform). Lockstep twin.
    PerformUpkeepRevealTransform(state);

    // Echo (CR 702.29) at TRUE upkeep timing -- BEFORE the draw step, after the other upkeep
    // triggers, mirroring the rollout's position in SimulateEndAndStartNextTurn (lockstep). See
    // AIEngine::ResolveEchoUpkeep for why this matters (goblins gi=149: a declined echo's
    // death-trigger impulse exile must eat the pre-draw library top, exactly as the search
    // modelled it). Param-gated on echo_cost -> byte-identical for every non-echo deck.
    m_ai.ResolveEchoUpkeep(state, /*defer_float_clear=*/upkeep_floated > 0);   // E34 (P21)
    // ...and the searched echo pin (Plan::echo_choice) is CONSUMED by this upkeep whatever it found -- the
    // rollout's echo block clears it the same way -- so a pin whose obligation left the battlefield before
    // the upkeep (a Mogg War Marshal sacrificed in main 2) cannot leak into this turn's plans as a cover.
    state.scripted_echo = -1;

    // Upkeep Call of the Wild (MTG_UPKEEP_CALL, default OFF -> byte-identical): put a fatty stacked
    // by LAST turn's tutor into play before the draw step pulls it into hand. After echo so the
    // obligation claims mana first; lockstep twin in TurnSolver::SimulateEndAndStartNextTurn.
    m_ai.ResolveUpkeepRevealTop(state, /*defer_float_clear=*/upkeep_floated > 0);   // E34 (P21)
    if (state.deck_has_dredge) { PerformProviderUpkeepTapDraw(state); }

    // MTG_UPKEEP_TUTOR_TRACE (diagnostic, default off; logging only): at the REAL upkeep's tutor window, the menu's
    // width (hold + every tutor-to-top instant / Sterling Grove option) and the pin the committed line left for it
    // (-1 = none decided, 0 = hold, > 0 = an option). One line per real upkeep with a non-trivial menu.
    static const bool s_upkeep_tutor_trace = EnvOn("MTG_UPKEEP_TUTOR_TRACE");
    if (s_upkeep_tutor_trace && g_play_tutor_chooser == nullptr)
    {
        ResolveStack(state);   // as both branches below do first (nothing happens in between)
        const auto opts = UpkeepTutorOptions(state);
        if (opts.size() > 1)
        {
            std::string names;
            for (std::size_t k = 1; k < opts.size(); ++k) { names += (k > 1 ? "," : "") + opts[k].second; }
            std::fprintf(stderr, "[upkeep-tutor] seed=%llu turn=%d width=%zu pin=%d menu=[%s]\n",
                         static_cast<unsigned long long>(state.game_seed), state.turn_number, opts.size(),
                         static_cast<int>(state.scripted_upkeep_tutor), names.c_str());
        }
    }
    // P21: the window's cursor lives for the whole upkeep (Paradox Haze's additional steps continue its ordinal stream),
    // and the live node for an uncovered ordinal is installed for THIS state only (ai/UpkeepWindow.h; the RealStutNode
    // pattern). Both are inert unless a step's window is widened.
    upkeepwin::Cursor window;
    window.engine = [this]() -> GameEngine& { return *this; };
    struct RealWindowNodeScope
    {
        upkeepwin::RealNodeFn fn; void* owner; const GameState* st;   // the enclosing game's (a bottom trial nests)
        RealWindowNodeScope(AIEngine* ai, const GameState* s)
            : fn(upkeepwin::t_real_node), owner(upkeepwin::t_real_owner), st(upkeepwin::t_real_state)
        {
            upkeepwin::t_real_node = &AIEngine::RealUpkeepWindowNodeThunk;
            upkeepwin::t_real_owner = ai;
            upkeepwin::t_real_state = s;
        }
        ~RealWindowNodeScope()
        { upkeepwin::t_real_node = fn; upkeepwin::t_real_owner = owner; upkeepwin::t_real_state = st; }
    } _rwn(&m_ai, &state);
    // Human-play priority window after upkeep triggers and before the draw. A tutor-to-top
    // instant cast here supplies THIS turn's draw. The ordinary cast path pays mana and fires
    // cast triggers; its normal resolution performs the library search and shuffle.
    // P21: a WIDENED step (Braid of Fire's mana floated) takes the shared body's own human prompt instead.
    if (g_play_tutor_chooser != nullptr && !upkeepwin::Widened(upkeep_floated))
    {
        ResolveStack(state);  // finish upkeep triggers before offering the priority window
        std::vector<int> tutor_numbers;
        for (const Card& c : state.ActivePlayer().hand)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->card.IsInstant() && d->params.tutor_to_top)
            { tutor_numbers.push_back(c.m_number); }
        }
        for (int number : tutor_numbers)
        {
            const Player& ap = state.ActivePlayer();
            auto it = std::find_if(ap.hand.begin(), ap.hand.end(), [&](const Card& c)
            { return c.m_number == number; });
            if (it == ap.hand.end()) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(*it);
            if (!d) { continue; }
            GameState trial = state;
            bool payable = false;
            {
                RevealLogPause pause;
                payable = TapForCostShared(trial, EffectiveSpellCost(*d, state, 1), /*for_creature=*/false,
                                           nullptr, /*honor_legacy_cco=*/true);
            }
            if (!payable) { continue; }
            const auto names = RankedTutorCandidates(ResolveProvider(state), state,
                                                       state.active_player_index, d->params);
            if (names.empty()) { continue; }
            const std::string source = d->card.m_name.str() + " (upkeep cast)";
            const int selected = (*g_play_tutor_chooser)(state, state.active_player_index,
                                                          source, names, /*default: hold=*/-1, {});
            if (selected < 0 || selected >= static_cast<int>(names.size())) { continue; }
            // The upkeep prompt already selected the target. Suppress the normal cast's
            // redundant resolution-time repick while preserving event and reveal logging.
            auto* chooser = g_play_tutor_chooser;
            g_play_tutor_chooser = nullptr;
            CastUpkeepTutor(state, number, names[static_cast<std::size_t>(selected)], /*clear_pool=*/upkeep_floated == 0);
            g_play_tutor_chooser = chooser;
        }
        // Sterling Grove's activation in the same window (the autonomous options' battlefield half).
        std::vector<int> grove_numbers;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != state.active_player_index) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->activated_tutor != nullptr && d->params.sac_tutor_top_cost.has_value())
            { grove_numbers.push_back(p.card.m_number); }
        }
        for (int number : grove_numbers)
        {
            const auto opts = UpkeepTutorOptions(state);
            std::vector<std::string> names;
            for (const auto& o : opts) { if (o.first == number) { names.push_back(o.second); } }
            if (names.empty()) { continue; }
            const CardDefinition* d = nullptr;
            for (const Permanent& p : state.battlefield)
            { if (p.card.m_number == number) { d = CardDatabase::Instance().LookupCached(p.card); break; } }
            if (!d) { continue; }
            const std::string source = d->card.m_name.str() + " (upkeep activation)";
            const int selected = (*g_play_tutor_chooser)(state, state.active_player_index,
                                                          source, names, /*default: hold=*/-1, {});
            if (selected < 0 || selected >= static_cast<int>(names.size())) { continue; }
            auto* chooser = g_play_tutor_chooser;
            g_play_tutor_chooser = nullptr;
            CastUpkeepTutor(state, number, names[static_cast<std::size_t>(selected)], /*clear_pool=*/upkeep_floated == 0);
            g_play_tutor_chooser = chooser;
        }
    }
    else
    {
        // P21: the window's shared body (lockstep twin: the rollout's SimulateUpkeepAfterArrivals). The pin is consumed
        // just below, after the window, exactly where this branch always consumed it.
        window.first = state.scripted_upkeep_tutor;
        window.ext = state.scripted_upkeep_plan;   // ordinals 1.. (empty unless a widened window was planned)
        window.resolve_first = true;
        window.floated = upkeep_floated;
        window.haze_remaining = p17_extra_steps;
        window.p17 = &p17_cursor;
        RunUpkeepWindowStep(state, window);
    }
    state.scripted_upkeep_tutor = -1;
    state.scripted_upkeep_plan.clear();
    // E34 (P21): END OF THE UPKEEP STEP (CR 500.4) when this step's cumulative upkeep floated mana (Braid of Fire): what
    // the window did not spend empties now, before any additional step or the draw. The per-cast and per-trigger clears
    // above were deferred to here. Lockstep twin: the rollout's SimulateUpkeepAfterArrivals, after its window.
    if (upkeep_floated > 0 || window.spent)
    {
        ResolveStack(state);
        if (UpkeepFloatClearEnabled()) { CrossManaBoundary(state, state.active_player_index); }
    }

    ResolveStack(state);
    // P17 PARADOX HAZE: each additional upkeep step, after this step's triggers and its priority window (lockstep twin in
    // the rollout's SimulateUpkeepAfterArrivals, after its tutor window). A no-op for every deck without a Haze.
    if (p17_extra_steps > 0)
    {
        // nothing it does uses the stack; P21: each step's own-upkeep window (widened steps only) through the tail
        PerformP17AdditionalUpkeepSteps(state, p17_extra_steps, p17_cursor, &GameEngine::UpkeepWindowStepTail, &window);
        if (state.player_lost_on_draw) { return; }
    }
    duelcensus::Note(state, duelcensus::Ev::Upkeep);   // WP-S0 census (logging only): the upkeep's priority point
    // S1: the upkeep's priority point after its triggers resolve and before the draw. Its menu remains empty until
    // the priority exchange is installed; the hook is null in goldfish, control, and rollout games.
    if (duelhook::t_priority != nullptr)
    {
        duelhook::PrioritySite site;
        site.kind = duelhook::PrioritySite::Kind::Upkeep;
        if (duelhook::t_priority(state, site)) { m_ai.DropCommittedLineForCtrlInject(); }
        if (duelhook::TurnOver()) { return; }
    }
    // The upkeep is over: its searched legend keep (Boars LK3, opened at the untap) stops deciding. Lockstep twin just
    // before the rollout's draw in SimulateEndAndStartNextTurn.
    LegendKeepCloseUpkeep(state);
}

void GameEngine::DrawStep(GameState& state)
{
    state.step = Step::Draw;

    // Player on the play skips their first draw step (CR 103.8a) -- the first TURN taken, so an
    // extra turn taken in round 1 draws (TurnSeq == turn_number for every other deck).
    if (state.on_the_play && state.TurnSeq() == 1)
    {
        ResolveStack(state);
        return;
    }

    // Gorgons: Damia, Sage of Stone -- "Skip your draw step." (CR 614.10: a skipped step does not happen): no draw, so no
    // miracle reveal, Howling Mine draw or draw ping; the Saga lore counter (a precombat-main event, CR 714.3b) and the
    // CR 500.4 float reset still happen. The duel's DrawStep priority window (RunTurnFrom) still opens: with no upkeep
    // window it stands for the responder's last priority in our upkeep, after the refill. Lockstep twin:
    // SimulateRolloutDrawToMain. A no-op without the param.
    if (SkipsDrawStep(state, state.active_player_index))
    {
        // No DRAW phase is logged (nothing was drawn) -- the on-the-play first turn's shape above.
        if (g_play_event_sink && !g_tap_speculating)
        { EmitPlayEvent(state.turn_number, "draw", "Draw step skipped (Damia, Sage of Stone)"); }
        AdvanceSagas(state);
        ResolveStack(state);
        if (FloatLeftoverManaEnabled())
        {
            state.floating_mana = ManaPool{}; state.floating_creature_mana = ManaPool{};
            state.floating_bigspell_mana = ManaPool{}; state.floating_bigspell_pp = nullptr;
            state.floating_haste_c = 0;
        }
        return;
    }

    Player& ap = state.ActivePlayer();
    const DrawAttemptResult draw = AttemptDrawIntoHand(state, state.active_player_index,
                                                       HandEntryReason::DrawStep);
    if (!draw.satisfied)
    {
        MarkLostOnDraw(state);
        return;
    }
    // Dredge replaces the draw; it does not count as a card drawn or fire draw triggers.
    ap.cards_drawn_this_turn += draw.drawn_count;
    if (state.deck_has_turn_gods) { FlushKeranosTriggers(state); }
    if (state.deck_has_ripple)
    { ForEachActualDraw(draw, [&](int number, const InternedName&, bool){ ripplestats::NoteRead(state, number); }); }
    // Human-play (--claude-play) accurate draw reporting: record the per-turn draw so the viewer
    // can show exactly what was drawn this turn (nulled by RevealLogPause during search).
    if (g_play_draw_sink)
    { ForEachActualDraw(draw, [&](int, const InternedName& name, bool)
        { g_play_draw_sink->push_back({ state.turn_number, name.str() }); }); }
    if (m_logger)
    {
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(state, bf, hand, obf, gy, staged);
        m_logger->StartPhase(state.turn_number, "DRAW", state.in_extra_turn ? state.extra_turns_taken : 0);
        ForEachActualDraw(draw, [&](int number, const InternedName& name, bool)
            { m_logger->LogDraw(number, name); });
        m_logger->CommitPhase(ap.life, state.Opponent().life, bf, hand, obf, gy, staged, PhaseLibraryTop(state));
    }
    ResolvePendingMiracle(state, m_logger);
    DrawHowlingMineCards(state, state.active_player_index, m_logger);
    // The Niv draw/damage loop: the draw step's draw pings here, in the draw step, before the Saga
    // lore counter below (lockstep with the rollout's draw step). No-op without the loop.
    if (state.deck_has_draw_ping) { ResolveDrawTriggers(state); }
    // SAGA (CR 714.2b): "after your draw step, add a lore counter" -- each Saga we control gains
    // one and the chapter it reaches resolves, the final one sacrificing it (CR 714.4). Lockstep
    // with the rollout's identical call after its draw. Param-gated -> byte-identical for every
    // deck without a Saga. (The turn-1-on-the-play early return above skips this, which is
    // unreachable: no Saga can be on the battlefield before its controller's first draw step.)
    AdvanceSagas(state);
    ResolveStack(state);
    // Miracle can tap a Lens-boosted land during the draw step. Its surplus mana is
    // usable for later draw-step triggers, but cannot cross into main 1 (CR 500.4).
    // Keep this boundary in lockstep with SimulateEndAndStartNextTurn.
    if (FloatLeftoverManaEnabled())
    {
        state.floating_mana = ManaPool{}; state.floating_creature_mana = ManaPool{};
        state.floating_bigspell_mana = ManaPool{}; state.floating_bigspell_pp = nullptr;
        state.floating_haste_c = 0;
    }
}

bool GameEngine::AdvanceToFirstMainForTest(GameState& state)
{
    RunTurnFrom(state, ResumeAt::End);
    if (OpponentHasLost(state)) { return true; }
    if (state.player_lost_on_draw) { return false; }
    const bool regular_first = m_regular_first_state == &state && state.NextExtraTurnIsOurs();   // RunTurnFrom's twin
    m_regular_first_state = nullptr;
    state.AdvanceTurnCounter(regular_first);
    UntapStep(state);
    UpkeepStep(state);
    if (state.player_lost_on_draw) { return false; }
    DrawStep(state);
    if (state.player_lost_on_draw) { return false; }
    BeginMainPhase(state, true);
    return true;
}

void GameEngine::BeginMainPhase(GameState& state, bool is_pre_combat)
{
    if (!is_pre_combat) { CrossManaBoundary(state, state.active_player_index); }
    if (is_pre_combat)
    {
        state.boundary_dredge_active = false;
        state.scripted_boundary_dredge.clear();
        state.scripted_boundary_dredge_cursor = 0;
        state.scripted_boundary_keranos = -1;
    }
    state.phase = is_pre_combat ? Phase::PreCombatMain : Phase::PostCombatMain;
    if (is_pre_combat) { StampMain1LandSources(state); }   // main-2 land drop (P6: + playable graveyard lands): newly arrived lands only (lockstep w/ SimulateEndAndStartNextTurn)
    state.step  = Step::MainPhase;

    // Rad counters mill at the beginning of the PREcombat main only (see ApplyRadMill). Before the
    // logger's phase marker so the mill is not attributed to a cast. Lockstep with the rollout.
    if (is_pre_combat) { ApplyRadMill(state, state.active_player_index); }
    if (is_pre_combat) { PerformKlothysFirstMain(state); }
}

void GameEngine::MainPhase(GameState& state, bool is_pre_combat)
{
    BeginMainPhase(state, is_pre_combat);

    if (m_logger)
    {
        m_logger->StartPhase(state.turn_number, is_pre_combat ? "MAIN_1" : "MAIN_2", state.in_extra_turn ? state.extra_turns_taken : 0);
    }

    // Initial cast pass. The AI resolves each cast before the next (we don't model
    // priority, so this reproduces legal sequential play: prowess/lords/spectacle and
    // on-cast triggers see the up-to-date board and life). TakeTurn returns whether it
    // cast a draw-engine spell (DrawUntilNonland / cascade) whose resolution can put
    // new castable spells in hand (e.g. Land's Edge found by Treasure Hunt).
    auto resolver = [this](GameState& s) { ResolveStack(s); };
    // MTG_FB_TRACE: DIAGNOSTIC (no play change). Firebreathing spends its pool without TAPPING
    // anything (ApplyFirebreathing takes the pool by value), which is only sound if combat is the
    // last mana use of the turn -- the comment on AIEngine::Firebreathe asserts exactly that. If a
    // post-combat main casts on a turn that pumped, the same mana was spent twice, and greedy-max
    // stops being provably dominant (it would be trading real main-2 casts for pump damage). This
    // prints the turns where that happens so the claim is measured, not assumed.
    static const bool s_fb_trace = EnvOn("MTG_FB_TRACE");
    const int fb_casts_before = state.spells_cast_this_turn;
    // The blind search (gamesetup::BlindSearchSalt; a non-clairvoyant duel side) re-decides after an unknown draw too:
    // its plan was searched against a SAMPLED library, so the drawn card is new information it never planned with.
    const bool nc_redraw = (NcSearchOn() || gamesetup::BlindSearchSalt() >= 0) && NcRedrawOn();
    int nc_unknown_draws = 0;
    std::optional<Library::UnknownDrawScope> nc_draw_watch;
    if (nc_redraw) { nc_draw_watch.emplace(state.ActivePlayer().library, nc_unknown_draws); }
    // What the policy knows as it decides (MTG_NC_REDRAW_SEEN): taken before EVERY decision of this phase, so a card that
    // becomes known during the pass (a Ponder's look) and is then drawn still re-opens the phase.
    const bool nc_seen = nc_redraw && NcRedrawSeenOn();
    auto nc_mark_decision = [&]()
    {
        if (nc_seen)
        {
            nc_draw_watch->SeenAtDecision(state.ActivePlayer().library,
                                          NcLibraryTopRevealed(state, state.active_player_index));
        }
    };
    nc_mark_decision();
    // idea-mburn R1 (MTG_PHASE_REENTRY_NOPROG_STOP, DEFAULT ON; execdrop::PhaseReentryRepeats): the real position before
    // each pass, so a pass that realised nothing and asks only for a breakpoint re-solve ends the phase instead of
    // re-rooting the same search on the same position (set11: 54-61 identical votes per MBurn END_TURN step).
    static const bool s_reentry_noprog = EnvOn("MTG_PHASE_REENTRY_NOPROG_STOP", true);
    std::uint64_t reentry_stamp = s_reentry_noprog ? execdrop::ProgressStamp(state, is_pre_combat) : 0;
    auto reentry_repeats = [&](int new_draws) -> bool
    {
        return s_reentry_noprog
            && execdrop::PhaseReentryRepeats(m_ai.BpReSolveRequested(),
                                             m_ai.WindowReSolveRequested() || m_ai.DropReSolveRequested()
                                                 || m_ai.SeedReSolveRequested(),
                                             new_draws, m_ai.HumanChoosesMains(), reentry_stamp,
                                             execdrop::ProgressStamp(state, is_pre_combat));
    };
    bool may_draw_spells = m_ai.TakeTurn(state, is_pre_combat, resolver);
    // Duel sweep 14: a HUMAN's main phase already re-prompts after every draw (AIEngine::TakeTurn's segment loop: the
    // phase ends only when the human passes), so the non-clairvoyant side's draw re-entry (a duel side, nc_redraw) asked
    // the identical pre-main question a second time after the human had passed on the post-draw board. For a human,
    // re-enter only for a draw the human has not seen: one in the trailing stack resolution. nc_redraw only, so goldfish
    // human play (no nc_redraw; its references pick by index) and every AI side are unchanged.
    const bool human_mains = nc_redraw && m_ai.HumanChoosesMains();   // a hand-back to the search uninstalls the chooser
    const int draws_seen = nc_unknown_draws;
    ResolveStack(state);  // resolve any trailing entries; usually empty after sequential casts
    // The post-pass re-entry decision (execdrop::PhaseReentryWanted, s12fix-vote3 #38): under nc_redraw the pass's return is
    // replaced by its unknown-draw count, then each pending re-solve re-asserts it -- the window, drop and breakpoint
    // re-solves (each described below) and the SEED re-solve (MTG_NC_SEED_RESOLVE_KEEP), which used to be lost when the
    // cycled card was already known. The ifs below are what the helper computes, kept for their notes.
    {
        execdrop::ReentryAfterPass rp;
        rp.nc_redraw = nc_redraw;
        rp.take_turn = may_draw_spells;
        rp.new_unknown_draws = human_mains ? nc_unknown_draws - draws_seen : nc_unknown_draws;
        rp.turn_over = duelhook::TurnOver();
        rp.window = m_ai.WindowReSolveRequested();
        rp.drop = m_ai.DropReSolveRequested();
        rp.bp = m_ai.BpReSolveRequested();
        rp.seed = m_ai.SeedReSolveRequested();
        may_draw_spells = execdrop::PhaseReentryWanted(rp, execdrop::NcSeedResolveKeepOn());
    }
    // THE WINDOW RE-SOLVE (AIEngine::WindowReSolveRequested; duel X-3b triage game 14): an opponent's response in a duel
    // window changed the real state mid-plan, so the rest of that plan was skipped and the phase is searched afresh.
    // Always false off a duel side's real turn. Bounded below: every window that sets it answered an action of ours
    // (a cast, an activation), and a re-solve that does nothing more opens no window.
    if (m_ai.WindowReSolveRequested() && !duelhook::TurnOver()) { may_draw_spells = true; }
    // THE DROP RE-SOLVE (AIEngine::DropReSolveRequested; set7 review 2c): a cast of the duel side's plan could not be paid
    // on the real board, so the phase is searched afresh on the board as it is -- under nc_redraw the pass's return value
    // above was overwritten by the unknown-draw count, which is how the request used to be lost. Bounded like the window
    // re-solve below; each request follows progress on the real board or excludes one more root plan (AIEngine.h).
    if (m_ai.DropReSolveRequested() && !duelhook::TurnOver()) { may_draw_spells = true; }
    // THE BREAKPOINT RE-SOLVE AS A PHASE RE-SEARCH (AIEngine::BpReSolveRequested; set10 review, s10fix-exec): a blind duel
    // side's plan reached a breakpoint (a draw, a tutor, a put) and stopped there; the phase is searched afresh on the
    // post-breakpoint board. Each request follows a cast of ours that resolved and moved a card out of the library or
    // onto the battlefield, so the bound below (library + hand + 8 at the phase's start) is exhaustive for the phase.
    if (m_ai.BpReSolveRequested() && !duelhook::TurnOver()) { may_draw_spells = true; }
    if (may_draw_spells && reentry_repeats(nc_unknown_draws)) { may_draw_spells = false; }   // idea-mburn R1
    const int window_reentries = static_cast<int>(state.ActivePlayer().hand.size()) + 8;
    const int bp_reentries = static_cast<int>(state.ActivePlayer().library.size() + state.ActivePlayer().hand.size()) + 8;

    // Give the AI a second opportunity to cast those newly drawn spells.
    // Each NC re-entry requires an unknown draw from this finite library, so this bound is
    // exhaustive for the phase; it cannot spin on a draw-free pass.
    const int draw_reentries = nc_redraw
        ? static_cast<int>(state.ActivePlayer().library.size()) + 1 : 1;
    // THE SEED RE-SOLVE (E7, W1-1 2026-12-25; AIEngine::SeedReSolveRequested): a pass that realised an uncommitted
    // searched cycle seed at depth > 0 stopped after it and asks for a re-solve on the post-cycle board. Each such pass
    // cycled a card (a draw, a typecycle's library search or a Cyclone walk -- the library shrinks), so this bound is
    // exhaustive for the phase. Every other pass keeps the one extra pass above.
    const int seed_reentries = static_cast<int>(state.ActivePlayer().library.size()) + 1;
    for (int pass = 0;
         may_draw_spells && (pass < draw_reentries || (m_ai.SeedReSolveRequested() && pass < seed_reentries)
                             || ((m_ai.WindowReSolveRequested() || m_ai.DropReSolveRequested()) && pass < window_reentries)
                             || (m_ai.BpReSolveRequested() && pass < bp_reentries));
         ++pass)
    {
        if (nc_redraw && OpponentHasLost(state)) { break; }
        if (duelhook::TurnOver()) { break; }   // a window ended the game (CR 704.5a): nothing more is played
        nc_unknown_draws = 0;
        nc_mark_decision();
        if (s_reentry_noprog) { reentry_stamp = execdrop::ProgressStamp(state, is_pre_combat); }   // idea-mburn R1
        may_draw_spells = m_ai.TakeTurn(state, is_pre_combat, resolver);
        const bool human_pass = nc_redraw && m_ai.HumanChoosesMains();   // duel sweep 14, as above
        const int pass_draws_seen = nc_unknown_draws;
        ResolveStack(state);
        {
            execdrop::ReentryAfterPass rp;   // as above (s12fix-vote3 #38: the seed re-solve is kept too)
            rp.nc_redraw = nc_redraw;
            rp.take_turn = may_draw_spells;
            rp.new_unknown_draws = human_pass ? nc_unknown_draws - pass_draws_seen : nc_unknown_draws;
            rp.turn_over = duelhook::TurnOver();
            rp.window = m_ai.WindowReSolveRequested();
            rp.drop = m_ai.DropReSolveRequested();
            rp.bp = m_ai.BpReSolveRequested();
            rp.seed = m_ai.SeedReSolveRequested();
            may_draw_spells = execdrop::PhaseReentryWanted(rp, execdrop::NcSeedResolveKeepOn());
        }
        if (may_draw_spells && reentry_repeats(nc_unknown_draws)) { may_draw_spells = false; }   // idea-mburn R1
    }

    // M2 FIXPOINT (MTG_M2_FIXPOINT; see AIEngine::HasCommittedPhasePlan and
    // AIEngine::WantsSecondMainReentry). Two re-entry conditions, one loop:
    //   * a COMMITTED line carrying consecutive plans for this phase (a plan that fired a draw
    //     breakpoint, then the search's re-solve on the post-draw state) -- replay them in
    //     order so realized == scored;
    //   * a NON-committed second main whose executed plan fired a breakpoint -- re-solve fresh
    //     on the realized post-draw state (the executor twin of ApplySecondMainInSearch).
    // SECOND MAIN ONLY, and gated on the LEVER: a committed SearchLine spans MULTIPLE turns
    // ([T4 m1, T5 m1, ...] for an m1-only deck), so "front matches this phase" is TRUE for
    // NEXT TURN's plan whenever two pre-combat entries are adjacent -- an ungated loop here
    // replayed dragonstorm's whole verified line in one main phase (+1.8/game, lever OFF; the
    // 2026-09-06 smoke incident). Consecutive m2 entries, by contrast, can only be a fixpoint
    // continuation pair for THIS turn: every turn's phases begin with a pre-combat entry, so
    // two adjacent is_pre_combat=false plans never straddle a turn boundary. Bounded: a
    // re-entry that finds nothing castable fires no breakpoint, and the hard cap backstops an
    // adversarial draw chain.
    for (int fp = 0; !is_pre_combat && M2FixModeFor(state) != 0 && fp < 8; ++fp)
    {
        if (OpponentHasLost(state)) { break; }
        if (m_ai.HasCommittedPhasePlan(false))
        {
            // A committed same-turn m2 continuation (search-scored) -- replay in order.
            m_ai.TakeTurn(state, is_pre_combat, resolver);
            ResolveStack(state);
            continue;
        }
        // Non-committed second main whose execution DREW: the kill-only scan (mode 1) or the
        // gated re-solve (mode 2) on the realized post-draw state -- the executor twin of the
        // search's fixpoint. Mode 1 either takes an outright kill or changes nothing; mode 2's
        // re-solve re-stamps the draw signal, so a draw chain iterates (bounded by fp's cap
        // and by the signal going false when nothing actionable remains).
        if (!m_ai.WantsSecondMainReentry(state)) { break; }
        if (!m_ai.TrySecondMainStrandedKill(state)) { break; }
        ResolveStack(state);
    }

    if (s_fb_trace && !is_pre_combat && g_fb_activations_this_turn > 0)
    {
        const int main2_casts = state.spells_cast_this_turn - fb_casts_before;
        std::cerr << "[fb_trace] pumped=" << g_fb_activations_this_turn
                  << " main2_casts=" << main2_casts
                  << (main2_casts > 0 ? "  DOUBLE-SPEND" : "  ok") << "\n";
    }

    // Discard lands to Land's Edge after stack resolves so Treasure Hunt's drawn
    // lands are in hand and any Land's Edge cast this turn has entered the battlefield.
    m_ai.ActivateLandsEdge(state, is_pre_combat);

    // Prevent Damage backstop (armed only): no tap-trigger may outlive the main phase.
    dmgev::BackstopFlush(state, "GameEngine::MainPhase"); dmgrx::VerifyQuiescent(state, "GameEngine::MainPhase");

    if (m_logger)
    {
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(state, bf, hand, obf, gy, staged);
        m_logger->CommitPhase(state.ActivePlayer().life, state.Opponent().life, bf, hand, obf, gy, staged, PhaseLibraryTop(state));
    }
}

bool GameEngine::RunQueuedExtraCombats(GameState& state)
{
    while (state.pending_extra_combats > 0)
    {
        --state.pending_extra_combats;
        CombatPhase(state, /*additional=*/true);
        // ...or a duel response ended the game in it (core/DuelResponseHooks.h TurnOver, CR 704.5a).
        if (CheckWinCondition(state) || duelhook::TurnOver()) { state.pending_extra_combats = 0; return true; }
    }
    return false;
}

void GameEngine::CombatPhase(GameState& state, bool additional)
{
    // Mana empties when leaving the pre-combat main phase (CR 500.4): drop any reserve
    // floated this main phase. Mirrors TurnSolver::SimulateCombat (lockstep). Off
    // (MTG_NO_FLOAT_LEFTOVER) -> no-op; byte-identical for non-floating decks regardless.
    if (FloatLeftoverManaEnabled()) { CrossManaBoundary(state, state.active_player_index); }
    // ...and a Colossification ETB tap responded to with the host's mana ability lands now, at the
    // end of the phase (Permanent::etb_tap_pending). Lockstep with TurnSolver::SimulateCombat.
    ApplyPendingEtbTaps(state);
    state.phase = Phase::Combat;

    state.step = Step::BeginCombat;
    ResolveStack(state);
    // Moraug's delayed trigger: "At the beginning of that combat, untap all creatures you control."
    if (additional) { UntapOwnCreaturesForCombat(state, state.active_player_index); }

    // Legend rule (CR 704.5j): a duplicate legendary (e.g. a second Haytham Kenway) is
    // put into the graveyard before attackers are declared, so duplicate legendary lords
    // cannot double-count their continuous buffs. No-op for decks with no legendaries.
    EnforceLegendRule(state, state.active_player_index);
    // CR 704.5m (orphaned Auras -> graveyard): the beginning-of-combat SBA checkpoint, so an Aura that
    // fell off a creature during main 1 is in the graveyard before attackers are declared (where
    // Bruna, Light of Alabaster's trigger can return it). Lockstep with TurnSolver::SimulateCombat.
    SweepOrphanedAuras(state);
    // ...and the same checkpoint for reconfigure creature-ness (Lizard Blades), so a piece whose host
    // left during main 1 by a path that does not refresh is a creature again before attackers are
    // declared. Lockstep with TurnSolver::SimulateCombat. One bool test for every other deck.
    RefreshReconfigureCreatures(state);
    // Bloodghast's "has haste as long as an opponent has 10 or less life": re-derived HERE, where attack
    // legality is decided (lockstep with TurnSolver::SimulateCombat; one bool test for every other deck).
    RefreshOppLifeHaste(state);

    // Ardenn, Intrepid Archaeologist (begin_combat_attach_all): "at the beginning of combat on your
    // turn, you may attach any number of Auras and Equipment you control to target permanent or
    // player". Resolves in the beginning-of-combat step, BEFORE attackers are declared (CR 507 then
    // 508): a moved Colossus Hammer swings this combat and a moved Lightning Greaves lets a
    // summoning-sick creature attack. Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared
    // body). Param-gated inert for every other deck.
    // All beginning-of-combat triggers already exist before either one opens priority. Record
    // source cards and targets on the same board; their effects still read the live board later.
    std::vector<BeginCombatAttachTrigger> ardenn_triggers;
    std::vector<XenagosCombatTrigger> xenagos_triggers;
    if (duelhook::t_priority != nullptr)
    {
        ardenn_triggers = CaptureBeginCombatAttachTriggers(state, state.active_player_index, true);
        xenagos_triggers = CaptureXenagosCombatTriggers(state, state.active_player_index, true);
    }
    if (FireBeginCombatAttach(state, state.active_player_index, /*live=*/true,
                              duelhook::t_priority != nullptr ? &ardenn_triggers : nullptr))
    { m_ai.DropCommittedLineForCtrlInject(); }
    if (duelhook::TurnOver()) { return; }
    if (FireXenagosCombat(state, state.active_player_index, true,
                          duelhook::t_priority != nullptr ? &xenagos_triggers : nullptr))
    { m_ai.DropCommittedLineForCtrlInject(); }
    if (duelhook::TurnOver()) { return; }
    // DUEL WINDOW, BEGINNING OF COMBAT (core/DuelResponseHooks.h, WP10a; null outside a duel side's real turn): after
    // the step's triggers, before attackers are declared (CR 507). The queued plan is stale if the other side acted.
    duelcensus::Note(state, duelcensus::Ev::BeginCombat);   // WP-S0 census (logging only)
    if (duelhook::t_priority != nullptr)
    {
        duelhook::PrioritySite site;
        site.window = duelhook::Window::BeginCombat;
        if (duelhook::t_priority(state, site)) { m_ai.DropCommittedLineForCtrlInject(); }
        if (duelhook::TurnOver()) { return; }   // the response ended the game (CR 704.5a)
    }

    state.step = Step::DeclareAttackers;
    std::vector<Permanent*> declared = m_ai.DeclareAttackers(state);
    ResolveStack(state);

    if (m_logger) { m_logger->StartPhase(state.turn_number, "COMBAT", state.in_extra_turn ? state.extra_turns_taken : 0); }

    // Attack triggers and their priority points resolve in the declare-attackers step.
    // Goldfish keeps the existing step value until the virtual stack migration is complete.
    if (duelhook::t_priority == nullptr) { state.step = Step::CombatDamage; }
    Player& opp = state.Opponent();

    // Convert the declared attackers to stable indices BEFORE any token creation (which
    // push_backs onto the battlefield and would invalidate the pointers). Appending tokens
    // does not shift existing indices.
    std::vector<int> atk_idx;
    atk_idx.reserve(declared.size());
    for (Permanent* p : declared)
    {
        atk_idx.push_back(static_cast<int>(p - state.battlefield.data()));
    }
    // Moraug's "for each time it has attacked this turn": the DECLARED attackers (before any token joins).
    NoteAttacksDeclared(state, state.active_player_index, atk_idx);
    // W1-7 S5: Norin the Wary's "whenever a creature attacks, exile Norin" -- before every declared-prefix bookkeeping
    // and attack trigger below (it repairs atk_idx; a Norin that attacked leaves combat). `declared` (the pointers) is
    // not read after this point. Rollout twin: SimulateOneCombat, same position. Deck-gated (kCtlNorinWatch).
    FireNorinAttackWatchers(state, atk_idx);
    const std::vector<int> declaration_nums = DeclaredNumbers(state, atk_idx, static_cast<int>(atk_idx.size()));
    // Re-finding after several responses must use the ORIGINAL declaration prefix. If its first
    // attacker leaves, a later re-find with the reduced count would misclassify a surviving later
    // attacker as undeclared.
    const int original_declared_n = static_cast<int>(atk_idx.size());
    int declared_n = original_declared_n;
    // These two categories are the first consumers of the declaration batch. Capture both before
    // either helper resolves: a later response to Beastmaster Ascension cannot erase Inferno
    // Titan's already-triggered damage by removing the Titan from combat or the battlefield.
    // Keep their priority points closed until every attack-trigger helper consumes this batch.
    std::vector<AttackUtvaraTrigger> utvara_triggers;
    std::vector<AttackQuestTrigger> quest_triggers;
    std::vector<AttackHoneTrigger> hone_triggers;
    std::vector<AttackDamageTrigger> damage_triggers;
    std::vector<AttackModalTrigger> modal_triggers;
    std::vector<AttackChooseOneTrigger> choose_triggers;
    std::vector<AttackMilitiaTrigger> militia_triggers;
    std::vector<AttackThresholdTrigger> threshold_triggers;
    std::vector<AttackUntapManaTrigger> untap_mana_triggers;
    std::vector<AttackDoubleTeamTrigger> double_team_triggers;
    std::vector<AttackExileTopTrigger> exile_top_triggers;
    std::vector<AttackOneOrMoreTokenTrigger> one_or_more_triggers;
    std::vector<AttackGoblinGuideTrigger> guide_triggers;
    std::vector<AttackUntapSnowTrigger> untap_snow_triggers;
    std::vector<AttackBattleCryTrigger> battle_cry_triggers;
    std::vector<AttackAnnihilatorTrigger> annihilator_triggers;
    std::vector<AttackLifegainTeamPumpTrigger> lifegain_team_triggers;
    std::vector<AttackSacFlingTrigger> sac_fling_triggers;
    std::vector<AttackPutFromHandTrigger> put_from_hand_triggers;
    std::vector<AttackReanimateTrigger> reanimate_triggers;
    std::vector<AttackCreateTokenTrigger> create_token_triggers;
    std::vector<AttackSelfPumpTrigger> self_pump_triggers;
    std::vector<AttackDigAttachTrigger> dig_attach_triggers;
    std::vector<AttackEquipDigHandTrigger> equip_dig_triggers;
    std::vector<AttackGatherAuraTrigger> gather_aura_triggers;
    std::vector<AttackAttachEquipmentTrigger> attach_equipment_triggers;
    std::vector<AttackDrawTrigger> draw_triggers;
    std::vector<AttackLandSearchTrigger> land_search_triggers;
    if (duelhook::t_priority != nullptr)
    {
        utvara_triggers = CaptureUtvaraAttackTriggers(state, state.active_player_index, atk_idx);
        quest_triggers = CaptureAttackQuestTriggers(state, state.active_player_index, atk_idx);
        hone_triggers = CaptureAttackHoneTriggers(state, state.active_player_index, atk_idx);
        damage_triggers = CaptureAttackDamageTriggers(state, state.active_player_index, atk_idx);
        modal_triggers = CaptureAttackModalTriggers(state, state.active_player_index, atk_idx);
        choose_triggers = CaptureAttackChooseOneTriggers(state, state.active_player_index, atk_idx);
        militia_triggers = CaptureAttackMilitiaTriggers(state, state.active_player_index, atk_idx);
        threshold_triggers = CaptureAttackThresholdTriggers(state, state.active_player_index, atk_idx);
        untap_mana_triggers = CaptureAttackUntapManaTriggers(state, state.active_player_index, atk_idx);
        double_team_triggers = CaptureAttackDoubleTeamTriggers(state, state.active_player_index, atk_idx);
        exile_top_triggers = CaptureAttackExileTopTriggers(state, state.active_player_index, atk_idx);
        one_or_more_triggers = CaptureAttackOneOrMoreTokenTriggers(state, state.active_player_index, atk_idx);
        guide_triggers = CaptureAttackGoblinGuideTriggers(state, state.active_player_index, atk_idx);
        untap_snow_triggers = CaptureAttackUntapSnowTriggers(state, state.active_player_index, atk_idx);
        battle_cry_triggers = CaptureAttackBattleCryTriggers(state, state.active_player_index, atk_idx);
        annihilator_triggers = CaptureAttackAnnihilatorTriggers(state, state.active_player_index, atk_idx);
        lifegain_team_triggers = CaptureAttackLifegainTeamPumpTriggers(state, state.active_player_index, atk_idx);
        sac_fling_triggers = CaptureAttackSacFlingTriggers(state, state.active_player_index, atk_idx);
        put_from_hand_triggers = CaptureAttackPutFromHandTriggers(
            state, state.active_player_index, atk_idx, static_cast<int>(atk_idx.size()));
        reanimate_triggers = CaptureAttackReanimateTriggers(state, state.active_player_index, atk_idx,
                                                            /*declaration_choice=*/true);
        create_token_triggers = CaptureAttackCreateTokenTriggers(
            state, state.active_player_index, &atk_idx, static_cast<int>(atk_idx.size()));
        self_pump_triggers = CaptureAttackSelfPumpTriggers(
            state, state.active_player_index, atk_idx, static_cast<int>(atk_idx.size()));
        dig_attach_triggers = CaptureAttackDigAttachTriggers(
            state, state.active_player_index, atk_idx, static_cast<int>(atk_idx.size()));
        equip_dig_triggers = CaptureAttackEquipDigHandTriggers(
            state, state.active_player_index, atk_idx, static_cast<int>(atk_idx.size()));
        gather_aura_triggers = CaptureAttackGatherAuraTriggers(
            state, state.active_player_index, atk_idx, static_cast<int>(atk_idx.size()));
        attach_equipment_triggers = CaptureAttackAttachEquipmentTriggers(
            state, state.active_player_index, atk_idx, static_cast<int>(atk_idx.size()),
            /*freeze_targets=*/true, /*live=*/true);
        draw_triggers = CaptureAttackDrawTriggers(state, state.active_player_index, atk_idx);
        land_search_triggers = CaptureAttackLandSearchTriggers(state, state.active_player_index, atk_idx);
    }

    // Utvara resolves first as before, but the duel has already frozen every attack trigger's
    // declaration facts. Its tokens enter before the other triggers resolve and before blockers;
    // later removal of Utvara or a declared Dragon cannot undo the token trigger.
    if (FireUtvaraAttackTokens(state, state.active_player_index, atk_idx,
                               duelhook::t_priority != nullptr ? &utvara_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Beastmaster Ascension's quest counters: one trigger per DECLARED attacker, resolving in the
    // declare-attackers step so the +5/+5 applies to this same combat. Fired BEFORE the Adeline
    // token block below, because tokens PUT onto the battlefield attacking were never declared
    // (CR 508.4) and must not trigger it. Mirrors TurnSolver::SimulateCombat (lockstep). Gated inert.
    if (ApplyAttackQuestCounters(state, state.active_player_index, atk_idx,
                                duelhook::t_priority != nullptr ? &quest_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    if (ApplyAttackHoneCounters(state, state.active_player_index, atk_idx,
                                duelhook::t_priority != nullptr ? &hone_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Inferno Titan's attack half ("whenever this creature enters or attacks, it deals 3 damage"):
    // 3 to the opponent's face per attacking copy. Fired HERE, before the Adeline token block, for
    // the same CR 508.4 reason the quest counters above are -- a token PUT onto the battlefield
    // attacking was never declared and must not trigger it. Mirrors TurnSolver::SimulateCombat.
    if (ApplyAttackTriggerDamage(state, state.active_player_index, atk_idx,
                                 duelhook::t_priority != nullptr ? &damage_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    // CARDS4 Jaya, Fiery Negotiator -2's delayed "whenever you attack this turn" trigger: damage = the attackers to the
    // marked creature, before blockers. Mirrors TurnSolver's SimulateOneCombat (lockstep). 0 mark -> a no-op.
    FireJayaAttackMark(state, state.active_player_index, atk_idx);
    if (duelhook::TurnOver()) { return; }

    // Tectonic Giant's modal attack trigger ("choose one -- 3 damage to each opponent; or exile
    // the top two and play one"). Same CR 508.4 position as the two calls above. The MODE is the
    // searched Plan::tectonic_mode_choice pin. Mirrors TurnSolver::SimulateCombat.
    if (ApplyAttackModalTriggers(state, state.active_player_index, atk_idx,
                                 duelhook::t_priority != nullptr ? &modal_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    // Elder Gargaroth's "choose one" attack trigger (token / life / draw): same CR 508.4 point, the searched
    // GameState::scripted_attack_choose_mode pin. Mirrors TurnSolver's SimulateOneCombat (lockstep, ONE shared
    // helper). Deck-gated inert.
    if (ApplyAttackChooseOneTriggers(state, state.active_player_index, atk_idx,
                                     duelhook::t_priority != nullptr ? &choose_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    // W1-7 Cityscape Leveler's attack trigger: same CR 508.4 point, the searched GameState::scripted_attack_destroy pin
    // (the human is asked). Mirrors TurnSolver's SimulateOneCombat (lockstep, ONE shared helper; it repairs atk_idx).
    // Deck-gated inert. No duel response window (disclosed in the helper).
    if (FireLevelerAttackTriggers(state, state.active_player_index, atk_idx, /*live=*/true))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Primeval Titan's attack trigger ("whenever this creature enters or attacks, you may search
    // your library for up to two land cards, put them onto the battlefield tapped"): same CR 508.4
    // position (declared attackers only), BEFORE anything reads power, so the fetched lands'
    // landfall payloads pump attacking Plants this combat. Pick = the searched
    // Plan::attack_land_search_choice pin. Repairs atk_idx (a fetched Karoo's bounce erases a slot).
    // Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared helper). Param-gated inert.
    m_ai.DecideAttackLand(state, atk_idx, additional,
                          duelhook::t_priority != nullptr ? &land_search_triggers : nullptr);
    if (FireAttackLandSearch(state, state.active_player_index, atk_idx,
                             duelhook::t_priority != nullptr ? &land_search_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    // ...then the IN-COMBAT Khalni Heart Expedition crack: an Expedition the trigger's landfalls
    // filled can be activated before damage (it has no timing restriction), so its two lands' landfall
    // reaches the attacking Plants too. Searched (Plan::combat_crack_choice); the human is asked.
    FireCombatLandSearchCracks(state, state.active_player_index, atk_idx);

    declared_n = static_cast<int>(atk_idx.size());   // CR 508.4: before tokens join (Ilharg's put may shrink it)
    const int exalted_at_declare = ExaltedAtDeclare(state, state.active_player_index, declared_n);   // CR 506.5
    NotePlayCombatDeclared(state, atk_idx);   // display-only hint (PlayCombatDisplay): never read by play
    // Mavren Fein, Dusk Apostle: "whenever one or more nontoken Vampires you control attack, create a
    // 1/1 white Vampire token with lifelink" -- once per combat, over the DECLARED attackers, BEFORE the
    // Adeline block so its untapped, non-attacking token is never appended to atk_idx. Mirrors
    // TurnSolver::SimulateCombat (lockstep, ONE shared helper). Param-gated inert.
    if (FireAttackOneOrMoreTokens(state, state.active_player_index, atk_idx,
                                  duelhook::t_priority != nullptr ? &one_or_more_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, declaration_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    if (FireMilitiaPrideTokens(state, state.active_player_index, atk_idx,
                               duelhook::t_priority != nullptr ? &militia_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        // Recount the ORIGINAL declaration prefix, then retain Pride tokens that entered
        // attacking during this helper. A response may have erased earlier battlefield slots.
        std::vector<int> attacking_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(declaration_nums.begin(), declaration_nums.end(), num) == declaration_nums.end())
            { attacking_nums.push_back(num); }
        }
        duelhook::RefindAttackers(state, attacking_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    // Ilharg, the Raze-Boar's attack put (Boars I5a): after the declared count, before anything reads power, so a
    // put End-Raze's ETB pump lands before damage. Mirrors SimulateOneCombatAfterTitan (lockstep, ONE shared
    // helper). Param-gated inert (one scan of the declared attackers).
    FireAttackPutFromHand(state, state.active_player_index, atk_idx, declared_n, /*live=*/true,
                          duelhook::t_priority != nullptr ? &put_from_hand_triggers : nullptr);
    // Thunderkin Awakener: each DECLARED copy returns a graveyard card tapped and attacking (searched pick,
    // GameState::scripted_attack_reanimate; repairs atk_idx). Mirrors TurnSolver's SimulateOneCombatAfterTitan
    // (lockstep, ONE shared helper). Deck-gated inert.
    FireAttackReanimate(state, state.active_player_index, atk_idx, /*live=*/true,
                        duelhook::t_priority != nullptr ? &reanimate_triggers : nullptr);
    // Attack triggers that create tapped-and-attacking tokens (Adeline). The declaration
    // snapshot keeps an already-created trigger even if its source or all attackers leave.
    // Geist of Saint Traft's Angel: "exile that token at end of combat" -- the numbers collected here are
    // exiled at Step::EndCombat below (ExileEndOfCombatTokens; rollout twin SimulateOneCombatAfterTitan).
    std::vector<int> eoc_exile_nums;
    if (duelhook::t_priority != nullptr)
    {
        // The declaration batch owns these triggers, even if a response removes a source.
        // Track attackers by card number between trigger resolutions: a response can erase a
        // battlefield slot, while each token effect can add more attacking creatures.
        std::vector<int> attacking_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(attacking_nums.begin(), attacking_nums.end(), num) == attacking_nums.end())
            { attacking_nums.push_back(num); }
        }
        for (const AttackCreateTokenTrigger& trigger : create_token_triggers)
        {
            StackEntry object;
            object.type = StackEntry::EntryType::Triggered;
            object.source = trigger.source;
            object.controller_index = trigger.controller;
            duelhook::PrioritySite site;
            site.kind = duelhook::PrioritySite::Kind::InlineTrigger;
            site.object = &object;
            site.counterable = true;   // W3-TRIG: this site skips its resolution when the point countered it
            if (duelhook::t_priority(state, site))
            {
                m_ai.DropCommittedLineForCtrlInject();
                duelhook::RefindAttackers(state, attacking_nums, original_declared_n, atk_idx, declared_n);
            }
            if (duelhook::TurnOver()) { return; }
            if (site.countered) { continue; }   // W3-TRIG: a countered trigger does nothing (CR 701.5a); the next one opens
            const std::vector<AttackCreateTokenTrigger> one{trigger};
            const int tok_start = FireAttackCreateTokens(
                state, state.active_player_index, &atk_idx, declared_n, &eoc_exile_nums, &one);
            for (int i = tok_start; i < static_cast<int>(state.battlefield.size()); ++i)
            {
                atk_idx.push_back(i);
                attacking_nums.push_back(state.battlefield[static_cast<std::size_t>(i)].card.m_number);
            }
        }
    }
    else if (!atk_idx.empty() || !create_token_triggers.empty())
    {
        // atk_idx is passed, not omitted: a creature-scoped token trigger (Hero of Bladehold's
        // "whenever THIS CREATURE attacks") must fire only when its own source is in that list.
        int tok_start = FireAttackCreateTokens(
            state, state.active_player_index, &atk_idx, declared_n, &eoc_exile_nums,
            duelhook::t_priority != nullptr ? &create_token_triggers : nullptr);
        for (int i = tok_start; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            atk_idx.push_back(i);
        }
    }

    // Kalonian Hydra: each DECLARED copy doubles the +1/+1 counters on every creature we control, after
    // every counter-putting attack trigger above (CR 603.3b, doubling-last dominant) and before anything
    // reads power. Mirrors SimulateOneCombatAfterTitan (lockstep, ONE shared helper). Param-gated inert.
    std::vector<int> double_attack_nums;
    if (duelhook::t_priority != nullptr && !double_team_triggers.empty())
    {
        double_attack_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(double_attack_nums.begin(), double_attack_nums.end(), num) == double_attack_nums.end())
            { double_attack_nums.push_back(num); }
        }
    }
    bool double_changed = false;
    ApplyAttackDoubleTeamCounters(state, state.active_player_index, atk_idx, declared_n,
                                  duelhook::t_priority != nullptr ? &double_team_triggers : nullptr,
                                  &double_changed);
    if (double_changed)
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, double_attack_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Goblins attack-trigger self-pumps (Piledriver +2/+0 per other attacking Goblin; Muxus +1/+1
    // per other Goblin you control): applied at declare-attackers BEFORE the damage loop reads power,
    // as until-end-of-turn temp bonuses. Mirrors TurnSolver::SimulateCombat (lockstep). Gated inert.
    ApplyAttackSelfPumps(state, state.active_player_index, atk_idx, declared_n,
                         duelhook::t_priority != nullptr ? &self_pump_triggers : nullptr);

    // Battle cry (Accorder Paladin, Hero of Bladehold): each OTHER attacking creature gets +1/+0
    // per attacking battle-cry source. AFTER the token block above, so Hero's own Soldiers and
    // Adeline's Human are pumped too (CR 603.3b -- the player orders simultaneous attack triggers,
    // and tokens-first is strictly dominant here). Mirrors TurnSolver::SimulateCombat. Gated inert.
    ApplyBattleCry(state, state.active_player_index, atk_idx, declared_n,
                   duelhook::t_priority != nullptr ? &battle_cry_triggers : nullptr);
    // Annihilator (Emrakul, Ulamog the Infinite Gyre): the defending player sacrifices N permanents.
    // Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared helper). Deck-gated inert.
    // DUEL (R2-7 / R2-8): the defender's window and choice run inside (duelhook::t_annihilator); its choice is not the
    // oldest-first rule the attacker's lookahead predicted, so the queued line is stale.
    if (ApplyAnnihilator(state, state.active_player_index, atk_idx, declared_n, &declared_n,
                         duelhook::t_priority != nullptr ? &annihilator_triggers : nullptr))
    { m_ai.DropCommittedLineForCtrlInject(); }
    std::vector<int> exile_attack_nums;
    if (duelhook::t_priority != nullptr && !exile_top_triggers.empty())
    {
        exile_attack_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(exile_attack_nums.begin(), exile_attack_nums.end(), num) == exile_attack_nums.end())
            { exile_attack_nums.push_back(num); }
        }
    }
    if (ApplyAttackExileDefenderTop(state, state.active_player_index, atk_idx, declared_n,
                                    duelhook::t_priority != nullptr ? &exile_top_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, exile_attack_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Two-Headed Hellkite attack-trigger draw (attack_draw_cards): drawn at declare-attackers,
    // so the cards are in hand for the post-combat main. Mirrors TurnSolver::SimulateCombat.
    ApplyAttackDrawTriggers(state, state.active_player_index, atk_idx, declared_n,
                            duelhook::t_priority != nullptr ? &draw_triggers : nullptr);
    std::vector<int> guide_attack_nums;
    if (duelhook::t_priority != nullptr && !guide_triggers.empty())
    {
        guide_attack_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(guide_attack_nums.begin(), guide_attack_nums.end(), num) == guide_attack_nums.end())
            { guide_attack_nums.push_back(num); }
        }
    }
    if (ApplyGoblinGuideAttackTriggers(state, state.active_player_index, atk_idx, declared_n,
                                      duelhook::t_priority != nullptr ? &guide_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        duelhook::RefindAttackers(state, guide_attack_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Jorn, God of Winter: in a real duel its untap resolves here, before the next priority point.
    // The hook-null goldfish/rollout path retains the older post-damage application. Combat.cpp
    // suppresses only its late declaration tap of snow attackers that stayed untapped meanwhile.
    std::vector<int> jorn_untapped;
    if (duelhook::t_priority != nullptr && !untap_snow_triggers.empty())
    {
        std::vector<int> attacking_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(attacking_nums.begin(), attacking_nums.end(), num) == attacking_nums.end())
            { attacking_nums.push_back(num); }
        }
        for (const AttackUntapSnowTrigger& trigger : untap_snow_triggers)
        {
            StackEntry object;
            object.type = StackEntry::EntryType::Triggered;
            object.source = trigger.source;
            object.controller_index = trigger.controller;
            duelhook::PrioritySite site;
            site.kind = duelhook::PrioritySite::Kind::InlineTrigger;
            site.object = &object;
            if (duelhook::t_priority(state, site))
            {
                m_ai.DropCommittedLineForCtrlInject();
                duelhook::RefindAttackers(state, attacking_nums, original_declared_n, atk_idx, declared_n);
            }
            if (duelhook::TurnOver()) { return; }
            UntapSnowPermanents(state, state.active_player_index);
            const bool ice_grants = AnyIceCounters(state) && IceGrantsSnow(state);
            for (int i : atk_idx)
            {
                if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
                const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
                if (p.controller_index != state.active_player_index
                    || !(p.card.HasSupertype(Supertype::Snow) || (ice_grants && p.ice_counters > 0)))
                { continue; }
                if (std::find(jorn_untapped.begin(), jorn_untapped.end(), p.card.m_number) == jorn_untapped.end())
                { jorn_untapped.push_back(p.card.m_number); }
            }
        }
    }
    const bool jorn_untap = AttackUntapSnowFires(
        state, state.active_player_index, atk_idx, declared_n,
        duelhook::t_priority != nullptr ? &untap_snow_triggers : nullptr);
    // Raggadragga (attack_untap_mana_ability_attackers, Boars I3b): the DECLARED attackers with a mana ability (the
    // first declared_n slots), by m_number; untapped right after ResolveCombatDamage, beside Jorn's untap.
    if (duelhook::t_priority != nullptr)
    {
        // Each Raggadragga/attacker pair already triggered at declaration. Keep the
        // original prefix and any attacking tokens stable across a response that
        // removes a battlefield slot before the later combat helpers use atk_idx.
        std::vector<int> attacking_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(attacking_nums.begin(), attacking_nums.end(), num) == attacking_nums.end())
            { attacking_nums.push_back(num); }
        }
        for (const AttackUntapManaTrigger& trigger : untap_mana_triggers)
        {
            StackEntry object;
            object.type = StackEntry::EntryType::Triggered;
            object.source = trigger.source;
            object.controller_index = trigger.controller;
            duelhook::PrioritySite site;
            site.kind = duelhook::PrioritySite::Kind::InlineTrigger;
            site.object = &object;
            if (duelhook::t_priority(state, site))
            {
                m_ai.DropCommittedLineForCtrlInject();
                duelhook::RefindAttackers(state, attacking_nums, original_declared_n, atk_idx, declared_n);
            }
            if (duelhook::TurnOver()) { return; }
        }
    }
    const std::vector<int> ragga_untap = AttackUntapManaAttackers(
        state, state.active_player_index, atk_idx, declared_n,
        duelhook::t_priority != nullptr ? &untap_mana_triggers : nullptr);

    // Blossoming Bogbeast: gain 2, then team +X/+X (X = life gained this turn). AFTER the token
    // block above so tokens put onto the battlefield attacking receive the pump (CR 603.3b lets the
    // controller order simultaneous attack triggers, and tokens-first is strictly dominant against
    // an opponent that never blocks -- the ApplyBattleCry precedent), and BEFORE the damage loop
    // reads power, so the counters the gain triggers grow this very swing. Mirrors
    // TurnSolver::SimulateCombat (lockstep -- ONE shared helper). Gated inert.
    if (ApplyAttackLifegainTeamPump(state, state.active_player_index, atk_idx, declared_n,
                                    duelhook::t_priority != nullptr ? &lifegain_team_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        std::vector<int> attacking_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(attacking_nums.begin(), attacking_nums.end(), num) == attacking_nums.end())
            { attacking_nums.push_back(num); }
        }
        duelhook::RefindAttackers(state, attacking_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }
    // Harbin, Vanguard Aviator: "whenever you attack with five or more Soldiers" -- counted over the
    // DECLARED attackers (declared_n, captured before the token block), pump applied after it.
    // Mirrors TurnSolver::SimulateCombat (lockstep -- ONE shared helper). Gated inert.
    if (ApplyAttackThresholdTeamPump(state, state.active_player_index, atk_idx, declared_n,
                                     duelhook::t_priority != nullptr ? &threshold_triggers : nullptr))
    {
        m_ai.DropCommittedLineForCtrlInject();
        std::vector<int> attacking_nums = declaration_nums;
        for (int i : atk_idx)
        {
            if (i < 0 || i >= static_cast<int>(state.battlefield.size())) { continue; }
            const int num = state.battlefield[static_cast<std::size_t>(i)].card.m_number;
            if (std::find(attacking_nums.begin(), attacking_nums.end(), num) == attacking_nums.end())
            { attacking_nums.push_back(num); }
        }
        duelhook::RefindAttackers(state, attacking_nums, original_declared_n, atk_idx, declared_n);
    }
    if (duelhook::TurnOver()) { return; }

    // Bruna, Light of Alabaster's attack trigger (gather Auras from the battlefield / put Aura cards
    // from hand and graveyard onto her), then Arcanum Wings' IN-COMBAT aura swap window -- both
    // AFTER the attack pumps above and BEFORE anything reads power, so the Auras swing THIS combat;
    // the swap after the gather, so every attack trigger has resolved (the swap window opens once
    // they have). BEFORE Firebreathe so a greedy leftover-mana sink can never eat the swap's mana.
    // Mirrors TurnSolver::SimulateCombat (lockstep; ONE shared helper each). Both inert unless a
    // Bruna / an Aura-swap pin is present.
    FireAttackGatherAuras(state, state.active_player_index, atk_idx, declared_n,
                          duelhook::t_priority != nullptr ? &gather_aura_triggers : nullptr);
    // PUMP CENSUS (control-mode replays only, design 5.6.1 default (2)): the board after the declare-attackers
    // triggers, before the instant-speed pumps below (aura swap, transform, firebreathing, the in-combat doublers);
    // DeclareBlocks compares the rule's declaration on it with the one on the pumped board. Inert at ctrl_block 0.
    if (state.ctrl_block != 0) { ctrlinject::SnapshotPrePump(state); }
    ApplyCombatAuraSwap(state, state.active_player_index, atk_idx);
    // Bloodline Keeper's IN-COMBAT transform (Vampires B): after every attack trigger (Mavren Fein's
    // token may be the fifth Vampire) and before anything reads power, so Lord of Lineage's +2/+2
    // reaches THIS combat's attackers. Searched (Plan::combat_transform_choice); the human is asked.
    // Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared helper). Gated inert.
    ApplyCombatTransforms(state, state.active_player_index, atk_idx);

    // Firebreathing (Scourge {R}:+1/+0 self, Lathliss {1}{R}: Dragons +1/+0 team): spend LEFTOVER
    // combat mana on attacker pumps BEFORE the damage loop reads their power. Delegated to the
    // AIEngine (it owns BuildAvailableMana/TapForCost); the shared ApplyFirebreathing reads a pool
    // byte-identical to the rollout's BuildPool -> lockstep. Inert without a firebreathing param.
    m_ai.Firebreathe(state, atk_idx);
    if (duelcensus::On())   // WP-S0 census (logging only): each firebreathing pump is an activated ability
    { duelcensus::Note(state, duelcensus::Ev::Activated, duelcensus::EvArgs{ nullptr, 0, g_fb_activations_this_turn, nullptr }); }

    // Exalted (Ignoble Hierarch): +1/+1 per Exalted ability to the creature DECLARED alone (CR 506.5; an
    // undeclared token / put body joining it does not cancel it). Shared with SimulateOneCombatAfterTitan.
    int exalted_bonus = ExaltedBonusForCombat(state, atk_idx, declared_n, exalted_at_declare);
    NotePlayCombatExalted(state, atk_idx, exalted_bonus);   // display-only: the board after combat shows +N/+N
    // Doubler after exalted (USER 2026-11-13, MTG_DOUBLER_AFTER_EXALTED): the plan's trailing doublers
    // are cast now, after exalted resolved, so they double its +E too. Lockstep twin: SimulateCombat.
    if (exalted_bonus > 0)
    {
        const Permanent& lone = state.battlefield[static_cast<std::size_t>(atk_idx[0])];
        const int dbl_extra = DoublerDeferExaltedExtra(state, lone, exalted_bonus);
        if (dbl_extra > 0)
        {
            if (g_play_event_sink)
            {
                // The run's spells are the latest doubler cards in the graveyard (nothing was cast after them).
                const int slot = DoublerDeferLiveSlot(state, lone);
                std::string names;
                const GameState::DblCombatPay* cp = DoublerCombatPayOn() ? DblCpLive(state) : nullptr;
                if (cp != nullptr)
                {
                    // MTG_DOUBLER_COMBAT_PAY: exactly the doublers whose mana came from the combat step.
                    for (const GameState::DblCombatRec& r : cp->recs)
                    { if (r.st == 3 && r.slot == slot) { names += (names.empty() ? "" : ", ") + r.name; } }
                }
                int left = (slot >= 0 && cp == nullptr) ? state.dbl_defer_n[slot] : 0;
                const auto& gy = state.ActivePlayer().graveyard;
                for (auto it = gy.rbegin(); it != gy.rend() && left > 0; ++it)
                {
                    const CardDefinition* d = CardDatabase::Instance().LookupCached(*it);
                    if (d == nullptr || !d->params.trick_double_power) { continue; }
                    names = it->m_name.str() + (names.empty() ? "" : ", ") + names;
                    --left;
                }
                if (names.empty()) { names = "the doublers"; }
                EmitPlayEvent(state.turn_number, "combat",
                              names + " cast in combat after exalted (declare-attackers step): "
                              + lone.card.m_name.str() + " +" + std::to_string(dbl_extra)
                              + " power (exalted +" + std::to_string(exalted_bonus) + " doubled)");
            }
            exalted_bonus += dbl_extra;
        }
    }


    // Raubahn, Bull of Ala Mhigo's attack trigger ("attach up to one target Equipment you control to
    // target attacking creature"): a declared Raubahn only, BEFORE the damage loop reads power, so the
    // moved Equipment swings this combat. Pair = the searched Plan::attack_attach_choice pin (the human
    // picks through two attach_host board-clicks). Repairs atk_idx (an attached Lizard Blades leaves
    // combat, CR 506.4). Immediately before the Skyhunter dig so the trigger order is one place in both
    // worlds. Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared body). Param-gated inert.
    FireAttackAttachEquipment(state, state.active_player_index, atk_idx, /*live=*/true, &declared_n,
                              duelhook::t_priority != nullptr ? &attach_equipment_triggers : nullptr);

    // Armored Skyhunter attack-trigger dig-and-attach: fired AFTER attack pumps/draws and BEFORE
    // the damage loop reads power, so a put-and-attached Colossus Hammer swings this combat.
    // Mirrors TurnSolver::SimulateCombat (lockstep). Param-gated inert for every other deck.
    FireAttackDigAttach(state, state.active_player_index, atk_idx, declared_n,
                        duelhook::t_priority != nullptr ? &dig_attach_triggers : nullptr);

    // Adaptive Omnitool's attack dig-to-HAND. Same two-world lockstep contract, immediately after
    // its dig-and-attach sibling so the trigger order is one place in both worlds. Ordering against
    // the Skyhunter put is unobservable here (this one only moves a card to hand, which cannot
    // change what the put may legally attach to), but keeping them adjacent is what makes that
    // checkable. Param-gated inert for every other deck.
    FireAttackEquipDigHand(state, state.active_player_index, atk_idx, declared_n,
                           duelhook::t_priority != nullptr ? &equip_dig_triggers : nullptr);

    // Surtland Flinger's attack-trigger fling: sacrifice another creature, deal its power (doubled
    // for a Giant) to the opponent's face. AFTER the pumps so the victim's power is read buffed,
    // BEFORE ResolveCombatDamage so a sacrificed attacker deals no combat damage. Mutates atk_idx
    // (the sacrifice shifts battlefield indices) -- see the contract note on the function.
    { const std::vector<int> decl_nums = DeclaredNumbers(state, atk_idx, declared_n);
      FireAttackSacFling(state, state.active_player_index, atk_idx, declared_n,
                         duelhook::t_priority != nullptr ? &sac_fling_triggers : nullptr);
      declared_n = RecountDeclared(state, atk_idx, decl_nums); }

    // Captured HERE, after every declare-attackers trigger has resolved, so the combat-damage
    // event's "(before->after)" range reports COMBAT DAMAGE ONLY. It used to be captured before
    // FireAttackSacFling, which made a 4-power attacker's log line read as a 16-point life swing
    // on a turn the Flinger also flung (life totals were always correct; only the annotation
    // paired the wrong two numbers). Flagged by several Stage-5d sweep agents, 2026-09-22.
    const int opp_life_before = opp.life;                  // play-viewer event: "(before->after)"

    // Damage, remaining attack triggers and the Goblin Lackey cheat are shared with the
    // rollout (ResolveCombatDamage, Combat.cpp) so the two can never disagree on what an attack
    // does. Only the real game collects the per-attacker descriptions for the play viewer.
    // DUEL (docs/design/duel-s1-plan.md 3.5): in a duel's real state the defender's searched declaration is forced for
    // this one combat. Inert (one thread-local compare) in every other game.
    // DUEL RESPONSE WINDOW (core/DuelHooks.h; null outside a duel side thread's real turn): the defender may exile
    // attackers at instant speed (Parallax Wave) before it blocks. The attacker's queued plan is stale if it did.
    // DUEL WINDOW, AFTER ATTACKERS (core/DuelResponseHooks.h, WP10a): the generalised window first, then the existing
    // Wave / Force window on the board it leaves. After a change the attackers are re-found by card number.
    if (duelcensus::On() && !atk_idx.empty())   // WP-S0 census (logging only)
    { duelcensus::Note(state, duelcensus::Ev::Attackers, duelcensus::EvArgs{ nullptr, 0, 1, &atk_idx }); }
    if (duelhook::t_priority != nullptr && !atk_idx.empty())
    {
        duelhook::PrioritySite site;
        site.window = duelhook::Window::AfterAttackers;
        site.atk_idx = &atk_idx;
        site.declared_n = declared_n;
        site.exalted_bonus = exalted_bonus;
        const std::vector<int> nums = DeclaredNumbers(state, atk_idx, static_cast<int>(atk_idx.size()));
        if (duelhook::t_priority(state, site))
        {
            m_ai.DropCommittedLineForCtrlInject();
            duelhook::RefindAttackers(state, nums, site.declared_n, atk_idx, declared_n);
        }
        if (duelhook::TurnOver()) { return; }   // the response ended the game (CR 704.5a)
    }
    if (duelhook::t_combat_response != nullptr && duelhook::t_combat_response(state, atk_idx, exalted_bonus, declared_n))
    { m_ai.DropCommittedLineForCtrlInject(); }
    ctrlblock::DuelForceScope duel_blocks(state, atk_idx, exalted_bonus, declared_n);
    state.step = Step::CombatDamage;
    const CombatDamageResult combat =
        ResolveCombatDamage(state, atk_idx, exalted_bonus, /*collect_descs=*/g_play_event_sink != nullptr,
                            declared_n, duelhook::t_priority != nullptr && jorn_untap ? &jorn_untapped : nullptr);
    if (combat.priority_changed) { m_ai.DropCommittedLineForCtrlInject(); }
    if (duelhook::TurnOver()) { return; }   // an after-blockers response ended the game (CR 704.5a)
    // Walking Ballista's post-combat-damage lethal finish (shared; rollout twin: SimulateOneCombat). Runs
    // AFTER the damage and its lifelink gains, BEFORE the history line below reads total_combat_dmg.
    CounterPingFinish(state, state.active_player_index);
    if (jorn_untap && duelhook::t_priority == nullptr)
    { UntapSnowPermanents(state, state.active_player_index); }   // legacy hook-null path
    UntapManaAttackers(state, state.active_player_index, ragga_untap);   // Raggadragga, see above (no-op when empty)
    // Zhur-Taa Druid's post-combat lethal finish (shared; rollout twin: SimulateOneCombat). No-op unless
    // ready ping dorks alone are lethal -- i.e. for every deck without one.
    PingDorkFinish(state, state.active_player_index);
    const int total_combat_dmg = combat.total_damage;
    const int trigger_life_loss = combat.trigger_life_loss;

    if (m_logger && total_combat_dmg > 0)
    {
        m_logger->LogAttack(total_combat_dmg, opp.life);
    }
    // Play-viewer history: enumerate the attackers and the damage they dealt (real play only).
    if (g_play_event_sink && total_combat_dmg > 0)
    {
        std::string names;
        for (size_t i = 0; i < combat.attacker_descs.size(); ++i)
        { names += (i ? ", " : "") + combat.attacker_descs[i]; }
        if (trigger_life_loss > 0)
        { names += (names.empty() ? "" : " + ") + std::to_string(trigger_life_loss) + " (attack triggers)"; }
        // Damage triggers raised by the combat damage (a Boros Reckoner / Guilty Conscience reflection) resolve
        // inside ResolveCombatDamage, so the arrow's after-life already includes them: name that part, or the event
        // reads '7 to opponent (9->-1)' (Stuffy Doll claude-play sweep 2026-11-20, seed 930011). Viewer text only.
        const int other_loss = opp_life_before - opp.life - total_combat_dmg - trigger_life_loss;
        const std::string other = other_loss > 0
            ? " + " + std::to_string(other_loss) + " from damage triggers" : std::string();
        EmitPlayEvent(state.turn_number, "combat",
                      "⚔ attacked: " + names + " — " + std::to_string(total_combat_dmg)
                      + " to opponent" + other + " (" + std::to_string(opp_life_before) + "→"
                      + std::to_string(opp.life) + ")");
    }

    CheckStateBasedActions(state);
    ResolveStack(state);

    state.step = Step::EndCombat;
    // "Exile that token at end of combat" (Geist of Saint Traft; CR 511.2). Lockstep twin in
    // TurnSolver's SimulateOneCombatAfterTitan. Empty for every deck without such a source.
    if (!eoc_exile_nums.empty()) { ExileEndOfCombatTokens(state, eoc_exile_nums); }
    ResolveStack(state);

    if (m_logger)
    {
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(state, bf, hand, obf, gy, staged);
        m_logger->CommitPhase(state.ActivePlayer().life, opp.life, bf, hand, obf, gy, staged, PhaseLibraryTop(state));
    }
}

void GameEngine::EndStep(GameState& state)
{
    CrossManaBoundary(state, state.active_player_index);
    state.phase = Phase::Ending;
    state.step  = Step::End;
    // Abiding Grace's legal targets are fixed as its trigger goes on the stack -- the beginning of
    // this step, before any other beginning-of-step effect below resolves (CR 603.3d). Lockstep twin
    // at the top of TurnSolver::SimulateEndAndStartNextTurn; empty for every deck without the card.
    const std::vector<int> grace_snapshot = SnapshotEndStepGraceTargets(state);
    // Reaper from the Abyss's intervening if ("if a creature died this turn") is checked as the step
    // begins, with its trigger (CR 603.4) -- snapshotted here, before any beginning-of-step effect below.
    // Lockstep twin at the top of TurnSolver::SimulateEndAndStartNextTurn; 0 for every deck without it.
    const int morbid_triggers = SnapshotEndStepMorbidTriggers(state);
    // Zhur-Taa Druid's free end-step ping (a sound dominance fold; lockstep twin at the same position in
    // TurnSolver::SimulateEndAndStartNextTurn). A lethal one is a win THIS turn: PlayOutFrom reads
    // CheckWinCondition right after RunTurn, before the counter advances. No-op without a ping dork.
    PingDorkEndSweep(state, state.active_player_index);
    // Our coin trigger can resolve before our delayed sacrifice/exile triggers.
    // That order preserves a marked Bronze-Blooded put through Athreos's return.
    PerformAthreosCoinEndStep(state, state.active_player_index);
    // "Exile those tokens at the beginning of the next end step" (Twinflame token copies,
    // Permanent::exile_at_end). Swept battlefield -> exile here, BEFORE cleanup (CR 512/514
    // order). Lockstep with the top of TurnSolver::SimulateEndAndStartNextTurn; no-op for every
    // deck that never sets the flag.
    for (int i = static_cast<int>(state.battlefield.size()) - 1; i >= 0; --i)
    {
        if (state.battlefield[i].exile_at_end)
        {
            const Permanent leaving = state.battlefield[i];
            state.exile.push_back(RevealedCard(leaving.card));
            state.battlefield.erase(state.battlefield.begin() + i);
            ResolveAthreosExile(state, leaving);
        }
    }
    // Unearth's "exile it at the beginning of the next end step" (Permanent::unearthed). Lockstep twin
    // at the same position in TurnSolver::SimulateEndAndStartNextTurn; no-op without the bit.
    PerformEndStepUnearthExiles(state);
    // Incandescent Soulstoke's put: "Sacrifice it at the beginning of the next end step"
    // (Permanent::sac_at_end_step). Lockstep twin at the same position in
    // TurnSolver::SimulateEndAndStartNextTurn; no-op for every deck that never sets the flag.
    PerformEndStepDelayedSacrifices(state);
    // Ilharg's put: "Return that creature to your hand at the beginning of the next end step"
    // (Permanent::return_at_end_step). Lockstep twin at the same position in the rollout; no-op without the bit.
    PerformEndStepDelayedReturns(state);
    // Berserk's "destroy that creature if it attacked this turn" (Permanent::destroy_at_end_if_attacked).
    // Lockstep twin at the same position in TurnSolver::SimulateEndAndStartNextTurn; no-op without the bit.
    DestroyAttackedAtEndStep(state);
    // Blistering Firecat's "at the beginning of the end step, sacrifice this creature" (face-up only;
    // lockstep twin at the same position in the other world). No-op without deck_has_endstep_self_sac.
    PerformEndStepSelfSacrifices(state);
    // W1-7: the end-step self-bounce core (S4): Glitterfang / Fleeting Effigy / Reinforced Ronin return to their OWNER's
    // hand (lockstep twin at the same position in TurnSolver::SimulateEndAndStartNextTurn). Same deck gate as above.
    PerformEndStepSelfBounces(state, state.active_player_index);
    // W1-7 S5: Norin the Wary's delayed return under its owner (after the self-bounces: the plan's sound order fold).
    // Lockstep twin at the same position in TurnSolver::SimulateEndAndStartNextTurn; no-op with nothing armed.
    PerformEndStepDelayedBattlefieldReturns(state);
    // "At the beginning of your end step, if you gained life this turn, create a 1/1 white Cat"
    // (Ocelot Pride). Lockstep twin at the top of TurnSolver::SimulateEndAndStartNextTurn; after
    // the exile sweep above, which is the other beginning-of-end-step effect. Param-gated ->
    // no-op for every deck without such a card.
    PerformEndStepLifegainTokens(state);
    // Pyrohemia's "if no creatures are on the battlefield, sacrifice this" (lockstep twin in
    // TurnSolver::SimulateEndAndStartNextTurn). After the token trigger: a token it makes is a
    // creature on the battlefield by the time this checks (both are beginning-of-end-step triggers
    // we control; making the token first is the order that keeps the enchantment).
    PerformEndStepNoCreatureSacrifice(state);
    // Abiding Grace's "choose one" (gain 1 / return an MV-1 creature card), the searched
    // Plan::grace_choice pin. Last: the intervening-ifs above (Ocelot's "if you gained life this
    // turn", Pyrohemia's "if no creatures") were checked as the step began (CR 603.4), so neither may
    // see this trigger's gain or body. Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn.
    // Manabond's optional end-step dump (Maze's End I3; the searched crossing-land pin). Lockstep twin in the
    // other world, same position. Deck-gated -> a no-op for every other deck.
    PerformEndStepManabond(state);
    // Maze's End's off-main WIN (F1 defect 4: a winning activation dominates; TryOffMainAltWinActivation). After
    // Manabond's dump, the one end-step event that shows a board main 2 did not. Rollout twin, same position.
    TryOffMainAltWinActivation(state);
    PerformEndStepAbidingGrace(state, grace_snapshot);
    // Shadowborn INT-2: Reaper from the Abyss's morbid destroy (the searched Plan::demon_trigger_choice
    // target, consumed here) and Sire of Insanity's hand discard. They COMMUTE (a destroy does not touch a
    // hand, a discard kills nothing, morbid was read as the step began), so the order is fixed. Lockstep
    // twin in TurnSolver::SimulateEndAndStartNextTurn; deck-gated -> inert elsewhere.
    PerformEndStepMorbidDestroy(state, morbid_triggers);
    PerformEndStepDiscardHands(state, state.active_player_index);
    // CR 704.3: the end step's SBA check -- a legend an end-step trigger returned or put (a delayed return,
    // Abiding Grace) is legend-ruled before cleanup, not at the next turn's combat. Lockstep twin in
    // TurnSolver::SimulateEndAndStartNextTurn, same position.
    LegendRuleSbaCheckpoint(state);
    // TODO: other "end of turn" triggered abilities (Phase 1.2)
    ResolveStack(state);
}

void GameEngine::CleanupStep(GameState& state)
{
    CrossManaBoundary(state, state.active_player_index);
    state.step = Step::Cleanup;
    // P5 Snapcaster Mage: a granted flashback lasts "until end of turn" (CR 514.2). Rollout twin:
    // TurnSolver::SimulateEndAndStartNextTurn. All-zero for every deck without the grant -> a no-op.
    ClearFlashbackGrants(state);
    Player& ap = state.ActivePlayer();

    // Check for "no maximum hand size" effects (e.g. Reliquary Tower).
    bool unlimited_hand = false;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index) { continue; }
        auto def = CardDatabase::Instance().LookupCached(p.card);
        if (def && def->params.no_max_hand_size) { unlimited_hand = true; break; }
    }

    // Discard down to maximum hand size (7 unless unlimited by a permanent).
    if (!unlimited_hand && ap.hand.size() > 7 && m_logger)
    {
        m_logger->StartPhase(state.turn_number, "CLEANUP", state.in_extra_turn ? state.extra_turns_taken : 0);
    }
    // MADNESS (Vampires A1): a madness card shed here is exiled and queued by the shared hook, and its
    // trigger resolves after the CR 514.2 reset below (lockstep twin: SimulateEndAndStartNextTurn).
    std::vector<MadnessPending> madness_q;
    // P18 no-greedy: the committed plan's searched Monument to Endurance ranks for THIS cleanup's discard triggers
    // (the Monument half of scripted_trigger_ext), installed for the discard loop and spent here whether or not a
    // discard happens. Lockstep twin: SimulateEndAndStartNextTurn.
    const MonumentCleanupPinScope _mon_cleanup(&state, state.active_player_index);
    state.scripted_trigger_ext = MonCleanupClear(state.scripted_trigger_ext);
    {
        // The discard to hand size is ONE simultaneous event: a graveyard-shuffle trigger it fires (Emrakul)
        // resolves after the whole discard (GyShuffleBatch; lockstep with SimulateEndAndStartNextTurn).
        GyShuffleBatch _gyb(state);
        bool shed_any = false;
        while (!unlimited_hand && ap.hand.size() > 7)
        {
            shed_any = true;
            Card* discard = m_ai.ChooseDiscard(state);
            // Human play: let the player pick WHICH card to discard (one per over-limit card). The
            // heuristic pick is the prepopulated default. Consulted only here in the real cleanup step
            // (search rollouts never reach GameEngine::CleanupStep), so autonomous play is unchanged.
            if (g_play_discard_chooser && !ap.hand.empty())
            {
                int heur = static_cast<int>(discard - &ap.hand[0]);
                if (heur < 0 || heur >= static_cast<int>(ap.hand.size())) { heur = 0; }
                std::vector<int> idxs(ap.hand.size());
                for (int i = 0; i < static_cast<int>(ap.hand.size()); ++i) { idxs[i] = i; }
                int chosen = (*g_play_discard_chooser)(state, state.active_player_index, idxs, heur);
                if (chosen >= 0 && chosen < static_cast<int>(ap.hand.size())) { discard = &ap.hand[chosen]; }
            }
            if (m_logger) { m_logger->LogDiscard(discard->m_number, discard->m_name); }
            // THE SHARED DISCARD HOOK: madness exile + queue, else Progenitus (shuffled into its owner's
            // library instead of the graveyard -- a replacement), else the graveyard.
            DiscardCardFromHand(state, state.active_player_index, static_cast<int>(discard - ap.hand.data()),
                                &madness_q, "cleanup");
        }
        // The searched pin's unreached later digits die with this cleanup (lockstep: the rollout clears
        // scripted_discard_choice after CleanupDiscardShed consulted the rule).
        if (shed_any) { m_ai.EndCleanupDiscard(); }
    }
    if (m_logger && m_logger->InPhase())
    {
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(state, bf, hand, obf, gy, staged);
        m_logger->CommitPhase(ap.life, state.Opponent().life, bf, hand, obf, gy, staged, PhaseLibraryTop(state));
    }

    // S10FIX-RULES item 4 (CR 406 / 514.2; S10__MBurn__Stompy__00 seq 61-74): a staged card (Light Up the Stage:
    // "Exile the top two cards of your library. Until the end of your next turn, you may play those cards.") whose LAST
    // playable turn is this one loses its permission HERE, at this turn's cleanup, and STAYS IN EXILE. It used to sit
    // in Player::staged_cards (shown in hand through the opponent's turn) until the owner's next turn merge dropped it
    // from every zone.
    ExileExpiredStagedCards(state, state.TurnSeq());

    // Remove all damage marks, "until end of turn" boosts, and animation effects (CR 514.2).
    bool coat_cleared = false;   // P15: a Liquimetal grant ended (its Artifact type goes at the refresh below)
    for (Permanent& p : state.battlefield)
    {
        p.damage                = 0;
        p.pending_death_trigger = 0;   // delayed Searing Blood trigger expires with the damage marks
        p.temp_power_bonus      = 0;
        p.temp_tough_bonus      = 0;
        p.temp_base_set         = false;   // Allosaurus Shepherd's until-EOT base P/T set expires with them
        p.maze_shield_eot       = false;   // W3-OFF: Maze of Ith's "this turn" prevention expires (lockstep)
        p.must_block_source     = 0;       // Gorgons: Sisters' "blocks ... this turn if able" expires (lockstep)
        p.temp_haste            = false;   // "gains haste until end of turn" (Expedite) expires
        p.temp_lifelink         = false;   // Heliod's "gains lifelink until end of turn" expires
        p.temp_double_strike    = false;   // Valiant Knight's team "gain double strike until EOT"
        p.temp_vigilance        = false;   // End-Raze Forerunners' team "gain vigilance until EOT"
        if (p.coated_artifact_eot) { p.coated_artifact_eot = false; coat_cleared = true; }   // P15 Liquimetal (CR 514.2)
        p.temp_evasion          = 0;       // ctrl_block until-EOT evasion (Blocking.h)
        p.temp_indestructible   = false;
        p.SetRegenShields(0);              // P9: regeneration shields last until end of turn (CR 701.15a, 514.2)
        p.cant_regen_this_turn = false;    // P9: Jaya's "can't be regenerated this turn" ends too
        p.temp_hexproof = false;   // P3 (lockstep with temp_indestructible)
        p.SetTempHexproofFromMask(0);   // P24 Veil of Summer (lockstep with temp_hexproof)
        p.temp_deathtouch = false;   // Gorgons: Reaper of the Wilds' until-EOT deathtouch (lockstep with temp_hexproof)
        if (p.islandize_target == p.card.m_number) { p.islandize_target = 0; }
        p.is_animated           = false;
        p.animated_printed_types = false;   // qualifies the animation, so it expires with it
    }
    if (coat_cleared) { RefreshTypeStatics(state); }   // P15 (lockstep twin in the other cleanup)

    // MADNESS at cleanup (Vampires A1; CR 514.3a: the trigger is put on the stack after the 514.2 reset,
    // the player gets priority, then a new cleanup step whose hand-size check madness cannot fail). Mana
    // empties between steps (CR 500.4): main 2's float is gone before this payment. The decision is the
    // provider's MadnessCastDefault (the PROVISIONAL cleanup dominance rule -- no plan axis); the human
    // is asked through `madness`. Lockstep twin: SimulateEndAndStartNextTurn.
    if (!madness_q.empty())
    {
        CrossManaBoundary(state, state.active_player_index);
        const MadnessHostScope _mh(&m_ai.MadnessPayer(), MadnessPin{});
        ResolvePendingMadness(state, madness_q, MadnessWindow::Cleanup, MadnessPin{}, "cleanup");
    }

    // Storage-counter lands (Dwarven Hold, Mercadian Bazaar): a storage land left UNTAPPED this turn
    // (i.e. NOT tapped for a burst -- and not just-entered, which enters tapped) banks one storage
    // counter at end of turn. This is the faithful goldfish model of BOTH charge modes -- Dwarven's
    // "hold tapped, +1 at upkeep" and Mercadian's "{T}: put a counter" (its tap makes no other mana) --
    // which are both weakly-dominant "charge while idle" and reproduce the SAME +1-per-idle-turn
    // accumulation and any-turn burst availability (verified equal to literal play, off-by-one and
    // earliest-burst turn). A tapped storage land was burst (or entered) this turn -> no charge (you
    // never charge the turn you burst). Lockstep with the rollout (TurnSolver::SimulateEndAndStartNextTurn).
    for (Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index || p.tapped) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d && d->params.storage_land) { ++p.storage_counters; }
    }
}

// ============================================================
// Stack / state-based actions
// ============================================================

// CHAIN LIGHTNING'S COPY, THE OTHER SIDE'S DECISION (core/DuelHooks.h): the ChainCopy priority site, opened inside the
// resolution. Declined at once without a duel hook, and by the hook itself on any state but the side's real one.
int duelhook::ChainCopyPriority(GameState& s, const CardDefinition& def)
{
    if (t_priority == nullptr || TurnOver()) { return -1; }
    PrioritySite site;
    site.window = Window::ChainCopy;
    site.chain_def = &def;
    if (t_priority(s, site)) { t_resolution_changed = true; }
    return TurnOver() ? -1 : site.chain_next;
}

// duelhook::t_redecide's function (s8fix-hulk2 item 1): a resolution-time pin re-decided inside a resolution (World War
// Hulk's freed Ghalta) goes to the same chooser as a spell on the stack.
static bool RedecideInResolution(void* ai, const GameState& s, StackEntry& entry, const CardDefinition& def)
{ return static_cast<AIEngine*>(ai)->RedecideAfterResponse(s, entry, def); }

void GameEngine::ResolveStack(GameState& state)
{
    while (!state.stack.empty())
    {
        StackEntry entry = state.stack.back();
        state.stack.pop_back();
        auto def = CardDatabase::Instance().LookupCached(entry.source);
        if (!def) { continue; }

        // For draw spells, capture hand snapshot before resolution so we can log new cards.
        // ETB-dig creatures (Acclaimed Contender) also add a card to hand on resolution.
        //
        // ...and an Equipment entering under a Puresteel Paladin, which is the SAME blind spot that
        // kept this draw out of the search (see TurnSolver::EquipmentDrawBreakpoint): every test
        // here reads a param of the RESOLVING card, and no param on Bone Saw says "this draws" --
        // the draw belongs to the watcher. Consequence before this line: the card appeared in hand
        // with no DRAW action ever logged, so the play viewer could not show where it came from and
        // a log-based census could only find it indirectly. Un-levered on purpose: the draw happens
        // whichever way MTG_EQUIP_DRAW_BP is set, and a diagnostic that moved with an A/B arm would
        // be reporting the arm rather than the game. The snapshot diff below already handles the
        // multi-watcher case (two Paladins draw two cards).
        bool is_draw_spell = (def->tmpl == CardTemplate::DrawUntilNonland
                              || def->params.draw > 0
                              || !def->params.draw_per_controlled_land_subtype.empty()   // Flow of Knowledge
                              || def->params.etb_dig_count > 0
                              || def->params.cast_dig_count > 0   // W1-3 Silundi Vision / Peer Through Depths
                              || def->params.etb_self_draw > 0   // Ice-Fang / Astrolabe ETB draw
                              || TurnSolver::EquipmentEtbDrawFires(state, *def));
        std::vector<int> hand_before_nums;
        // The log's position before the resolution: a card its own triggered draw already recorded is not recorded
        // again by the hand diff below (GameLogger::LogDrawUnlessLogged; the digest fold is unchanged).
        std::size_t draw_mark = 0;
        std::vector<int> library_before_nums;   // S10FIX-RULES item 6: the DRAW lines' order (log only)
        if (m_logger && is_draw_spell)
        {
            for (const Card& c : state.ActivePlayer().hand)
            { hand_before_nums.push_back(c.m_number); }
            draw_mark = m_logger->ActionMark();
            const Library& lib = state.ActivePlayer().library;
            library_before_nums.reserve(lib.size());
            for (std::size_t li = 0; li < lib.size(); ++li) { library_before_nums.push_back(lib[li].m_number); }
        }

        // S1: native cast triggers already occupy real stack entries above their spell. Open their
        // empty priority point before resolution, then the existing AfterCast point opens when the
        // spell reaches the top. EtbExileFreeCast is an enters trigger, not a cast trigger.
        if (duelhook::t_priority != nullptr && entry.type == StackEntry::EntryType::Triggered
            && entry.trigger_kind != StackEntry::TriggerKind::None
            && entry.trigger_kind != StackEntry::TriggerKind::EtbExileFreeCast
            && entry.trigger_kind != StackEntry::TriggerKind::EtbGyFreeCast   // P5: an enters trigger too
            && entry.controller_index == state.active_player_index)
        {
            duelhook::PrioritySite site;
            site.kind = duelhook::PrioritySite::Kind::CastTrigger;
            site.object = &entry;
            site.counterable = true;   // W3-TRIG: a countered native cast trigger never resolves (below)
            if (duelhook::t_priority(state, site)) { m_ai.DropCommittedLineForCtrlInject(); }
            if (duelhook::TurnOver()) { return; }
            // W3-TRIG: COUNTERED (CR 701.5a; Sublime Epiphany's "counter target activated or triggered ability", C9):
            // the trigger leaves the stack and does nothing -- Emrakul's extra turn, Ulamog's exiles, a cascade. The
            // spell below it is untouched and opens its own AfterCast point when it reaches the top.
            // (W3-MODAL C9 added the same skip; one copy kept at the W3 pre-merge.)
            if (site.countered) { continue; }
        }

        // DUEL WINDOW, AFTER EACH CAST (core/DuelResponseHooks.h, WP10a; null outside a duel side's real turn): the active
        // side's spell, its cast triggers resolved, about to resolve (CR 117.4). The other side may respond; a counter
        // moves the card (the window does) and the spell never resolves. The plan that cast it is stale if anything
        // changed.
        // WP-S0 census (logging only): the point after the active side's spell is put on the stack, and -- below, once
        // it was not countered -- the enters-trigger point of a creature spell with its own enters trigger.
        // THE COMMIT-TIME BECOMES-THE-TARGET POINT (SpellEffects.h SpellTargetsBecomeTargets; review of duel sweep 2,
        // finding 1): a spell's "becomes the target" triggers (a Phantasmal Image copy's sacrifice) resolve above it, so
        // they happen BEFORE the after-cast window and the control-mode counter below can counter it. A targeted Image is
        // sacrificed whether or not the spell then resolves; the entry's departed targets are made illegal. A no-op
        // without an Image copy on the battlefield (every goldfish board but Merfolk's, whose spells never target one).
        if (entry.type == StackEntry::EntryType::Spell) { SpellTargetsBecomeTargets(state, entry, *def); }
        const bool census_spell = duelcensus::On() && entry.type == StackEntry::EntryType::Spell && !entry.is_copy
                               && entry.controller_index == state.active_player_index;
        if (census_spell) { duelcensus::Note(state, duelcensus::Ev::Cast, duelcensus::EvArgs{ &entry.source, 0, 1, nullptr }); }
        // W3-HOLD H1 (core/DuelHooks.h t_fc_cast_record): a development forecast records the spell (set only on a forecast
        // scratch thread, and the recorder keeps only its forecast game's own state). H5: a counter counterfactual's replay
        // counters it here (the hook moved the card; true): it never resolves, as with the control-injection counter below.
        if (duelhook::t_fc_cast_record != nullptr && entry.type == StackEntry::EntryType::Spell && !entry.is_copy
            && entry.controller_index == state.active_player_index && duelhook::t_fc_cast_record(state, entry))
        {
            m_ai.DropCommittedLineForCtrlInject();
            // S2 (duel-stage2-dragonstorm.md): a countered storm spell's copies still resolve.
            (void)ResolveStormCopiesOfCountered(state, entry.controller_index, *def,
                                                entry.storm_count >= 0 ? entry.storm_count : StormCount(state));
            CheckStateBasedActions(state);
            continue;
        }
        // s8fix-pin item 1 (ai/RespRedecide.h): did a window on THIS spell change our state before it resolves?
        bool responded_to_spell = false;
        if (duelhook::t_priority != nullptr && entry.type == StackEntry::EntryType::Spell && !entry.is_copy
            && entry.controller_index == state.active_player_index)
        {
            duelhook::PrioritySite site;
            site.window = duelhook::Window::AfterCast;
            site.spell = &entry;
            if (duelhook::t_priority(state, site)) { m_ai.DropCommittedLineForCtrlInject(); responded_to_spell = true; }
            if (duelhook::TurnOver()) { return; }   // the response ended the game (CR 704.5a): nothing more resolves
            if (site.countered)
            {
                // S2 (duel-stage2-dragonstorm.md): a countered storm spell's copies still resolve (CR 702.40a, 707.10).
                if (ResolveStormCopiesOfCountered(state, entry.controller_index, *def,
                                                  entry.storm_count >= 0 ? entry.storm_count : StormCount(state)))
                { CheckStateBasedActions(state); }
                continue;
            }
            // WP10e: the EtbTrigger window (core/DuelResponseHooks.h) -- a creature spell whose card has its own enters
            // trigger: the responder's priority while that trigger waits. The part of a response that acts on the
            // entering creature runs right after the resolution below (t_after_resolve).
            if (def->self_etb_trigger && def->card.IsCreature())
            {
                duelhook::PrioritySite et;
                et.window = duelhook::Window::EtbTrigger;
                et.spell = &entry;
                if (duelhook::t_priority(state, et)) { m_ai.DropCommittedLineForCtrlInject(); responded_to_spell = true; }
                if (duelhook::TurnOver()) { return; }
                if (et.after_resolve) { duelhook::t_after_resolve = { entry.source.m_number, std::move(et.after_resolve) }; }
            }
            // The spell's RESOLUTION-TIME choices (CR 608.2: Natural Order's put, Ghalta's "any number") were pinned at
            // the cast for a board the response has changed: re-decide them on the board as it now stands (the plan's
            // own pin first, so an exact tie keeps it). Inert unless a response changed the state; duel real turns only.
            if (responded_to_spell) { (void)m_ai.RedecideAfterResponse(state, entry, *def); }
        }
        if (census_spell && def != nullptr && def->self_etb_trigger && def->card.IsCreature())
        { duelcensus::Note(state, duelcensus::Ev::EtbSpell, duelcensus::EvArgs{ &entry.source, 0, 1, nullptr }); }
        // CONTROL-EFFECT INJECTION: an opponent's counterspell (core/ControlInject.h), REAL game only. The spell's
        // cast triggers have already fired (CR 603.2: they trigger on the cast) and its mana stays spent; the
        // counter moves it to the zone it names and the spell never resolves. The plan that cast it is stale.
        if (ctrlinject::Armed() && !m_ai.InRolloutForCtrlInject() && ctrlinject::OnSpellResolving(state, entry))
        {
            m_ai.DropCommittedLineForCtrlInject();
            // S2 (duel-stage2-dragonstorm.md): a countered storm spell's copies still resolve.
            (void)ResolveStormCopiesOfCountered(state, entry.controller_index, *def,
                                                entry.storm_count >= 0 ? entry.storm_count : StormCount(state));
            CheckStateBasedActions(state);
            continue;
        }
        // ctrl_log_cards (core/ControlSched.h): a listed instant / sorcery resolving is logged with what it hit.
        // Read-only, real game only; -1 (nothing) unless a job armed it.
        const int ctrl_sched_tok =
            (ctrlsched::On(state) && !m_ai.InRolloutForCtrlInject() && entry.type == StackEntry::EntryType::Spell
             && (entry.source.IsInstant() || entry.source.IsSorcery()))
                ? ctrlsched::ResolveBegin(state, entry.source.m_name.str(), entry.source.m_number, entry.controller_index)
                : -1;
        {
            // s8fix-hulk2 item 1: a pin decided INSIDE this resolution (World War Hulk's freed Ghalta hold-back) is
            // re-decided after a response too (duelhook::t_redecide). A duel side's real spell only; null elsewhere.
            std::optional<duelhook::RedecideScope> redecide_scope;
            if (duelhook::t_priority != nullptr && duelhook::t_real == &state
                && entry.type == StackEntry::EntryType::Spell && entry.controller_index == state.active_player_index)
            { redecide_scope.emplace(&RedecideInResolution, static_cast<void*>(&m_ai), responded_to_spell); }
            EffectHandler::Resolve(state, entry, *def);
        }
        // A duel window inside the resolution (the Chain Lightning copy: duelhook::ChainCopyPriority) changed the state:
        // the plan that cast the spell is stale; a copy that ended the game ends the turn here (CR 704.5a). Both are
        // false (two thread-local reads) everywhere but a duel side's real turn.
        if (duelhook::t_resolution_changed)
        {
            duelhook::t_resolution_changed = false;
            m_ai.DropCommittedLineForCtrlInject();
        }
        if (ctrl_sched_tok >= 0) { ctrlsched::ResolveEnd(state, ctrl_sched_tok); }
        if (duelhook::TurnOver()) { return; }
        // WP10e: a duel response's part that acts on the creature this spell entered (the EtbTrigger window). Empty
        // (one int compare) everywhere else.
        if (duelhook::t_after_resolve.fn && duelhook::t_after_resolve.spell_num == entry.source.m_number)
        {
            const std::function<void(GameState&)> fn = std::move(duelhook::t_after_resolve.fn);
            duelhook::t_after_resolve = duelhook::AfterResolve{};
            fn(state);
        }

        if (m_logger && is_draw_spell)
        {
            // S10FIX-RULES item 6: one call records every DRAW line of the resolution in DRAW order (the put-back cards
            // of a Brainstorm included) and then the put-back REVEAL; the digest fold is the hand diff's, as before.
            std::vector<std::pair<int, std::string>> new_in_hand;
            for (const Card& c : state.ActivePlayer().hand)
            {
                bool was_there = std::find(hand_before_nums.begin(), hand_before_nums.end(),
                                           c.m_number) != hand_before_nums.end();
                if (!was_there) { new_in_hand.emplace_back(c.m_number, c.m_name.str()); }
            }
            m_logger->LogResolutionDraws(draw_mark, hand_before_nums, new_in_hand, library_before_nums);
        }

        // A miracle offer belongs to this draw's resolution window. Resolve it
        // before the next stack object or turn action can see the new hand.
        ResolvePendingMiracle(state, m_logger);
        CheckStateBasedActions(state);
        // CR 704.5j after EVERY resolution, not only a legendary spell's (EffectHandler::Resolve): a GSZ-put second
        // Surrak, a reanimated copy. Rollout twin: DepletionSbaAtResolution's exit (TurnSolver.cpp).
        LegendRuleSbaCheckpoint(state);
        // ctrl_log_cards (core/ControlSched.h): a listed permanent this resolution (or its SBAs) moved. Read-only.
        if (ctrlsched::On(state) && !m_ai.InRolloutForCtrlInject()) { ctrlsched::Sync(state); }
    }
}

void GameEngine::CheckStateBasedActions(GameState& state)
{
    ZeroLoyaltySbaCheckpoint(state);
    // Sacrifice depletion lands (e.g. Saprazzan Skerry) whose counters have run out.
    SacrificeDepletedLands(state);
    // Morph CR 708.9 backstop / MTG_FACEDOWN_AUDIT tripwire (no-op without deck_has_morph).
    NormalizeFaceDownZoneCards(state);

    bool changed = true;
    while (changed)
    {
        changed = false;
        // Collect creatures that died this pass so their death-watchers (Pashalik ping / Rundvelt
        // impulse / Mogg death token) fire AFTER the erase loop -- OnCreatureDies may append tokens
        // to the battlefield, which would invalidate the iterator if fired mid-loop.
        struct DeadCreature { Card card; int controller; bool was_token; int minus_counters; int total_counters;
                              int owner; };
        std::vector<DeadCreature> died;
        std::vector<Permanent> unearth_left;   // unearthed: exiled instead (UnearthExileDeferred)
        for (std::vector<Permanent>::iterator it = state.battlefield.begin();
             it != state.battlefield.end(); )
        {
            Permanent& p = *it;
            bool destroy = p.marked_for_destruction;
            const bool is_creature = p.card.IsCreature();
            if (is_creature)
            {
                int tough = p.EffectiveToughness();
                // `EffectiveToughness()` is printed + temp bonus + counters ONLY. Three sources of
                // static toughness are NOT in it: lord anthems (ComputeLordBonus, which also
                // covers self-scaling creatures like Borderland Behemoth), characteristic-defining
                // toughness (DynamicBaseToughness -- Faeburrow Elder's domain, Voice of
                // Resurgence's Elemental) and Equipment (EquipBonusFor -- Grafted Wargear +3/+2).
                //
                // These used to be added ONLY when the raw value was already <= 0, which left the
                // DAMAGE test below comparing against the RAW toughness. So a 3/4 Giant Harbinger
                // under a Sunrise Sovereign is really a 5/6 but died to 4 damage, and any creature
                // holding Grafted Wargear died 2 damage early. Found during the Giants analysis
                // (reachable there on a double-Pyroclasm turn).
                //
                // Gated on "could this possibly change the verdict" so the overwhelmingly common
                // case keeps the old fast path and stays byte-identical: with no damage marked and
                // a positive raw toughness, neither test below can fire whatever the bonus is.
                // ASSUMPTION: the static bonus is never NEGATIVE. True of the entire card pool
                // today -- no entry carries a negative power_bonus / tough_bonus /
                // static_self_pump_tough -- but a future -X/-X anthem MUST revisit this gate,
                // because such a creature could need to die with zero damage marked.
                // P14: a Curse (Curse of Death's Hold) IS a negative static -- PlayerToughnessStaticMayBeNegative
                // widens the gate for the enchanted player's creatures only (one bool test for every other deck).
                if (p.damage > 0 || tough <= 0 || PlayerToughnessStaticMayBeNegative(state, p.controller_index))
                { tough = LethalToughness(p, state); }
                // CR 704.5a (toughness 0 -> graveyard) is NOT destruction, so Indestructible does
                // not save it; CR 704.5g (lethal damage) IS, so it does. Keep them separate.
                if (tough <= 0)
                {
                    destroy = true;
                    // DUEL (R2-17): a projection that dies here crosses to its owner as an SBA death, not a destroy
                    // (no-op below the projection base, so every goldfish / control game is unchanged).
                    state.NoteDuelLeave(p.card.m_number, GameState::DuelLeave::Sba);
                }
                // P9: a regeneration shield replaces a lethal-damage destroy (CR 701.15; tapped, damage removed), never
                // a toughness-0 death (the `tough > 0` guard: 704.5f already set `destroy` and is not regenerable).
                if (!destroy && p.damage >= tough
                    && !SurvivesDestroy(state, p)) { destroy = true; }   // incl. a lord's grant (Knight Exemplar)
            }
            if (destroy && p.unearthed)
            {
                // Unearth's replacement (CR 702.84a): the SBA still applies, but the card goes to exile and
                // does not die. Lockstep twin: SbaKillDeadCreatures / CounterPingKillAt (SpellEffects.h).
                const std::ptrdiff_t at = it - state.battlefield.begin();
                UnearthExileDeferred(state, static_cast<std::size_t>(at), "would die (state-based action)",
                                     unearth_left);
                it = state.battlefield.begin() + at;
                changed = true;
                continue;
            }
            if (destroy)
            {
                if (is_creature)
                { died.push_back(DeadCreature{p.card, p.controller_index, p.is_token,
                                               MinusCountersOn(p), DyingCountersTotal(p), p.owner_index}); }
                // The OWNER's graveyard (CR 400.3): a stolen creature goes home. Every token and
                // every permanent we did not steal has owner == controller.
                state.players[p.owner_index].graveyard.push_back(RevealedCard(p));
                it = state.battlefield.erase(it);
                changed = true;
            }
            else { ++it; }
        }
        // Equipment falls off a dead host (CR 301.5c): zero equipped_to for every died creature.
        // The Equipment itself stays on the battlefield.
        for (const DeadCreature& dd : died)
        {
            for (Permanent& q : state.battlefield)
            {
                if (q.equipped_to == dd.card.m_number) { q.equipped_to = 0; }
            }
        }
        FireUnearthedLeaves(state, unearth_left);   // empty unless an unearthed permanent left
        DeathScryLkiScope _dsl;   // Gorgons: a Reaper dying in this SBA pass still sees the others (CR 603.10a)
        for (const DeadCreature& d : died) { _dsl.Note(d.card, d.controller); }
        for (const DeadCreature& d : died)
        {
            // no-op unless a death-watcher (or persist) is in play
            OnCreatureDies(state, d.controller, d.card, d.was_token, d.minus_counters,
                           nullptr, d.total_counters, d.owner);
            FireSbaProjectionDies(state, d.controller, d.card.m_number);   // DUEL (WP6): a projection's death
        }
    }
}

bool GameEngine::CheckWinCondition(const GameState& state) const
{
    return OpponentHasLost(state);   // life/poison OR decked -- see GameState.h
}
