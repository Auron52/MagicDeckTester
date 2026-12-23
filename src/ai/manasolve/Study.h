#pragma once

#include "../TurnSolver.h"
#include "../ManaOracle.h"
#include "../PostApplyOracle.h"
#include <cstdint>
#include <optional>

// Default-off coverage probe for the isolated one-payer study. This never supplies
// a payment to the live game. A root-line answer is only a model-coverage datum:
// breakpoint continuations are excluded and no certificate is installed.
namespace manasolve::study
{
void ObserveRoot(const GameState& state, const TurnSolver::Plan& selected, bool pre_combat,
                 const char* source, const char* job, int game_index);
void ObserveBreakpoint(const GameState& state, bool pre_combat, int site, int seen_before,
                       bool class_on, bool eligible, int selected_bp_choice, int recorded_actions,
                       const std::vector<postapply::PayRec>& payments, std::size_t segment_start,
                       const char* source, const char* job, int game_index);
void ObserveOptions(const postapply::PayRec& first_payment, int site, int seen_before,
                    int distinct_results, int replayed, int native_match, int orchard_lag_match,
                    bool unmodeled, const char* source,
                    const char* job, int game_index, std::uint64_t phase_id, int breakpoint,
                    int frontier_max, int frontier_offered, bool frontier_overflow,
                    bool native_option_found);
void ObserveFrontierOption(const postapply::PayRec& first_payment, std::uint64_t phase_id,
                           int breakpoint, int option_index, const manaoracle::PayOption& option,
                           const char* job, int game_index);
// A0 control: one exact recorded bill, without future-flexibility pricing.
// The independent engine replay checks any model certificate on a copy.
std::optional<manaoracle::PayOption> ObserveA0Bill(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// Preliminary priced bare-bill candidate. Scenario prices use visible hand
// and unordered deck composition; this does not yet carry hard line demands.
std::optional<manaoracle::PayOption> ObservePricedBill(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// Same visible-information prices, with the rest of the recorded current line
// imposed as a hard same-window reserve. Still copy-only and default off.
std::optional<manaoracle::PayOption> ObservePricedLine(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// The recorded current cast and ordered remaining casts are one resource-time
// query, so their in-line mana effects can fund later bills.
std::optional<manaoracle::PayOption> ObservePricedSequence(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// The same ordered query, stopped after its first action that opens a replan
// breakpoint. Casts after that point are future intents, not hard current-line bills.
std::optional<manaoracle::PayOption> ObservePricedSegment(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// As segment, but a chosen sideboard Wish target is known across its replan.
std::optional<manaoracle::PayOption> ObservePricedKnownWish(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// Copy-only same-payer variants, ranked by visible one-cast demand and
// residual color capacity after the current hard segment.
std::optional<manaoracle::PayOption> ObservePricedFlex(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index);
// The same flex choice on the prepayment board, before native pays. `post` is
// not read. The caller must isolate the copied solver/replay from real play.
std::optional<manaoracle::PayOption> ChoosePricedFlexBeforePayment(const postapply::PayRec& request);
void ObservePrepaymentPair(const postapply::PayRec& payment, std::uint64_t phase_id,
    int breakpoint, int site, int seen_before, bool before, bool after,
    bool before_replayed, bool after_replayed, bool same_board,
    const char* source, const char* job, int game_index);
void ObservePrepaymentTiming(const std::vector<long long>& micros, std::size_t calls,
    const char* job, int game_index);
struct ContinuationScore
{
    int enumerated = 0, checked = 0, legal = 0, lethal = 0, best_eval = -1, thrown = 0;
    bool error = false;
    long long micros = 0;
};
ContinuationScore ScoreContinuation(GameState board, bool pre_combat, int cap = 64);
void ObserveContinuationPair(const GameState& entry, const char* arm, int site, int seen,
    const ContinuationScore& native, const ContinuationScore& alternative,
    const char* job, int game_index);
void ObservePrefixReplay(const GameState& entry, int real_events, int copied_events,
                         int shape_match, int exact_match, bool replay_ok, bool end_equal, long long micros,
                         const char* source, const char* job, int game_index);
void ObservePrefixStop(const GameState& entry, int copied_events, int real_site, int real_seen,
    int copy_site, int copy_seen, bool real_pre, bool copy_pre, bool first_shape, bool first_board,
    bool replay_ok, long long micros, const char* job, int game_index);
void ObserveDrawScenario(const GameState& entry, std::uint64_t phase_id,
    const char* selected, int count, int library_size, bool same_top,
    int copied_events, bool site_equal, bool pre_equal, bool hand_diff, bool library_diff,
    bool replay_ok, long long micros, const char* job, int game_index);
void ObserveScenarioContinuation(const GameState& entry, std::uint64_t phase_id,
    const char* selected, int count,
    int library_size, const ContinuationScore& score, const char* job, int game_index);
void ObserveScenarioPair(const GameState& entry, std::uint64_t phase_id,
    const char* selected, const char* arm,
    bool replay_ok, bool served, bool payment_equal, bool origin_visible, bool target,
    bool hand_equal, bool library_equal, bool same_draw,
    bool strict, bool same_board, const ContinuationScore& native,
    const ContinuationScore& alternative, const char* job, int game_index);
void ObserveAlternative(const GameState& entry, const char* arm, int site, int seen, int payment_index,
                        bool replay_ok, bool served, bool pre_equal, bool target_reached,
                        bool same_draw, bool same_board, int end_same, int native_win, int alt_win,
                        int native_tail, int alt_tail, int tail_same, long long micros,
                        const char* source, const char* job, int game_index);
void ObserveNcPaymentMismatch(const postapply::PayRec& real, const postapply::PayRec* copy,
    int site, int seen, const char* job, int game_index);
}
