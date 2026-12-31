#include "EnvFlags.h"
#include "GameLogger.h"
#include "cards/CardDatabase.h"
#include <algorithm>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <nlohmann/json.hpp>
#include <stdexcept>

using json = nlohmann::json;

thread_local GameLogger*   g_reveal_logger = nullptr;
thread_local TopChooser*    g_play_top_chooser = nullptr;
// Search-scripted scry/surveil/reorder disposition; -1 = the provider heuristic decides at
// resolution (the default, byte-identical). See SpellEffects.h ChooseTopDisposition.
thread_local int            g_scripted_top_choice = -1;
thread_local bool           g_real_resolution = true;   // cleared by RevealLogPause (diagnostic only)
thread_local bool           g_le_pitch_ranking = false; // set by LandsEdgePitchOrder (diagnostic only)
thread_local int            g_scripted_etbdig_choice = -1;
// Searched Saga chapter I free cast (Plan::saga_ch1_choice); -1 = the heuristic, -2 = decline.
thread_local int            g_scripted_saga_ch1 = -1;
thread_local int            g_scripted_tutor_choice  = -1;
thread_local int            g_scripted_reorder_choice = -1;
// Searched sac-land pin list + consumption cursor (Plan::sac_pins, MTG_SAC_AXIS); null = the
// provider heuristic decides every sacrifice (the default, byte-identical).
thread_local const std::vector<int>* g_scripted_sac_pins = nullptr;
thread_local int            g_scripted_sac_cursor = 0;
// Searched hold-vs-tap of the mana creatures; 0 = the shipped "spare the body" default.
thread_local int            g_scripted_tapmode = 0;
// Searched fresh-mint release (MTG_FRESH_SPEND_AXIS); 0 = the fresh-hold doctrine holds.
thread_local int            g_scripted_freshmode = 0;
thread_local TargetChooser* g_play_target_chooser = nullptr;
thread_local BounceChooser*  g_play_bounce_chooser = nullptr;
thread_local BounceChooser*  g_play_sacrifice_chooser = nullptr;
// {0,1} = an ordinary single sacrifice; a burst raises `total` for the span of each iteration.
thread_local SacBurstDisclosure g_sac_burst_disclosure{};
thread_local BounceChooser*  g_play_attach_host_chooser = nullptr;
thread_local const char*    g_attach_host_pick = nullptr;
thread_local LoyaltyTargetChooser* g_play_loyalty_chooser = nullptr;
thread_local DigChooser*     g_play_dig_chooser    = nullptr;
thread_local AttackModeChooser* g_play_attack_mode_chooser = nullptr;
thread_local LifegainCountersChooser* g_play_lifegain_counters_chooser = nullptr;
thread_local BounceChooser*  g_play_fling_chooser  = nullptr;
thread_local EtbColorChooser* g_play_etb_color_chooser = nullptr;
thread_local EtbTypeChooser* g_play_etb_type_chooser = nullptr;
thread_local EtbTypeChooser* g_play_card_name_chooser = nullptr;   // P16 Pithing Needle
thread_local EtbKeywordsChooser* g_play_etb_keywords_chooser = nullptr;
thread_local CreatureTypeChooser* g_play_creature_type_chooser = nullptr;
thread_local DiscardChooser* g_play_discard_chooser = nullptr;
thread_local EIChooser*      g_play_ei_chooser      = nullptr;
thread_local RetraceDiscardChooser* g_play_retrace_chooser = nullptr;
thread_local ReplicateChooser* g_play_replicate_chooser = nullptr;
thread_local XValueChooser* g_play_x_value_chooser = nullptr;
thread_local LandEntryChooser* g_play_land_entry_chooser = nullptr;
thread_local LandRadChooser* g_play_land_rad_chooser = nullptr;
thread_local SoulfireTargetChooser* g_play_soulfire_chooser = nullptr;
thread_local DragonChooser*  g_play_dragon_chooser = nullptr;
thread_local SacTutorChooser* g_play_sac_tutor_chooser = nullptr;
thread_local ReviveChooser* g_play_revive_chooser = nullptr;
thread_local GyReturnOneChooser* g_play_gy_return_one_chooser = nullptr;
thread_local BounceChooser* g_play_flicker_chooser = nullptr;
thread_local BounceChooser* g_play_treasurify_chooser = nullptr;
thread_local RummageChooser* g_play_rummage_chooser = nullptr;
thread_local LackeyChooser*  g_play_lackey_chooser = nullptr;
thread_local FreeCastChooser* g_play_free_cast_chooser = nullptr;
thread_local const FreeCastPaidInfo* g_play_free_cast_paid = nullptr;
thread_local MadnessChooser* g_play_madness_chooser = nullptr;   // Vampires A1 madness
thread_local DemonstrateChooser* g_play_demonstrate_chooser = nullptr;
thread_local TutorChooser*   g_play_tutor_chooser  = nullptr;
thread_local std::vector<PlayReveal>* g_play_reveal_sink = nullptr;
thread_local LightPawsChooser* g_play_lightpaws_chooser = nullptr;
thread_local FirebreatheChooser* g_play_firebreathe_chooser = nullptr;
thread_local FirebreatheChooser* g_play_jitte_chooser = nullptr;
thread_local int                 g_fb_activations_this_turn = 0;   // MTG_FB_TRACE diagnostic
thread_local CastOrderChooser* g_play_cast_order_chooser = nullptr;
thread_local bool g_play_frame_no_ordinal = false;
thread_local AttackersChooser* g_play_attackers_chooser = nullptr;
thread_local TapPrefChooser* g_play_tap_pref_chooser = nullptr;
thread_local int g_play_cur_main_ordinal = -1;
thread_local StorageHoldChooser* g_play_storage_hold_chooser = nullptr;
thread_local FaceUpChooser* g_play_face_up_chooser = nullptr;
thread_local EotPutChooser* g_play_eot_put_chooser = nullptr;
thread_local bool g_play_magus_upkeep_prompt = false;
thread_local std::vector<std::pair<int, std::string>>* g_play_draw_sink = nullptr;
thread_local std::vector<PlayEvent>* g_play_event_sink = nullptr;
thread_local int g_play_extra_turns_taken = 0;
thread_local std::vector<std::string>* g_play_dropped_cast_sink = nullptr;
thread_local std::vector<std::string>*       g_play_dropped_reason_sink = nullptr;   // see GameLogger.h (Q37)
thread_local const std::vector<std::string>* g_play_dropped_reason_pair = nullptr;
thread_local bool g_human_play_suppressed = false;
thread_local bool g_human_play_thread     = false;   // see GameLogger.h (duel human side)
thread_local bool g_unpruned_suppressed   = false;   // see GameLogger.h (hand-back pruning switch)
// Live only inside the COMBO OFF verify / apply -- see ComboOffFinishScope in GameLogger.h.
thread_local bool g_combo_off_finish = false;
// See GameLogger.h. STICKY: set when a human-play hook is installed, NEVER cleared. Sticky rather
// than a +1/-1 counter so that under-counting -- the only unsafe direction -- is structurally
// impossible: a counter that missed a clear-site would read low and let a human chooser fire
// inside the search, whereas a sticky flag can only ever be stale TRUE (= today's slow path).
thread_local bool g_play_hooks_installed = false;

void PauseHookAuditFail()
{
    std::fprintf(stderr,
                 "[pause-hook-audit] FATAL: g_play_hooks_installed is FALSE but a g_play_* hook is "
                 "non-null -- an install site is missing the flag set (see GameLogger.h).\n");
    std::abort();
}

// Affordability audit (MTG_AFFORD_AUDIT): plan-cast payment-failure counters, dumped at process exit.
std::atomic<long> g_afford_rollout_fails{0};
std::atomic<long> g_afford_rollout_attempts{0};
std::atomic<long> g_afford_real_fails{0};
std::atomic<long> g_afford_real_attempts{0};
bool AffordAuditOn() { static const bool on = EnvOn("MTG_AFFORD_AUDIT"); return on; }

// DROPPED trailing-ACTIVATION audit (MTG_ACT_DROP_AUDIT; see GameLogger.h).
std::atomic<long> g_act_drop_tapped{0};
std::atomic<long> g_act_drop_unpaid{0};
std::atomic<long> g_act_drop_gone{0};
std::atomic<long> g_act_drop_notap{0};
std::atomic<long> g_act_fired{0};
// MTG_TURN_CENSUS implies the COUNTING half: the per-decision census (src/ai/TurnCensus.h) carries
// drop_tapped / drop_unpaid / drop_gone / drop_notap / act_fired columns, and the user's standing
// rule is that a silent drop is a defect to surface -- so a census that reported zero drops because
// a second flag was unset would be reporting the absence of the instrument as the absence of the
// problem. EnvPath is the shared reader, so this test cannot disagree with turncensus::On().
//
// The LEVEL is deliberately NOT forced: level 2 prints one stderr line per drop (hundreds of
// thousands on a snow cell), which would bury the census's own output. A census run gets the
// counters at level 1 and can ask for the per-drop lines explicitly.
bool ActDropAuditOn()
{
    // MTG_PLAN_DUMP forces it too: the dump's whole purpose is to name WHICH activations a plan
    // loses, and both the sink below and g_act_fired are gated here -- so without this the dump
    // would print a menu with no drop lines and read as "this plan loses nothing".
    static const bool on = EnvOn("MTG_ACT_DROP_AUDIT") || EnvPath("MTG_TURN_CENSUS") != nullptr
                        || EnvInt("MTG_PLAN_DUMP", 0) != 0 || EnvOn("MTG_LINE_PAY_AUDIT");
    return on;
}
int  ActDropAuditLevel()
{
    static const int lvl = EnvOn("MTG_ACT_DROP_AUDIT") ? EnvInt("MTG_ACT_DROP_AUDIT", 1)
                         : (ActDropAuditOn() ? 1 : 0);
    return lvl;
}
void NoteActDrop(int reason, const char* card, int turn, int cost_mv)
{
    static const char* kWhy[4] = { "gone(left the battlefield)", "tapped(mana stole the {T})",
                                   "noTap(sick/restricted)",     "unpaid(pip stranded)" };
    switch (reason)
    {
        case 0:  g_act_drop_gone  .fetch_add(1, std::memory_order_relaxed); break;
        case 1:  g_act_drop_tapped.fetch_add(1, std::memory_order_relaxed); break;
        case 2:  g_act_drop_notap .fetch_add(1, std::memory_order_relaxed); break;
        default: g_act_drop_unpaid.fetch_add(1, std::memory_order_relaxed); break;
    }
    if ((reason == 1 || reason == 3) && g_line_pay_frame != nullptr)
    { NoteLinePayShort(reason == 1 ? "act-tapped" : "act-unpaid", card); }
    if (g_act_drop_sink != nullptr)
    {
        g_act_drop_sink->push_back(std::string(card ? card : "?") + " "
                                   + kWhy[(reason >= 0 && reason < 4) ? reason : 3]);
    }
    if (ActDropAuditLevel() >= 2)
    {
        std::fprintf(stderr, "ACT_DROP t%d %s mv=%d %s\n", turn, card ? card : "?", cost_mv,
                     kWhy[(reason >= 0 && reason < 4) ? reason : 3]);
    }
}
thread_local std::vector<std::string>* g_act_drop_sink = nullptr;
bool LinePayAuditOn() { static const bool on = EnvOn("MTG_LINE_PAY_AUDIT"); return on; }
int  LinePayAuditLevel() { static const int l = LinePayAuditOn() ? EnvInt("MTG_LINE_PAY_AUDIT", 1) : 0; return l; }
thread_local LinePayAuditFrame* g_line_pay_frame = nullptr;
std::atomic<long> g_lpa[2][LPA_N] = {};
bool LinePayAuditRolloutOn() { static const bool on = EnvOn("MTG_LINE_PAY_AUDIT_ROLLOUT"); return on; }
void NoteLinePayShort(const char* kind, const char* card)
{
    if (g_line_pay_frame == nullptr || (!g_line_pay_frame->rollout && !g_real_resolution)) { return; }
    g_line_pay_frame->short_steps.push_back(std::string(kind ? kind : "?") + " " + (card ? card : "?"));
}
namespace {
struct LinePayDump
{
    ~LinePayDump()
    {
        if (!LinePayAuditOn()) { return; }
        for (int w = 0; w < 2; ++w)
        {
            if (w == 1 && !LinePayAuditRolloutOn()) { continue; }
            std::fprintf(stderr,
                "LINE_PAY_AUDIT %s plans=%ld paying>=2=%ld short_plans=%ld short_steps=%ld | joint_yes=%ld (DEFECT) "
                "joint_no=%ld unknown=%ld cont=%ld selftap=%ld rec_short=%ld (DEFECT) rec_no=%ld canon_hold=%ld (dropped)\n",
                w ? "ROLLOUT" : "REAL",
                g_lpa[w][LPA_PLANS].load(), g_lpa[w][LPA_PAYING].load(), g_lpa[w][LPA_SHORT_PLANS].load(),
                g_lpa[w][LPA_SHORT_STEPS].load(), g_lpa[w][LPA_YES].load(), g_lpa[w][LPA_NO].load(),
                g_lpa[w][LPA_UNKNOWN].load(), g_lpa[w][LPA_CONT].load(), g_lpa[w][LPA_SELFTAP].load(),
                g_lpa[w][LPA_REC].load(), g_lpa[w][LPA_REC_NO].load(),
                g_lpa[w][LPA_CANON_HOLD].load());
        }
    }
} g_line_pay_dump;
}   // namespace
std::atomic<long> g_act_pay_calls{0};
std::atomic<long> g_act_hold_mask{0};
std::atomic<long> g_act_hold_solo{0};
std::atomic<long> g_act_hold_retry{0};
std::atomic<long> g_act_solo_retry{0};
namespace {
struct ActDropDump
{
    ~ActDropDump()
    {
        if (!ActDropAuditOn()) { return; }
        const long tp = g_act_drop_tapped.load(), up = g_act_drop_unpaid.load();
        const long gn = g_act_drop_gone.load(),   nt = g_act_drop_notap.load();
        const long f  = g_act_fired.load();
        std::fprintf(stderr,
            "ACT_DROP_AUDIT  DEFECTS tapped=%ld unpaid=%ld | benign gone=%ld noTap=%ld | fired=%ld  %s\n",
            tp, up, gn, nt, f,
            (tp == 0 && up == 0) ? "(CLEAN)"
                                 : "<-- enumerated activations the trailing pass silently declined");
        const long pc = g_act_pay_calls.load(), hm = g_act_hold_mask.load();
        const long hs = g_act_hold_solo.load(), hr = g_act_hold_retry.load();
        const long sr = g_act_solo_retry.load();
        std::fprintf(stderr,
            "ACT_HOLD_COST   pay_calls=%ld hold_mask=%ld (%.2f%%) hold_solo=%ld "
            "hold_retry=%ld solo_retry=%ld (%.2f%% of pay_calls = the EXTRA solves)\n",
            pc, hm, pc ? 100.0 * static_cast<double>(hm) / static_cast<double>(pc) : 0.0, hs, hr, sr,
            pc ? 100.0 * static_cast<double>(sr) / static_cast<double>(pc) : 0.0);
    }
} g_act_drop_dump;
}   // namespace

// WILD-pays-a-COLOUR-pip audit (MTG_WILD_PIP_AUDIT; see GameLogger.h).
std::atomic<long> g_ritual_uncolored_float{0};
std::atomic<long> g_wild_prepay_excess{0};
bool WildPipAuditOn() { static const bool on = EnvOn("MTG_WILD_PIP_AUDIT"); return on; }
namespace {
struct WildPipDump
{
    ~WildPipDump()
    {
        if (WildPipAuditOn())
        {
            const long a = g_ritual_uncolored_float.load(), b = g_wild_prepay_excess.load();
            std::fprintf(stderr,
                "WILD_PIP_AUDIT  uncoloured ritual floats=%ld  prepay wild beyond generic=%ld  %s\n",
                a, b, (a == 0 && b == 0) ? "(CLEAN)" : "<-- inflexible mana is reaching `wild`");
        }
    }
} g_wild_pip_dump;
}   // namespace
// =2 also prints one line PER DROP (turn, card, cost, what was still untapped). The aggregate counts
// tell you a class of drop exists; only the per-drop line tells you whether the subset was ever
// payable or whether an earlier cast in the same turn took the colour this one needed.
int AffordAuditLevel()
{
    static const int lvl = AffordAuditOn() ? EnvInt("MTG_AFFORD_AUDIT", 1) : 0;
    return lvl;
}
namespace {
// Dropped-cast breakdown for the stranded-accelerant detector. Guarded by AffordAuditOn() at every
// call site, so the lock is never taken (and the map never grows) in a normal run.
std::mutex g_drop_mutex;
struct DropStat { long total_short = 0; long colour_short = 0; bool accelerant = false; };
std::map<std::string, DropStat> g_drop_counts;   // card name -> why it was dropped

// STRANDED-EQUIP detector (see GameLogger.h). Per-thread because a plan is applied on one thread and
// the "was this host's cast dropped?" question is scoped to that plan; the tally is process-wide
// like every other audit counter.
thread_local std::vector<int> t_dropped_cast_numbers;
std::map<std::string, long>   g_stranded_equips;   // "<equipment> -> <host>" -> count

struct AffordAuditDump
{
    ~AffordAuditDump()
    {
        if (AffordAuditOn())
        {
            std::fprintf(stderr,
                "AFFORD_AUDIT  rollout: fails=%ld / attempts=%ld   real: fails=%ld / attempts=%ld\n",
                g_afford_rollout_fails.load(), g_afford_rollout_attempts.load(),
                g_afford_real_fails.load(), g_afford_real_attempts.load());
            long stranded = 0, benign = 0;
            for (const auto& kv : g_drop_counts)
            {
                const long n = kv.second.total_short + kv.second.colour_short;
                (kv.second.accelerant ? stranded : benign) += n;
            }
            std::fprintf(stderr, "AFFORD_AUDIT  real drops: STRANDED accelerants=%ld  other=%ld"
                                 "   (total-short = an ORDER could strand/save it; colour-short = the"
                                 " flat wild-pool approximation, order-independent)\n", stranded, benign);
            for (const auto& kv : g_drop_counts)
            {
                std::fprintf(stderr, "AFFORD_AUDIT    %-28s total-short=%-6ld colour-short=%-6ld%s\n",
                             kv.first.c_str(), kv.second.total_short, kv.second.colour_short,
                             kv.second.accelerant ? "   <-- accelerant" : "");
            }
            long stranded_eq = 0;
            for (const auto& kv : g_stranded_equips) { stranded_eq += kv.second; }
            std::fprintf(stderr,
                "AFFORD_AUDIT  real drops: STRANDED equips=%ld   (an Equip whose co-selected HOST"
                " cast was dropped: it still PAID and then no-opped)\n", stranded_eq);
            for (const auto& kv : g_stranded_equips)
            { std::fprintf(stderr, "AFFORD_AUDIT    %-40s x%ld\n", kv.first.c_str(), kv.second); }
        }
    }
};
AffordAuditDump g_afford_audit_dump;
}  // namespace

bool LegacyKarooPay() { static const bool v = EnvOn("MTG_LEGACY_KAROO"); return v; }
std::atomic<long> g_illegal_bundle_taps{0};

void NoteIllegalBundleTap(const std::string& source, int chosen_color, int amount)
{
    g_illegal_bundle_taps.fetch_add(1, std::memory_order_relaxed);
    if (AffordAuditLevel() >= 2)
    {
        static const char* kC[] = { "W", "U", "B", "R", "G", "C" };
        const int ci = chosen_color;
        std::fprintf(stderr, "[illegal-bundle-tap] %s tapped for %d x {%s} (it adds one of each)\n",
                     source.c_str(), amount, (ci >= 0 && ci < 6) ? kC[ci] : "?");
    }
}

void NoteDroppedCast(const std::string& name, bool is_accelerant, bool colour_short)
{
    std::lock_guard<std::mutex> lk(g_drop_mutex);
    DropStat& e = g_drop_counts[name];
    ++(colour_short ? e.colour_short : e.total_short);
    e.accelerant = is_accelerant;
}

void ResetDroppedCastNumbers() { t_dropped_cast_numbers.clear(); }

void NoteDroppedCastNumber(int card_number)
{
    if (card_number > 0) { t_dropped_cast_numbers.push_back(card_number); }
}

bool WasCastDroppedThisPlan(int card_number)
{
    for (int n : t_dropped_cast_numbers) { if (n == card_number) { return true; } }
    return false;
}

void NoteStrandedEquip(const std::string& equipment, const std::string& host)
{
    std::lock_guard<std::mutex> lk(g_drop_mutex);
    ++g_stranded_equips[equipment + " -> " + host];
}

void GameLogger::StartGame(const std::string& run_id, int game_number,
                            const std::string& deck_id, uint64_t seed,
                            const std::map<std::string, std::vector<int>>& card_numbering)
{
    m_run_id       = run_id;
    m_game_number  = game_number;
    m_deck_id      = deck_id;
    m_seed         = seed;
    m_numbering    = card_numbering;
    m_mulligan_sequence.clear();
    m_phases.clear();
    m_off_phase.clear();
    m_in_phase     = false;
    m_offphase     = false;
    m_nofold       = false;
    m_win_turn     = -1;
    m_digest       = FNV_OFFSET;   // reset the running play digest for this game
}

void GameLogger::StartPhase(int turn, const std::string& phase, int extra)
{
    StartPhase(turn, phase);
    if (extra <= 0) { return; }
    FoldStr("X"); FoldInt(extra);
    if (m_digest_only) { return; }
    m_current.extra_turn = extra;
}

void GameLogger::StartPhase(int turn, const std::string& phase)
{
    if (m_offphase) { EndOffPhase(); }   // an off-phase never spans a real phase (and never suppresses its fold)
    FoldStr("P"); FoldInt(turn); FoldStr(phase);
    m_in_phase        = true;
    if (m_digest_only) { return; }
    m_current         = PhaseEntry{};
    m_current.turn    = turn;
    m_current.phase   = phase;
    if (m_obs != nullptr) { m_obs(m_obs_ctx, *this, kObsStartPhase); }
    // F9: the activations made while no phase was open (NoteOffPhaseAbility), first in this phase. Log only.
    if (!m_off_phase.empty())
    {
        std::vector<std::tuple<int, std::string, std::string>> held;
        held.swap(m_off_phase);
        for (auto& [num, name, ability] : held)
        {
            Action a;
            a.type      = "ABILITY";
            a.card_num  = num;
            a.card_name = std::move(name);
            a.ability   = std::move(ability);
            PushAction(std::move(a));
        }
    }
}

void GameLogger::NoteOffPhaseAbility(int source_card_num, const std::string& source_card_name,
                                     const std::string& ability)
{
    if (m_digest_only) { return; }   // log only: nothing here touches the digest
    if (m_in_phase) { LogAbility(source_card_num, source_card_name, ability, /*fold_digest=*/false); return; }
    m_off_phase.emplace_back(source_card_num, source_card_name, ability);
}

void GameLogger::LogMulliganAttempt(int attempt,
                                     const std::vector<int>& hand_nums,
                                     const std::vector<std::string>& hand_names,
                                     bool kept)
{
    FoldStr("M"); FoldInt(attempt);
    for (int n : hand_nums) { FoldInt(n); }
    FoldInt(kept ? 1 : 0);
    if (m_digest_only) { return; }
    MulliganAttempt ma;
    ma.attempt    = attempt;
    ma.hand_nums  = hand_nums;
    ma.hand_names = hand_names;
    ma.kept       = kept;
    m_mulligan_sequence.push_back(std::move(ma));
}

void GameLogger::LogBottomed(int card_num, const std::string& card_name)
{
    FoldStr("B"); FoldInt(card_num);
    if (m_digest_only) { return; }
    if (m_mulligan_sequence.empty()) { return; }
    m_mulligan_sequence.back().bottomed_nums.push_back(card_num);
    m_mulligan_sequence.back().bottomed_names.push_back(card_name);
}

void GameLogger::LogOpeningHand(const std::vector<int>& card_nums,
                                 const std::vector<std::string>& card_names)
{
    FoldStr("O"); for (int n : card_nums) { FoldInt(n); }
    if (CardSummaryOn()) { m_seen_nums.insert(m_seen_nums.end(), card_nums.begin(), card_nums.end()); }
    if (m_digest_only) { return; }
    m_opening_hand_nums  = card_nums;
    m_opening_hand_names = card_names;
}

void GameLogger::LogPlayLand(int card_num, const std::string& card_name, bool from_library_top,
                             bool from_graveyard)
{
    if (!m_in_phase) { return; }
    FoldStr("L"); FoldInt(card_num);
    // The SOURCE is a decision (a top Forest and a hand Forest are different plays), so it is in
    // the digest -- but only when it is the new one, so every hand land keeps its exact fold.
    if (from_library_top) { FoldStr("T"); }
    if (from_graveyard)   { FoldStr("G"); }   // P6: the graveyard source, same rule
    if (CardSummaryOn() && card_num && !m_nofold) { m_cast_nums.push_back(card_num); }
    if (m_digest_only) { return; }
    Action a;
    a.type      = "PLAY_LAND";
    a.card_num  = card_num;
    a.card_name = card_name;
    a.from_library_top = from_library_top;
    a.from_graveyard   = from_graveyard;
    PushAction(std::move(a));
}

void GameLogger::LogCastSpell(int card_num, const std::string& card_name,
                               const std::string& mana_paid, int chosen_x,
                               const std::vector<TargetDesc>& targets,
                               const std::vector<TargetDesc>* log_targets,
                               const std::string* display_paid)
{
    if (!m_in_phase) { return; }
    // The digest folds X only when POSITIVE. An {X} spell cast at X=0 is now reported as 0
    // rather than elided (see AIEngine's logged_x), which is a change to what the log SAYS, not
    // to what was played -- so the fold keeps the old expression and every recorded fingerprint,
    // GT number and reference digest stays byte-identical.
    FoldStr("C"); FoldInt(card_num); FoldStr(mana_paid); FoldInt(chosen_x > 0 ? chosen_x : -1);
    for (const TargetDesc& t : targets) { FoldStr(t.kind); FoldStr(t.who); FoldStr(t.card_name); }
    if (CardSummaryOn() && card_num && !m_nofold) { m_cast_nums.push_back(card_num); }
    if (m_digest_only) { return; }
    Action a;
    a.type      = "CAST_SPELL";
    a.card_num  = card_num;
    a.card_name = card_name;
    a.mana_paid = display_paid != nullptr ? *display_paid : mana_paid;   // display only (the fold above is unchanged)
    a.chosen_x  = chosen_x;
    a.targets   = targets;
    if (log_targets != nullptr) { a.targets.insert(a.targets.end(), log_targets->begin(), log_targets->end()); }
    PushAction(std::move(a));
}

void GameLogger::LogUntapSources(const std::vector<int>& nums,
                                  const std::vector<std::string>& names)
{
    if (!m_in_phase) { return; }
    // Folded into the play digest like every other action: the event only fires under
    // MTG_SPASM_UNTAP_LITERAL (and only when something actually untapped), so every recorded
    // fingerprint, GT number and reference digest stays byte-identical with the flag off.
    FoldStr("US");
    for (int n : nums) { FoldInt(n); }
    if (m_digest_only) { return; }
    Action a;
    a.type            = "UNTAP_SOURCES";
    a.looked_at       = nums;
    a.looked_at_names = names;
    PushAction(std::move(a));
}

void GameLogger::LogReveal(const std::string& source_name,
                            const std::vector<int>& looked_at_nums,
                            const std::vector<std::string>& looked_at_names,
                            const std::vector<int>& kept_nums,
                            const std::vector<int>& bottomed_nums,
                            const std::vector<std::string>& dispositions)
{
    if (!m_in_phase) { return; }
    FoldStr("R"); FoldStr(source_name);
    for (const std::string& n : looked_at_names) { FoldStr(n); }
    for (const std::string& n : dispositions)    { FoldStr(n); }
    if (m_digest_only) { return; }
    Action a;
    a.type            = "REVEAL";
    a.card_name       = source_name;
    a.looked_at       = looked_at_nums;
    a.looked_at_names = looked_at_names;
    a.kept            = kept_nums;
    a.bottomed        = bottomed_nums;
    a.dispositions    = dispositions;
    PushAction(std::move(a));
}

// See GameLogger.h. The one place a reveal fans out to the saved log and the live viewer.
void EmitReveal(int turn, const std::string& source,
                const std::vector<int>& looked_at_nums,
                const std::vector<std::string>& looked_at_names,
                const std::vector<int>& kept_nums,
                const std::vector<int>& bottomed_nums,
                const std::vector<std::string>& dispositions)
{
    if (g_reveal_logger != nullptr)
    {
        g_reveal_logger->LogReveal(source, looked_at_nums, looked_at_names,
                                   kept_nums, bottomed_nums, dispositions);
    }
    if (g_play_reveal_sink == nullptr || looked_at_names.empty()) { return; }
    PlayReveal pr;
    pr.turn   = turn;
    pr.source = source;
    pr.cards  = looked_at_names;
    pr.disposition.reserve(looked_at_names.size());
    for (std::size_t i = 0; i < looked_at_names.size(); ++i)
    {
        // Same inputs the log got, same derivation -- the viewer cannot show a disposition the log
        // does not carry (explicitly in `dispositions`, or implicitly in kept / bottomed).
        if (i < dispositions.size() && !dispositions[i].empty())
        { pr.disposition.push_back(dispositions[i]); continue; }
        const int num = (i < looked_at_nums.size()) ? looked_at_nums[i] : 0;
        pr.disposition.push_back(RevealDisposition(num, kept_nums, bottomed_nums));
    }
    g_play_reveal_sink->push_back(std::move(pr));
}

std::string RevealDisposition(int card_num,
                              const std::vector<int>& kept_nums,
                              const std::vector<int>& bottomed_nums)
{
    if (std::find(kept_nums.begin(), kept_nums.end(), card_num) != kept_nums.end())
    { return "kept"; }
    if (std::find(bottomed_nums.begin(), bottomed_nums.end(), card_num) != bottomed_nums.end())
    { return "to the bottom"; }
    return {};
}

void GameLogger::LogAbility(int source_card_num, const std::string& source_card_name,
                             const std::string& ability, bool fold_digest,
                             const std::string* digest_ability)
{
    if (!m_in_phase) { return; }
    if (fold_digest) { FoldStr("A"); FoldInt(source_card_num); FoldStr(digest_ability ? *digest_ability : ability); }
    if (m_digest_only) { return; }
    Action a;
    a.type      = "ABILITY";
    a.card_num  = source_card_num;
    a.card_name = source_card_name;
    a.ability   = ability;
    PushAction(std::move(a));
}

void GameLogger::LogDraw(int card_num, const std::string& card_name)
{
    // ABOVE the phase guard, unlike the trace's DRAW action: the turn's draw-step draw happens
    // before StartPhase("MAIN_1"), so a phase-gated record misses one card per turn -- which showed
    // up immediately as games that CAST a card the summary said they had never seen (2,150 of 2,880
    // on the plumbing run). Nothing here touches the digest, so the guard still stands for
    // everything that does.
    if (CardSummaryOn() && card_num) { m_seen_nums.push_back(card_num); }
    if (!m_in_phase) { return; }
    FoldStr("D"); FoldInt(card_num);
    if (m_digest_only) { return; }
    Action a;
    a.type      = "DRAW";
    a.card_num  = card_num;
    a.card_name = card_name;
    PushAction(std::move(a));
}

void GameLogger::NotePutBack(const std::string& source, const std::vector<int>& nums,
                             const std::vector<std::string>& names)
{
    if (m_digest_only || !m_in_phase) { return; }   // log only: nothing here touches the digest
    if (!m_pb_source.empty()) { FlushPutBack({}); }  // a second put-back before a flush: keep both
    m_pb_source = source;
    m_pb_nums   = nums;
    m_pb_names  = names;
}

std::vector<std::string> GameLogger::ActionLines() const
{
    std::vector<std::string> out;
    for (const PhaseEntry& pe : m_phases)
    {
        for (const Action& a : pe.actions)
        {
            std::string l = "T" + std::to_string(pe.turn) + " " + pe.phase + " " + a.type + " " + a.card_name;
            if (!a.looked_at_names.empty())
            {
                l += ":";
                for (std::size_t i = 0; i < a.looked_at_names.size(); ++i) { l += (i ? ", " : " ") + a.looked_at_names[i]; }
            }
            out.push_back(std::move(l));
        }
    }
    return out;
}

void GameLogger::FlushPutBack(const std::vector<int>& hand_before_nums)
{
    if (m_pb_source.empty()) { return; }
    if (!m_digest_only && m_in_phase)
    {
        // The cards drawn by this resolution and put straight back: in no hand-diff DRAW line, so logged here.
        if (!hand_before_nums.empty())
        {
            for (std::size_t i = 0; i < m_pb_nums.size(); ++i)
            {
                if (std::find(hand_before_nums.begin(), hand_before_nums.end(), m_pb_nums[i]) != hand_before_nums.end())
                { continue; }
                Action d;
                d.type      = "DRAW";
                d.card_num  = m_pb_nums[i];
                d.card_name = i < m_pb_names.size() ? m_pb_names[i] : std::string();
                PushAction(std::move(d));
            }
        }
        Action a;
        a.type            = "REVEAL";
        a.card_name       = m_pb_source + " (put back)";
        a.looked_at       = m_pb_nums;
        a.looked_at_names = m_pb_names;
        a.kept            = m_pb_nums;   // top first: the first is drawn first
        PushAction(std::move(a));
    }
    m_pb_source.clear();
    m_pb_nums.clear();
    m_pb_names.clear();
}

void GameLogger::LogDiscard(int card_num, const std::string& card_name, const std::string* sac_ability)
{
    if (!m_in_phase) { return; }
    FoldStr("X"); FoldInt(card_num);   // the same fold whichever way it is recorded (the digest never moves)
    if (m_digest_only) { return; }
    Action a;
    a.type      = "DISCARD";
    a.card_num  = card_num;
    a.card_name = card_name;
    if (sac_ability != nullptr && m_detail)   // DUEL REPLAY DETAIL: a sacrifice from the battlefield, not a discard
    {
        a.type    = "ABILITY";
        a.ability = *sac_ability;
    }
    PushAction(std::move(a));
}

void GameLogger::LogDrawUnlessLogged(std::size_t mark, int card_num, const std::string& card_name)
{
    if (m_in_phase && !m_digest_only && mark <= m_current.actions.size())
    {
        for (std::size_t i = mark; i < m_current.actions.size(); ++i)
        {
            const Action& a = m_current.actions[i];
            if (a.type != "DRAW" || a.card_num != card_num) { continue; }
            // Already recorded by this resolution: LogDraw's effects without its second record.
            if (CardSummaryOn() && card_num) { m_seen_nums.push_back(card_num); }
            FoldStr("D"); FoldInt(card_num);
            return;
        }
    }
    LogDraw(card_num, card_name);
}

void GameLogger::LogResolutionDraws(std::size_t mark, const std::vector<int>& hand_before_nums,
                                    const std::vector<std::pair<int, std::string>>& new_in_hand,
                                    const std::vector<int>& library_before)
{
    struct Rec { int num; std::string name; };
    std::vector<Rec> recs;
    const bool record = m_in_phase && !m_digest_only;
    auto recorded_since_mark = [&](int num)
    {
        if (!record || mark > m_current.actions.size()) { return false; }
        for (std::size_t i = mark; i < m_current.actions.size(); ++i)
        {
            const Action& a = m_current.actions[i];
            if (a.type == "DRAW" && a.card_num == num) { return true; }
        }
        return false;
    };
    // (1) The fold, in hand order: LogDrawUnlessLogged's effects card by card, minus the record.
    for (const auto& nc : new_in_hand)
    {
        if (CardSummaryOn() && nc.first) { m_seen_nums.push_back(nc.first); }
        if (!m_in_phase) { continue; }
        const bool already = recorded_since_mark(nc.first);   // a triggered draw this resolution already recorded
        FoldStr("D"); FoldInt(nc.first);
        if (record && !already) { recs.push_back(Rec{ nc.first, nc.second }); }
    }
    // (2) The cards this resolution drew and put straight back (Brainstorm): in no hand-diff line. Log only.
    if (record && !m_pb_source.empty())
    {
        for (std::size_t i = 0; i < m_pb_nums.size(); ++i)
        {
            const int n = m_pb_nums[i];
            if (std::find(hand_before_nums.begin(), hand_before_nums.end(), n) != hand_before_nums.end()) { continue; }
            bool dup = false;
            for (const Rec& r : recs) { dup = dup || r.num == n; }
            if (dup || recorded_since_mark(n)) { continue; }
            recs.push_back(Rec{ n, i < m_pb_names.size() ? m_pb_names[i] : std::string() });
        }
    }
    // (3) Draw order: each card's position in the library before the resolution (top first).
    std::vector<std::size_t> pos(recs.size(), 0);
    bool all_known = true;
    for (std::size_t i = 0; i < recs.size(); ++i)
    {
        const auto it = std::find(library_before.begin(), library_before.end(), recs[i].num);
        if (it == library_before.end()) { all_known = false; break; }
        pos[i] = static_cast<std::size_t>(it - library_before.begin());
    }
    std::vector<std::size_t> order(recs.size());
    for (std::size_t i = 0; i < order.size(); ++i) { order[i] = i; }
    if (all_known)
    { std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return pos[a] < pos[b]; }); }
    for (std::size_t i : order)
    {
        Action a;
        a.type      = "DRAW";
        a.card_num  = recs[i].num;
        a.card_name = recs[i].name;
        PushAction(std::move(a));
    }
    FlushPutBack({});   // the put-back REVEAL only (its draws are recorded above)
}

bool GameLogger::BeginOffPhase(int turn, const std::string& phase)
{
    if (!m_detail || m_digest_only || m_in_phase) { return false; }
    m_in_phase = true;
    m_offphase = true;
    m_nofold   = true;
    m_current       = PhaseEntry{};
    m_current.turn  = turn;
    m_current.phase = phase;
    if (m_obs != nullptr) { m_obs(m_obs_ctx, *this, kObsStartPhase); }
    return true;
}

void GameLogger::EndOffPhase(int player_life, int opp_life, const std::vector<PermSnapshot>& battlefield,
                             const std::vector<int>& hand, const std::vector<PermSnapshot>& opp_battlefield,
                             const std::vector<int>& graveyard, const std::vector<int>& staged)
{
    if (!m_in_phase || !m_offphase) { return; }
    FlushPutBack({});   // a put-back no resolution flushed (log only, as CommitPhase does)
    if (!m_current.actions.empty())
    {
        m_current.player_life     = player_life;
        m_current.opp_life        = opp_life;
        m_current.battlefield     = battlefield;
        m_current.opp_battlefield = opp_battlefield;
        m_current.hand            = hand;
        m_current.graveyard       = graveyard;
        m_current.staged          = staged;
        m_phases.push_back(std::move(m_current));
    }
    m_current  = PhaseEntry{};
    m_in_phase = false;
    m_offphase = false;
    m_nofold   = false;
}

void GameLogger::LogAttack(int damage, int opp_life_after)
{
    if (!m_in_phase) { return; }
    FoldStr("K"); FoldInt(damage); FoldInt(opp_life_after);
    if (m_digest_only) { return; }
    Action a;
    a.type     = "ATTACK";
    a.damage   = damage;
    a.opp_life = opp_life_after;
    PushAction(std::move(a));
}

void GameLogger::CommitPhase(int player_life, int opp_life,
                              const std::vector<PermSnapshot>& battlefield,
                              const std::vector<int>& hand,
                              const std::vector<PermSnapshot>& opp_battlefield,
                              const std::vector<int>& graveyard,
                              const std::vector<int>& staged,
                              int library_top)
{
    if (!m_in_phase) { return; }
    if (m_offphase)   // a real commit inside an off-phase closes the off-phase (nothing folds, as for EndOffPhase)
    {
        EndOffPhase(player_life, opp_life, battlefield, hand, opp_battlefield, graveyard, staged);
        return;
    }
    FlushPutBack({});   // a put-back no ResolveStack flushed (log only)
    // MTG_DUMP_CARDS availability, taken from the HAND SNAPSHOT rather than from draw events.
    // Draw events are not enough: a card put into hand by a spell is logged only when the engine's
    // draw-spell reconciliation recognises the source (`params.draw`/`etb_dig_count`), and Ancestral
    // Anger's draw is not one of those -- so 90 of 120 probe games cast a card the draw-based
    // summary said they had never seen. The end-of-phase hand is the ground truth and closes every
    // such path at once, including any future card that moves a card to hand.
    if (CardSummaryOn()) { m_seen_nums.insert(m_seen_nums.end(), hand.begin(), hand.end()); }
    // Board snapshots are derived state (fully determined by the decisions already folded), and
    // costly to hash -- so they are NOT part of the digest. Just close the phase.
    if (m_digest_only) { m_in_phase = false; return; }
    m_current.player_life     = player_life;
    m_current.opp_life        = opp_life;
    m_current.battlefield     = battlefield;
    m_current.opp_battlefield = opp_battlefield;
    m_current.hand            = hand;
    m_current.graveyard       = graveyard;
    m_current.staged          = staged;
    m_current.library_top     = library_top;
    m_phases.push_back(std::move(m_current));
    m_in_phase = false;
    if (m_obs != nullptr) { m_obs(m_obs_ctx, *this, kObsCommitPhase); }
}

void GameLogger::EndGame(int win_turn)
{
    m_win_turn = win_turn;
}

// GameLogger's JSON writers (a friend, so the private Action type stays private).
struct GameLoggerJson
{
    static json ActionJson(const GameLogger::Action& a)
    {
        json act;
        act["type"] = a.type;
        if (a.type == "PLAY_LAND" || a.type == "CAST_SPELL"
            || a.type == "DRAW"    || a.type == "DISCARD")
        {
            act["card"]     = a.card_num;
            act["cardName"] = a.card_name;
            if (a.type == "PLAY_LAND" && a.from_library_top) { act["from"] = "library_top"; }
            if (a.type == "PLAY_LAND" && a.from_graveyard)   { act["from"] = "graveyard"; }   // P6
            if (a.type == "CAST_SPELL")
            {
                if (!a.mana_paid.empty()) { act["manaPaid"] = a.mana_paid; }
                if (a.chosen_x >= 0)      { act["chosenX"]  = a.chosen_x; }
                if (!a.targets.empty())
                {
                    json tgts = json::array();
                    for (const GameLogger::TargetDesc& t : a.targets)
                    {
                        json tj;
                        tj["kind"] = t.kind;
                        tj["who"]  = t.who;
                        if (t.kind == "permanent")
                        {
                            tj["card"]     = t.card_num;
                            tj["cardName"] = t.card_name;
                        }
                        tgts.push_back(std::move(tj));
                    }
                    act["targets"] = tgts;
                }
            }
        }
        else if (a.type == "ATTACK")
        {
            act["damage"]  = a.damage;
            act["oppLife"] = a.opp_life;
        }
        else if (a.type == "REVEAL")
        {
            act["source"] = a.card_name;
            json looked = json::array();
            for (std::size_t i = 0; i < a.looked_at.size(); ++i)
            {
                json c;
                c["card"] = a.looked_at[i];
                if (i < a.looked_at_names.size()) { c["cardName"] = a.looked_at_names[i]; }
                if (i < a.dispositions.size() && !a.dispositions[i].empty())
                { c["to"] = a.dispositions[i]; }
                looked.push_back(std::move(c));
            }
            act["lookedAt"] = looked;
            json kept = json::array();
            for (int n : a.kept)     { kept.push_back(n); }
            act["kept"] = kept;
            json bot = json::array();
            for (int n : a.bottomed) { bot.push_back(n); }
            act["bottomed"] = bot;
        }
        else if (a.type == "UNTAP_SOURCES")
        {
            // The literal untap ritual's chosen targets (see LogUntapSources): one entry per
            // untapped source, so the prepay ledger can credit each source's own colours.
            json cards = json::array();
            for (std::size_t i = 0; i < a.looked_at.size(); ++i)
            {
                json c;
                c["card"] = a.looked_at[i];
                if (i < a.looked_at_names.size()) { c["cardName"] = a.looked_at_names[i]; }
                cards.push_back(std::move(c));
            }
            act["cards"] = cards;
        }
        else if (a.type == "ABILITY")
        {
            act["card"]     = a.card_num;
            act["cardName"] = a.card_name;
            act["ability"]  = a.ability;
        }
        return act;
    }
};

void GameLogger::PushAction(Action&& a)
{
    m_current.actions.push_back(std::move(a));
    if (m_obs != nullptr) { m_obs(m_obs_ctx, *this, kObsAction); }
}

std::string GameLogger::LastActionJson() const
{
    if (m_current.actions.empty()) { return std::string(); }
    return GameLoggerJson::ActionJson(m_current.actions.back()).dump();
}

void GameLogger::WriteToFile(const std::filesystem::path& path) const
{
    std::ofstream file(path);
    if (!file) { throw std::runtime_error("Cannot write game log: " + path.string()); }
    file << ToJsonString(2);
}

std::string GameLogger::ToJsonString(int indent) const
{
    json root;
    root["runId"]      = m_run_id;
    root["gameNumber"] = m_game_number;
    root["deckId"]     = m_deck_id;
    root["seed"]       = m_seed;

    if (m_win_turn > 0)
    {
        root["result"] = { {"winner", "player"}, {"turn", m_win_turn} };
    }
    else
    {
        root["result"] = { {"winner", "none"}, {"turn", nullptr} };
    }

    // Card numbering map — stored for reference (spec requirement)
    json numbering_obj = json::object();
    for (const std::pair<const std::string, std::vector<int>>& kv : m_numbering)
    {
        json nums = json::array();
        for (int n : kv.second) { nums.push_back(n); }
        numbering_obj[kv.first] = nums;
    }
    root["cardNumbering"] = numbering_obj;
    // Alternate-printing art for the replay viewer (cards.json `scryfall_image`; Rick, Steadfast
    // Leader -> sld/143). Only for alias cards in this deck, so every other deck's log is unchanged.
    {
        json refs = json::object();
        for (const auto& [name, ref] : CardDatabase::Instance().ImageRefs())
        { if (m_numbering.count(name) != 0) { refs[name] = ref; } }
        if (!refs.empty()) { root["imageRefs"] = refs; }
    }

    // Mulligan sequence: one entry per hand drawn; last entry is the kept hand.
    json mull_arr = json::array();
    for (const MulliganAttempt& ma : m_mulligan_sequence)
    {
        json entry;
        entry["attempt"] = ma.attempt;
        entry["kept"]    = ma.kept;
        json hand_arr = json::array();
        for (std::size_t i = 0; i < ma.hand_nums.size(); ++i)
        {
            json card_entry;
            card_entry["card"]     = ma.hand_nums[i];
            card_entry["cardName"] = ma.hand_names[i];
            hand_arr.push_back(std::move(card_entry));
        }
        entry["hand"] = hand_arr;
        if (!ma.bottomed_nums.empty())
        {
            json bot_arr = json::array();
            for (std::size_t i = 0; i < ma.bottomed_nums.size(); ++i)
            {
                json card_entry;
                card_entry["card"]     = ma.bottomed_nums[i];
                card_entry["cardName"] = ma.bottomed_names[i];
                bot_arr.push_back(std::move(card_entry));
            }
            entry["bottomed"] = bot_arr;
        }
        mull_arr.push_back(std::move(entry));
    }
    root["mulliganSequence"] = mull_arr;

    // Opening hand (kept after mulligan, before T1 draw step)
    json oh_arr = json::array();
    for (std::size_t i = 0; i < m_opening_hand_nums.size(); ++i)
    {
        json entry;
        entry["card"]     = m_opening_hand_nums[i];
        entry["cardName"] = m_opening_hand_names[i];
        oh_arr.push_back(std::move(entry));
    }
    root["openingHand"] = oh_arr;

    json turns_arr = json::array();
    for (const PhaseEntry& pe : m_phases)
    {
        json entry;
        entry["turn"]  = pe.turn;
        if (pe.extra_turn > 0) { entry["extraTurn"] = pe.extra_turn; }   // only in an extra turn (byte-identical else)
        entry["phase"] = pe.phase;

        json actions_arr = json::array();
        for (const Action& a : pe.actions)
        {
            json act = GameLoggerJson::ActionJson(a);
            actions_arr.push_back(std::move(act));
        }
        entry["actions"] = actions_arr;

        json board;
        board["playerLife"]  = pe.player_life;
        board["opponentLife"] = pe.opp_life;
        // Battlefield as [{card, cardName, tapped}] so the viewer can name tokens and rotate
        // tapped permanents. opponentBattlefield is the opponent's side (tokens/spawns).
        auto serialize_bf = [](const std::vector<PermSnapshot>& perms)
        {
            json arr = json::array();
            for (const PermSnapshot& p : perms)
            {
                json j;
                j["card"]     = p.card_num;
                j["cardName"] = p.card_name;
                j["tapped"]   = p.tapped;
                j["isLand"]   = p.is_land;
                if (p.attached_to != 0) { j["attachedTo"] = p.attached_to; }
                if (!p.counters.empty())
                {
                    json cs = json::array();
                    for (const CounterInfo& c : p.counters)
                    {
                        cs.push_back({ {"kind", c.kind}, {"count", c.count} });
                    }
                    j["counters"] = cs;
                }
                arr.push_back(std::move(j));
            }
            return arr;
        };
        board["battlefield"]         = serialize_bf(pe.battlefield);
        board["opponentBattlefield"] = serialize_bf(pe.opp_battlefield);
        json hand = json::array();
        for (int n : pe.hand) { hand.push_back(n); }
        board["hand"] = hand;
        json gy = json::array();
        for (int n : pe.graveyard) { gy.push_back(n); }
        board["graveyard"] = gy;
        json staged = json::array();
        for (int n : pe.staged) { staged.push_back(n); }
        board["staged"] = staged;
        if (pe.library_top != 0) { board["libraryTop"] = pe.library_top; }   // Courser: revealed top
        entry["boardAfter"] = board;

        turns_arr.push_back(std::move(entry));
    }
    root["turns"] = turns_arr;
    return root.dump(indent);
}
