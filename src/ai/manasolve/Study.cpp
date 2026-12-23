#include "Study.h"

#include "Certificate.h"
#include "LineQuery.h"
#include "ResourceSolver.h"
#include "../ManaPayment.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <map>
#include <mutex>
#include <string>

namespace manasolve::study
{
namespace
{
std::mutex g_output_mutex;

std::FILE* Output()
{
    static std::FILE* out = [] {
        const char* path = std::getenv("MTG_MANA_L2_STUDY_OUT");
        if (path == nullptr || *path == '\0') { return stderr; }
        std::FILE* f = std::fopen(path, "a");
        return f != nullptr ? f : stderr;
    }();
    return out;
}

void Write(const GameState& state, const char* source, const char* job, int game_index,
           int root_actions, int nested, int recorded, int steps, const char* verdict,
           int fail_step, const char* fail_card, const char* certificate, const char* empty_certificate,
           long long micros, const char* reason)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(), "[l2-root] job=%s gi=%d seed=%llu turn=%d src=%s root=%d nested=%d recorded=%d steps=%d verdict=%s fail=%d card=%s cert=%s empty_cert=%s us=%lld reason=%s\n",
                 job != nullptr ? job : "-", game_index,
                 static_cast<unsigned long long>(state.game_seed), state.turn_number,
                 source != nullptr ? source : "-", root_actions, nested, recorded, steps,
                 verdict, fail_step, fail_card, certificate, empty_certificate,
                 micros, reason != nullptr ? reason : "-");
    std::fflush(Output());
}
}

void ObserveRoot(const GameState& state, const TurnSolver::Plan& selected, bool pre_combat,
                 const char* source, const char* job, int game_index)
{
    const bool recorded = !selected.breakpoint_actions.empty();
    if (!recorded && selected.bp_choice < 0) { return; }

    int nested = 0;
    for (const Action& a : selected.actions) { nested += !a.breakpoint_casts.empty(); }

    // A's level-1 query describes only the root actions. Removing the
    // continuation pins makes that model question explicit. Its answer is not
    // evidence that the selected full plan pays, or even that this is the exact
    // prefix before the first draw; the later experiment will replay candidates.
    TurnSolver::Plan root = selected;
    root.breakpoint_actions.clear();
    root.bp_choice = -1;
    root.bp_pre.clear();
    root.bp_all = false;
    try
    {
        const auto start = std::chrono::steady_clock::now();
        LineQuery q = LineQueryFromPlan(state, root, pre_combat);
        q.site = "l2-root-coverage";
        SearchBudget budget(100000);
        q.budget = &budget;
        auto solver = MakeResourceSolver();
        const Verdict v = SolveChecked(*solver, q);
        const char* cert = "-";
        const char* empty_cert = "-";
        std::string reason = v.unmodeled_reason;
        if (v.kind == Verdict::Payable)
        {
            const CertCheck check = CheckCertificate(q, v.cert);
            cert = CertResultName(check.result);
            if (!check.ok()) { reason = check.why; }
            // Ask the same checker with the engine's explicit stop-at-first-
            // breakpoint arm. This separates a root payment witness from an
            // unrelated greedy continuation's later payment requests.
            TurnSolver::Plan empty = root;
            empty.bp_choice = TurnSolver::kBpEmptyChoice;
            LineQuery stop = q;
            stop.plan = std::make_shared<const TurnSolver::Plan>(std::move(empty));
            const CertCheck stopped = CheckCertificate(stop, v.cert);
            empty_cert = CertResultName(stopped.result);
        }
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - start).count();
        reason.resize(std::min<std::size_t>(reason.size(), 160));
        for (char& c : reason) { if (c == '\n' || c == '\r' || c == '\t' || c == ' ') { c = '_'; } }
        if (reason.empty()) { reason = "-"; }
        std::string fail_card = "-";
        if (v.fail_step >= 0 && static_cast<std::size_t>(v.fail_step) < q.steps.size())
        {
            fail_card = q.steps[static_cast<std::size_t>(v.fail_step)].action.card_name.str();
            for (char& c : fail_card) { if (c == ' ' || c == '\t') { c = '_'; } }
        }
        Write(state, source, job, game_index, static_cast<int>(root.actions.size()), nested,
              recorded ? 1 : 0, static_cast<int>(q.steps.size()), KindName(v.kind),
              v.fail_step, fail_card.c_str(), cert, empty_cert, us, reason.c_str());
    }
    catch (const std::exception&)
    {
        Write(state, source, job, game_index, static_cast<int>(root.actions.size()), nested,
              recorded ? 1 : 0, -1, "exception", -1, "-", "-", "-", -1, "std");
    }
    catch (...)
    {
        Write(state, source, job, game_index, static_cast<int>(root.actions.size()), nested,
              recorded ? 1 : 0, -1, "exception", -1, "-", "-", "-", -1, "unknown");
    }
}

void ObserveBreakpoint(const GameState& state, bool pre_combat, int site, int seen_before,
                       bool class_on, bool eligible, int selected_bp_choice, int recorded_actions,
                       const std::vector<postapply::PayRec>& payments, std::size_t segment_start,
                       const char* source, const char* job, int game_index)
{
    const int controller = state.active_player_index;
    int lands = 0, open_lands = 0, creatures = 0, open_creatures = 0;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller) { continue; }
        if (p.card.IsLand()) { ++lands; open_lands += !p.tapped; }
        if (p.card.IsCreature()) { ++creatures; open_creatures += !p.tapped; }
    }
    const int float_units = state.floating_mana.Total() + state.floating_creature_mana.Total()
        + state.floating_bigspell_mana.Total();
    const std::size_t from = std::min(segment_start, payments.size());
    const std::size_t segment_pays = payments.size() - from;
    int successful_pays = 0;
    for (std::size_t i = from; i < payments.size(); ++i) { successful_pays += payments[i].ok; }
    auto open_sources = [](const GameState& board)
    {
        int count = 0;
        for (const Permanent& p : board.battlefield)
        {
            if (p.controller_index == board.active_player_index && !p.tapped
                && (p.card.IsLand() || p.card.IsCreature())) { ++count; }
        }
        return count;
    };
    const postapply::PayRec* first = segment_pays ? &payments[from] : nullptr;
    const postapply::PayRec* last = segment_pays ? &payments.back() : nullptr;
    const int first_pre_open = first != nullptr ? open_sources(first->pre) : -1;
    const int last_post_open = last != nullptr ? open_sources(last->post) : -1;
    const std::string first_bill = first != nullptr ? first->cost.ToString() : "-";
    const std::string last_bill = last != nullptr ? last->cost.ToString() : "-";
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-breakpoint] job=%s gi=%d seed=%llu turn=%d src=%s pre=%d site=%d seen=%d class_on=%d eligible=%d choice=%d recorded=%d hand=%zu library=%zu lands=%d open_lands=%d creatures=%d open_creatures=%d float=%d segment_pays=%zu successful_pays=%d first_bill=%s last_bill=%s first_pre_open=%d last_post_open=%d\n",
        job != nullptr ? job : "-", game_index, static_cast<unsigned long long>(state.game_seed),
        state.turn_number, source != nullptr ? source : "-", pre_combat ? 1 : 0, site, seen_before,
        class_on ? 1 : 0, eligible ? 1 : 0, selected_bp_choice, recorded_actions,
        state.ActivePlayer().hand.size(), state.ActivePlayer().library.size(),
        lands, open_lands, creatures, open_creatures, float_units,
        segment_pays, successful_pays, first_bill.c_str(), last_bill.c_str(), first_pre_open, last_post_open);
    std::fflush(Output());
}

void ObserveOptions(const postapply::PayRec& first_payment, int site, int seen_before,
                    int distinct_results, int replayed, int native_match, int orchard_lag_match,
                    bool unmodeled, const char* source,
                    const char* job, int game_index, std::uint64_t phase_id, int breakpoint,
                    int frontier_max, int frontier_offered, bool frontier_overflow,
                    bool native_option_found)
{
    const GameState& board = first_payment.pre;
    int open_lands = 0, open_creatures = 0;
    for (const Permanent& p : board.battlefield)
    {
        if (p.controller_index != board.active_player_index || p.tapped) { continue; }
        open_lands += p.card.IsLand();
        open_creatures += p.card.IsCreature();
    }
    std::string who = first_payment.has_spell ? first_payment.spell.m_name.str()
        : first_payment.has_src ? first_payment.src.m_name.str() : "-";
    for (char& c : who) { if (c == ' ' || c == '\t') { c = '_'; } }
    const std::string bill = first_payment.cost.ToString();
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-options] job=%s gi=%d seed=%llu turn=%d src=%s site=%d seen=%d who=%s bill=%s results=%d replayed=%d native_match=%d orchard_lag_match=%d unmodeled=%d open_lands=%d open_creatures=%d\n",
        job != nullptr ? job : "-", game_index, static_cast<unsigned long long>(board.game_seed),
        board.turn_number, source != nullptr ? source : "-", site, seen_before, who.c_str(),
        bill.empty() ? "-" : bill.c_str(), distinct_results, replayed, native_match, orchard_lag_match,
        unmodeled ? 1 : 0,
        open_lands, open_creatures);
    if (frontier_max > 2)
    {
        std::fprintf(Output(),
            "[l2-frontier] job=%s gi=%d seed=%llu turn=%d phase=%llu bp=%d who=%s bill=%s max=%d returned=%d offered=%d overflow=%d native_found=%d unmodeled=%d\n",
            job != nullptr ? job : "-", game_index,
            static_cast<unsigned long long>(board.game_seed), board.turn_number,
            static_cast<unsigned long long>(phase_id), breakpoint, who.c_str(),
            bill.empty() ? "-" : bill.c_str(), frontier_max, distinct_results,
            frontier_offered, frontier_overflow ? 1 : 0,
            native_option_found ? 1 : 0, unmodeled ? 1 : 0);
    }
    std::fflush(Output());
}

void ObserveFrontierOption(const postapply::PayRec& first_payment, std::uint64_t phase_id,
                           int breakpoint, int option_index, const manaoracle::PayOption& option,
                           const char* job, int game_index)
{
    auto color_name = [](int c) -> char
    {
        static constexpr char names[] = "WUBRGC";
        return c >= 0 && c < 6 ? names[c] : '-';
    };
    std::string taps;
    for (const TurnSolver::PreTap& tap : option.taps)
    {
        if (!taps.empty()) { taps += ','; }
        taps += tap.name + '#' + std::to_string(tap.num);
        taps += ':';
        taps += color_name(tap.color);
        taps += '/';
        taps += color_name(tap.feed_color);
        if (!tap.combo.empty())
        {
            taps += '/';
            for (int c : tap.combo) { taps += color_name(c); }
        }
        if (tap.sac_crack) { taps += "/crack"; }
        if (tap.sac_fodder) { taps += "/fodder"; }
    }
    if (taps.empty()) { taps = "-"; }
    for (char& c : taps) { if (c == ' ' || c == '\t') { c = '_'; } }
    std::string route;
    for (char c : option.creature_route) { route += c ? '1' : '0'; }
    if (route.empty()) { route = "-"; }
    std::string who = first_payment.has_spell ? first_payment.spell.m_name.str()
        : first_payment.has_src ? first_payment.src.m_name.str() : "-";
    for (char& c : who) { if (c == ' ' || c == '\t') { c = '_'; } }
    const ManaPool& stash = option.stash;
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-frontier-option] job=%s gi=%d seed=%llu turn=%d phase=%llu bp=%d opt=%d who=%s bill=%s taps=%s route=%s stash=%d,%d,%d,%d,%d,%d haste=%d\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(first_payment.pre.game_seed),
        first_payment.pre.turn_number, static_cast<unsigned long long>(phase_id),
        breakpoint, option_index, who.c_str(), first_payment.cost.ToString().c_str(),
        taps.c_str(), route.c_str(), stash.white, stash.blue, stash.black,
        stash.red, stash.green, stash.colorless, option.stash_haste);
    std::fflush(Output());
}

std::optional<manaoracle::PayOption> ObserveA0Bill(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{
    const auto start = std::chrono::steady_clock::now();
    const char* verdict = "exception";
    int entries = -1, replayed = 0, native_raw = 0;
    std::string taps = "-";
    std::optional<manaoracle::PayOption> alternative;
    try
    {
        LineQuery q;
        q.board = &payment.pre;
        q.controller = payment.pre.active_player_index;
        q.phase = payment.pre.phase;
        q.pre_combat = q.phase == Phase::PreCombatMain;
        q.order = OrderPolicy::Fixed;
        q.site = "l2-a0-bill";
        SearchBudget budget(100000);
        q.budget = &budget;
        Step step;
        step.kind = StepKind::Cast;
        step.action.kind = Action::Kind::CastFromHand;
        step.action.is_noncreature = !payment.for_creature;
        step.pins.cost = payment.cost;
        q.steps.push_back(std::move(step));
        auto solver = MakeResourceSolver();
        const Verdict v = SolveChecked(*solver, q);
        verdict = KindName(v.kind);
        if (v.kind == Verdict::Payable)
        {
            const auto script = v.cert.script.empty() ? ScriptFromSteps(q, v.cert) : v.cert.script;
            entries = static_cast<int>(script.size());
            if (script.size() == 1 && !script[0].engine && !script[0].fail)
            {
                GameState copy = payment.pre;
                replayed = manaoracle::ReplayPaymentOption(copy, script[0], payment.cost,
                                                             payment.for_creature);
                if (replayed)
                {
                    native_raw = copy == payment.post;
                    if (!native_raw) { alternative = script[0]; }
                    taps.clear();
                    for (const TurnSolver::PreTap& tap : script[0].taps)
                    {
                        if (!taps.empty()) { taps += ','; }
                        taps += tap.name + '#' + std::to_string(tap.num);
                    }
                    if (taps.empty()) { taps = "-"; }
                    for (char& c : taps) { if (c == ' ' || c == '\t') { c = '_'; } }
                }
            }
        }
    }
    catch (...) { verdict = "exception"; }
    const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start).count();
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-a0-bill] job=%s gi=%d seed=%llu turn=%d phase=%llu bp=%d src=%s site=%d seen=%d bill=%s verdict=%s entries=%d replay=%d native_raw=%d taps=%s us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(payment.pre.game_seed), payment.pre.turn_number,
        static_cast<unsigned long long>(phase_id), breakpoint,
        source != nullptr ? source : "-", site, seen_before,
        payment.cost.ToString().c_str(), verdict, entries, replayed, native_raw,
        taps.c_str(), static_cast<long long>(micros));
    std::fflush(Output());
    return alternative;
}

// Read-only same-window capacity for each pure color after a payment. Each
// query includes float and legal untapped sources. The one-pip form is timed
// independently; the six-pip form diagnoses losses that one bit cannot see.
// Coordinates are alternatives, not one simultaneously payable six-color bill.
static std::string ResidualColorCapacity(const GameState& board, int cap)
{
    static constexpr char letters[] = "WUBRGC";
    auto solver = MakeResourceSolver();
    std::string out;
    for (int color = 0; color < 6; ++color)
    {
        int maximum = 0;
        bool unknown = false;
        for (int amount = 1; amount <= cap; ++amount)
        {
            ManaCost cost;
            switch (color)
            {
                case 0: cost.white = amount; break;
                case 1: cost.blue = amount; break;
                case 2: cost.black = amount; break;
                case 3: cost.red = amount; break;
                case 4: cost.green = amount; break;
                default: cost.colorless = amount; break;
            }
            LineQuery q;
            q.board = &board;
            q.controller = board.active_player_index;
            q.phase = board.phase;
            q.pre_combat = q.phase == Phase::PreCombatMain;
            q.order = OrderPolicy::Fixed;
            q.site = "l2-residual-capacity";
            Step step;
            step.kind = StepKind::Cast;
            step.action.kind = Action::Kind::CastFromHand;
            step.action.is_noncreature = true;
            step.pins.cost = cost;
            q.steps.push_back(std::move(step));
            SearchBudget budget(10000);
            q.budget = &budget;
            const Verdict verdict = SolveChecked(*solver, q);
            if (verdict.kind == Verdict::Payable) { maximum = amount; continue; }
            unknown = verdict.kind != Verdict::Unpayable;
            break;
        }
        if (!out.empty()) { out += ','; }
        out += letters[color];
        if (cap == 1 && unknown) { out += '?'; }
        else
        {
            out += std::to_string(maximum);
            if (unknown) { out += '?'; }
        }
    }
    return out;
}

static std::optional<manaoracle::PayOption> ObservePricedBillImpl(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index,
    bool hard_line, bool sequence_line, bool segment_line = false, bool known_wish = false,
    bool flex = false, bool prepayment = false)
{
    struct Scenario
    {
        ManaCost cost;
        bool creature = false;
        int hand = 0, deck = 0, planned = 0;
        int x1_hand = 0, x1_deck = 0;
    };
    const auto start = std::chrono::steady_clock::now();
    const GameState& board = payment.pre;
    const auto& player = board.ActivePlayer();
    std::size_t modeled_actions = payment.line_actions.size();
    if (segment_line && modeled_actions > 1)
    {
        // A draw/search changes the options available to the continuation.
        // The actual applier re-plans there. Use its existing breakpoint
        // predicate on successive cast prefixes, rather than inferring the
        // boundary from card names. This remains a cast-only study probe.
        TurnSolver::Plan prefix;
        prefix.searched_order = true;
        for (std::size_t i = 0; i < payment.line_actions.size(); ++i)
        {
            const Action& action = payment.line_actions[i];
            prefix.actions.push_back(action);
            const CardDefinition* def = action.def != nullptr ? action.def
                : CardDatabase::Instance().LookupInterned(action.card_name);
            // A creature tutor can put a new mana source onto the battlefield.
            // Jumbo's GSZ -> Greaves-unlocked Arbor Elf is the concrete case:
            // PostCreatureTutorBreakpoint re-plans it, while the static plan
            // predicate only marks tutor puts that gain cards.
            const bool creature_tutor = def != nullptr && def->params.tutor_to_battlefield_single;
            // A Wish target is a searched, known sideboard card. Keep the
            // plan's already chosen later bill across that deterministic
            // replan; a draw still ends the hard segment.
            const bool known_target = known_wish && def != nullptr
                && def->params.tutor_to_hand && def->params.wish_from_sideboard;
            if (creature_tutor || (payment.line_opens_unseen && !known_target
                                   && TurnSolver::PlanOpensBreakpointForTest(board, prefix) != 0))
            { modeled_actions = i + 1; break; }
        }
    }
    ManaCost line_rest;
    bool line_held = false;
    // The recorder's line total includes this bill. A nonflat or unmatched
    // total cannot be subtracted safely into one aggregate reserve; leave that
    // case to the existing bare-bill measurement and report line_held=0.
    if (hard_line && payment.line_owed.IsFlat() && payment.cost.IsFlat()
        && payment.line_owed.ManaValue() >= payment.cost.ManaValue()
        && payment.line_owed.generic >= payment.cost.generic
        && payment.line_owed.white >= payment.cost.white
        && payment.line_owed.blue >= payment.cost.blue
        && payment.line_owed.black >= payment.cost.black
        && payment.line_owed.red >= payment.cost.red
        && payment.line_owed.green >= payment.cost.green
        && payment.line_owed.colorless >= payment.cost.colorless)
    {
        line_rest = payment.line_owed;
        SubManaCost(line_rest, payment.cost);
        line_held = line_rest.ManaValue() > 0;
    }
    std::map<std::string, Scenario> scenarios;
    int skipped = 0, skipped_hand = 0, skipped_deck = 0, considered = 0;
    int x1_hand = 0, x1_deck = 0;
    // DEFAULT OFF: a minimum useful X=1 bill lets the copied study include
    // high-impact X spells in its hand/deck one-cast soft demands.
    static const bool x1_scenarios = EnvOn("MTG_MANA_L2_STUDY_X1_SCENARIOS");
    auto add = [&](const Card& card, bool hand)
    {
        if (hand && payment.has_spell && card.m_number == payment.spell.m_number
            && card.m_name == payment.spell.m_name) { return; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(card);
        if (def == nullptr)
        { ++skipped; ++(hand ? skipped_hand : skipped_deck); return; }
        const Card& printed = def->card;
        if (printed.IsLand() || printed.m_mana_cost.ManaValue() == 0) { return; }
        if (printed.m_mana_cost.has_x && !x1_scenarios)
        { ++skipped; ++(hand ? skipped_hand : skipped_deck); return; }
        ++considered;
        const bool creature = printed.IsCreature();
        ManaCost cost = printed.m_mana_cost;
        const bool x1 = cost.has_x;
        if (cost.has_x)
        {
            cost.generic += std::max(1, cost.x_pips);
            cost.has_x = false;
            cost.x_pips = 0;
            ++(hand ? x1_hand : x1_deck);
        }
        const std::string key = cost.ToString() + (creature ? "/C" : "/N");
        Scenario& scenario = scenarios[key];
        scenario.cost = cost;
        scenario.creature = creature;
        (hand ? scenario.hand : scenario.deck)++;
        if (x1) { ++(hand ? scenario.x1_hand : scenario.x1_deck); }
    };
    for (const Card& card : player.hand) { add(card, true); }
    for (const Card& card : player.library) { add(card, false); }
    // DEFAULT OFF: the searched cast tail after this information breakpoint
    // is a planned soft hold. It ranks ahead of other hand and deck demands,
    // but is not part of the hard pre-breakpoint segment's source prices.
    static const bool planned_hold = EnvOn("MTG_MANA_L2_STUDY_PLANNED_HOLD");
    int planned_demands = 0, planned_skipped = 0, planned_in_hand = 0;
    if (flex && planned_hold && payment.line_opens_unseen)
    {
        for (std::size_t i = modeled_actions; i < payment.line_actions.size(); ++i)
        {
            const Action& action = payment.line_actions[i];
            const CardDefinition* def = action.def != nullptr ? action.def
                : CardDatabase::Instance().LookupInterned(action.card_name);
            if (def == nullptr || def->card.IsLand() || def->card.m_mana_cost.has_x
                || def->card.m_mana_cost.ManaValue() == 0)
            { ++planned_skipped; continue; }
            const bool creature = def->card.IsCreature();
            const ManaCost& cost = def->card.m_mana_cost;
            Scenario& scenario = scenarios[cost.ToString() + (creature ? "/C" : "/N")];
            scenario.cost = cost;
            scenario.creature = creature;
            ++scenario.planned;
            ++planned_demands;
            if (std::any_of(player.hand.begin(), player.hand.end(), [&](const Card& card)
                { return card.m_name == def->card.m_name; }))
            { ++planned_in_hand; }
        }
    }

    auto query = [&](const GameState& at, const ManaCost& cost, bool creature, int excluded,
                     const std::vector<std::pair<int, int>>& prices,
                     bool hold_line = false, bool ordered_line = false,
                     int excluded_second = 0) -> Verdict
    {
        LineQuery q;
        GameState released;
        if (ordered_line)
        {
            if (payment.line_actions.empty() || cost.ManaValue() == 0)
            { Verdict v; v.unmodeled_reason = "no recorded paid cast sequence"; return v; }
            const GameState* model_board = &at;
            if (payment.reserved_host > 0)
            {
                released = at;
                auto it = std::find_if(released.battlefield.begin(), released.battlefield.end(),
                    [&](const Permanent& p) { return p.card.m_number == payment.reserved_host; });
                if (it == released.battlefield.end() || !it->card.IsLand() || !it->tapped)
                { Verdict v; v.unmodeled_reason = "reserved host missing from prepayment board"; return v; }
                it->tapped = false;
                model_board = &released;
            }
            TurnSolver::Plan plan;
            plan.actions.assign(payment.line_actions.begin(),
                                payment.line_actions.begin() + modeled_actions);
            plan.actions.front().cost = cost; // the payer's actual bill after any cost change
            plan.searched_order = true;
            q = LineQueryFromPlan(*model_board, plan, at.phase == Phase::PreCombatMain);
            q.plan.reset(); // the mid-cast board is a model input, not a full-plan replay entry
            q.has_continuation = false;
            q.source_ready_after_first = payment.reserved_host;
            if (q.steps.size() != plan.actions.size())
            { Verdict v; v.unmodeled_reason = "recorded cast sequence changed shape"; return v; }
            for (std::size_t i = 0; i < q.steps.size(); ++i)
            {
                if (q.steps[i].action_index != static_cast<int>(i))
                { Verdict v; v.unmodeled_reason = "recorded cast sequence reordered"; return v; }
            }
        }
        else
        {
            q.board = &at;
            q.controller = at.active_player_index;
            q.phase = at.phase;
            q.pre_combat = q.phase == Phase::PreCombatMain;
            Step step;
            step.kind = StepKind::Cast;
            step.action.kind = Action::Kind::CastFromHand;
            step.action.is_noncreature = !creature;
            step.pins.cost = cost;
            q.steps.push_back(std::move(step));
        }
        q.order = OrderPolicy::Fixed;
        q.site = known_wish ? "l2-priced-known" : segment_line ? "l2-priced-segment" : sequence_line ? "l2-priced-sequence"
                 : hard_line ? "l2-priced-line" : "l2-priced-bill";
        if (excluded > 0) { q.keep_untapped.push_back(excluded); }
        if (excluded_second > 0) { q.keep_untapped.push_back(excluded_second); }
        q.source_prices = prices;
        if (hold_line && line_held)
        { q.reserve.demands.push_back(ReserveDemand{line_rest, false, "recorded current line"}); }
        SearchBudget budget(10000);
        q.budget = &budget;
        auto solver = MakeResourceSolver();
        return SolveChecked(*solver, q);
    };

    const int skipped_weight = skipped_hand * 200
        + (player.library.empty() ? 0
            : (skipped_deck * 100 + static_cast<int>(player.library.size()) / 2)
                / static_cast<int>(player.library.size()));
    int total_weight = skipped_weight, payable_weight = 0;
    int unknown_weight = skipped_weight, marginal_unknown = 0;
    std::map<int, int> prices_by_num;
    const int deck_size = static_cast<int>(player.library.size());
    // DEFAULT OFF: keep X=1 demands for flex ranking but exclude them from
    // the base marginal source-price ledger, isolating those two mechanisms.
    static const bool x1_rank_only = EnvOn("MTG_MANA_L2_STUDY_X1_RANK_ONLY");
    auto weight_of = [&](const Scenario& scenario)
    {
        return scenario.hand * 200
            + (deck_size > 0 ? (scenario.deck * 100 + deck_size / 2) / deck_size : 0);
    };
    auto potential = [&](const GameState& after, int* hand_score = nullptr,
                         int* deck_score = nullptr, int* planned_score = nullptr)
    {
        std::pair<int, int> result{0, skipped_weight};
        int hand_total = 0, deck_total = 0, planned_total = 0;
        for (const auto& [key, scenario] : scenarios)
        {
            (void)key;
            const int weight = weight_of(scenario);
            if (weight <= 0 && scenario.planned <= 0) { continue; }
            try
            {
                const Verdict v = query(after, scenario.cost, scenario.creature, 0, {});
                if (v.kind == Verdict::Payable)
                {
                    result.first += weight;
                    hand_total += scenario.hand * 200;
                    deck_total += weight - scenario.hand * 200;
                    planned_total += scenario.planned * 200;
                }
                else if (v.kind == Verdict::Unmodeled || v.kind == Verdict::Capped)
                { result.second += weight; }
            }
            catch (...) { result.second += weight; }
        }
        if (hand_score != nullptr) { *hand_score = hand_total; }
        if (deck_score != nullptr) { *deck_score = deck_total; }
        if (planned_score != nullptr) { *planned_score = planned_total; }
        return result;
    };
    const char* verdict = "exception";
    std::string model_reason = "-";
    int fail_step = -1;
    int replayed = 0, native_raw = 0;
    int native_potential = -1, priced_potential = -1;
    int native_potential_unknown = -1, priced_potential_unknown = -1;
    std::string taps = "-", price_receipt = "-";
    std::string residual_native, residual_priced;
    std::string spectrum_native, spectrum_priced;
    std::string float_native, float_priced, tapped_native, tapped_priced;
    std::string intent_native = "-", intent_priced = "-";
    int native_float_r = -1, priced_float_r = -1;
    int flex_tried = 0, flex_replayed = 0, flex_chosen_source = 0;
    int flex_force_hit = 0;
    int flex_pairs_tried = 0, flex_pairs_replayed = 0, flex_pair_a = 0, flex_pair_b = 0;
    int flex_pair_force_hit = 0;
    int flex_price_tried = 0, flex_price_replayed = 0, flex_price_source = 0;
    int flex_price_force_hit = 0;
    int flex_potential = -1, flex_planned = -1, flex_hand = -1, flex_deck = -1;
    int flex_color_demand = -1, flex_capacity = -1;
    int planned_variant_higher = 0, planned_variant_lower = 0;
    int script_events = -1, script_bill = -1, script_engine = -1, script_fail = -1;
    int script_selected = -1, replay_taps_ok = -1;
    std::string script_what = "-", script_taps = "-", replay_issue = "-";
    long long residual_us = -1;
    std::optional<manaoracle::PayOption> alternative;
    try
    {
        for (const auto& [key, scenario] : scenarios)
        {
            (void)key;
            const int weight = weight_of(scenario);
            Scenario priced_scenario = scenario;
            if (x1_rank_only)
            {
                priced_scenario.hand -= scenario.x1_hand;
                priced_scenario.deck -= scenario.x1_deck;
            }
            const int price_weight = weight_of(priced_scenario);
            total_weight += weight;
            if (weight <= 0) { continue; }
            const Verdict base = query(board, scenario.cost, scenario.creature, 0, {});
            if (base.kind == Verdict::Unmodeled || base.kind == Verdict::Capped)
            { unknown_weight += weight; continue; }
            if (base.kind != Verdict::Payable) { continue; }
            payable_weight += weight;
            for (const Permanent& permanent : board.battlefield)
            {
                if (permanent.controller_index != board.active_player_index || permanent.tapped
                    || permanent.card.m_number <= 0) { continue; }
                const Verdict without = query(board, scenario.cost, scenario.creature,
                    permanent.card.m_number, {});
                if (without.kind == Verdict::Unpayable && price_weight > 0)
                { prices_by_num[permanent.card.m_number] += price_weight; }
                else if (without.kind == Verdict::Unmodeled || without.kind == Verdict::Capped)
                { ++marginal_unknown; }
            }
        }
        // Copy-only source-preservation probe. A source with no marginal
        // one-spell price can still matter to a post-breakpoint route (AA gi29:
        // two open Forests versus two extra floating green). Keep this below
        // every explicit future-use price and outside the live payer.
        static const int source_tax = std::clamp(EnvInt("MTG_MANA_L2_STUDY_SOURCE_TAX", 0), 0, 100);
        // DEFAULT OFF: a single model script event may carry a transformed
        // cost label. The independent replay must still pay the actual bill.
        static const bool single_event_replay = EnvOn("MTG_MANA_L2_STUDY_SINGLE_EVENT_REPLAY");
        // The payment recorder begins inside the payer, after an earlier
        // tap-ahead event has already changed this copied board. In this
        // study arm, try the following payment event against the actual bill.
        static const bool after_tapahead = EnvOn("MTG_MANA_L2_STUDY_AFTER_TAPAHEAD");
        auto payment_event = [&](const std::vector<manaoracle::PayOption>& script)
        {
            return after_tapahead && script.size() >= 2 && script[0].what == "tap-ahead"
                && script[1].what != "tap-ahead" && script[1].what != "untap-lands" ? 1u : 0u;
        };
        if (source_tax > 0)
        {
            for (const Permanent& permanent : board.battlefield)
            {
                if (permanent.controller_index == board.active_player_index && !permanent.tapped
                    && permanent.card.m_number > 0
                    && (permanent.card.IsLand() || permanent.card.IsCreature()))
                { prices_by_num[permanent.card.m_number] += source_tax; }
            }
        }
        std::vector<std::pair<int, int>> prices;
        for (const auto& [num, weight] : prices_by_num)
        {
            const int bounded = std::min(weight, 900);
            prices.emplace_back(num, bounded);
            if (price_receipt == "-") { price_receipt.clear(); }
            else { price_receipt += ','; }
            price_receipt += std::to_string(num) + ':' + std::to_string(bounded);
        }
        Verdict priced = query(board, payment.cost, payment.for_creature, 0, prices,
                               hard_line, sequence_line);
        if (flex && priced.kind == Verdict::Payable)
        {
            // Ask this same payer for a small set of distinct legal source
            // arrangements. The independent oracle only replays each chosen
            // payment on a copy; it never supplies a candidate to this arm.
            auto first_payment = [&](const Verdict& candidate)
                -> std::optional<GameState>
            {
                if (candidate.kind != Verdict::Payable) { return std::nullopt; }
                LineQuery q;
                q.board = &board;
                q.controller = board.active_player_index;
                q.phase = board.phase;
                q.pre_combat = q.phase == Phase::PreCombatMain;
                Step step;
                step.kind = StepKind::Cast;
                step.action.kind = Action::Kind::CastFromHand;
                step.action.is_noncreature = !payment.for_creature;
                step.pins.cost = payment.cost;
                q.steps.push_back(std::move(step));
                Certificate cert = candidate.cert;
                if (sequence_line && cert.script.empty())
                {
                    cert.order.clear();
                    if (cert.per_step.size() > 1) { cert.per_step.resize(1); }
                }
                const auto script = cert.script.empty() ? ScriptFromSteps(q, cert) : cert.script;
                const auto selected = payment_event(script);
                const bool first_is_bill = !script.empty() && (selected == 1
                    || script[selected].what == "step 0"
                    || script[selected].what == payment.cost.ToString()
                    || (single_event_replay && script.size() == 1));
                if (!(sequence_line ? first_is_bill : script.size() == 1 || selected == 1)
                    || script[selected].engine || script[selected].fail) { return std::nullopt; }
                GameState copy = board;
                if (!manaoracle::ReplayPaymentOption(copy, script[selected], payment.cost,
                                                      payment.for_creature))
                { return std::nullopt; }
                return copy;
            };
            // DEFAULT OFF: a partial deck-pip score distinguishes residual
            // color mixes when whole-card one-cast payability ties.
            static const bool color_demand_on = EnvOn("MTG_MANA_L2_STUDY_FLEX_COLOR_DEMAND");
            auto capacity_score = [&](const GameState& copy, int* color_demand)
            {
                const std::string spectrum = ResidualColorCapacity(copy, 6);
                int caps[6] = {}, count = 0, sum = 0;
                for (char c : spectrum)
                {
                    if (c >= '0' && c <= '9' && count < 6)
                    { caps[count++] = c - '0'; sum += c - '0'; }
                }
                *color_demand = 0;
                if (color_demand_on)
                {
                    for (const auto& [key, scenario] : scenarios)
                    {
                        (void)key;
                        const ManaCost& cost = scenario.cost;
                        const int pips[6] = {cost.white, cost.blue, cost.black,
                                             cost.red, cost.green, cost.colorless};
                        for (int i = 0; i < 6; ++i)
                        { *color_demand += scenario.deck * std::min(caps[i], pips[i]); }
                    }
                }
                return sum;
            };
            if (const auto base = first_payment(priced))
            {
                ++flex_replayed;
                flex_potential = potential(*base, &flex_hand, &flex_deck, &flex_planned).first;
                const int base_planned = flex_planned;
                flex_capacity = capacity_score(*base, &flex_color_demand);
                std::vector<int> seen_sources;
                // DEFAULT 8: study-only variant cap; widening this lets a
                // pinned replay check whether source iteration hid a choice.
                static const int flex_max = std::clamp(
                    EnvInt("MTG_MANA_L2_STUDY_FLEX_MAX", 8), 1, 32);
                // DEFAULT -1: a pinned copied-score probe may select one
                // independently replayed source variant without changing play.
                static const int flex_force_source = EnvInt("MTG_MANA_L2_STUDY_FLEX_FORCE_SOURCE", -1);
                // DEFAULT OFF: bounded pairwise exclusions test whether a
                // useful payment is absent from the one-source candidate set.
                static const bool flex_pairs = EnvOn("MTG_MANA_L2_STUDY_FLEX_PAIRS");
                // DEFAULT 2 / OFF: study the cost of restricting pair probes
                // to wider boards and to lines that open unseen information.
                static const int flex_pair_min_sources = std::clamp(
                    EnvInt("MTG_MANA_L2_STUDY_FLEX_PAIR_MIN_SOURCES", 2), 2, 8);
                static const bool flex_pairs_unseen_only = EnvOn("MTG_MANA_L2_STUDY_FLEX_PAIRS_UNSEEN_ONLY");
                static const int flex_force_pair_a = EnvInt("MTG_MANA_L2_STUDY_FLEX_FORCE_PAIR_A", 0);
                static const int flex_force_pair_b = EnvInt("MTG_MANA_L2_STUDY_FLEX_FORCE_PAIR_B", 0);
                const bool force_pair = flex_force_pair_a > 0 && flex_force_pair_b > 0;
                // DEFAULT OFF: vary a source's study price to request a
                // distinct legal payment in O(sources) solver calls.
                static const bool flex_price_sweep = EnvOn("MTG_MANA_L2_STUDY_FLEX_PRICE_SWEEP");
                static const int flex_force_price_source = EnvInt(
                    "MTG_MANA_L2_STUDY_FLEX_FORCE_PRICE_SOURCE", -1);
                const bool force_price = flex_price_sweep && flex_force_price_source >= 0;
                for (const Permanent& permanent : board.battlefield)
                {
                    if (flex_tried >= flex_max) { break; }
                    const int num = permanent.card.m_number;
                    if (permanent.controller_index != board.active_player_index || permanent.tapped
                        || num <= 0 || !(permanent.card.IsLand() || permanent.card.IsCreature())
                        || std::find(seen_sources.begin(), seen_sources.end(), num) != seen_sources.end())
                    { continue; }
                    seen_sources.push_back(num);
                    ++flex_tried;
                    Verdict variant = query(board, payment.cost, payment.for_creature,
                                            num, prices, hard_line, sequence_line);
                    const auto after = first_payment(variant);
                    if (!after) { continue; }
                    ++flex_replayed;
                    int candidate_planned = 0, candidate_hand = 0, candidate_deck = 0;
                    const int candidate_potential = potential(*after, &candidate_hand,
                                                              &candidate_deck, &candidate_planned).first;
                    if (candidate_planned > base_planned) { ++planned_variant_higher; }
                    if (candidate_planned < base_planned) { ++planned_variant_lower; }
                    int candidate_color_demand = 0;
                    const int candidate_capacity = capacity_score(*after, &candidate_color_demand);
                    const bool ranked = candidate_planned > flex_planned
                        || (candidate_planned == flex_planned && candidate_hand > flex_hand)
                        || (candidate_planned == flex_planned && candidate_hand == flex_hand
                            && candidate_deck > flex_deck)
                        || (candidate_planned == flex_planned && candidate_hand == flex_hand
                            && candidate_deck == flex_deck
                            && candidate_color_demand > flex_color_demand)
                        || (candidate_planned == flex_planned && candidate_hand == flex_hand
                            && candidate_deck == flex_deck
                            && candidate_color_demand == flex_color_demand
                            && candidate_capacity > flex_capacity);
                    if (!force_pair && !force_price
                        && (flex_force_source >= 0 ? num == flex_force_source : ranked))
                    {
                        priced = std::move(variant);
                        flex_force_hit = flex_force_source >= 0 ? 1 : 0;
                        flex_potential = candidate_potential;
                        flex_planned = candidate_planned;
                        flex_hand = candidate_hand;
                        flex_deck = candidate_deck;
                        flex_color_demand = candidate_color_demand;
                        flex_capacity = candidate_capacity;
                        flex_chosen_source = num;
                    }
                }
                if (flex_pairs && seen_sources.size() >= static_cast<std::size_t>(flex_pair_min_sources)
                    && (!flex_pairs_unseen_only || payment.line_opens_unseen))
                {
                    for (std::size_t i = 0; i < seen_sources.size(); ++i)
                    {
                        for (std::size_t j = i + 1; j < seen_sources.size(); ++j)
                        {
                            const int a = seen_sources[i], b = seen_sources[j];
                            ++flex_pairs_tried;
                            Verdict variant = query(board, payment.cost, payment.for_creature,
                                                    a, prices, hard_line, sequence_line, b);
                            const auto after = first_payment(variant);
                            if (!after) { continue; }
                            ++flex_pairs_replayed;
                            int candidate_planned = 0, candidate_hand = 0, candidate_deck = 0;
                            const int candidate_potential = potential(*after, &candidate_hand,
                                                                      &candidate_deck, &candidate_planned).first;
                            int candidate_color_demand = 0;
                            const int candidate_capacity = capacity_score(*after, &candidate_color_demand);
                            const bool ranked = candidate_planned > flex_planned
                                || (candidate_planned == flex_planned && candidate_hand > flex_hand)
                                || (candidate_planned == flex_planned && candidate_hand == flex_hand
                                    && candidate_deck > flex_deck)
                                || (candidate_planned == flex_planned && candidate_hand == flex_hand
                                    && candidate_deck == flex_deck
                                    && candidate_color_demand > flex_color_demand)
                                || (candidate_planned == flex_planned && candidate_hand == flex_hand
                                    && candidate_deck == flex_deck
                                    && candidate_color_demand == flex_color_demand
                                    && candidate_capacity > flex_capacity);
                            const bool pair_hit = (a == flex_force_pair_a && b == flex_force_pair_b)
                                || (a == flex_force_pair_b && b == flex_force_pair_a);
                            if (force_pair ? pair_hit
                                : flex_force_source < 0 && !force_price && ranked)
                            {
                                priced = std::move(variant);
                                flex_pair_force_hit = force_pair ? 1 : 0;
                                flex_potential = candidate_potential;
                                flex_planned = candidate_planned;
                                flex_hand = candidate_hand;
                                flex_deck = candidate_deck;
                                flex_color_demand = candidate_color_demand;
                                flex_capacity = candidate_capacity;
                                flex_chosen_source = 0;
                                flex_pair_a = a;
                                flex_pair_b = b;
                            }
                        }
                    }
                }
                if (flex_price_sweep)
                {
                    for (int num : seen_sources)
                    {
                        ++flex_price_tried;
                        std::map<int, int> biased(prices.begin(), prices.end());
                        for (int source_num : seen_sources)
                        {
                            const int old_price = biased[source_num];
                            biased[source_num] = source_num == num ? 0 : std::min(old_price + 4, 900);
                        }
                        std::vector<std::pair<int, int>> source_bias(biased.begin(), biased.end());
                        Verdict variant = query(board, payment.cost, payment.for_creature,
                                                0, source_bias, hard_line, sequence_line);
                        const auto after = first_payment(variant);
                        if (!after) { continue; }
                        ++flex_price_replayed;
                        int candidate_planned = 0, candidate_hand = 0, candidate_deck = 0;
                        const int candidate_potential = potential(*after, &candidate_hand,
                                                                  &candidate_deck, &candidate_planned).first;
                        int candidate_color_demand = 0;
                        const int candidate_capacity = capacity_score(*after, &candidate_color_demand);
                        const bool ranked = candidate_planned > flex_planned
                            || (candidate_planned == flex_planned && candidate_hand > flex_hand)
                            || (candidate_planned == flex_planned && candidate_hand == flex_hand
                                && candidate_deck > flex_deck)
                            || (candidate_planned == flex_planned && candidate_hand == flex_hand
                                && candidate_deck == flex_deck
                                && candidate_color_demand > flex_color_demand)
                            || (candidate_planned == flex_planned && candidate_hand == flex_hand
                                && candidate_deck == flex_deck
                                && candidate_color_demand == flex_color_demand
                                && candidate_capacity > flex_capacity);
                        if (force_price ? num == flex_force_price_source
                            : flex_force_source < 0 && !force_pair && ranked)
                        {
                            priced = std::move(variant);
                            flex_price_force_hit = force_price ? 1 : 0;
                            flex_potential = candidate_potential;
                            flex_planned = candidate_planned;
                            flex_hand = candidate_hand;
                            flex_deck = candidate_deck;
                            flex_color_demand = candidate_color_demand;
                            flex_capacity = candidate_capacity;
                            flex_chosen_source = 0;
                            flex_pair_a = 0;
                            flex_pair_b = 0;
                            flex_price_source = num;
                        }
                    }
                }
            }
        }
        if (prepayment)
        {
            if (priced.kind != Verdict::Payable) { return std::nullopt; }
            LineQuery one;
            one.board = &board;
            one.controller = board.active_player_index;
            one.phase = board.phase;
            one.pre_combat = one.phase == Phase::PreCombatMain;
            Step step;
            step.kind = StepKind::Cast;
            step.action.kind = Action::Kind::CastFromHand;
            step.action.is_noncreature = !payment.for_creature;
            step.pins.cost = payment.cost;
            one.steps.push_back(std::move(step));
            Certificate first = priced.cert;
            if (sequence_line && first.script.empty())
            {
                first.order.clear();
                if (first.per_step.size() > 1) { first.per_step.resize(1); }
            }
            const auto script = first.script.empty() ? ScriptFromSteps(one, first) : first.script;
            const auto selected = payment_event(script);
            const bool first_is_bill = !script.empty() && (selected == 1
                || script[selected].what == "step 0"
                || script[selected].what == payment.cost.ToString()
                || (single_event_replay && script.size() == 1));
            if (!(sequence_line ? first_is_bill : script.size() == 1 || selected == 1)
                || script[selected].engine || script[selected].fail) { return std::nullopt; }
            GameState copy = board;
            if (!manaoracle::ReplayPaymentOption(copy, script[selected], payment.cost,
                                                  payment.for_creature)) { return std::nullopt; }
            return script[selected];
        }
        verdict = KindName(priced.kind);
        fail_step = priced.fail_step;
        if (!priced.unmodeled_reason.empty())
        {
            model_reason = priced.unmodeled_reason.substr(0, 120);
            for (char& c : model_reason) { if (c == ' ' || c == '\t' || c == '\n') { c = '_'; } }
        }
        if (priced.kind == Verdict::Payable)
        {
            LineQuery q;
            q.board = &board;
            q.controller = board.active_player_index;
            q.phase = board.phase;
            q.pre_combat = q.phase == Phase::PreCombatMain;
            Step step;
            step.kind = StepKind::Cast;
            step.action.kind = Action::Kind::CastFromHand;
            step.action.is_noncreature = !payment.for_creature;
            step.pins.cost = payment.cost;
            q.steps.push_back(std::move(step));
            Certificate first_payment = priced.cert;
            if (sequence_line && first_payment.script.empty())
            {
                // The probe replays only the bill being observed. Its later
                // model payments are checked by the copied phase, not served
                // into this one-bill engine replay.
                first_payment.order.clear();
                if (first_payment.per_step.size() > 1) { first_payment.per_step.resize(1); }
            }
            const auto script = first_payment.script.empty()
                ? ScriptFromSteps(q, first_payment) : first_payment.script;
            const auto selected = payment_event(script);
            const bool first_is_bill = !script.empty() && (selected == 1
                || script[selected].what == "step 0"
                || script[selected].what == payment.cost.ToString()
                || (single_event_replay && script.size() == 1));
            script_events = static_cast<int>(script.size());
            if (!script.empty()) { script_selected = static_cast<int>(selected); }
            script_bill = first_is_bill ? 1 : 0;
            if (script.empty()) { replay_issue = "empty-script"; }
            else
            {
                script_engine = script[selected].engine ? 1 : 0;
                script_fail = script[selected].fail ? 1 : 0;
                script_what = script[selected].what.substr(0, 80);
                for (char& c : script_what)
                { if (c == ' ' || c == '\t' || c == '\n') { c = '_'; } }
                for (const TurnSolver::PreTap& tap : script[selected].taps)
                {
                    if (script_taps == "-") { script_taps.clear(); }
                    else { script_taps += ','; }
                    script_taps += tap.name + '#' + std::to_string(tap.num);
                }
                for (char& c : script_taps)
                { if (c == ' ' || c == '\t' || c == '\n') { c = '_'; } }
                if (!first_is_bill) { replay_issue = "first-event-not-bill"; }
                else if (script[selected].engine) { replay_issue = "engine-event"; }
                else if (script[selected].fail) { replay_issue = "failed-event"; }
                else { replay_issue = "replay-refused"; }
            }
            if ((sequence_line ? first_is_bill : script.size() == 1 || selected == 1)
                && !script[selected].engine && !script[selected].fail)
            {
                GameState copy = board;
                replayed = manaoracle::ReplayPaymentOption(copy, script[selected], payment.cost,
                                                             payment.for_creature);
                if (!replayed && EnvOn("MTG_MANA_L2_STUDY_REPLAY_DIAG"))
                {
                    GameState tap_probe = board;
                    replay_taps_ok = manaoracle::PerformPayTaps(tap_probe, script[selected]) ? 1 : 0;
                }
                if (replayed)
                {
                    replay_issue = "-";
                    native_raw = copy == payment.post;
                    if (!native_raw || flex) { alternative = script[selected]; }
                    if (!native_raw && !hard_line && !sequence_line)
                    {
                        const auto residual_start = std::chrono::steady_clock::now();
                        try
                        {
                            residual_native = ResidualColorCapacity(payment.post, 1);
                            residual_priced = ResidualColorCapacity(copy, 1);
                        }
                        catch (...)
                        { residual_native = "error"; residual_priced = "error"; }
                        residual_us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - residual_start).count();
                        // The wider probe remains study-only. It does not enter
                        // the one-pip timing or choose a live payment.
                        try
                        {
                            spectrum_native = ResidualColorCapacity(payment.post, 6);
                            spectrum_priced = ResidualColorCapacity(copy, 6);
                        }
                        catch (...)
                        { spectrum_native = "error"; spectrum_priced = "error"; }
                        auto float_text = [](const GameState& g)
                        {
                            auto pool_text = [](const ManaPool& pool)
                            {
                                return std::to_string(pool.white) + "," + std::to_string(pool.blue)
                                    + "," + std::to_string(pool.black) + "," + std::to_string(pool.red)
                                    + "," + std::to_string(pool.green) + ","
                                    + std::to_string(pool.colorless) + "," + std::to_string(pool.wild);
                            };
                            return pool_text(g.floating_mana) + "/"
                                + pool_text(g.floating_creature_mana) + "/"
                                + pool_text(g.floating_bigspell_mana) + "/h"
                                + std::to_string(g.floating_haste_c);
                        };
                        auto tapped_text = [](const GameState& g)
                        {
                            std::string ids;
                            for (const Permanent& permanent : g.battlefield)
                            {
                                if (permanent.controller_index != g.active_player_index
                                    || !permanent.tapped || permanent.card.m_number <= 0) { continue; }
                                if (!ids.empty()) { ids += ','; }
                                ids += std::to_string(permanent.card.m_number);
                            }
                            return ids.empty() ? std::string("-") : ids;
                        };
                        float_native = float_text(payment.post);
                        float_priced = float_text(copy);
                        tapped_native = tapped_text(payment.post);
                        tapped_priced = tapped_text(copy);
                        if (payment.line_actions.size() > 1)
                        {
                            const Action& intent = payment.line_actions[1];
                            if ((intent.kind == Action::Kind::CastFromHand
                                    || intent.kind == Action::Kind::CastFromGraveyard)
                                && intent.cost.ManaValue() > 0)
                            {
                                try
                                {
                                    intent_native = KindName(query(payment.post, intent.cost,
                                        !intent.is_noncreature, 0, {}).kind);
                                    intent_priced = KindName(query(copy, intent.cost,
                                        !intent.is_noncreature, 0, {}).kind);
                                }
                                catch (...)
                                { intent_native = "exception"; intent_priced = "exception"; }
                            }
                        }
                        auto red_float = [](const GameState& g)
                        { return g.floating_mana.red + g.floating_bigspell_mana.red
                            + g.floating_creature_mana.red; };
                        native_float_r = red_float(payment.post);
                        priced_float_r = red_float(copy);
                    }
                    const auto native_score = potential(payment.post);
                    const auto priced_score = potential(copy);
                    native_potential = native_score.first;
                    native_potential_unknown = native_score.second;
                    priced_potential = priced_score.first;
                    priced_potential_unknown = priced_score.second;
                    taps.clear();
                    for (const TurnSolver::PreTap& tap : script[selected].taps)
                    {
                        if (!taps.empty()) { taps += ','; }
                        taps += tap.name + '#' + std::to_string(tap.num);
                    }
                    if (taps.empty()) { taps = "-"; }
                    for (char& c : taps) { if (c == ' ' || c == '\t') { c = '_'; } }
                }
            }
        }
    }
    catch (...) { verdict = "exception"; }
    if (prepayment) { return std::nullopt; }
    const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start).count();
    const std::string line_owed = payment.line_owed.ToString();
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[%s] job=%s gi=%d seed=%llu turn=%d phase=%llu bp=%d src=%s site=%d seen=%d bill=%s line_owed=%s line_rest=%s line_held=%d line_actions=%zu modeled_actions=%zu reserved_host=%d line_unseen=%d scenarios=%zu cards=%d skipped=%d x1_hand=%d x1_deck=%d skipped_weight=%d weight=%d payable_weight=%d unknown_weight=%d marginal_unknown=%d priced_sources=%zu prices=%s verdict=%s fail_step=%d reason=%s replay=%d native_raw=%d taps=%s native_potential=%d priced_potential=%d native_potential_unknown=%d priced_potential_unknown=%d script_events=%d script_bill=%d script_engine=%d script_fail=%d script_selected=%d script_what=%s script_taps=%s replay_issue=%s replay_taps_ok=%d flex_tried=%d flex_replayed=%d flex_source=%d flex_force_hit=%d flex_pairs_tried=%d flex_pairs_replayed=%d flex_pair_a=%d flex_pair_b=%d flex_pair_force_hit=%d flex_price_tried=%d flex_price_replayed=%d flex_price_source=%d flex_price_force_hit=%d flex_potential=%d planned_demands=%d planned_skipped=%d planned_in_hand=%d planned_variant_higher=%d planned_variant_lower=%d flex_planned=%d flex_hand=%d flex_deck=%d flex_color_demand=%d flex_capacity=%d us=%lld\n",
        flex ? "l2-priced-flex" : known_wish ? "l2-priced-known" : segment_line ? "l2-priced-segment" : sequence_line ? "l2-priced-sequence"
        : hard_line ? "l2-priced-line" : "l2-priced-bill",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(board.game_seed), board.turn_number,
        static_cast<unsigned long long>(phase_id), breakpoint,
        source != nullptr ? source : "-", site, seen_before, payment.cost.ToString().c_str(),
        line_owed.empty() ? "-" : line_owed.c_str(),
        line_held ? line_rest.ToString().c_str() : "-", line_held ? 1 : 0,
        payment.line_actions.size(), modeled_actions, payment.reserved_host,
        payment.line_opens_unseen ? 1 : 0,
        scenarios.size(), considered, skipped, x1_hand, x1_deck,
        skipped_weight, total_weight, payable_weight, unknown_weight,
        marginal_unknown, prices_by_num.size(), price_receipt.c_str(), verdict,
        fail_step, model_reason.c_str(), replayed, native_raw,
        taps.c_str(), native_potential, priced_potential,
        native_potential_unknown, priced_potential_unknown,
        script_events, script_bill, script_engine, script_fail, script_selected,
        script_what.c_str(), script_taps.c_str(), replay_issue.c_str(), replay_taps_ok,
        flex_tried, flex_replayed, flex_chosen_source, flex_force_hit,
        flex_pairs_tried, flex_pairs_replayed, flex_pair_a, flex_pair_b, flex_pair_force_hit,
        flex_price_tried, flex_price_replayed, flex_price_source, flex_price_force_hit,
        flex_potential,
        planned_demands, planned_skipped, planned_in_hand,
        planned_variant_higher, planned_variant_lower,
        flex_planned, flex_hand, flex_deck, flex_color_demand,
        flex_capacity,
        static_cast<long long>(micros));
    std::fflush(Output());
    if (!residual_native.empty())
    {
        std::fprintf(Output(),
            "[l2-one-pip-support] job=%s gi=%d turn=%d phase=%llu bp=%d native=%s priced=%s native_float_r=%d priced_float_r=%d us=%lld\n",
            job != nullptr ? job : "-", game_index, board.turn_number,
            static_cast<unsigned long long>(phase_id), breakpoint,
            residual_native.c_str(), residual_priced.c_str(),
            native_float_r, priced_float_r, residual_us);
        std::fflush(Output());
    }
    if (!spectrum_native.empty())
    {
        std::string intent_name = "-", intent_cost = "-";
        if (payment.line_actions.size() > 1)
        {
            const Action& intent = payment.line_actions[1];
            intent_name = intent.card_name.str();
            intent_cost = intent.cost.ToString();
            for (char& c : intent_name)
            { if (c == ' ' || c == '\t' || c == '\n') { c = '_'; } }
        }
        std::fprintf(Output(),
            "[l2-residual-capacity] job=%s gi=%d turn=%d phase=%llu bp=%d native=%s priced=%s native_float=%s priced_float=%s native_tapped=%s priced_tapped=%s next_intent=%s next_cost=%s next_native=%s next_priced=%s\n",
            job != nullptr ? job : "-", game_index, board.turn_number,
            static_cast<unsigned long long>(phase_id), breakpoint,
            spectrum_native.c_str(), spectrum_priced.c_str(),
            float_native.c_str(), float_priced.c_str(),
            tapped_native.c_str(), tapped_priced.c_str(),
            intent_name.c_str(), intent_cost.c_str(),
            intent_native.c_str(), intent_priced.c_str());
        std::fflush(Output());
    }
    return alternative;
}

std::optional<manaoracle::PayOption> ObservePricedBill(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{ return ObservePricedBillImpl(payment, phase_id, breakpoint, site, seen_before,
                               source, job, game_index, false, false); }

std::optional<manaoracle::PayOption> ObservePricedLine(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{ return ObservePricedBillImpl(payment, phase_id, breakpoint, site, seen_before,
                               source, job, game_index, true, false); }

std::optional<manaoracle::PayOption> ObservePricedSequence(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{ return ObservePricedBillImpl(payment, phase_id, breakpoint, site, seen_before,
                               source, job, game_index, false, true); }

std::optional<manaoracle::PayOption> ObservePricedSegment(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{ return ObservePricedBillImpl(payment, phase_id, breakpoint, site, seen_before,
                               source, job, game_index, false, true, true); }

std::optional<manaoracle::PayOption> ObservePricedKnownWish(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{
    // Without a Wish this arm is exactly PRICED_SEGMENT. Avoid another
    // copied continuation on every non-Wish draw (Hinata gi6 is costly).
    const bool has_wish = std::any_of(payment.line_actions.begin(), payment.line_actions.end(),
        [](const Action& action)
        {
            const CardDefinition* def = action.def != nullptr ? action.def
                : CardDatabase::Instance().LookupInterned(action.card_name);
            return def != nullptr && def->params.tutor_to_hand && def->params.wish_from_sideboard;
        });
    if (!has_wish) { return std::nullopt; }
    return ObservePricedBillImpl(payment, phase_id, breakpoint, site, seen_before,
                                 source, job, game_index, false, true, true, true);
}

std::optional<manaoracle::PayOption> ObservePricedFlex(const postapply::PayRec& payment,
    std::uint64_t phase_id, int breakpoint, int site, int seen_before,
    const char* source, const char* job, int game_index)
{
    return ObservePricedBillImpl(payment, phase_id, breakpoint, site, seen_before,
                                 source, job, game_index, false, true, true, true, true);
}

std::optional<manaoracle::PayOption> ChoosePricedFlexBeforePayment(const postapply::PayRec& request)
{
    return ObservePricedBillImpl(request, 0, 0, 0, 0, "prepay", "-", 0,
                                 false, true, true, true, true, true);
}

void ObservePrepaymentPair(const postapply::PayRec& payment, std::uint64_t phase_id,
    int breakpoint, int site, int seen_before, bool before, bool after,
    bool before_replayed, bool after_replayed, bool same_board,
    const char* source, const char* job, int game_index)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-prepayment-pair] job=%s gi=%d turn=%d phase=%llu bp=%d src=%s site=%d seen=%d bill=%s before=%d after=%d before_replay=%d after_replay=%d same_board=%d\n",
        job != nullptr ? job : "-", game_index, payment.pre.turn_number,
        static_cast<unsigned long long>(phase_id), breakpoint,
        source != nullptr ? source : "-", site, seen_before,
        payment.cost.ToString().c_str(), before ? 1 : 0, after ? 1 : 0,
        before_replayed ? 1 : 0, after_replayed ? 1 : 0, same_board ? 1 : 0);
    std::fflush(Output());
}

void ObservePrepaymentTiming(const std::vector<long long>& micros, std::size_t calls,
    const char* job, int game_index)
{
    std::vector<long long> attempted;
    attempted.reserve(micros.size());
    long long sum = 0;
    for (long long us : micros)
    {
        if (us < 0) { continue; }
        attempted.push_back(us);
        sum += us;
    }
    std::sort(attempted.begin(), attempted.end());
    auto percentile = [&](std::size_t numerator)
    {
        return attempted.empty() ? 0LL
            : attempted[(attempted.size() - 1) * numerator / 100];
    };
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-prepayment-timing] job=%s gi=%d calls=%zu attempted=%zu sum_us=%lld p50_us=%lld p90_us=%lld p99_us=%lld max_us=%lld\n",
        job != nullptr ? job : "-", game_index, calls, attempted.size(), sum,
        percentile(50), percentile(90), percentile(99), percentile(100));
    std::fflush(Output());
}

ContinuationScore ScoreContinuation(GameState board, bool pre_combat, int cap)
{
    ContinuationScore score;
    const auto start = std::chrono::steady_clock::now();
    try
    {
        // Study-only work limit, default 64. A larger value tests whether an apparent
        // continuation loss was only hidden beyond the first 64 enumerated plans.
        static const int study_cap = std::clamp(EnvInt("MTG_MANA_L2_STUDY_CONT_CAP", 64), 1, 100000);
        // A binary immediate-win audit can stop once a legal win is found. A zero
        // still checks the complete requested prefix of plans.
        static const bool stop_at_win = EnvOn("MTG_MANA_L2_STUDY_STOP_AT_WIN");
        cap = cap == 64 ? study_cap : cap;
        const auto plans = TurnSolver::EnumerateBreakpointPlans(board, pre_combat);
        score.enumerated = static_cast<int>(plans.size());
        score.checked = std::min(score.enumerated, std::max(0, cap));
        for (int i = 0; i < score.checked; ++i)
        {
            const TurnSolver::Plan& plan = plans[static_cast<std::size_t>(i)];
            try
            {
                GameState end;
                const CertCheck check = CheckScript(board, plan, pre_combat, {}, true, &end);
                if (!check.ok()) { continue; }
                ++score.legal;
                const bool lethal = OpponentHasLost(end);
                score.lethal += lethal;
                std::vector<std::string> casts;
                for (const Action& action : plan.actions)
                {
                    if (action.kind == Action::Kind::CastFromHand
                        || action.kind == Action::Kind::CastFromGraveyard)
                    { casts.push_back(action.card_name.str()); }
                }
                score.best_eval = std::max(score.best_eval, TurnSolver::PlanBaselineEval(board, casts));
                if (lethal && stop_at_win)
                {
                    score.checked = i + 1;
                    break;
                }
            }
            catch (...) { ++score.thrown; }
        }
    }
    catch (...) { score.error = true; }
    score.micros = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start).count();
    return score;
}

void ObserveContinuationPair(const GameState& entry, const char* arm, int site, int seen,
    const ContinuationScore& native, const ContinuationScore& alternative,
    const char* job, int game_index)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-continuation] job=%s gi=%d seed=%llu turn=%d arm=%s site=%d seen=%d native_enum=%d native_checked=%d native_legal=%d native_lethal=%d native_eval=%d native_thrown=%d native_error=%d native_us=%lld alt_enum=%d alt_checked=%d alt_legal=%d alt_lethal=%d alt_eval=%d alt_thrown=%d alt_error=%d alt_us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        arm != nullptr ? arm : "-", site, seen,
        native.enumerated, native.checked, native.legal, native.lethal, native.best_eval, native.thrown,
        native.error ? 1 : 0, native.micros,
        alternative.enumerated, alternative.checked, alternative.legal,
        alternative.lethal, alternative.best_eval, alternative.thrown, alternative.error ? 1 : 0,
        alternative.micros);
    std::fflush(Output());
}

void ObservePrefixReplay(const GameState& entry, int real_events, int copied_events,
                         int shape_match, int exact_match, bool replay_ok, bool end_equal, long long micros,
                         const char* source, const char* job, int game_index)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-prefix-replay] job=%s gi=%d seed=%llu turn=%d src=%s real=%d copied=%d shape=%d exact=%d ok=%d end_equal=%d us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        source != nullptr ? source : "-", real_events, copied_events,
        shape_match, exact_match, replay_ok ? 1 : 0, end_equal ? 1 : 0, micros);
    std::fflush(Output());
}

void ObservePrefixStop(const GameState& entry, int copied_events, int real_site, int real_seen,
    int copy_site, int copy_seen, bool real_pre, bool copy_pre, bool first_shape, bool first_board,
    bool replay_ok, long long micros, const char* job, int game_index)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-prefix-stop] job=%s gi=%d seed=%llu turn=%d copied=%d real_site=%d real_seen=%d copy_site=%d copy_seen=%d real_pre=%d copy_pre=%d shape=%d board=%d ok=%d us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        copied_events, real_site, real_seen, copy_site, copy_seen,
        real_pre ? 1 : 0, copy_pre ? 1 : 0,
        first_shape ? 1 : 0, first_board ? 1 : 0,
        replay_ok ? 1 : 0, micros);
    std::fflush(Output());
}

void ObserveDrawScenario(const GameState& entry, std::uint64_t phase_id,
    const char* selected, int count, int library_size, bool same_top,
    int copied_events, bool site_equal, bool pre_equal, bool hand_diff, bool library_diff,
    bool replay_ok, long long micros, const char* job, int game_index)
{
    std::string card = selected != nullptr ? selected : "-";
    for (char& c : card) { if (c == ' ') { c = '_'; } }
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-draw-scenario] job=%s gi=%d seed=%llu turn=%d phase=%llu selected=%s count=%d library=%d same_top=%d copied=%d site=%d pre=%d hand_diff=%d library_diff=%d ok=%d us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        static_cast<unsigned long long>(phase_id), card.c_str(), count, library_size,
        same_top ? 1 : 0, copied_events, site_equal ? 1 : 0,
        pre_equal ? 1 : 0, hand_diff ? 1 : 0, library_diff ? 1 : 0,
        replay_ok ? 1 : 0, micros);
    std::fflush(Output());
}

void ObserveScenarioContinuation(const GameState& entry, std::uint64_t phase_id,
    const char* selected, int count,
    int library_size, const ContinuationScore& score, const char* job, int game_index)
{
    std::string card = selected != nullptr ? selected : "-";
    for (char& c : card) { if (c == ' ') { c = '_'; } }
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-scenario-continuation] job=%s gi=%d seed=%llu turn=%d phase=%llu selected=%s count=%d library=%d enumerated=%d checked=%d legal=%d lethal=%d eval=%d thrown=%d error=%d us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        static_cast<unsigned long long>(phase_id), card.c_str(), count, library_size,
        score.enumerated, score.checked,
        score.legal, score.lethal, score.best_eval, score.thrown,
        score.error ? 1 : 0, score.micros);
    std::fflush(Output());
}

void ObserveScenarioPair(const GameState& entry, std::uint64_t phase_id,
    const char* selected, const char* arm,
    bool replay_ok, bool served, bool payment_equal, bool origin_visible, bool target,
    bool hand_equal, bool library_equal, bool same_draw,
    bool strict, bool same_board, const ContinuationScore& native,
    const ContinuationScore& alternative, const char* job, int game_index)
{
    std::string card = selected != nullptr ? selected : "-";
    for (char& c : card) { if (c == ' ') { c = '_'; } }
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-scenario-pair] job=%s gi=%d seed=%llu turn=%d phase=%llu selected=%s arm=%s ok=%d served=%d payment_equal=%d origin_visible=%d target=%d hand_equal=%d library_equal=%d same_draw=%d strict=%d same_board=%d native_checked=%d native_legal=%d native_lethal=%d alt_enumerated=%d alt_checked=%d alt_legal=%d alt_lethal=%d alt_thrown=%d alt_error=%d alt_us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        static_cast<unsigned long long>(phase_id), card.c_str(), arm != nullptr ? arm : "-",
        replay_ok ? 1 : 0, served ? 1 : 0,
        payment_equal ? 1 : 0, origin_visible ? 1 : 0, target ? 1 : 0,
        hand_equal ? 1 : 0, library_equal ? 1 : 0, same_draw ? 1 : 0,
        strict ? 1 : 0, same_board ? 1 : 0,
        native.checked, native.legal, native.lethal,
        alternative.enumerated, alternative.checked, alternative.legal, alternative.lethal,
        alternative.thrown, alternative.error ? 1 : 0, alternative.micros);
    std::fflush(Output());
}

void ObserveAlternative(const GameState& entry, const char* arm, int site, int seen, int payment_index,
                        bool replay_ok, bool served, bool pre_equal, bool target_reached,
                        bool same_draw, bool same_board, int end_same, int native_win, int alt_win,
                        int native_tail, int alt_tail, int tail_same, long long micros,
                        const char* source, const char* job, int game_index)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-alternative] job=%s gi=%d seed=%llu turn=%d src=%s arm=%s site=%d seen=%d pay=%d ok=%d served=%d pre_equal=%d target=%d same_draw=%d same_board=%d end_same=%d native_win=%d alt_win=%d native_tail=%d alt_tail=%d tail_same=%d us=%lld\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(entry.game_seed), entry.turn_number,
        source != nullptr ? source : "-", arm != nullptr ? arm : "-", site, seen, payment_index,
        replay_ok ? 1 : 0, served ? 1 : 0, pre_equal ? 1 : 0,
        target_reached ? 1 : 0, same_draw ? 1 : 0, same_board ? 1 : 0,
        end_same, native_win, alt_win, native_tail, alt_tail, tail_same, micros);
    std::fflush(Output());
}

void ObserveNcPaymentMismatch(const postapply::PayRec& real, const postapply::PayRec* copy,
    int site, int seen, const char* job, int game_index)
{
    const GameState& a = real.pre;
    const GameState* b = copy != nullptr ? &copy->pre : nullptr;
    std::string real_who = real.has_spell ? real.spell.m_name.str()
        : real.has_src ? real.src.m_name.str() : "-";
    std::string copy_who = copy == nullptr ? "-" : copy->has_spell ? copy->spell.m_name.str()
        : copy->has_src ? copy->src.m_name.str() : "-";
    for (char& c : real_who) { if (c == ' ') { c = '_'; } }
    for (char& c : copy_who) { if (c == ' ') { c = '_'; } }
    const bool float_equal = b != nullptr && a.floating_mana == b->floating_mana
        && a.floating_creature_mana == b->floating_creature_mana
        && a.floating_bigspell_mana == b->floating_bigspell_mana;
    auto float_text = [](const ManaPool& pool)
    {
        return std::to_string(pool.white) + '/' + std::to_string(pool.blue) + '/'
            + std::to_string(pool.black) + '/' + std::to_string(pool.red) + '/'
            + std::to_string(pool.green) + '/' + std::to_string(pool.colorless) + '/'
            + std::to_string(pool.wild);
    };
    std::string field_delta;
    if (b != nullptr)
    {
        for (const Permanent& real_perm : a.battlefield)
        {
            const auto it = std::find_if(b->battlefield.begin(), b->battlefield.end(),
                [&](const Permanent& p) { return p.card.m_number == real_perm.card.m_number; });
            if (it != b->battlefield.end() && real_perm == *it) { continue; }
            if (!field_delta.empty()) { field_delta += ','; }
            field_delta += real_perm.card.m_name.str() + '#' + std::to_string(real_perm.card.m_number)
                + ':' + std::to_string(real_perm.tapped) + '/'
                + (it == b->battlefield.end() ? "missing" : std::to_string(it->tapped));
        }
    }
    if (field_delta.empty()) { field_delta = "-"; }
    for (char& c : field_delta) { if (c == ' ') { c = '_'; } }
    const std::string real_float = float_text(a.floating_mana);
    const std::string copy_float = b != nullptr ? float_text(b->floating_mana) : "-";
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(),
        "[l2-nc-pay-gap] job=%s gi=%d seed=%llu turn=%d site=%d seen=%d copied=%d real_bill=%s copy_bill=%s real_who=%s copy_who=%s board=%d field=%d hand=%d library=%d float=%d phase=%d cast_count=%d real_owed=%s copy_owed=%s field_delta=%s real_float=%s copy_float=%s\n",
        job != nullptr ? job : "-", game_index,
        static_cast<unsigned long long>(a.game_seed), a.turn_number, site, seen, copy != nullptr ? 1 : 0,
        real.cost.ToString().c_str(), copy != nullptr ? copy->cost.ToString().c_str() : "-",
        real_who.c_str(), copy_who.c_str(),
        b != nullptr && a == *b, b != nullptr && a.battlefield == b->battlefield,
        b != nullptr && a.ActivePlayer().hand == b->ActivePlayer().hand,
        b != nullptr && a.ActivePlayer().library == b->ActivePlayer().library,
        float_equal, b != nullptr && a.phase == b->phase,
        b != nullptr && a.spells_cast_this_turn == b->spells_cast_this_turn,
        real.line_owed.ToString().c_str(), copy != nullptr ? copy->line_owed.ToString().c_str() : "-",
        field_delta.c_str(), real_float.c_str(), copy_float.c_str());
    std::fflush(Output());
}
}
