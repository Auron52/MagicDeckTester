#include "GameEngine.h"
#include "UpkeepPriority.h"
#include "OpponentDeck.h"
#include "EffectHandler.h"
#include "SpellEffects.h"
#include "EndStepHuman.h"     // PerformEndStepHuman: a person orders the end-step triggers (CR 603.3b)
#include "FreeTurns.h"         // MTG_FREE_TURNS: the end-of-opponent-turn lock check (lockstep twin in TurnSolver)
#include "../ai/AIEngine.h"
#include "../ai/Combat.h"
#include "../ai/EngineFlags.h"   // M2FixpointEnabled (the second-main fixpoint re-entry loop)
#include "../ai/DecisionProviders.h"   // M2FixModeFor -- the per-deck fixpoint resolver
#include "../ai/ManaPayment.h"  // upkeep instant tutor affordability
#include "../ai/TurnSolver.h"   // EquipmentEtbDrawFires (the log's draw reporter, below)
#include "../ai/GameWorkMeter.h"
#include "../ai/EscStats.h"     // t_job / t_gi: the batch job a bottom trial belongs to (MTG_BOTTOM_TRIAL_TRACE)
#include "../cards/CardDatabase.h"
#include <algorithm>
#include <iostream>   // MTG_FB_TRACE diagnostic
#include <optional>

// Native lookahead trials retain their configured depth. The ordinary census
// predicate deliberately excludes those trials and cannot decide owned defaults.
static bool CanDefaultUpkeepResponse(const GameState& state, const AIEngine& ai)
{
    return state.HasOwnedStackRules()
        ? !ai.SearchDepthActive() && !HumanPlayActive() : !ai.SearchesTurnsForCensus();
}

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
        snap.ring_bearer = IsRingBearer(p);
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
                             : c.type == Counter::Type::Luck             ? "luck"
                             : c.type == Counter::Type::Divinity         ? "divinity"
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
        TrialTrace(long long i, const GameState& s, int sa) : id(i), st(s), stop(sa) { if (id != 0) { ++gamework::t_in_trial; } }
        ~TrialTrace()
        {
            if (id == 0) { return; }
            --gamework::t_in_trial;
            u.push_back(gamework::t_used);   // the trial's END (so u.back() - u.front() is the whole trial's units)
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
    // Finish the turn already in progress before the normal fresh-turn loop takes over.
    if (from != ResumeAt::NewTurn)
    {
        RunTurnFrom(state, from);
        if (state.player_lost_on_draw)      { return -1; }
        if (gamework::Abandoned()) { return kAbandoned; }
        if (CheckWinCondition(state))       { return state.turn_number; }
        if (state.ActivePlayer().HasLost() && !PlayerCantLose(state, state.active_player_index)) { return -1; }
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
        RunTurn(state);
        if (ttrace.id) { ttrace.u.push_back(gamework::t_used); }
        // A failed draw ends the game at that priority boundary, even when
        // this deck does not arm the separate life-loss model.
        if (state.player_lost_on_draw) { return tnote(-1); }
        // Check opponent loss first: if we dealt lethal and also triggered ourselves to
        // death in the same turn, the win still counts.
        if (CheckWinCondition(state)) { return tnote(state.turn_number); }
        if (state.ActivePlayer().HasLost() && !PlayerCantLose(state, state.active_player_index)) { return tnote(-1); }
        // The search refuted every line through max_turns (see GameState::proven_no_win).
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

void GameEngine::RunTurnFrom(GameState& state, ResumeAt from)
{
    const int at = static_cast<int>(from);
    // MTG_FREE_TURN_REACH_AUDIT: the opponent's hand as OUR turn starts (empty unless the audit is on; no behaviour).
    std::vector<int> reach_hand_at_start;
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
        // A resumed between-turn frame may not have run the preceding cycle's
        // last-priority window. Real completed cycles have already tapped these
        // sources, so this fallback cannot bank or trigger them a second time.
        // Resolve it before advancing, while an off-turn kill still belongs to N.
        PerformPreUntapBank(state, m_logger);
        PerformOrchardLastPriorityTaps(state);
        if (CheckWinCondition(state)) { return; }
        // ++turn_number, or (a pending extra turn) ++extra_turns_taken with the round unchanged.
        // Lockstep twin: SimulateEndAndStartNextTurn. Identical to ++turn_number for every other deck.
        state.AdvanceTurnCounter();
        // play-event turn_seq stamp (GameLogger.h): turns taken beyond the round, extra AND free turns.
        g_play_extra_turns_taken = state.extra_turns_taken + state.free_turns_taken;
        freeturn::EmitFreeTurnEvent(state);   // a no-op unless this turn is a free turn (MTG_FREE_TURNS)
        if (state.in_extra_turn)
        {
            EmitPlayEvent(state.turn_number, "extra_turn",
                          "\xE2\x8F\xB3 Extra turn begins (turn " + std::to_string(state.turn_number)
                          + ", extra " + std::to_string(static_cast<int>(state.extra_turns_taken)) + ")");
        }
        UntapStep(state);
        UpkeepStep(state);   // includes UpkeepTail
    }
    else if (at <= static_cast<int>(ResumeAt::UpkeepTail))
    {
        // Resumed from inside the Vial charge loop: finish the upkeep the caller interrupted.
        UpkeepTail(state);
    }
    // Chance Encounter and other upkeep triggers can win before the draw step.
    // Do not ask the viewer for another choice after that game has ended.
    if (CheckWinCondition(state)) { return; }
    // ...nor after it killed us. Scoped to the Shrines' upkeep, the one trigger known to do it before our draw.
    if (state.deck_has_upkeep_shrines && SelfHasLostUnderModel(state)) { NoteOwnDeath(state); return; }
    if (at <= static_cast<int>(ResumeAt::Draw))
    {
        DrawStep(state);
        if (state.player_lost_on_draw) { return; }
    }
    if (CheckWinCondition(state)) { return; }
    if (at <= static_cast<int>(ResumeAt::Main1)) { MainPhase(state, /*is_pre_combat=*/true); }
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
    if (!CheckWinCondition(state) && SelfHasLostUnderModel(state))
    { NoteOwnDeath(state); return; }
    if (at <= static_cast<int>(ResumeAt::Combat))
    {
        // Moraug, Fury of Akoum: the additional combats main 1's landfalls queued come FIRST, each untapping
        // our creatures at its beginning; the regular combat after them does not untap (Scryfall ruling
        // 2020-09-25). No main phase between them. Lockstep with TurnSolver's SimulateCombat wrapper.
        if (RunQueuedExtraCombats(state)) { return; }
        if (state.player_lost_on_draw) { return; }
        CombatPhase(state);
        if (state.player_lost_on_draw) { return; }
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
    if (at <= static_cast<int>(ResumeAt::Main2)) { MainPhase(state, /*is_pre_combat=*/false); }
    if (!CheckWinCondition(state) && SelfHasLostUnderModel(state))
    { NoteOwnDeath(state); return; }
    // ...and the ones main 2 queued run after it, before the end step (no main phase follows them).
    if (RunQueuedExtraCombats(state,/*after_second_main=*/true)) { return; }
    if (state.player_lost_on_draw) { return; }
    // MTG_LANDDRAW_CENSUS (diagnostic only, a no-op unless set): did this turn's dig chain draw a
    // land with the drop open and end with the drop unused? Read before the end step changes nothing.
    AIEngine::LandDrawCensusEndTurn(state);
    // The executor's crossing node: a Profane Tutor fetch due at the next upkeep that the
    // committed line left unpinned is searched here, before the crossing (no-op for every other deck / rollouts).
    m_ai.DecideCrossingFetch(state);
    if (at <= static_cast<int>(ResumeAt::End))   { EndStep(state); }
    CleanupStep(state);
    if (state.HasOwnedStackRules() && gamework::Abandoned()) { return; }
    if (state.HasOwnedStackRules() && (SelfHasLost(state) || OpponentHasLost(state))) { return; }
    state.boundary_dredge_active = true;
    state.scripted_boundary_dredge_cursor = 0;
    // EXTRA TURN NEXT (pending_extra_turns > 0): the opponent takes NO turn before it, so neither
    // their upkeep nor their notional draw happens (CR 500.7: the extra turn is taken directly after
    // this one). Lockstep twin: SimulateEndAndStartNextTurn. 0 for every deck without the card.
    auto opponent_turn = [&]()
    {
        // Their notional turn starts: under a per-turn draw cap every player's draw count restarts
        // (core/DrawCap.h). Deck-gated no-op elsewhere. Lockstep twin in the other world's opponent_turn.
        drawcap::TurnBoundary(state);
        state.ephara_creature_entered_last_turn = state.ephara_creature_entered_this_turn;
        state.ephara_creature_entered_this_turn = false;
        state.compressed_opponent_upkeep = true;
        if (QueueNextTurnUpkeepDraws(state))
        {
            state.phase = Phase::Beginning; state.step = Step::Upkeep;
            while (!RunUpkeepResponses(state, *this, CanDefaultUpkeepResponse(state,m_ai), true))
            { if (!m_ai.DecideUpkeepResponses(state)) { throw std::logic_error("uncovered delayed-draw response"); } }
        }
        if (SelfHasLost(state) || OpponentHasLost(state)) { state.compressed_opponent_upkeep = false; return; }
        PerformMogisOpponentUpkeep(state);
        if (OpponentHasLost(state)) { state.compressed_opponent_upkeep = false; return; }
        // "Enchant player" Curses on the opponent (Thirst / the Pierced Heart; Curses 2026-12-24): their upkeep
        // triggers. Deck-gated. Lockstep twin: the rollout's opponent_turn.
        PerformCurseUpkeepTriggers(state, /*opponent_upkeep=*/true);
        if (OpponentHasLost(state)) { state.compressed_opponent_upkeep = false; return; }
        // Illusions of Grandeur under the opponent's control (Donate cluster): its cumulative upkeep at the opponent's
        // upkeep -- the passive opponent does not pay, so it is sacrificed and the opponent loses 20. Deck-gated.
        // Lockstep twin: the rollout's opponent_turn.
        if (state.deck_has_cumulative_upkeep_cost)
        {
            PerformOpponentCumulativeUpkeep(state);
            if (OpponentHasLost(state)) { state.compressed_opponent_upkeep = false; return; }
        }
        PerformEpharaUpkeep(state);
        state.compressed_opponent_upkeep = false;
        if (state.player_lost_on_draw) { return; }
        // KEEP MANA: Awakening at the OPPONENT's upkeep -- per copy, the bank fold then untap all creatures and
        // lands. Lockstep twin in the rollout's opponent_turn; a no-op without an Awakening. Skipped with the whole
        // lambda on our extra turns (no opponent upkeep happens).
        PerformUpkeepUntapAll(state, /*opponent_upkeep=*/true, m_logger);
        // Asylum Visitor at THE OPPONENT'S upkeep (Vampires A1), which precedes their notional draw below.
        // A no-op unless the opponent was dealt a hand and holds none. Lockstep twin: the rollout's.
        if (!PerformOpponentUpkeepHellbentDraw(state)) { state.player_lost_on_draw = true; }
        // The passive opponent's notional draw for THEIR turn, which falls between ours (see
        // core/OpponentDeck.h for why here, and why that makes a deck-out's win turn OUR turn).
        // No-op for every deck that was not dealt an opponent library. Lockstep with the rollout's
        // TurnSolver::SimulateEndAndStartNextTurn.
        const std::size_t opp_lib_before  = state.players[static_cast<std::size_t>(1 - state.active_player_index)].library.size();
        const std::size_t opp2_lib_before = state.opponent2_library.size();
        opponentdeck::EndOfTurnDraw(state);
        if (!state.opponent_decked) { DrawHowlingMineCards(state, 1 - state.active_player_index); }
        // Curse of Fool's Wisdom on the opponent: one trigger per card it drew (Curses 2026-12-26). Deck-gated; true only
        // when its life loss killed (the kill is OUR turn N's, as for Thirst). Lockstep twin: the rollout's opponent_turn.
        if (PerformCurseOpponentDrawTriggers(state, opp_lib_before, opp2_lib_before)) { return; }
        if (!state.opponent_decked) { ResolvePassiveOpponentLandTurn(state); }
        // ...and Maze's End's off-main WIN after a Burgeoning put on their turn (F1 defect 4; rollout twin).
        TryOffMainAltWinActivation(state);
        // Parallax Wave + Opalescence at the OPPONENT's end step (USER ruling 7, the deck default; lock cluster step 4):
        // every targetable opponent creature exiled for good through the self-exile loop, before the rest of the
        // end-step window and so before the lock check below. Deck-gated (deck_has_wave_opal_sweep). Rollout twin.
        PerformWaveOpalSweep(state);
        // Sire of Insanity at the OPPONENT's notional end step ("each end step"): after their draw.
        // Our hand is empty by then in this pool (our own end step discarded it), so it is faithful and
        // inert; the opponent discards a dealt hand. Lockstep twin in the rollout; deck-gated.
        freeturn::NoteSireBeforeDiscard(state);   // MTG_FREE_TURN_SIRE_FAIR: the hand Sire meets (rollout twin)
        PerformEndStepDiscardHands(state, state.active_player_index);
        // Krovikan Horror at the OPPONENT's end step ("the end step" = every end step): snapshot + resolve, always
        // accepted (see PerformEndStepHorrorReturns). Lockstep twin in the rollout's opponent turn; deck-gated.
        PerformEndStepHorrorReturns(state, state.active_player_index,
                                    SnapshotEndStepHorrorReturns(state, state.active_player_index), /*our_end_step=*/false);
        // MORPH at the opponent's end step: its self-sacrifice sweep (inert -- a face-up Firecat died at ours),
        // then the searched flip window (the plan's pin, the human's `face_up` prompt, or beyond the horizon the
        // provider's front). Lockstep twin: SimulateEndAndStartNextTurn's opponent_turn. Deck-gated.
        PerformEndStepSelfSacrifices(state);
        // ...and Soulstoke's delayed "sacrifice it at the beginning of the next end step" for a body a previous
        // opponent-end-step window put (only an opponent EXTRA turn reaches one; our own end step swept every other).
        // The window below (flips, then Soulstoke puts) runs after it, so ITS puts meet our end step. Deck-gated.
        if (state.deck_has_eot_tap_put) { PerformEndStepDelayedSacrifices(state); }
        PerformOpponentEndStepFaceUp(state);
        // The opponent's cleanup discard is a DISCARD: Tourach's watcher counts it (a no-op without the watcher).
        // Lockstep twin: the rollout's opponent_turn.
        FireOpponentDiscardWatchers(state, 1, opponentdeck::EndOfTurnCleanup(state));
        DayNightTurnBoundary(state);
    };
    while (state.NextExtraTurnIsOpponent() && !state.opponent_decked)
    {
        state.ConsumeOpponentExtraTurn();
        opponent_turn();
    }
    // FREE TURNS (MTG_FREE_TURNS; core/FreeTurns.h): the opponent's regular turn ended -- if it ended LOCKED,
    // our next turn keeps the round (pending_free_turn, consumed by AdvanceTurnCounter). Lockstep twin:
    // SimulateEndAndStartNextTurn. A no-op with the flag off.
    freeturn::ReachAuditHandAtTurnEnd(state, reach_hand_at_start);   // MTG_FREE_TURN_REACH_AUDIT (no behaviour)
    if (!state.NextExtraTurnIsOurs() && !state.opponent_decked)
    {
        const int reach_audit = freeturn::ReachAuditBefore(state);   // MTG_FREE_TURN_REACH_AUDIT (no behaviour)
        opponent_turn();
        freeturn::NoteOpponentTurnEnd(state);
        freeturn::ReachAuditAfter(state, reach_audit);
        static const bool exec_log = EnvOn("MTG_FLICKER_EXEC_LOG");   // diagnostic only
        if (exec_log && !t_in_bottom_trial && state.pending_free_turn)
        {
            std::fprintf(stderr, "[flicker-exec] seed=%llu T%d LOCK\n", static_cast<unsigned long long>(state.game_seed),
                         state.turn_number);
        }
    }
    // Heap Gate's last-chance Treasure (Maze's End P5, MTG_MAZE_HEAP_STRICT; a no-op unless the lever is on): the
    // last point before our untap step, after every off-main activation. Rollout twin, same position.
    PerformLastChanceTreasure(state);
    // Still the preceding turn cycle: these taps resolve at the last priority
    // before untap, and a Priest kill belongs to this turn even at the game cap.
    // Bank retained mana first, preserving the existing order of the two folds.
    PerformPreUntapBank(state, m_logger);
    PerformOrchardLastPriorityTaps(state);
    state.scripted_eot_face_up = -1;   // a pin no opponent end step consumed (an extra turn of ours) expires here
    state.scripted_crossing_lands = -1;   // Manabond / Burgeoning pin (I3): consumed by this crossing, expires here
    state.ephara_creature_entered_last_turn = state.ephara_creature_entered_this_turn;
    state.ephara_creature_entered_this_turn = false;
    // DAY / NIGHT turn-based check (CR 726.3a) for the opponent's notional untap and our next one
    // (Brutal Cathar). Lockstep with SimulateEndAndStartNextTurn; no-op unless a daybound card set it.
    if (state.NextExtraTurnIsOurs()) { DayNightTurnBoundary(state); }
}

void GameEngine::UntapStep(GameState& state)
{
    RefreshRepeatingUpkeepObligations(state);
    state.phase = Phase::Beginning;
    state.step  = Step::Untap;
    PhaseInCoinPermanents(state, state.active_player_index);
    state.opponent_lost_life_this_turn = false;
    state.opponent_searched_library_this_turn = false;
    state.players_cant_gain_life_this_turn = false;
    state.damage_cant_be_prevented_this_turn = false;
    state.creature_died_this_turn = false;   // morbid resets each turn (lockstep w/ SimulateEndAndStartNextTurn)
    state.permanent_left_under_control_this_turn = false;
    state.player_dealt_damage_this_turn = {};   // Needle Drop's damaged-this-turn (lockstep w/ SimulateEndAndStartNextTurn)
    state.combat_damage_prevented_this_turn = false;   // Kami of False Hope (lockstep w/ SimulateEndAndStartNextTurn)
    state.ripple_script = RippleScript{};    // the ripple chain script is turn-scoped (lockstep twin: SimulateEndAndStartNextTurn)
    state.noncombat_damage_received_this_turn = {};
    state.pending_incinerator_damage.clear();
    // The preceding cycle's last-priority bank runs before the counter advances;
    // now convert or retain that mana at the untap boundary, as in the rollout.
    CrossManaBoundary(state, state.active_player_index);
    if (state.is_casts_this_turn != GameState::kIsCastsUntracked) { state.is_casts_this_turn = 0; }   // Sentinel Tower's count, reset with the storm counter (both worlds)
    state.spells_cast_this_turn = 0;    // STORM counter resets each turn (lockstep w/ SimulateEndAndStartNextTurn); no-op for non-storm decks
    state.noncreature_spells_cast_this_turn = 0;   // Nullstone Gargoyle's "first noncreature spell of a turn" (lockstep)
    state.yusri_free_cast_this_turn = false;
    state.mv_cast_this_turn     = 0;    // CFT damage accumulator resets with its pair
    DrainPendingZeroToughness(state);   // safety net: a 0/0 Walking Ballista entrant (lockstep w/ the rollout)
    DrainPendingSelfBounces(state);     // safety net: an off-cascade bounce (e.g. off-suspend Dragon) lands by turn start
    DrainPendingEtbBounces(state);      // safety net (Sea Creatures I4): an off-cascade Brinelin entry resolves by turn start
    DrainPendingLookTop(state);         // safety net (lockstep w/ SimulateEndAndStartNextTurn): a watcher-only entry's Risen Reef trigger
    DrainPendingSagaEnters(state);      // safety net (lockstep w/ SimulateEndAndStartNextTurn): Saga enters take their counter by turn start
    DropOfHoneyStateCheck(state);       // Drop of Honey safety net, BEFORE this turn's spawns arrive (lockstep w/ the rollout)
    SweepOrphanedAuras(state);          // CR 704.5m SBA checkpoint (lockstep w/ SimulateEndAndStartNextTurn)
    TypeStaticsSbaCheckpoint(state);    // Enchanted Evening / Opalescence SBA safety net (lockstep w/ SimulateEndAndStartNextTurn)
    state.casts_remaining_this_turn = -1; // Irencrag "one more spell" budget clears each turn (see GameState); no-op for non-restrictor decks
    state.hand_size_at_combat   = -1;   // post-combat productivity markers are per turn (see GameState);
    state.battlefield_at_combat = -1;   // -1 = no combat yet this turn = "assume productive"
    state.life_at_combat        = -1;   // Wild Pair's Griselbrand M2 snapshot, with the markers
    state.scripted_cheat_choice = -1;   // searched Lackey put is per-turn (lockstep w/ SimulateEndAndStartNextTurn)
    state.scripted_prophets_sac.clear();
    state.scripted_prophets_sac_cursor = 0;
    state.scripted_combat_reflect.clear();   // searched combat-time reflection pins are per-turn (same lockstep)
    state.scripted_fling_victim = -1;   // searched Flinger victim is per-turn (same lockstep)
    state.eot_attack_draw_n = 0;        // Summon: Leviathan's until-EOT attack draws end with the turn (same lockstep)
    state.scripted_tectonic_mode = -1;  // searched Tectonic mode is per-turn (same lockstep)
    state.scripted_grace_choice = -1;   // searched Abiding Grace pin is per-turn (same lockstep)
    state.scripted_athreos_coin = -1;   // searched Shroud-Veiled end-step target is per-turn
    state.scripted_endstep_blink = -1;  // searched end-step blink pin is per-turn (Flicker; lockstep with the rollout)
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
    state.scripted_well_combat_pay = -1;    // Well of Lost Dreams (both turn-start sites)
    state.well_combat_paid = 0;
    state.lifegain_draw_carry = 0;
    state.cards_drawn_in_combat = 0;
    state.scripted_mihail_pay_choice.Clear();
    state.scripted_mihail_trigger_ordinal = 0;
    state.scripted_attack_put = -1;     // Ilharg's searched attack put (same lockstep)
    // The turn's searched legend-rule keep ends; the NEXT-UPKEEP pin (Boars LK3) becomes the keep in force until the end
    // of the upkeep (LegendKeepCloseUpkeep, the end of UpkeepTail). Lockstep twin in SimulateEndAndStartNextTurn.
    LegendKeepOpenUpkeep(state);
    state.scripted_attack_attach = -1;  // searched Raubahn attack attach (same lockstep)
    state.scripted_attack_reanimate = -1;  // searched Thunderkin Awakener return (same lockstep)
    state.scripted_attack_choose_mode = -1;  // searched Elder Gargaroth mode (same lockstep)
    state.scripted_combat_dig = -1;     // searched Garruk's Harbinger dig rank (same lockstep)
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
    for (Player& pl : state.players) { pl.walker_entered_this_turn = false; }   // Oath of Liliana's bit: per TURN, both players (same lockstep)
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
            if (!exert_holds && !(ice_locks && p.ice_counters > 0 && p.card.IsCreature()))
            { p.tapped = false; }
            p.entered_this_turn = false;
            p.fresh_hold_exempt = false;   // meaningful only with entered_this_turn (Permanent.h)
            p.gained_control_this_turn = false;   // control-change sickness clears on YOUR untap (CR 302.6)
            p.storage_hold_this_turn = false;  // #6: the tap-vs-charge hold is a per-turn human choice
            p.colored_cast_lifegain_used_this_turn = false;   // Ancient Cornucopia once-each-turn
            p.lifegain_counters_used_this_turn = false;   // Nykthos Paragon once-each-turn (PER COPY)
            p.once_per_turn_used = false;                 // Stromkirk Condemned once-each-turn (PER COPY)
            p.landfall_resolved_once  = false;            // Scythecat Cub's "second time this turn" (PER COPY)
            p.landfall_resolved_twice = false;
            p.SetAttacksThisTurn(0);                       // Moraug's per-turn attack count (PER COPY)
            p.storied_draw_used_this_turn      = false;   // Kili once-each-turn draw (PER COPY)
            p.loyalty_activated_this_turn = false;   // planeswalkers: one loyalty ability per turn
        }
    }
    // Maelstrom Archangel: an unspent banked free cast expires with the turn (lockstep with the
    // rollout's per-turn reset).
    ResetFreeHandOrTopCastPermissions(state);
    state.free_casts_available = 0;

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
    }

    // ENCHANTED EVENING + OPALESCENCE: a spawn body is a definition-less token of mana value
    // 0 -- under both statics a 0/0 enchantment creature, dead to the toughness SBA as it appears (these sites push
    // directly, no enter cascade). Lockstep twin: the rollout's spawn site. A no-op without deck_has_type_statics.
    TypeStaticsSbaCheckpoint(state);
}

void GameEngine::UpkeepStep(GameState& state)
{
    state.step = Step::Upkeep;
    if (QueueNextTurnUpkeepDraws(state))
    {
        while (!RunUpkeepResponses(state, *this, CanDefaultUpkeepResponse(state,m_ai), true))
        { if (!m_ai.DecideUpkeepResponses(state)) { throw std::logic_error("uncovered delayed-draw response"); } }
    }
    if (SelfHasLost(state) || OpponentHasLost(state)) { return; }
    BeginUpkeepSacTutor(state);   // CR 603.4: before any beginning-of-upkeep resolution
    QueueTriadUpkeepTriggers(state); // beginning snapshot, before later entrants
    // KEEP MANA: Awakening at OUR upkeep -- per copy, the bank fold (the trigger is on the stack and we hold
    // priority, so tapping first is a real extra tap) then untap all creatures and lands. Lockstep twin before the
    // rollout's PerformEpharaUpkeep. A no-op without an Awakening.
    PerformUpkeepUntapAll(state, /*opponent_upkeep=*/false, m_logger);
    PerformEpharaUpkeep(state);
    if (state.deck_has_turn_gods) { FlushKeranosTriggers(state); }
    if (state.player_lost_on_draw) { return; }

    // Asylum Visitor (Vampires A1): FIRST among our upkeep triggers -- see PerformUpkeepHellbentDraw.
    // Here at the top of UpkeepStep, so a ResumeAt::UpkeepTail resume never re-runs it. An empty-library
    // draw loses exactly as the draw step's. Lockstep twin: SimulateEndAndStartNextTurn.
    if (!PerformUpkeepHellbentDraw(state)) { state.player_lost_on_draw = true; }
    // Phyrexian Arena (Black Drain): each upkeep_draw permanent draws and loses life, right after the Visitor --
    // still above the resume point, so a ResumeAt::UpkeepTail resume never re-runs it. Lockstep twin:
    // SimulateEndAndStartNextTurn. A no-op for every deck without the param.
    if (!state.player_lost_on_draw && !PerformUpkeepDrawLoseLife(state)) { state.player_lost_on_draw = true; }
    // A Curse on US (human play / MTG_UNPRUNED only): its upkeep trigger, still above the resume point. Deck-gated.
    // Lockstep twin: SimulateEndAndStartNextTurn's upkeep.
    PerformCurseUpkeepTriggers(state, /*opponent_upkeep=*/false);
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
            RealStutNodeScope(AIEngine* ai, const GameState* s)
                : fn(t_real_stut_node), owner(t_real_stut_owner), st(t_real_stut_state),
                  land_fn(t_real_land_node), land_owner(t_real_land_owner), land_st(t_real_land_state)
            {
                t_real_stut_node = &AIEngine::RealStutNodeThunk; t_real_stut_owner = ai; t_real_stut_state = s;
                t_real_land_node = &AIEngine::RealLandNodeThunk; t_real_land_owner = ai; t_real_land_state = s;
            }
            ~RealStutNodeScope()
            {
                t_real_stut_node = fn; t_real_stut_owner = owner; t_real_stut_state = st;
                t_real_land_node = land_fn; t_real_land_owner = land_owner; t_real_land_state = land_st;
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
        const auto names = d->params.tutor_top_count > 1
            ? OrderedTutorTopPackages(state, state.active_player_index, d->params)
            : RankedTutorCandidates(ResolveProvider(state), state, state.active_player_index, d->params);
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

bool GameEngine::CastUpkeepTutor(GameState& state, int hand_number, const std::string& target)
{
    if (!m_ai.CastUpkeepTutor(state, hand_number, target)) { return false; }
    ResolveStack(state);
    if (UpkeepFloatClearEnabled())
    { CrossManaBoundary(state, state.active_player_index); }
    return true;
}

namespace
{
bool UpkeepMiracleChoicePending(GameState& state)
{
    Player& player = state.ActivePlayer();
    const int number = player.pending_miracle_card_number;
    if (number == 0) { return false; }
    const auto card = std::find_if(player.hand.begin(), player.hand.end(),
        [=](const Card& c) { return c.m_number == number; });
    const auto* definition = card == player.hand.end() ? nullptr
        : CardDatabase::Instance().LookupCached(*card);
    if (definition && definition->params.miracle_cost.has_value()) { return true; }
    // The draw tracker names every first draw on an armed deck, even a card
    // without miracle. Such a marker is not an outstanding response decision.
    player.pending_miracle_card_number = 0;
    return false;
}
}

bool GameEngine::CastUpkeepTutorResponse(GameState& state, int hand_number, const std::string& target)
{
    if (state.phase != Phase::Beginning || state.step != Step::Upkeep
        || UpkeepMiracleChoicePending(state)) { return false; }
    const std::size_t pending_depth = state.stack.size();
    if (!m_ai.CastUpkeepTutor(state, hand_number, target)) { return false; }
    ResolveStack(state, pending_depth, false, true);
    return true;
}

std::vector<Action> GameEngine::UpkeepSpellOptions(const GameState& state)
{
    if (!OwnedResponseWindow(state)) { return {}; }
    std::vector<Action> options = TurnSolver::CollectPrioritySpellActions(state);
    // Main-phase X enumeration may credit this turn's unplayed land. An upkeep
    // priority menu cannot use that land drop; show only Comet Storm casts that
    // the current floating mana and available sources can actually pay.
    const ManaPool now = AvailableManaPool(state);
    std::erase_if(options, [&](const Action& a)
    {
        if (a.card_name == "Comet Storm" && !now.CanPay(a.cost)) { return true; }
        // Main-phase planning may include a burn target still in hand when a
        // preceding cast brings it onto the battlefield. An upkeep response is
        // a single action, so that target is not legal in this menu.
        FixedBurnPin pin;
        if (!DecodeFixedBurnPin(a.tutor_target.str(), pin)) { return false; }
        const auto on_battlefield = [&](int number)
        {
            return number <= 0 || std::any_of(state.battlefield.begin(), state.battlefield.end(),
                [&](const Permanent& p) { return p.card.m_number == number && !p.def_absent; });
        };
        return !on_battlefield(pin.first) || !on_battlefield(pin.second);
    });
    return options;
}

bool GameEngine::AnnounceUpkeepSpell(GameState& state, const Action& action)
{
    if (!OwnedResponseWindow(state) || !state.waiting_declared_attack_triggers.empty()
        || UpkeepMiracleChoicePending(state)) { return false; }
    return m_ai.CastPrioritySpell(state, action);
}

bool GameEngine::CastUpkeepSpellResponse(GameState& state, const Action& action)
{
    const std::size_t pending_depth = state.stack.size();
    if (!AnnounceUpkeepSpell(state, action)) { return false; }
    ResolveStack(state, pending_depth, false, true);
    return true;
}

bool GameEngine::PassUpkeepPriority(GameState& state)
{
    if (!OwnedResponseWindow(state) || state.stack.empty() || !state.waiting_declared_attack_triggers.empty()
        || UpkeepMiracleChoicePending(state)) { return false; }
    if (state.stack.back().type == StackEntry::EntryType::Activated
        && state.stack.back().activation_kind == StackEntry::ActivationKind::LandSearch
        && state.stack.back().activation_search_pin == -1) { return false; }
    if (!state.stack.back().tutor_resolution_selected && !UpkeepTutorResolutionOptions(state).empty())
    { return false; } // the current library/order decision must precede resolution
    ResolveStack(state, 0, true, true);
    return true;
}

std::vector<Action> GameEngine::UpkeepActivationOptions(const GameState& state)
{
    if (!OwnedResponseWindow(state)) { return {}; }
    std::vector<Action> out;
    const int controller = state.active_player_index;
    for (const Permanent& source : state.battlefield)
    {
        if (source.controller_index != controller || source.def_absent || source.pay_sac_eaten || source.card.m_number <= 0) { continue; }
        const CardDefinition* definition = CardDatabase::Instance().LookupCached(source.card);
        if (!definition) { continue; }
        auto action = [&](Action::AbilityMode mode)
        {
            Action a;
            a.kind = Action::Kind::ActivatePermAbility;
            a.ability_mode = mode;
            a.card_name = source.card.m_name;
            a.def = definition;
            a.hand_index = -1;
            a.sac_source_id = source.card.m_number;
            a.is_noncreature = true;
            return a;
        };
        // Braid of Fire can pay a morph cost in upkeep before its red mana
        // expires. Turning face up is a special action, but it belongs in the
        // same searched priority sequence as an upkeep Comet Storm cast.
        if (const std::optional<ManaCost> face_cost = FaceUpCost(source))
        {
            if (AvailableManaPool(state).CanPay(*face_cost))
            {
                Action a = action(Action::AbilityMode::TurnFaceUp);
                a.cost = *face_cost;
                out.push_back(std::move(a));
            }
        }
        // A payer-owned untapper (autonomous Triad play) is mana, not a priority action: the payer re-taps one of
        // its hosts (UntapperPaymentOwned). The literal targeted activation stays for human play.
        if (definition->params.untap_target_land && !UntapperPaymentOwned(state, *definition) && !source.tapped
            && CanTapNow(source, state.battlefield))
        {
            for (const Permanent& target : state.battlefield)
            {
                if (target.card.m_number <= 0
                    || !LiteralUntapLandTargetLegal(state, target, controller, *definition)) { continue; }
                Action a = action(Action::AbilityMode::UntapLand);
                a.sac_victim_id = target.card.m_number;
                out.push_back(std::move(a));
            }
        }
        const CardParams& params = definition->params;
        if (params.land_search_count > 0 && (params.land_search_activation_cost.has_value()
            || params.land_search_activation_remove_quest > 0))
        {
            const auto mode = params.land_search_activation_remove_quest > 0
                ? Action::AbilityMode::QuestSacLandSearch : Action::AbilityMode::SacLandSearch;
            if (!PermAbilitySourceLive(state, controller, source.card.m_number, mode)) { continue; }
            Action a = action(mode);
            a.cost = EffectiveActivationCost(state, controller, source.card,
                                             params.land_search_activation_cost.value_or(ManaCost{}));
            out.push_back(std::move(a));
        }
    }
    return out;
}

namespace
{
// Pay an upkeep Firebreathing cost. Mana first: on the autonomous path the provider keeps an upkeep pump
// only while Braid of Fire's floating mana is about to expire, and that mana pays a {R/P} pip before any life.
// When the mana payment fails, each Phyrexian pip may instead be paid with 2 life (CR 107.4f, Moltensteel
// Dragon's "{R/P}: +1/+0"). The life must leave the player alive, the same gate as the life-paid Phyrexian
// cast (AIEngine) and the combat pump (ApplyFirebreathing). Each attempt starts from the board as it was
// before the first one.
bool PayUpkeepFirebreathCost(GameState& state, const ManaCost& cost)
{
    if (cost.phyrexian_count <= 0) { return TapForCostShared(state, cost, false, nullptr, false); }
    const GameState before = state;
    if (TapForCostShared(state, cost, false, nullptr, false)) { return true; }
    const int me = state.active_player_index;
    for (int pips = 1; pips <= cost.phyrexian_count; ++pips)
    {
        state = before;
        const int life = 2 * pips;
        if (state.players[me].life <= life) { break; }
        ManaCost rest = cost;
        rest.StripPhyrexianForLife(pips);
        if (TapForCostShared(state, rest, false, nullptr, false))
        {
            state.players[me].life -= life;
            return true;
        }
    }
    state = before;
    return false;
}
}   // namespace

std::vector<int> GameEngine::UpkeepFirebreathOptions(const GameState& state)
{
    if (state.phase != Phase::Beginning || state.step != Step::Upkeep
        || !OwnedResponseWindow(state)) { return {}; }
    std::vector<int> out;
    for (const Permanent& source : state.battlefield)
    {
        if (source.controller_index != state.active_player_index || source.def_absent
            || source.pay_sac_eaten || source.card.m_number <= 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(source.card);
        if (!d || !d->params.firebreathing_cost.has_value() || d->params.firebreathing_power <= 0
            || d->params.firebreathing_discard || d->params.firebreathing_grants_lifelink
            || d->params.firebreathing_remove_oil_counters > 0) { continue; }
        if (!HumanPlayActive() && !ResolveProvider(state).UpkeepFirebreathSearched(state, source))
        { continue; }
        GameState trial = state;
        bool payable = false;
        {
            RevealLogPause pause;
            payable = PayUpkeepFirebreathCost(trial,
                EffectiveActivationCost(state, state.active_player_index, source.card,
                    *d->params.firebreathing_cost));
        }
        if (payable) { out.push_back(source.card.m_number); }
    }
    return out;
}

bool GameEngine::ActivateUpkeepFirebreath(GameState& state, int source_number)
{
    if (state.phase != Phase::Beginning || state.step != Step::Upkeep
        || !OwnedResponseWindow(state) || !state.waiting_declared_attack_triggers.empty()
        || UpkeepMiracleChoicePending(state)) { return false; }
    const auto source = std::find_if(state.battlefield.begin(), state.battlefield.end(),
        [&](const Permanent& p)
        { return p.controller_index == state.active_player_index && p.card.m_number == source_number; });
    if (source == state.battlefield.end() || source->def_absent
        || source->pay_sac_eaten) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(source->card);
    if (!d || !d->params.firebreathing_cost.has_value() || d->params.firebreathing_power <= 0
        || d->params.firebreathing_discard || d->params.firebreathing_grants_lifelink
        || d->params.firebreathing_remove_oil_counters > 0) { return false; }
    const std::string name = source->card.m_name.str();
    const ManaCost cost = EffectiveActivationCost(state, state.active_player_index, source->card,
        *d->params.firebreathing_cost);
    if (!PayUpkeepFirebreathCost(state, cost)
        || !ApplyPlainSelfFirebreathingBonus(state, state.active_player_index, source_number))
    { return false; }
    if (m_logger) { m_logger->LogAbility(source_number, name, "firebreathing", false); }
    return true;
}

bool GameEngine::ActivateUpkeepResponse(GameState& state, const Action& action)
{
    if (!state.waiting_declared_attack_triggers.empty() || !OwnedResponseWindow(state)
        || UpkeepMiracleChoicePending(state) || action.kind != Action::Kind::ActivatePermAbility)
    { return false; }
    const bool untap = action.ability_mode == Action::AbilityMode::UntapLand;
    const bool search = TurnSolver::IsLandSearchActivation(action);
    const bool face_up = action.ability_mode == Action::AbilityMode::TurnFaceUp;
    if (!untap && !search && !face_up) { return false; }
    const int controller = state.active_player_index;
    const auto source = std::find_if(state.battlefield.begin(), state.battlefield.end(), [&](const Permanent& p)
    { return p.controller_index == controller && p.card.m_number == action.sac_source_id; });
    if (source == state.battlefield.end() || source->def_absent || source->pay_sac_eaten
        || source->card.m_name != action.card_name) { return false; }
    const CardDefinition* definition = CardDatabase::Instance().LookupCached(source->card);
    if (!definition) { return false; }
    if (face_up)
    {
        const std::optional<ManaCost> cost = FaceUpCost(*source);
        if (!cost || !TapForCostShared(state, *cost, false, nullptr, false)) { return false; }
        const auto live = std::find_if(state.battlefield.begin(), state.battlefield.end(), [&](const Permanent& p)
        { return p.controller_index == controller && p.card.m_number == action.sac_source_id; });
        if (live == state.battlefield.end() || FaceDownRealDef(*live) == nullptr) { return false; }
        TurnFaceDownPermanentUp(state, controller, static_cast<int>(live - state.battlefield.begin()));
        return true;
    }
    const CardParams& params = definition->params;
    if (search && (params.land_search_count <= 0
        || (!params.land_search_activation_cost.has_value() && params.land_search_activation_remove_quest <= 0)
        || (action.ability_mode == Action::AbilityMode::QuestSacLandSearch)
            != (params.land_search_activation_remove_quest > 0))) { return false; }
    const TapTargetPumpPinScope target_pin(untap ? action.sac_victim_id : 0, 0);
    if (!PermAbilitySourceLive(state, controller, action.sac_source_id, action.ability_mode)) { return false; }
    if (untap && action.sac_victim_id <= 0) { return false; }
    StackEntry entry;
    entry.type = StackEntry::EntryType::Activated;
    entry.activation_kind = untap ? StackEntry::ActivationKind::UntapLand : StackEntry::ActivationKind::LandSearch;
    entry.source = source->card;
    entry.controller_index = controller;
    entry.activation_target_number = untap ? action.sac_victim_id : 0;
    const ManaCost cost = untap ? ManaCost{} : EffectiveActivationCost(state, controller, source->card,
                                                  params.land_search_activation_cost.value_or(ManaCost{}));
    // Put the ability on the stack before costs. Cost-created triggers belong above it.
    const std::size_t position = state.stack.size();
    state.stack.push_back(entry);
    const bool taps = PermAbilityTaps(action.ability_mode);
    if (taps) { SetPermTapped(state, controller, action.sac_source_id, true); }
    std::vector<int> reserved = g_plan_reserved_sources;
    reserved.push_back(action.sac_source_id);
    const PlanSourceReserveScope reserve(std::move(reserved));
    if (!TapForCostShared(state, cost, false, nullptr, false))
    {
        if (taps) { SetPermTapped(state, controller, action.sac_source_id, false); }
        state.stack.erase(state.stack.begin() + static_cast<std::ptrdiff_t>(position));
        return false;
    }
    if (search)
    {
        const auto live = std::find_if(state.battlefield.begin(), state.battlefield.end(), [&](const Permanent& p)
        { return p.controller_index == controller && p.card.m_number == action.sac_source_id; });
        if (live == state.battlefield.end()
            || !PayLandSearchActivationCosts(state, controller,
                static_cast<int>(live - state.battlefield.begin()), *definition))
        {
            if (taps) { SetPermTapped(state, controller, action.sac_source_id, false); }
            state.stack.erase(state.stack.begin() + static_cast<std::ptrdiff_t>(position));
            return false;
        }
    }
    if (m_logger)
    { m_logger->LogAbility(action.sac_source_id, action.card_name.str(),
                           PermAbilityLabelFor(action.ability_mode, definition), false); }
    return true; // no automatic resolution: the next response is a distinct decision
}

std::vector<std::string> GameEngine::UpkeepTutorResolutionOptions(const GameState& state)
{
    if (!OwnedResponseWindow(state) || state.stack.empty()) { return {}; }
    const StackEntry& entry = state.stack.back();
    if (entry.type != StackEntry::EntryType::Spell || entry.casting_announcement
        || entry.controller_index != state.active_player_index) { return {}; }
    const auto* def = CardDatabase::Instance().LookupCached(entry.source);
    if (!def || (!TopTutorSpellChoosesAtResolution(*def)
        && !(state.triad_rules_observable && SingleHandTutorSpellChoosesAtResolution(*def))))
    { return {}; }
    if (def->params.tutor_top_count > 1)
    { return OrderedTutorTopPackages(state, entry.controller_index, def->params); }
    auto names = RankedTutorCandidates(ResolveProvider(state), state, entry.controller_index, def->params);
    std::vector<std::string> out;
    for (const auto& name : names)
    {
        if (std::find(out.begin(), out.end(), name) == out.end()) { out.push_back(name); }
    }
    // A search for cards with a stated quality may find none; the shuffle
    // still occurs. This applies to either library destination.
    // A mandatory unrestricted search can fail only with an empty library.
    if (!def->params.tutor_types.empty() || state.players[entry.controller_index].library.empty())
    { out.push_back(kTutorDeclineTarget); }
    return out;
}

bool GameEngine::ResolveUpkeepTutor(GameState& state, int source_number, const std::string& pin)
{
    if (!state.waiting_declared_attack_triggers.empty()) { return false; }
    if (UpkeepMiracleChoicePending(state)) { return false; }
    const auto menu = UpkeepTutorResolutionOptions(state);
    if (menu.empty() || state.stack.back().source.m_number != source_number
        || std::find(menu.begin(), menu.end(), pin) == menu.end()) { return false; }
    state.stack.back().tutor_target = pin;
    state.stack.back().tutor_resolution_selected = true;
    return PassUpkeepPriority(state);
}

std::vector<std::pair<int, std::vector<std::string>>> GameEngine::UpkeepLandSearchOptions(const GameState& state)
{
    if (!OwnedResponseWindow(state) || state.stack.empty()) { return {}; }
    const StackEntry& entry = state.stack.back();
    if (entry.type != StackEntry::EntryType::Activated
        || entry.activation_kind != StackEntry::ActivationKind::LandSearch) { return {}; }
    const auto* definition = CardDatabase::Instance().LookupCached(entry.source);
    if (!definition) { return {}; }
    const auto& menu = LandSearchMemoSlot(state, entry.controller_index, LandSearchSpecOf(definition->params));
    std::vector<std::pair<int, std::vector<std::string>>> out;
    for (int pin = 0; pin < LandSearchExtendedWidth(menu); ++pin)
    { out.emplace_back(pin, menu.picks[static_cast<std::size_t>(LandSearchPinDecode(menu, pin).pick)]); }
    out.emplace_back(-2, std::vector<std::string>{}); // search, fail to find, then shuffle
    return out;
}

std::vector<UpkeepLandSearchChoice> GameEngine::UpkeepLandSearchChoices(const GameState& state)
{
    const auto options = UpkeepLandSearchOptions(state);
    if (options.empty()) { return {}; }
    const auto& entry = state.stack.back();
    const auto* source = CardDatabase::Instance().LookupCached(entry.source);
    if (!source) { return {}; }
    const auto spec = LandSearchSpecOf(source->params);
    const auto& memo = LandSearchMemoSlot(state, entry.controller_index, spec);
    std::vector<UpkeepLandSearchChoice> out;
    for (const auto& option : options)
    {
        const int pin = option.first;
        if (pin == -2 || spec.count != 1 || LandSearchBattlefieldCount(spec, 1) == 0 || option.second.empty())
        { out.push_back({pin, -1, -1}); continue; }
        const auto& defs = memo.pick_defs[static_cast<std::size_t>(LandSearchPinDecode(memo, pin).pick)];
        if (defs.empty() || !defs.front()) { continue; }
        const auto& def = EffectiveLandDef(state, *defs.front());
        std::vector<int> entries = ResolveProvider(state).LandEntryPinCandidates(state, entry.controller_index, def);
        if (entries.empty()) { entries.push_back(-1); }
        std::vector<int> shocks{-1};
        if (!spec.tapped && def.params.etb_pay_life_to_untap > 0
            && !GateEntersUntappedByGond(state, def, entry.controller_index))
        {
            shocks = {0};
            if (lifechange::CanPay(state, entry.controller_index, def.params.etb_pay_life_to_untap))
            { shocks.push_back(1); } // paying down to zero is legal; SBA follows resolution
        }
        for (const int ep : entries)
        { for (const int shock : shocks) { out.push_back({pin, ep, shock}); } }
    }
    return out;
}

bool GameEngine::ResolveUpkeepLandSearch(GameState& state, int search_pin, int entry_pin, int shock_choice)
{
    if (!state.waiting_declared_attack_triggers.empty()) { return false; }
    if (UpkeepMiracleChoicePending(state)) { return false; }
    const auto options = UpkeepLandSearchChoices(state);
    const UpkeepLandSearchChoice selected{search_pin, entry_pin, shock_choice};
    if (std::find(options.begin(), options.end(), selected) == options.end()) { return false; }
    state.stack.back().activation_search_pin = search_pin;
    state.stack.back().activation_entry_pin = entry_pin;
    state.stack.back().activation_shock_choice = shock_choice;
    return PassUpkeepPriority(state);
}

int GameEngine::UpkeepMiracleCard(const GameState& state)
{
    if (!OwnedResponseWindow(state)) { return 0; }
    const Player& player = state.ActivePlayer();
    const int number = player.pending_miracle_card_number;
    const auto card = std::find_if(player.hand.begin(), player.hand.end(),
        [=](const Card& c) { return c.m_number == number; });
    const auto* definition = card == player.hand.end() ? nullptr
        : CardDatabase::Instance().LookupCached(*card);
    return definition && definition->params.miracle_cost.has_value() ? number : 0;
}

bool GameEngine::CanAnnounceUpkeepMiracle(const GameState& state, int card_number)
{
    if (card_number <= 0 || UpkeepMiracleCard(state) != card_number
        || state.casts_remaining_this_turn == 0) { return false; }
    const auto& hand = state.ActivePlayer().hand;
    const auto card = std::find_if(hand.begin(), hand.end(),
        [=](const Card& value) { return value.m_number == card_number; });
    const auto* definition = CardDatabase::Instance().LookupCached(*card);
    const ManaCost cost = EffectiveSpellCostWithBase(*definition, state, *definition->params.miracle_cost);
    GameState trial = state;
    const RevealLogPause quiet;
    const SpellSubtypePayScope subtype(&definition->card);
    return TapForCostShared(trial, cost, definition->card.IsCreature(), nullptr, false);
}

bool GameEngine::AnnounceUpkeepMiracle(GameState& state, int card_number)
{
    if (!state.waiting_declared_attack_triggers.empty()) { return false; }
    if (card_number <= 0 || UpkeepMiracleCard(state) != card_number) { return false; }
    if (!m_ai.CastMiracleFromHand(state, card_number)) { return false; }
    state.scripted_miracle_choice = -1;
    if (state.ActivePlayer().pending_miracle_card_number == card_number)
    { state.ActivePlayer().pending_miracle_card_number = 0; }
    return true;
}

bool GameEngine::ChooseUpkeepMiracle(GameState& state, int card_number, bool cast)
{
    if (!state.waiting_declared_attack_triggers.empty()) { return false; }
    if (card_number <= 0 || UpkeepMiracleCard(state) != card_number) { return false; }
    if (!cast)
    {
        state.ActivePlayer().pending_miracle_card_number = 0;
        state.scripted_miracle_choice = -1;
        return true;
    }
    const std::size_t pending_depth = state.stack.size();
    if (!AnnounceUpkeepMiracle(state, card_number)) { return false; }
    ResolveStack(state, pending_depth, false, true);
    return true;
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
    AIEngine ai(AIEngine::Helper{g_searched_play ? 1 : 0});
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
    ResolveUpkeepCoinWins(state, state.active_player_index);

    // Emeria, the Sky Ruin: its intervening if and legal targets are fixed as the beginning-of-upkeep
    // triggers go on the stack -- BEFORE any of the upkeep triggers below resolves (CR 603.3d / 603.4).
    // Lockstep twin before the rollout's upkeep-token loop; empty for every deck without the card.
    const UpkeepGyReanimateSnapshot emeria_snapshot = SnapshotUpkeepGyReanimate(state);
    // Squee / Master of Death: the graveyard copies whose upkeep return triggers, fixed at the same moment (and the
    // previous turn's pin, before PerformUpkeepGyReanimate consumes it). Lockstep twin in the rollout; deck-gated.
    const UpkeepSelfReturnSnapshot self_return_snapshot = SnapshotUpkeepSelfReturn(state);
    // Curse of Misfortunes: its triggers are fixed beside Emeria's (lockstep twin in SimulateEndAndStartNextTurn).
    const UpkeepCurseTutorSnapshot curse_tutor_snapshot = SnapshotUpkeepCurseTutor(state);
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
        if (count <= 0) { continue; }
        const int tok_p = def->params.upkeep_token_power;
        const int tok_t = def->params.upkeep_token_toughness;
        const std::vector<std::string> tok_subs = def->params.upkeep_token_subtypes;
        const std::string tok_col = def->params.upkeep_token_color;
        // Bulk (lockstep twin of TurnSolver's SimulateEndAndStartNextTurn upkeep block).
        CreateTokens(state, state.active_player_index, count, tok_p, tok_t, tok_subs, tok_col);
    }

    // Shrines: the Hondens, Sanctum of All's put, Paradox Haze's additional upkeeps (consumes this crossing's share of
    // scripted_shrine_crossing). Lockstep twin in SimulateUpkeepAfterArrivals; deck-gated -> inert elsewhere.
    PerformUpkeepShrines(state);
    // A Honden aimed at ourselves killed us (CR 704.5a): no later trigger, prompt or draw. RunTurnFrom ends the turn.
    if (state.deck_has_upkeep_shrines && SelfHasLostUnderModel(state)) { return; }
    // Spore counters (the Thallid family), before the other upkeep triggers. Mirrors
    // TurnSolver::SimulateEndAndStartNextTurn (lockstep). Param-gated -> byte-identical elsewhere.
    PerformUpkeepSporeCounters(state);
    // Forgotten Ancient's searched upkeep move, BEFORE the Hydra doubling (a sound order fold: moved counters get
    // doubled; proof at PerformUpkeepDoubleSelfCounters). Lockstep twin in SimulateEndAndStartNextTurn.
    PerformUpkeepMoveSelfCounters(state);
    PerformUpkeepDoubleSelfCounters(state);   // Primordial Hydra (lockstep: SimulateEndAndStartNextTurn)
    // Fading (Saproling Burst): remove a fade counter, or sacrifice if you cannot -- and the LTB
    // then destroys every token it made. Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn.
    PerformUpkeepFading(state);
    PerformUpkeepVanishing(state);   // Keldon Marauders (lockstep twin of the other upkeep site)
    // Abhorrent Overlord: "At the beginning of your upkeep, sacrifice a creature" -- the victim the
    // previous turn's plan pinned (Plan::demon_trigger_choice, high byte), consumed here whatever happens.
    // Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn; deck-gated -> inert elsewhere.
    PerformUpkeepSacrificeCreature(state);
    // Drop of Honey: destroy the least-power creature (either side), then its no-creature state trigger. Lockstep
    // twin in TurnSolver::SimulateEndAndStartNextTurn; deck-gated -> inert elsewhere.
    PerformUpkeepDestroyLeastPower(state);

    // Varchild gifts may resolve before already-triggered Defense of the Heart abilities,
    // but cannot make a missing beginning-of-upkeep trigger eligible (BeginUpkeepSacTutor).
    // Defense rechecks the live threshold at resolution. Mirrors the rollout's identical block in
    // TurnSolver::SimulateEndAndStartNextTurn (lockstep); param-gated -> byte-identical elsewhere.
    PerformUpkeepCumulativeGifts(state);
    // Defense of the Heart: resolves the searched put list the previous turn's plan pinned
    // (GameState::scripted_doth_put, MTG_DOTH_AXIS) through the same function the rollout uses, and
    // consumes the pin whatever it finds. The flag only feeds the MTG_DOTH_AXIS_STATS census.
    PerformUpkeepSacTutor(state, nullptr, m_ai.SearchesTurnsForCensus());
    PerformUpkeepSlumber(state);   // Marit Lage's Slumber (lockstep twin in SimulateEndAndStartNextTurn)
    // Emeria, the Sky Ruin's intervening-if return (consumes the previous turn's searched pin), against
    // the triggers and targets fixed at the top of this upkeep (emeria_snapshot). Lockstep twin in
    // SimulateEndAndStartNextTurn; gated on deck_has_upkeep_reanimate -> inert elsewhere.
    {
        const int upkeep_pick_pin = state.scripted_upkeep_gy_reanimate;   // Emeria consumes it; Misfortunes shares it
        PerformUpkeepGyReanimate(state, emeria_snapshot);
        // Curse of Misfortunes: the searched Curse tutor on the same pin, ordinals after Emeria's (deck-gated).
        PerformUpkeepCurseTutor(state, curse_tutor_snapshot, upkeep_pick_pin,
                                static_cast<int>(emeria_snapshot.triggers.size()));
    }
    // Squee / Master of Death's returns, then Ivory Tower's gain (after every return: a sound order fold). Lockstep
    // twin in SimulateEndAndStartNextTurn; deck-gated.
    PerformUpkeepSelfReturn(state, self_return_snapshot);
    PerformUpkeepHandLifegain(state);
    // Mirri's Guile: arrange the top 3 at upkeep (before the draw). Lockstep in both worlds.
    PerformUpkeepReorder(state);
    // Herald's Horn's look-at-top "may" (Boars I1): folded take, else the searched pin. Lockstep twin.
    PerformUpkeepHornReveal(state);

    // Echo (CR 702.29) at TRUE upkeep timing -- BEFORE the draw step, after the other upkeep
    // triggers, mirroring the rollout's position in SimulateEndAndStartNextTurn (lockstep). See
    // AIEngine::ResolveEchoUpkeep for why this matters (goblins gi=149: a declined echo's
    // death-trigger impulse exile must eat the pre-draw library top, exactly as the search
    // modelled it). Param-gated on echo_cost -> byte-identical for every non-echo deck.
    // Puca's Mischief's upkeep exchange (Donate cluster), BEFORE the echo-family obligations (a sound trigger-order
    // fold: an exchanged Illusions owes us nothing). Lockstep twin: the rollout's, before its echo block. Deck-gated.
    if (state.deck_has_upkeep_exchange) { PerformUpkeepExchange(state); }
    m_ai.ResolveEchoUpkeep(state);
    // ...and the searched echo pin (Plan::echo_choice) is CONSUMED by this upkeep whatever it found -- the
    // rollout's echo block clears it the same way -- so a pin whose obligation left the battlefield before
    // the upkeep (a Mogg War Marshal sacrificed in main 2) cannot leak into this turn's plans as a cover.
    state.scripted_echo = -1;

    // Upkeep Call of the Wild (MTG_UPKEEP_CALL, default OFF -> byte-identical): put a fatty stacked
    // by LAST turn's tutor into play before the draw step pulls it into hand. After echo so the
    // obligation claims mana first; lockstep twin in TurnSolver::SimulateEndAndStartNextTurn.
    m_ai.ResolveUpkeepRevealTop(state);
    PerformUpkeepCumulativeRedMana(state);   // Braid of Fire; before upkeep priority, after echo's float clear
    if (state.deck_has_dredge) { PerformProviderUpkeepTapDraw(state); }

    const bool triad_priority = HasTriadPriorityWindow(state);
    if (triad_priority)
    {
        const bool default_response = CanDefaultUpkeepResponse(state,m_ai);
        while (!RunUpkeepResponses(state, *this, default_response))
        {
            if (!m_ai.DecideUpkeepResponses(state))
            { throw std::logic_error("uncovered or invalid upkeep response sequence"); }
        }
        CrossManaBoundary(state, state.active_player_index); // actual upkeep/draw boundary
    }
    // Human-play priority window after upkeep triggers and before the draw. A tutor-to-top
    // instant cast here supplies THIS turn's draw. The ordinary cast path pays mana and fires
    // cast triggers; its normal resolution performs the library search and shuffle.
    if (!triad_priority && g_play_tutor_chooser != nullptr)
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
            // A multi-top search chooses its set and order as the spell resolves.
            // Here the only decision is whether to cast it before the draw.
            const auto names = d->params.tutor_top_count > 1
                ? std::vector<std::string>{d->card.m_name.str()}
                : RankedTutorCandidates(ResolveProvider(state), state, state.active_player_index, d->params);
            if (names.empty()) { continue; }
            const std::string source = d->card.m_name.str() + " (upkeep cast)";
            const int selected = (*g_play_tutor_chooser)(state, state.active_player_index,
                                                          source, names, /*default: hold=*/-1, {});
            if (selected < 0 || selected >= static_cast<int>(names.size())) { continue; }
            // The upkeep prompt already selected the target. Suppress the normal cast's
            // redundant resolution-time repick while preserving event and reveal logging.
            auto* chooser = g_play_tutor_chooser;
            g_play_tutor_chooser = nullptr;
            CastUpkeepTutor(state, number, d->params.tutor_top_count > 1
                ? std::string{} : names[static_cast<std::size_t>(selected)]);
            g_play_tutor_chooser = chooser;
        }
        // Sterling Grove's activation in the same window (the autonomous options' battlefield half).
        std::vector<int> grove_numbers;
        for (const Permanent& p : state.battlefield)
        {
            if (OpponentHasLost(state)) { break; }   // an upkeep trigger already won the game: nothing left to ask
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
            CastUpkeepTutor(state, number, names[static_cast<std::size_t>(selected)]);
            g_play_tutor_chooser = chooser;
        }
    }
    else if (!triad_priority && state.scripted_upkeep_tutor > 0)
    {
        ResolveStack(state);  // upkeep triggers resolve before the priority window
        const auto options = UpkeepTutorOptions(state);
        const int pick = state.scripted_upkeep_tutor;
        if (pick < static_cast<int>(options.size()))
        { CastUpkeepTutor(state, options[static_cast<std::size_t>(pick)].first,
                          options[static_cast<std::size_t>(pick)].second); }
    }
    state.scripted_upkeep_tutor = -1;

    ResolveStack(state);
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

    Player& ap = state.ActivePlayer();
    const DrawAttemptResult draw = AttemptDrawIntoHand(state, state.active_player_index,
                                                       HandEntryReason::DrawStep);
    if (!draw.satisfied)
    {
        state.player_lost_on_draw = true;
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
        m_logger->CommitPhase(ap.life, state.Opponent().life, bf, hand, obf, gy, staged, PhaseLibraryTop(state), state.ActivePlayer().ring_level, state.Opponent().ring_level);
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
    // It is a step boundary like any other, so it goes through CrossManaBoundary: a Kruphix / Horizon Stone /
    // Omnath keeps its banked mana into main 1 (before 2026-12-03 this wiped the pool unconditionally, so a
    // Kruphix bank never reached the turn it was banked for). With no retention permanent CrossManaBoundary
    // empties exactly the five fields this used to -> byte-identical for every other deck.
    if (FloatLeftoverManaEnabled()) { CrossManaBoundary(state, state.active_player_index); }
}

bool GameEngine::AdvanceToFirstMainForTest(GameState& state)
{
    RunTurnFrom(state, ResumeAt::End);
    if (OpponentHasLost(state)) { return true; }
    if (state.player_lost_on_draw) { return false; }
    state.AdvanceTurnCounter();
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
    state.step  = Step::MainPhase;

    // Rad counters mill at the beginning of the PREcombat main only (see ApplyRadMill). Before the
    // logger's phase marker so the mill is not attributed to a cast. Lockstep with the rollout.
    if (is_pre_combat) { ApplyRadMill(state, state.active_player_index); }
    if (is_pre_combat) { PerformKlothysFirstMain(state); }
    if (is_pre_combat) { PerformFirstMainShrines(state); }   // the first-main Sanctums (lockstep: SimulateAfterUpkeepPriority)
    // Main-2 land drop: newly arrived lands only. AFTER the beginning-of-main triggers, as the rollout stamps it (their mill
    // and their draws are part of the hand main 1 opens with); it also tells PerformFirstMainShrines main 1 has begun.
    if (is_pre_combat) { state.StampMain1Hand(PlayableTopLandNumber(state)); }
    // A reference recorded before Forbidden Orchard's tap trigger was corrected is replayed with every Orchard
    // tapped here, the start of the main 1 its Spirits were credited to (no-op otherwise; LegacyOrchardReplayTap).
    if (g_play_legacy_orchard_turn_tap)
    {
        g_legacy_orchard_wild_hold = 0;   // a new phase's float holds none of the previous phase's units
        if (is_pre_combat) { LegacyOrchardReplayTap(state); }
    }
}

void GameEngine::MainPhase(GameState& state, bool is_pre_combat)
{
    BeginMainPhase(state, is_pre_combat);

    if (m_logger)
    {
        m_logger->StartPhase(state.turn_number, is_pre_combat ? "MAIN_1" : "MAIN_2", state.in_extra_turn ? state.extra_turns_taken : 0);
    }
    // A Shrine trigger as the phase began ended the game (Stone Fangs' drain, Calm Waters' draw from an empty library).
    if (is_pre_combat && state.deck_has_first_main_shrines && (state.player_lost_on_draw || OpponentHasLost(state))) { return; }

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
    const bool nc_redraw = NcSearchOn() && NcRedrawOn();
    int nc_unknown_draws = 0;
    std::optional<Library::UnknownDrawScope> nc_draw_watch;
    if (nc_redraw) { nc_draw_watch.emplace(state.ActivePlayer().library, nc_unknown_draws); }
    bool may_draw_spells = m_ai.TakeTurn(state, is_pre_combat, resolver);
    ResolveStack(state);  // resolve any trailing entries; usually empty after sequential casts
    if (state.player_lost_on_draw) { return; }
    m_ai.OnMainPlanComplete(state, is_pre_combat);
    if (nc_redraw) { may_draw_spells = nc_unknown_draws > 0; }

    // Give the AI a second opportunity to cast those newly drawn spells.
    // Each NC re-entry requires an unknown draw from this finite library, so this bound is
    // exhaustive for the phase; it cannot spin on a draw-free pass.
    const int draw_reentries = nc_redraw
        ? static_cast<int>(state.ActivePlayer().library.size()) + 1 : 1;
    for (int pass = 0; may_draw_spells && pass < draw_reentries; ++pass)
    {
        if (nc_redraw && OpponentHasLost(state)) { break; }
        nc_unknown_draws = 0;
        may_draw_spells = m_ai.TakeTurn(state, is_pre_combat, resolver);
        ResolveStack(state);
        if (state.player_lost_on_draw) { return; }
        m_ai.OnMainPlanComplete(state, is_pre_combat);
        if (nc_redraw) { may_draw_spells = nc_unknown_draws > 0; }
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
    // A saved same-phase suffix is finite and advances on each exact completion;
    // it must not inherit the legacy speculative reentry count limit.
    for (int fp = 0; !is_pre_combat
         && ((M2FixModeFor(state) != 0 && fp < 8) || m_ai.HasObservedPhasePlan(state, false)); ++fp)
    {
        if (OpponentHasLost(state)) { break; }
        if (m_ai.HasCommittedPhasePlan(false) || m_ai.HasObservedPhasePlan(state, false))
        {
            // A committed same-turn m2 continuation (search-scored) -- replay in order.
            m_ai.TakeTurn(state, is_pre_combat, resolver);
            ResolveStack(state);
            m_ai.OnMainPlanComplete(state, is_pre_combat);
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
        if (state.player_lost_on_draw) { return; }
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
    m_ai.OnObservedMainPhaseComplete(state);

    if (m_logger)
    {
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(state, bf, hand, obf, gy, staged);
        m_logger->CommitPhase(state.ActivePlayer().life, state.Opponent().life, bf, hand, obf, gy, staged, PhaseLibraryTop(state), state.ActivePlayer().ring_level, state.Opponent().ring_level);
    }
}

bool GameEngine::RunQueuedExtraCombats(GameState& state, bool after_second_main)
{
    while (state.pending_extra_combats > 0)
    {
        --state.pending_extra_combats;
        CombatPhase(state, /*additional=*/true,after_second_main);
        if (CheckWinCondition(state)) { state.pending_extra_combats = 0; return true; }
    }
    return false;
}

void GameEngine::CombatPhase(GameState& state, bool additional, bool after_second_main)
{
    ErasePhaseManaSources(state);      // Shrine Mana leaves with main 1, before the markers count the board (lockstep)
    state.StampCombatEntryMarkers();   // before the first combat can change either resource count
    // Mana empties when leaving the pre-combat main phase (CR 500.4): drop any reserve
    // floated this main phase. Mirrors TurnSolver::SimulateCombat (lockstep). Off
    // (MTG_NO_FLOAT_LEFTOVER) -> no-op; byte-identical for non-floating decks regardless.
    // KEEP MANA: the pre-combat green bank fold (c) runs BEFORE that boundary, for the regular combat only
    // (lockstep twin in TurnSolver's CombatPreDeclare). A no-op without an Omnath-pump creature + green retainer.
    if (!additional) { PerformPreCombatGreenBank(state, m_logger); }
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
    FireBeginCombatAttach(state, state.active_player_index, /*live=*/true);
    FireXenagosCombat(state, state.active_player_index);

    state.step = Step::DeclareAttackers;
    std::vector<Permanent*> declared = m_ai.DeclareAttackers(state);
    ResolveStack(state);

    if (m_logger) { m_logger->StartPhase(state.turn_number, "COMBAT", state.in_extra_turn ? state.extra_turns_taken : 0); }

    if (!state.HasOwnedStackRules()) { state.step = Step::CombatDamage; }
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
    const auto position = !additional ? CombatContinuationPosition::Regular
        : after_second_main ? CombatContinuationPosition::AfterSecondMainExtra
                            : CombatContinuationPosition::BeforeRegularExtra;
    std::optional<DeclaredAttackTriggers> captured;
    if (state.HasOwnedStackRules())
    {
        const auto declarations = m_ai.DecideAttackDefenders(state,atk_idx,position);
        captured = CaptureDeclaredAttackTriggers(state,state.active_player_index,atk_idx,declarations);
        if (!captured) { throw std::logic_error("invalid combat defender declaration"); }
    }
    // Moraug's "for each time it has attacked this turn": the DECLARED attackers (before any token joins).
    // Tap declaration is a rule action, before any attack-trigger response.
    const auto declaration_entries = captured
        ? DeclaredAttackTriggerEntries(state,state.active_player_index,*captured)
        : std::optional<std::vector<StackEntry>>{};
    if (captured && !declaration_entries) { throw std::logic_error("invalid captured attack triggers"); }
    if (state.HasOwnedStackRules())
    {
        const bool marked = declaration_entries && !declaration_entries->empty()
            ? OpenDeclaredAttackPriority(state,state.active_player_index,atk_idx,*captured)
            : MarkDeclaredAttackersForPriority(state,state.active_player_index,atk_idx);
        if (!marked) { throw std::logic_error("invalid current-combat membership"); }
    }
    NoteAttacksDeclared(state, state.active_player_index, atk_idx);
    if (state.HasOwnedStackRules() && (SelfHasLost(state) || OpponentHasLost(state)))
    {
        state.declared_attack_priority_numbers.clear(); state.waiting_declared_attack_triggers.clear();
        ClearDeclaredAttackMembership(state); return;
    }
    if (captured)
    {
        const auto entries = DeclaredAttackTriggerEntries(state,state.active_player_index,*captured);
        if (!entries) { throw std::logic_error("invalid captured attack triggers"); }
        if (!entries->empty())
        {
            for (;;)
            {
                const auto control = g_play_upkeep_response_chooser || HumanPlayActive()
                    ? UpkeepResponseScript::Control::Explicit : UpkeepResponseScript::Control::PaymentOwned;
                // The provider-default branch below reads only its pick (first_only when it takes menu[0]).
                const bool first_only = !g_play_upkeep_response_chooser && !HumanPlayActive()
                    && !m_ai.SearchDepthActive() && ResolveProvider(state).DefaultUpkeepResponseTakesFirst();
                auto menu = CollectUpkeepResponses(state,control,first_only);
                if (menu.empty()) { throw std::logic_error("empty declaration priority menu"); }
                // A human sees only the entries the real step can announce (HumanPriorityOffer; human play only).
                // The survivors keep their menu_rank, so ApplyUpkeepResponsePrefix below still validates them.
                if (g_play_upkeep_response_chooser) { menu = HumanPriorityOffer(state,std::move(menu),control); }
                UpkeepResponseChoice selected;
                if (g_play_upkeep_response_chooser)
                {
                    const int rank = (*g_play_upkeep_response_chooser)(state,menu);
                    if (rank < 0 || static_cast<std::size_t>(rank) >= menu.size())
                    { throw std::logic_error("invalid declaration priority choice"); }
                    selected = menu[static_cast<std::size_t>(rank)];
                }
                else if (!HumanPlayActive() && !m_ai.SearchDepthActive())
                {
                    const int rank = ResolveProvider(state).DefaultUpkeepResponse(state,menu);
                    if (rank < 0 || static_cast<std::size_t>(rank) >= menu.size())
                    { throw std::logic_error("invalid declaration priority policy"); }
                    selected = menu[static_cast<std::size_t>(rank)];
                }
                else if (!m_ai.DecideDeclaredAttackResponse(state,position,selected))
                {
                    if (gamework::Abandoned()) { return; }
                    throw std::logic_error("no complete declaration priority response");
                }
                UpkeepResponseScript one{{selected}};
                one.control = control;
                const auto result = ApplyUpkeepResponsePrefix(state,*this,one);
                if (result == UpkeepResponseResult::Invalid)
                { throw std::logic_error("stale declaration priority response"); }
                if (result == UpkeepResponseResult::Complete) { break; }
            }
            atk_idx = CloseDeclaredAttackPriority(state,state.active_player_index);
            captured->clear(); // their independent owned entries already resolved
            if (SelfHasLost(state) || OpponentHasLost(state))
            { ClearDeclaredAttackMembership(state); return; }
        }
    }

    // Beastmaster Ascension's quest counters: one trigger per DECLARED attacker, resolving in the
    // declare-attackers step so the +5/+5 applies to this same combat. Fired BEFORE the Adeline
    // token block below, because tokens PUT onto the battlefield attacking were never declared
    // (CR 508.4) and must not trigger it. Mirrors TurnSolver::SimulateCombat (lockstep). Gated inert.
    ApplyAttackQuestCounters(state, state.active_player_index, atk_idx);
    ApplyAttackHoneCounters(state, state.active_player_index, atk_idx);

    // Inferno Titan's attack half ("whenever this creature enters or attacks, it deals 3 damage"):
    // 3 to the opponent's face per attacking copy. Fired HERE, before the Adeline token block, for
    // the same CR 508.4 reason the quest counters above are -- a token PUT onto the battlefield
    // attacking was never declared and must not trigger it. Mirrors TurnSolver::SimulateCombat.
    ApplyAttackTriggerDamage(state, state.active_player_index, atk_idx);

    // Tectonic Giant's modal attack trigger ("choose one -- 3 damage to each opponent; or exile
    // the top two and play one"). Same CR 508.4 position as the two calls above. The MODE is the
    // searched Plan::tectonic_mode_choice pin. Mirrors TurnSolver::SimulateCombat.
    ApplyAttackModalTriggers(state, state.active_player_index, atk_idx);
    // Elder Gargaroth's "choose one" attack trigger (token / life / draw): same CR 508.4 point, the searched
    // GameState::scripted_attack_choose_mode pin. Mirrors TurnSolver's SimulateOneCombat (lockstep, ONE shared
    // helper). Deck-gated inert.
    ApplyAttackChooseOneTriggers(state, state.active_player_index, atk_idx);

    // Primeval Titan's attack trigger ("whenever this creature enters or attacks, you may search
    // your library for up to two land cards, put them onto the battlefield tapped"): same CR 508.4
    // position (declared attackers only), BEFORE anything reads power, so the fetched lands'
    // landfall payloads pump attacking Plants this combat. Pick = the searched
    // Plan::attack_land_search_choice pin. Repairs atk_idx (a fetched Karoo's bounce erases a slot).
    // Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared helper). Param-gated inert.
    m_ai.DecideAttackLand(state, atk_idx, additional,position,captured ? &*captured : nullptr);
    FireAttackLandSearch(state, state.active_player_index, atk_idx);
    // ...then the IN-COMBAT Khalni Heart Expedition crack: an Expedition the trigger's landfalls
    // filled can be activated before damage (it has no timing restriction), so its two lands' landfall
    // reaches the attacking Plants too. Searched (Plan::combat_crack_choice); the human is asked.
    FireCombatLandSearchCracks(state, state.active_player_index, atk_idx);

    int declared_n = static_cast<int>(atk_idx.size());   // CR 508.4: before tokens join (Ilharg's put may shrink it)
    const int exalted_at_declare = ExaltedAtDeclare(state, state.active_player_index, declared_n);   // CR 506.5
    NotePlayCombatDeclared(state, atk_idx);   // display-only hint (PlayCombatDisplay): never read by play
    // Mavren Fein, Dusk Apostle: "whenever one or more nontoken Vampires you control attack, create a
    // 1/1 white Vampire token with lifelink" -- once per combat, over the DECLARED attackers, BEFORE the
    // Adeline block so its untapped, non-attacking token is never appended to atk_idx. Mirrors
    // TurnSolver::SimulateCombat (lockstep, ONE shared helper). Param-gated inert.
    FireAttackOneOrMoreTokens(state, state.active_player_index, atk_idx);
    FireMilitiaPrideTokens(state, state.active_player_index, atk_idx);
    // Ilharg, the Raze-Boar's attack put (Boars I5a): after the declared count, before anything reads power, so a
    // put End-Raze's ETB pump lands before damage. Mirrors SimulateOneCombatAfterTitan (lockstep, ONE shared
    // helper). Param-gated inert (one scan of the declared attackers).
    FireAttackPutFromHand(state, state.active_player_index, atk_idx, declared_n);
    // Thunderkin Awakener: each DECLARED copy returns a graveyard card tapped and attacking (searched pick,
    // GameState::scripted_attack_reanimate; repairs atk_idx). Mirrors TurnSolver's SimulateOneCombatAfterTitan
    // (lockstep, ONE shared helper). Deck-gated inert.
    FireAttackReanimate(state, state.active_player_index, atk_idx, /*live=*/true);
    // Attack triggers that create tapped-and-attacking tokens (Adeline). Fire only when at
    // least one creature is attacking; the new tokens deal damage this combat too.
    // Geist of Saint Traft's Angel: "exile that token at end of combat" -- the numbers collected here are
    // exiled at Step::EndCombat below (ExileEndOfCombatTokens; rollout twin SimulateOneCombatAfterTitan).
    std::vector<int> eoc_exile_nums;
    if (!atk_idx.empty())
    {
        // atk_idx is passed, not omitted: a creature-scoped token trigger (Hero of Bladehold's
        // "whenever THIS CREATURE attacks") must fire only when its own source is in that list.
        int tok_start = FireAttackCreateTokens(state, state.active_player_index, &atk_idx, declared_n, &eoc_exile_nums);
        for (int i = tok_start; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            atk_idx.push_back(i);
        }
    }

    // Kalonian Hydra: each DECLARED copy doubles the +1/+1 counters on every creature we control, after
    // every counter-putting attack trigger above (CR 603.3b, doubling-last dominant) and before anything
    // reads power. Mirrors SimulateOneCombatAfterTitan (lockstep, ONE shared helper). Param-gated inert.
    ApplyAttackDoubleTeamCounters(state, state.active_player_index, atk_idx, declared_n);

    // Goblins attack-trigger self-pumps (Piledriver +2/+0 per other attacking Goblin; Muxus +1/+1
    // per other Goblin you control): applied at declare-attackers BEFORE the damage loop reads power,
    // as until-end-of-turn temp bonuses. Mirrors TurnSolver::SimulateCombat (lockstep). Gated inert.
    ApplyAttackSelfPumps(state, state.active_player_index, atk_idx, declared_n);

    // Battle cry (Accorder Paladin, Hero of Bladehold): each OTHER attacking creature gets +1/+0
    // per attacking battle-cry source. AFTER the token block above, so Hero's own Soldiers and
    // Adeline's Human are pumped too (CR 603.3b -- the player orders simultaneous attack triggers,
    // and tokens-first is strictly dominant here). Mirrors TurnSolver::SimulateCombat. Gated inert.
    ApplyBattleCry(state, state.active_player_index, atk_idx, declared_n);
    // Annihilator (Emrakul, Ulamog the Infinite Gyre): the defending player sacrifices N permanents.
    // Mirrors TurnSolver::SimulateCombat (lockstep, ONE shared helper). Deck-gated inert.
    if (captured)
    {
        ApplyAnnihilatorToDeclaredHeads(state,state.active_player_index,atk_idx,*captured);
        ApplyDeclaredAttackExileDefenderTop(state,state.active_player_index,*captured);
    }
    else
    {
        ApplyAnnihilator(state, state.active_player_index, atk_idx, declared_n);
        ApplyAttackExileDefenderTop(state, state.active_player_index, atk_idx, declared_n);
    }

    // Two-Headed Hellkite attack-trigger draw (attack_draw_cards): drawn at declare-attackers,
    // so the cards are in hand for the post-combat main. Mirrors TurnSolver::SimulateCombat.
    ApplyAttackDrawTriggers(state, state.active_player_index, atk_idx, declared_n);
    ApplyGoblinGuideAttackTriggers(state, state.active_player_index, atk_idx, declared_n);

    // Jorn, God of Winter (attack_untap_snow_permanents): did it attack? The untap itself is applied
    // AFTER ResolveCombatDamage, which is where attackers get tapped -- see AttackUntapSnowFires.
    // Mirrors TurnSolver::SimulateCombat (same two shared helpers, same two points).
    const bool jorn_untap = AttackUntapSnowFires(state, state.active_player_index, atk_idx, declared_n);
    // Raggadragga (attack_untap_mana_ability_attackers, Boars I3b): the DECLARED attackers with a mana ability (the
    // first declared_n slots), by m_number; untapped right after ResolveCombatDamage, beside Jorn's untap.
    const std::vector<int> ragga_untap = AttackUntapManaAttackers(state, state.active_player_index, atk_idx, declared_n);

    // Blossoming Bogbeast: gain 2, then team +X/+X (X = life gained this turn). AFTER the token
    // block above so tokens put onto the battlefield attacking receive the pump (CR 603.3b lets the
    // controller order simultaneous attack triggers, and tokens-first is strictly dominant against
    // an opponent that never blocks -- the ApplyBattleCry precedent), and BEFORE the damage loop
    // reads power, so the counters the gain triggers grow this very swing. Mirrors
    // TurnSolver::SimulateCombat (lockstep -- ONE shared helper). Gated inert.
    ApplyAttackLifegainTeamPump(state, state.active_player_index, atk_idx, declared_n);
    // Harbin, Vanguard Aviator: "whenever you attack with five or more Soldiers" -- counted over the
    // DECLARED attackers (declared_n, captured before the token block), pump applied after it.
    // Mirrors TurnSolver::SimulateCombat (lockstep -- ONE shared helper). Gated inert.
    ApplyAttackThresholdTeamPump(state, state.active_player_index, atk_idx, declared_n);

    // Bruna, Light of Alabaster's attack trigger (gather Auras from the battlefield / put Aura cards
    // from hand and graveyard onto her), then Arcanum Wings' IN-COMBAT aura swap window -- both
    // AFTER the attack pumps above and BEFORE anything reads power, so the Auras swing THIS combat;
    // the swap after the gather, so every attack trigger has resolved (the swap window opens once
    // they have). BEFORE Firebreathe so a greedy leftover-mana sink can never eat the swap's mana.
    // Mirrors TurnSolver::SimulateCombat (lockstep; ONE shared helper each). Both inert unless a
    // Bruna / an Aura-swap pin is present.
    FireAttackGatherAuras(state, state.active_player_index, atk_idx, declared_n);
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
    FireAttackAttachEquipment(state, state.active_player_index, atk_idx, /*live=*/true, &declared_n);

    // Armored Skyhunter attack-trigger dig-and-attach: fired AFTER attack pumps/draws and BEFORE
    // the damage loop reads power, so a put-and-attached Colossus Hammer swings this combat.
    // Mirrors TurnSolver::SimulateCombat (lockstep). Param-gated inert for every other deck.
    FireAttackDigAttach(state, state.active_player_index, atk_idx, declared_n);

    // Adaptive Omnitool's attack dig-to-HAND. Same two-world lockstep contract, immediately after
    // its dig-and-attach sibling so the trigger order is one place in both worlds. Ordering against
    // the Skyhunter put is unobservable here (this one only moves a card to hand, which cannot
    // change what the put may legally attach to), but keeping them adjacent is what makes that
    // checkable. Param-gated inert for every other deck.
    FireAttackEquipDigHand(state, state.active_player_index, atk_idx, declared_n);

    // Surtland Flinger's attack-trigger fling: sacrifice another creature, deal its power (doubled
    // for a Giant) to the opponent's face. AFTER the pumps so the victim's power is read buffed,
    // BEFORE ResolveCombatDamage so a sacrificed attacker deals no combat damage. Mutates atk_idx
    // (the sacrifice shifts battlefield indices) -- see the contract note on the function.
    { const std::vector<int> decl_nums = DeclaredNumbers(state, atk_idx, declared_n);
      FireAttackSacFling(state, state.active_player_index, atk_idx, declared_n);
      declared_n = RecountDeclared(state, atk_idx, decl_nums); }

    // Captured HERE, after every declare-attackers trigger has resolved, so the combat-damage
    // event's "(before->after)" range reports COMBAT DAMAGE ONLY. It used to be captured before
    // FireAttackSacFling, which made a 4-power attacker's log line read as a 16-point life swing
    // on a turn the Flinger also flung (life totals were always correct; only the annotation
    // paired the wrong two numbers). Flagged by several Stage-5d sweep agents, 2026-09-22.
    const int opp_life_before = opp.life;                  // play-viewer event: "(before->after)"

    // Damage, attack triggers, Utvara tokens and the Goblin Lackey cheat are shared with the
    // rollout (ResolveCombatDamage, Combat.cpp) so the two can never disagree on what an attack
    // does. Only the real game collects the per-attacker descriptions for the play viewer.
    if (state.HasOwnedStackRules()) { state.step = Step::CombatDamage; }
    const CombatDamageResult combat =
        ResolveCombatDamage(state, atk_idx, exalted_bonus, /*collect_descs=*/g_play_event_sink != nullptr, declared_n);
    // Walking Ballista's post-combat-damage lethal finish (shared; rollout twin: SimulateOneCombat). Runs
    // AFTER the damage and its lifelink gains, BEFORE the history line below reads total_combat_dmg.
    CounterPingFinish(state, state.active_player_index);
    if (jorn_untap) { UntapSnowPermanents(state, state.active_player_index); }   // Jorn, see above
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

    if (state.HasOwnedStackRules()) { ClearDeclaredAttackMembership(state); }
    state.step = Step::EndCombat;
    // "Exile that token at end of combat" (Geist of Saint Traft; CR 511.2). Lockstep twin in
    // TurnSolver's SimulateOneCombatAfterTitan. Empty for every deck without such a source.
    ResolveRingEndCombatSacrifices(state);
    if (!eoc_exile_nums.empty()) { ExileEndOfCombatTokens(state, eoc_exile_nums); }
    ResolveStack(state);

    if (m_logger)
    {
        std::vector<GameLogger::PermSnapshot> bf, obf;
        std::vector<int> hand, gy, staged;
        CollectBoardState(state, bf, hand, obf, gy, staged);
        m_logger->CommitPhase(state.ActivePlayer().life, opp.life, bf, hand, obf, gy, staged, PhaseLibraryTop(state), state.ActivePlayer().ring_level, state.Opponent().ring_level);
    }
}

// THE END STEP IN THE SAVED LOG (Flicker item 12c, USER 2026-12-20). Every beginning-of-end-step action -- the end-step
// blinks and Venser's returns, a delayed sacrifice / return, a token, Manabond, Abiding Grace, a Reclamation untap, the
// draws they cause -- is recorded in an "END" phase entry with the board after the step. The entry is LOG-ONLY
// (GameLogger::StartLogOnlyPhase): nothing folds into the play digest, so every fingerprint and GT digest is unchanged,
// and it is written only when the step did something. The actions are the step's play events (EmitPlayEvent ->
// g_play_event_log_mirror: ABILITY, card 0, the event text) and its DRAW lines, in order. A saved-log game without the
// viewer gets a local event sink for the step's duration (narration only: the sink is never read by a decision; the
// viewer plays the same game with its own sink installed throughout).
void GameEngine::EndStep(GameState& state)
{
    if (m_logger == nullptr || m_logger->DigestOnly() || m_logger->InPhase()) { EndStepBody(state); return; }
    m_logger->StartLogOnlyPhase(state.turn_number, "END", state.in_extra_turn ? state.extra_turns_taken : 0);
    std::vector<PlayEvent> local_events;
    std::vector<PlayEvent>* const outer_sink = g_play_event_sink;
    GameLogger* const outer_mirror = g_play_event_log_mirror;
    if (outer_sink == nullptr) { g_play_event_sink = &local_events; }
    g_play_event_log_mirror = m_logger;
    const int ap_idx = state.active_player_index;
    std::vector<int> lib_before, hand_before;
    {
        // CONST and NON-RECORDING (RawAt): the numbers only label log lines and never reach a decision, so the
        // read must not unseal the library nor mark it whole-read for the index carry (an iteration would, and only
        // in logged games).
        const Player& ap = state.players[ap_idx];
        for (std::size_t i = 0; i < ap.library.size(); ++i) { lib_before.push_back(ap.library.RawAt(i).m_number); }
        for (const Card& c : ap.hand) { hand_before.push_back(c.m_number); }
    }
    EndStepBody(state);
    g_play_event_sink = outer_sink;
    g_play_event_log_mirror = outer_mirror;
    // The step's DRAWS (a blinked Wall's enter draw, ...): every card that went library -> hand, after the step's
    // events (log only; a card a LogDraw line already recorded is not repeated).
    for (const Card& c : static_cast<const Player&>(state.players[ap_idx]).hand)
    {
        if (std::find(hand_before.begin(), hand_before.end(), c.m_number) != hand_before.end()) { continue; }
        if (std::find(lib_before.begin(), lib_before.end(), c.m_number) == lib_before.end()) { continue; }
        m_logger->LogDrawLine(c.m_number, c.m_name.str());
    }
    if (!m_logger->PhaseHasActions()) { m_logger->DropPhase(); return; }
    std::vector<GameLogger::PermSnapshot> bf, obf;
    std::vector<int> hand, gy, staged;
    CollectBoardState(state, bf, hand, obf, gy, staged);
    m_logger->CommitPhase(state.ActivePlayer().life, state.Opponent().life, bf, hand, obf, gy, staged,
                          PhaseLibraryTop(state));
}

void GameEngine::EndStepBody(GameState& state)
{
    // The end-of-turn loyalty fold (Shades' Liliana +1, a provider dominance fold): the last act of the last main phase,
    // so BEFORE the mana boundary. Lockstep twin at the top of TurnSolver::SimulateEndAndStartNextTurn. No-op for every
    // deck whose provider has no such fold.
    PerformEndOfTurnLoyaltyFold(state);
    PerformEndOfTurnFetchCrack(state);   // Panglacial Wurm's within-turn fetch hold ends here (lockstep twin likewise)
    CrossManaBoundary(state, state.active_player_index);
    state.phase = Phase::Ending;
    state.step  = Step::End;
    // Abiding Grace's legal targets are fixed as its trigger goes on the stack -- the beginning of
    // this step, before any other beginning-of-step effect below resolves (CR 603.3d). Lockstep twin
    // at the top of TurnSolver::SimulateEndAndStartNextTurn; empty for every deck without the card.
    const std::vector<int> grace_snapshot = SnapshotEndStepGraceTargets(state);
    // Krovikan Horror's intervening-if ("in your graveyard with a creature card directly above it"), checked as the step
    // begins (CR 603.4). Lockstep twin at the top of the rollout's end step; empty unless the deck reads graveyard order.
    const std::vector<int> horror_snapshot = SnapshotEndStepHorrorReturns(state, state.active_player_index);
    // The end-step blinkers' triggers and legal targets (Teleportation Circle / Soulherder / Thassa; CR 603.3d),
    // fixed at the same moment. Lockstep twin at the top of TurnSolver::SimulateEndAndStartNextTurn; empty for every
    // deck without one.
    const EndStepBlinkSnapshot blink_snapshot = SnapshotEndStepBlinks(state);
    // Reaper from the Abyss's intervening if ("if a creature died this turn") is checked as the step
    // begins, with its trigger (CR 603.4) -- snapshotted here, before any beginning-of-step effect below.
    // Lockstep twin at the top of TurnSolver::SimulateEndAndStartNextTurn; 0 for every deck without it.
    const int morbid_triggers = SnapshotEndStepMorbidTriggers(state);
    // The other intervening-if triggers (Ocelot Pride's family, Pyrohemia) exist only if their condition holds NOW, as
    // the step begins (CR 603.4); each is checked again as it resolves. Lockstep twin at the top of
    // TurnSolver::SimulateEndAndStartNextTurn; the human end step collects from it too.
    const EndStepIfSnapshot if_snapshot = SnapshotEndStepIfTriggers(state);
    // Zhur-Taa Druid's free end-step ping (a sound dominance fold; lockstep twin at the same position in
    // TurnSolver::SimulateEndAndStartNextTurn). A lethal one is a win THIS turn: PlayOutFrom reads
    // CheckWinCondition right after RunTurn, before the counter advances. No-op without a ping dork.
    PingDorkEndSweep(state, state.active_player_index);
    // A HUMAN (viewer / claude-play) puts every beginning-of-end-step trigger they control on the stack with its
    // targets and modes, ORDERS them (CR 603.3b) and resolves them with the intervening-if and target re-checks
    // (EndStepHuman.h). The fixed sequence below is the AI's order of that prompt; the search never takes this branch
    // (g_play_flicker_chooser is null in every search scope), so autonomous play is unchanged.
    if (EndStepHumanOrders())
    {
        PerformEndStepHuman(state, grace_snapshot, blink_snapshot, morbid_triggers, if_snapshot, m_logger);
        LegendRuleSbaCheckpoint(state);
        ResolveStack(state);
        return;
    }
    // Our coin trigger can resolve before our delayed sacrifice/exile triggers.
    // That order preserves a marked Bronze-Blooded put through Athreos's return.
    PerformAthreosCoinEndStep(state, state.active_player_index);
    // "Exile those tokens at the beginning of the next end step" (Twinflame token copies,
    // Permanent::exile_at_end). Swept battlefield -> exile here, BEFORE cleanup (CR 512/514
    // order). Lockstep with the top of TurnSolver::SimulateEndAndStartNextTurn; no-op for every
    // deck that never sets the flag.
    for (int i = static_cast<int>(state.battlefield.size()) - 1; i >= 0; --i)
    {
        if (state.battlefield[i].exile_at_end) { ExileEndStepTokenAt(state, i); }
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
    // "At the beginning of your end step, if you gained life this turn, create a 1/1 white Cat"
    // (Ocelot Pride). Lockstep twin at the top of TurnSolver::SimulateEndAndStartNextTurn; after
    // the exile sweep above, which is the other beginning-of-end-step effect. Param-gated ->
    // no-op for every deck without such a card.
    PerformEndStepLifegainTokens(state, if_snapshot);
    PerformEndStepWalkerZombies(state);   // Oath of Liliana (lockstep twin of the other world's call)
    // Pyrohemia's "if no creatures are on the battlefield, sacrifice this" (lockstep twin in
    // TurnSolver::SimulateEndAndStartNextTurn): the trigger exists only if no creature was on the battlefield as the
    // step BEGAN (`if_snapshot`), and is checked again here, on resolution. After the token trigger: a token it makes
    // is a creature on the battlefield by the time this resolves (both are beginning-of-end-step triggers we control;
    // making the token first is the order that keeps the enchantment).
    PerformEndStepNoCreatureSacrifice(state, if_snapshot);
    // The end-step blinks (searched Plan::endstep_blink_choice, consumed here; ONE shared resolver). After the
    // intervening-if checks above, before Manabond / Grace. Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn,
    // same position. Deck-gated no-op elsewhere.
    {
        static const bool exec_log = EnvOn("MTG_FLICKER_EXEC_LOG");   // diagnostic only (SpellEffects.h)
        t_flicker_exec_log = exec_log && !t_in_bottom_trial;
        PerformEndStepBlinks(state, blink_snapshot);
        t_flicker_exec_log = false;
    }
    // Abiding Grace's "choose one" (gain 1 / return an MV-1 creature card), the searched
    // Plan::grace_choice pin. Last: the intervening-ifs above (Ocelot's "if you gained life this
    // turn", Pyrohemia's "if no creatures") were snapshotted as the step began (CR 603.4, `if_snapshot`), so
    // neither may see this trigger's gain or body. Lockstep twin in TurnSolver::SimulateEndAndStartNextTurn.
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
    // Krovikan Horror's return at OUR end step (the searched may; lockstep twin in the rollout, same position).
    PerformEndStepHorrorReturns(state, state.active_player_index, horror_snapshot, /*our_end_step=*/true);
    // KEEP MANA: Wilderness Reclamation -- once per copy, the bank fold then "untap all lands you control"; last
    // among our beginning-of-end-step triggers (we order them, CR 603.3b). Lockstep twin at the same position in
    // TurnSolver::SimulateEndAndStartNextTurn. A no-op without a Reclamation.
    PerformEndStepUntapAndBank(state, m_logger);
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
    if (state.triad_rules_observable) { state.phase = Phase::Ending; }
    Player& ap = state.ActivePlayer();
    for (;;)
    {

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
        {
            // The discard to hand size is ONE simultaneous event: a graveyard-shuffle trigger it fires (Emrakul)
            // resolves after the whole discard (GyShuffleBatch; lockstep with SimulateEndAndStartNextTurn).
            GyArrangeByProvider _gy_arrange;   // Krovikan Horror: the cleanup's graveyard order is the provider's (doctrine)
            GyShuffleBatch _gyb(state);
            while (!unlimited_hand && ap.hand.size() > 7)
            {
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
        }
        if (m_logger && m_logger->InPhase())
        {
            std::vector<GameLogger::PermSnapshot> bf, obf;
            std::vector<int> hand, gy, staged;
            CollectBoardState(state, bf, hand, obf, gy, staged);
            m_logger->CommitPhase(ap.life, state.Opponent().life, bf, hand, obf, gy, staged, PhaseLibraryTop(state), state.ActivePlayer().ring_level, state.Opponent().ring_level);
        }

        // Remove all damage marks, "until end of turn" boosts, and animation effects (CR 514.2).
        delayeddeath::Expire(state);
        for (Permanent& p : state.battlefield)
        {
            p.damage                = 0;
            p.temp_power_bonus      = 0;
            p.temp_tough_bonus      = 0;
            p.temp_base_set         = false;   // Allosaurus Shepherd's until-EOT base P/T set expires with them
            p.temp_haste            = false;   // "gains haste until end of turn" (Expedite) expires
            p.temp_lifelink         = false;   // Heliod's "gains lifelink until end of turn" expires
            p.temp_double_strike    = false;   // Valiant Knight's team "gain double strike until EOT"
            p.temp_vigilance        = false;   // End-Raze Forerunners' team "gain vigilance until EOT"
            p.temp_attack_despite_defender = false;   // Assault Formation's "can attack as though no defender"
            p.temp_lost_defender = false;   // Grozoth's {4} self-unlock (lockstep w/ the rollout cleanup)
            p.temp_indestructible   = false;
            if (p.islandize_target == p.card.m_number) { p.islandize_target = 0; }
            p.is_animated           = false;
            p.animated_printed_types = false;   // qualifies the animation, so it expires with it
        }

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

    if (!state.triad_rules_observable) { break; }
    CheckPriorityStateBasedActions(state);
    if (SelfHasLost(state) || OpponentHasLost(state)) { return; }
    // This packet covers queued cleanup triggers. A checkpoint which performs
    // SBAs without queuing a trigger still needs a separate activity receipt.
    if (state.stack.empty()) { break; }
    while (!RunUpkeepResponses(state, *this, !m_ai.SearchDepthActive() && !HumanPlayActive(), true))
    {
        if (!m_ai.DecideCleanupResponses(state))
        {
            // The per-game meter already owns the void-result contract. A hard
            // cut in that meter must not become an uncovered-choice error or
            // let this unfinished cleanup advance to the opponent's turn.
            if (gamework::Abandoned()) { return; }
            throw std::runtime_error("cleanup response search produced no complete legal sequence");
        }
    }
    if (SelfHasLost(state) || OpponentHasLost(state)) { return; }
    // CR 514.3a: empty-stack all-pass starts another complete cleanup step.
    // The next iteration recomputes hand limits and sheds any newly drawn cards.
    CrossManaBoundary(state, state.active_player_index);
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

void GameEngine::ResolveStack(GameState& state, std::size_t floor, bool single_object, bool priority_window)
{
    while (state.stack.size() > floor)
    {
        if (SelfHasLostUnderModel(state) || OpponentHasLost(state)) { return; }
        if (priority_window && UpkeepMiracleChoicePending(state)) { return; }
        // Leave a newly queued main-phase shuffle for the owned priority host.
        // A Pass inside that host explicitly authorizes one object's resolution.
        if (!priority_window && NativeGraveyardPriorityPending(state)
            && state.stack.back().type == StackEntry::EntryType::Triggered
            && state.stack.back().trigger_kind == StackEntry::TriggerKind::GraveyardShuffle) { return; }
        StackEntry entry = state.stack.back();
        state.stack.pop_back();
        auto def = CardDatabase::Instance().LookupCached(entry.source);
        // The Ring grants the ability to the bearer, including tokens whose
        // printed name has no database entry. Resolution uses the event receipt.
        if (!def && entry.type == StackEntry::EntryType::Triggered
            && entry.trigger_kind == StackEntry::TriggerKind::RingAttackLoot)
        {
            static const CardDefinition ring_loot = [] { CardDefinition d; d.params.draw=1; return d; }();
            def = &ring_loot;
        }
        if (!def) { if (single_object) { return; } continue; }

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
                              || def->params.etb_dig_count > 0
                              || def->params.etb_self_draw > 0   // Ice-Fang / Astrolabe ETB draw
                              || TurnSolver::EquipmentEtbDrawFires(state, *def));
        std::vector<int> hand_before_nums;
        if (m_logger && is_draw_spell)
        {
            for (const Card& c : state.ActivePlayer().hand)
            { hand_before_nums.push_back(c.m_number); }
        }

        EffectHandler::Resolve(state, entry, *def);

        if (m_logger && is_draw_spell)
        {
            for (const Card& c : state.ActivePlayer().hand)
            {
                bool was_there = std::find(hand_before_nums.begin(), hand_before_nums.end(),
                                           c.m_number) != hand_before_nums.end();
                if (!was_there) { m_logger->LogDraw(c.m_number, c.m_name); }
            }
            m_logger->FlushPutBack(hand_before_nums);   // Brainstorm's drawn-and-put-back cards + the put-back (log only)
        }

        // A miracle offer belongs to this draw's resolution window. Resolve it
        // before the next stack object or turn action can see the new hand.
        // A priority host must offer the miracle as a separate response. The
        // legacy helper drains a fresh GameEngine stack and would resolve lower
        // pending objects; retain its owned pending card for that next offer.
        if (!priority_window) { ResolvePendingMiracle(state, m_logger); }
        CheckStateBasedActions(state);
        // CR 704.5j after EVERY resolution, not only a legendary spell's (EffectHandler::Resolve): a GSZ-put second
        // Surrak, a reanimated copy. Rollout twin: DepletionSbaAtResolution's exit (TurnSolver.cpp).
        LegendRuleSbaCheckpoint(state);
        if (single_object || (priority_window && UpkeepMiracleChoicePending(state)))
        { return; }
    }
}

void GameEngine::CheckPriorityStateBasedActions(GameState& state)
{
    CheckStateBasedActions(state);
    LegendRuleSbaCheckpoint(state);
    CheckStateBasedActions(state); // a legend-rule death may remove a static bonus
}

void GameEngine::CheckStateBasedActions(GameState& state)
{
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
                              int owner; DelayedDeathHead death_damage; };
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
                // `EffectiveToughness()` is printed + temp bonus + counters ONLY. Four sources of
                // static toughness are NOT in it: lord anthems (ComputeLordBonus, which also
                // covers self-scaling creatures like Borderland Behemoth), characteristic-defining
                // toughness (DynamicBaseToughness -- Faeburrow Elder's domain, Voice of
                // Resurgence's Elemental), Auras (AuraBonusFor -- Daybreak Coronet), and Equipment
                // (EquipBonusFor -- Grafted Wargear +3/+2).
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
                // ASSUMPTION: the static bonus is never NEGATIVE -- except Curse of Death's Hold's
                // "-1/-1" (CardParams::enchanted_creatures_toughness, 2026-12-24), so a deck that holds one
                // (deck_has_curse_pt) always asks LethalToughness: its 1/1 spawn dies with zero damage
                // marked. Any future -X/-X static MUST open this gate the same way.
                if (p.damage > 0 || tough <= 0 || state.deck_has_curse_pt) { tough = LethalToughness(p, state); }
                // CR 704.5a (toughness 0 -> graveyard) is NOT destruction, so Indestructible does
                // not save it; CR 704.5g (lethal damage) IS, so it does. Keep them separate.
                if (tough <= 0) { destroy = true; }
                if (p.damage >= tough
                    && !p.HasKeyword(Keyword::Indestructible)) { destroy = true; }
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
                                               MinusCountersOn(p), DyingCountersTotal(p), p.owner_index, DeathTriggerDamageLki(p)}); }
                // The OWNER's graveyard (CR 400.3): a stolen creature goes home. Every token and
                // every permanent we did not steal has owner == controller.
                state.players[p.owner_index].graveyard.push_back(RevealedCard(p.card));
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
        for (const DeadCreature& d : died)
        {
            // no-op unless a death-watcher (or persist) is in play
            OnCreatureDies(state, d.controller, d.card, d.was_token, d.minus_counters,
                           nullptr, d.total_counters, d.owner, d.death_damage);
        }
    }
}

bool GameEngine::CheckWinCondition(const GameState& state) const
{
    return OpponentHasLost(state);   // life/poison OR decked -- see GameState.h
}
