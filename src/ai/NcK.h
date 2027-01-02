#pragma once
// K JOINT SAMPLES PER DECISION (docs/design/duel-nc.md section 7; USER 2026-12-11: "we sample all unknown cards at once a
// certain number of times in order to make our decisions"). A non-clairvoyant duel side decides its main-phase root plan
// on the EXPECTED outcome over K joint samples of everything it cannot see: its own unseen library order (nclib::BlindCopy)
// AND the other side's hidden hand + library (the development forecast's determinisation, duel side). Every candidate
// root plan is scored on the SAME K samples (common random numbers) by the side's own search with its root restricted to
// that plan, and the best aggregate is played. K = 1 is the single-sample engine, byte-identical.
//
// This header holds the engine-side pieces: the per-thread K and sample hook (installed by the duel runner around a
// side's real turn), the ROOT KEY that names a root decision independent of the sample it was found in, the ROOT
// FILTER the search reads at its root, and the pure aggregation (unit-tested: test/unit/test_duel_nck.cpp).
#include "TurnSolver.h"
#include "../core/EnvFlags.h"   // EnvOn: MTG_NCK_KEY_AXES
#include "../core/OpponentDiscard.h"   // duel hidden hand: the pick-free root key
#include "HeuristicArm.h"   // heurarm::DUEL_SUSPEND_KVOTE (ResolutionNodeK)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace nck
{
// The side's K on this thread (1 = one sample). Set by the duel runner on the side's own thread for its real turn only
// (never on a forecast, window or mulligan thread), so a model of the side inside a forecast decides with one sample.
inline thread_local int t_k = 1;
// Installs joint sample k's duel-side inputs on this thread (the other side's forecast made on determinisation k) and
// clears the per-game search caches that were filled under another sample's forecast. Sample 0 is the K = 1 sample;
// the caller re-installs 0 when it is done. Null outside a duel turn: then only the own library is sampled.
using SampleFn = void (*)(void* ctx, int k);
inline thread_local SampleFn t_sample = nullptr;
inline thread_local void*    t_sample_ctx = nullptr;
inline void InstallSample(int k) { if (t_sample != nullptr) { t_sample(t_sample_ctx, k); } }
// W3-LDF: the duel part of joint sample k's VIEW (the state copy sample k searches): re-deals the other side's hidden
// hand + library that a zone view put into it (duel::ResampleOpponentHidden; a no-op without one). Null outside a duel
// turn; installed by the duel runner beside t_sample.
using ViewSampleFn = void (*)(GameState& view, int k);
inline thread_local ViewSampleFn t_view_sample = nullptr;

// THE K OF THE UPKEEP RESOLUTION NODES (MTG_DUEL_SUSPEND_KVOTE, heurarm DUEL_SUSPEND_KVOTE; DEFAULT ON; =0 = the single
// sample; logs/duel/s9fix-suspend.md). The suspended-burn target node and the rebound node
// (TurnSolver::ChooseRealResolutionSuspendBurn / ...Rebound) inherited the goldfish shape: each option scored by ONE win
// turn on ONE sample. On a duel side's real turn (t_k > 1) they score every option on the side's K joint samples and pick
// by Pick (samples won first: the USER's win-probability objective, 2026-12-26). S9__EE__MBurn__01 seq 42: one sample's
// opponent model stopped attacking at low life, so a suspended Rift Bolt at EE's face read "no win" and at Burn's own
// face "T8", and the Bolt hit Burn. 1 outside a duel side's real turn (goldfish, a forecast thread, a window), so those
// keep the single-sample node byte-identical. Read on the deciding side's thread (per-job arm: one side can run it off).
inline int ResolutionNodeK()
{
    static const bool env = EnvOn("MTG_DUEL_SUSPEND_KVOTE", true);
    if (t_k <= 1 || !heurarm::Flag(heurarm::DUEL_SUSPEND_KVOTE, env)) { return 1; }
    return std::min(t_k, 16);
}

// THE ROOT KEY: what the side commits to at the root before the hidden cards are known -- the land decision (with its
// sub-decisions: the fetch target and the face) and the actions in order (card, X, targets). Not the recorded
// breakpoint continuation (bp_choice, breakpoint_actions): under non-clairvoyant play a continuation after a draw is
// re-solved when the draw is seen, so it is not part of the root decision. Every plan that does nothing (no action; no
// land, or the land left to the heuristic) is one key, "<pass>", so the idle pass is one candidate whatever its
// sub-decision axes.
// `root` (the state the plan was found on; null = numbers as they are): an Aura's target that is a card of the side's
// OWN LIBRARY at the root (a land the plan fetches this turn and then enchants: fetch + Utopia Sprawl / Wild Growth) is
// keyed by its NAME, not its card number. Which copy a fetch takes is a fact of the sample (the library order), so by
// number the same decision got a different key on every sample (@44 / @43 / @42) and was dropped as "not playable on
// every sample" -- every fetch-then-Aura plan was excluded at K > 1 (duel-nc.md 6.9). Copies of one card are the same
// decision: an identity fold.
inline std::string TargetKey(int n, const GameState* root)
{
    if (root != nullptr && n > 0)
    {
        const Player& me = root->players[static_cast<std::size_t>(root->active_player_index)];
        for (std::size_t i = 0; i < me.library.size(); ++i)
        {
            const Card& c = me.library.RawAt(i);
            if (c.m_number == n) { return "L:" + c.m_name.str(); }
        }
    }
    return std::to_string(n);
}
// THE ROOT DECISION'S FULL AXES (MTG_NCK_KEY_AXES, DEFAULT ON; logs/duel/duel-rootkey.md). The key above named the
// land and each action's card / X / Aura target / tutor target only, so plans that differ in another axis the side
// commits to at the root -- the searched dig (Plan::dig_choice: the dig base 2 and its no-dig twin 0), a kicker, an
// alternative cost, a mode, a player target, an ability mode, the payment mode -- were ONE candidate. Each sample then
// scored whichever variant ITS search preferred (a per-sample, i.e. clairvoyant, choice of the axis), while the line
// played was one sample's variant: the scored line was not the executed line. Census MBurn-Cyclone 1 round 2 (WP on):
// the vote scored "Scalding Tarn, held" at the no-dig twin's survival on all 8 samples and played sample 0's dig base,
// which cycled Street Wraith twice (4 life) and cost Cyclone a round. Every token below is a decision taken from
// visible information (no hidden card decides it), so it names the same decision on every sample; post-reveal
// choices (Ponder / Brainstorm / scry pins: the real game's blind chooser re-decides them) and later-window pins
// (combat, cleanup, next upkeep) stay out, as before. Tokens are emitted only off their default, so an ordinary
// plan's key is unchanged; the dig token is LAST, so a base's key is exactly its no-dig twin's key + " dig".
// =0 restores the old key (A/B arm).
inline bool KeyAxesOn()
{
    static const bool on = EnvOn("MTG_NCK_KEY_AXES", true);
    return on;
}
inline void AppendActionAxes(std::string& s, const Action& a, const GameState* root)
{
    auto tok = [&s](const char* t, long long v) { s += " #"; s += t; s += std::to_string(v); };
    if (a.alt_cost) { tok("alt", a.alt_lifegain); }
    if (a.evoke) { s += " #evoke"; }
    if (a.emerge) { s += " #emerge"; }
    if (a.adventure) { s += " #adv"; }
    if (a.bestow) { s += " #bestow"; }
    if (a.awaken) { s += " #awaken"; }
    if (a.kicked) { tok("kick", a.kick_count); }
    if (a.face_down != 0) { tok("fd", a.face_down); }
    if (a.free_cast) { s += " #free"; }
    if (a.cast_from_top) { s += " #top"; }
    if (a.land_from_top) { s += " #ltop"; }
    if (a.land_from_gy) { s += " #lgy"; }
    if (a.sacrifice_land) { s += " #sacland"; }
    if (a.discard_lands != 0) { tok("dl", a.discard_lands); }
    if (a.ability_mode != Action::AbilityMode::None) { tok("am", static_cast<int>(a.ability_mode)); }
    if (a.loyalty_ability >= 0) { tok("loy", a.loyalty_ability); }
    if (a.player_target != 0) { tok("pt", a.player_target); }
    if (a.devour_count >= 0) { tok("dev", a.devour_count); }
    if (a.splice_count > 0) { tok("splice", a.splice_count); }
    if (!a.splice_pack.empty()) { s += " #pack" + a.splice_pack.str(); }
    if (a.replicate_count >= 0) { tok("rep", a.replicate_count); }
    if (a.phyrexian_life != 0) { tok("phy", a.phyrexian_life); }
    if (a.twobrid_colored != 0) { tok("2b", a.twobrid_colored); }
    if (a.convoke_green != 0 || a.convoke_other != 0) { tok("cvg", a.convoke_green); tok("cvo", a.convoke_other); }
    if (a.delve_count >= 0) { tok("delve", a.delve_count); }
    if (a.sac_victim_id != 0) { s += " #victim" + TargetKey(a.sac_victim_id, root); }
    if (a.sac_source_id != 0) { s += " #sacsrc" + TargetKey(a.sac_source_id, root); }
    if (a.sac_count != 1) { tok("sacn", a.sac_count); }
    if (a.soulfire_own_targets != 0) { tok("sft", a.soulfire_own_targets); }
    if (a.draw_target != 0) { tok("dt", a.draw_target); }
    if (a.browbeat_flip != 0) { tok("bb", a.browbeat_flip); }
    if (a.trick_redirect != 0) { s += " #redir" + TargetKey(a.trick_redirect, root); }
    if (a.attach_equip_id != 0) { s += " #equip" + TargetKey(a.attach_equip_id, root); }
    if (!a.chosen_float_color.empty()) { s += " #col" + a.chosen_float_color.str(); }
    if (!a.modal.Empty())
    {
        tok("mm", a.modal.mask);
        for (int i = 0; i < kMaxModalModes; ++i)
        { if (a.modal.Has(i) && a.modal.tgt[static_cast<std::size_t>(i)] != 0) { s += "/" + TargetKey(a.modal.tgt[static_cast<std::size_t>(i)], root); } }
    }
    // THE AXES THE KEY STILL MERGED (logs/duel/rootkey-unpayable.md section 1, 2026-12-28). Every field below is one the
    // enumeration varies across sibling plans (the plan signature keys it: PlanSignatureFast) and both apply worlds
    // execute as pinned, decided from visible information at the root. Without a token, plans that differ only there
    // were ONE vote candidate: each sample scored its own preferred variant and the vote played the lowest proposing
    // world's variant, an arbitrary representative. A sound refinement: it splits only what was wrongly merged. Left
    // out on purpose, as before: post-reveal pins (scry_pin, ponder_keep, cont_pins -- the real game's chooser decides
    // them after the reveal) and bookkeeping that names no decision (hand_index, equiv_tag/ord, cost, def, needs_cast_mask).
    if (a.untap_pin != 0) { tok("untap", a.untap_pin); }
    if (a.dies_tuck != 0) { tok("tuck", a.dies_tuck); }
    if (a.legend_keep != 0) { tok("lk", a.legend_keep); }
    if (!a.exchange_pin.empty()) { s += " #xc" + a.exchange_pin.str(); }
    if (!a.pitch_name.empty()) { s += " #pitch" + a.pitch_name.str(); }
    if (!a.remand_by.empty()) { s += " #rm" + a.remand_by.str(); }
    if (!a.remand_chain_by.empty()) { s += " #rc" + a.remand_chain_by.str(); }
    if (a.remand_discard != 0) { tok("rx", a.remand_discard); }
    if (a.gy_card_number != 0) { s += " #gn" + TargetKey(a.gy_card_number, root); }
    if (a.gy_cast_source_id >= 0) { tok("lu", a.gy_cast_source_id); }
    if (a.delve_pick >= 0) { tok("dpick", a.delve_pick); }
    if (!a.discard_name.empty()) { s += " #dn" + a.discard_name.str(); }
    if (a.convoke_plan_pip != 0 || a.convoke_plan_other != 0) { tok("cpp", a.convoke_plan_pip); tok("cpo", a.convoke_plan_other); }
    if (a.copy_rider_n > 0) { tok("cr", a.copy_rider_n); }
    if (a.asc_copies >= 0) { tok("asc", a.asc_copies); }
    if (a.loop_count != 0) { tok("loop", a.loop_count); }
    if (!a.trick_hand_target.empty()) { s += " #th" + a.trick_hand_target; }
    if (a.trick_put_target) { s += " #tput"; }
    if (!a.attach_equip_hand.empty()) { s += " #eqh" + a.attach_equip_hand.str(); tok("eqo", a.attach_equip_hand_ord); }
    if (a.seed_pay_split != 0) { tok("ps", a.seed_pay_split); }
    if (a.dig_sacrifice) { s += " #digsac"; }
    if (!a.victim_name.empty()) { s += " #vn" + a.victim_name.str(); }
    if (a.madness_choice >= 0) { tok("mad", a.madness_choice); tok("marm", a.madness_arm); }
    if (a.madness_target != 0) { s += " #mt" + TargetKey(a.madness_target, root); }
    if (a.mint_gain != 0) { tok("mint", a.mint_gain); }
    if (a.mint_magnet || a.mint_hand_magnet) { tok("mag", (a.mint_magnet ? 1 : 0) + (a.mint_hand_magnet ? 2 : 0)); }
    if (a.crackle_targets >= 0) { tok("crk", a.crackle_targets); }
    if (a.alt_cost && a.direct_damage == 0) { s += " #uw"; }   // the unbacked free wipe (PlanSignatureFast's #UW)
    if (a.rock_mana.Total() > 0)   // a land-put credit variant (PlanSignatureFast's #LP)
    {
        const ManaPool& m = a.rock_mana;
        s += " #lp" + std::to_string(m.white) + "." + std::to_string(m.blue) + "." + std::to_string(m.black) + "."
           + std::to_string(m.red) + "." + std::to_string(m.green) + "." + std::to_string(m.colorless);
    }
    if (a.ripple_pinned)   // the ripple chain's script (PlanSignatureFast's #RP): fixed at the cast, before the reveals
    {
        tok("rp", a.ripple_reveals); tok("rpt", a.ripple_take_cap); tok("rpm", a.ripple_mask);
        tok("rpd", a.ripple_decline); tok("rpf", a.ripple_free_tutor); tok("rpv", a.ripple_free_victim);
    }
    // A land played as an ACTION (a continuation's PlayLand) carries the land's own sub-decisions.
    if (!a.land_fetch_target.empty()) { s += " #lft" + a.land_fetch_target.str(); }
    if (!a.land_face.empty()) { s += " #lface" + a.land_face.str(); }
    if (a.land_rad_mode >= 0) { tok("lrad", a.land_rad_mode); }
    if (!a.land_exchange_pin.empty()) { s += " #lxp" + a.land_exchange_pin.str(); }
}
// A pin LIST as one token ("#lsp0,3"): emitted only when non-empty, so an unpinned plan's key is unchanged.
inline void AppendPinList(std::string& s, const char* t, const std::vector<int>& v, const GameState* root = nullptr,
                          bool numbers = false)
{
    if (v.empty()) { return; }
    s += " #"; s += t;
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        if (i != 0) { s += ","; }
        s += numbers ? TargetKey(v[i], root) : std::to_string(v[i]);
    }
}
// THE PLAN-LEVEL ROOT DECISIONS the key merged (same section of logs/duel/rootkey-unpayable.md). Each is decided at this
// main phase from visible information and executed as pinned by both apply worlds (AIEngine::TakeTurn installs the
// Scripted* scope or state pin from the committed plan). The case that found it: S7__Cyclone__Merfolk__00 seq 43, a held
// Scalding Tarn activated inside the plan -- ~30 variants differing only in land_search_pins (WHICH land the in-plan
// fetch takes) and land_search_act_slot (WHEN it is cracked: before the casts, or in the trailing pass after them) were
// one candidate, every world proposed it, and the vote played world 0's variant: a TAPPED Xander's Lounge cracked after
// Brainsurge, which could then not be paid. Ranks / card numbers are as the plan carries them (a land-search pin is an
// index into the provider-ordered pick list, which is built from the side's own known library: the same list on every
// sample). Left out, as before: post-reveal pins (scry / etbdig / ponder / putback / look_top / keranos -- re-decided
// after the reveal), later-window pins (combat, end step, cleanup, next upkeep: the window re-decides or the plan's
// recorded state pin rides along), breakpoint continuations, and metadata (value, groups, move_tier, labels).
// A CYCLE WALK'S CAST-TRIGGER TARGET PIN IS POST-REVEAL (s11fix-cyc item 2; MTG_NCK_CTT_REVEAL_FOLD, DEFAULT ON, =0 keys it
// as before; a sound identity fold). Plan::cast_trigger_target_choice is the rank policy for a targeted cast trigger
// (Ulamog's "exile two target permanents" / "destroy target permanent"). When the plan CASTS such a card from hand the
// trigger's source is known at the root and the rank is a root decision (keyed). When the only route to the trigger is the
// plan's cycle seed (Unpredictable Cyclone's walk free-casts whatever creature it reaches; TurnSolver
// CycleSeedCastTriggerTargets gives the axis to every such plan), WHICH card the walk reaches -- and so whether any trigger
// fires, with how many targets -- is revealed only by the walk, and a player picks the targets then: a post-reveal pin like
// Ponder's keep or the Chandra +1's cast pin, which the key already leaves out. Keyed, every rank was its own candidate:
// S11__Cyclone__Merfolk__00 seq 62 ran 20 completeness rounds, each re-finding `Unpredictable Cyclone + Street Wraith`
// with the next rank (#ctt1 .. #ctt18: one plan scored 19 times, the exclusion round never excluding the next rank), and
// the turn cost 420 s. Folded, the exclusion removes every rank at once and each world's restricted search takes its own
// best rank (the targets the walk's actual hit wants). Nothing is removed: every rank stays a searched root variant.
inline bool CttRevealFoldOn()
{
    static const bool on = EnvOn("MTG_NCK_CTT_REVEAL_FOLD", true);
    return on;
}
inline bool CttIsPostReveal(const TurnSolver::Plan& p)
{
    if (!CttRevealFoldOn() || CycleSeedOf(p.actions) == nullptr) { return false; }
    for (const Action& a : p.actions)
    {
        if (IsCycleSeed(a)) { continue; }
        const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
        if (d == nullptr) { continue; }
        if (d->params.cast_trigger_exile_target_permanents > 0 || d->params.cast_trigger_destroy_target_permanents > 0)
        { return false; }   // a hand-cast trigger card: the rank is a root decision
    }
    return true;
}
inline void AppendPlanAxes(std::string& s, const TurnSolver::Plan& p, const GameState* root)
{
    auto tok = [&s](const char* t, long long v) { s += " #"; s += t; s += std::to_string(v); };
    if (p.land_slot != 0) { tok("lslot", p.land_slot); }
    if (p.rad_mode >= 0) { tok("rad", p.rad_mode); }   // the land's entry pin: a shock's pay (1) / tapped (0), a colour
    if (p.bounce_choice >= 1) { tok("bounce", p.bounce_choice); }
    if (!p.land_exchange_pin.empty()) { s += " #lx" + p.land_exchange_pin.str(); }
    if (p.tutor_choice >= 0) { tok("tut", p.tutor_choice); }
    AppendPinList(s, "sac", p.sac_pins);
    AppendPinList(s, "lsp", p.land_search_pins);
    if (p.land_search_act_slot != -1) { tok("lsa", p.land_search_act_slot); }
    if (p.land_search_before_land) { s += " #lsb"; }
    if (p.landfall_target_choice >= 0) { tok("lft", p.landfall_target_choice); }
    if (p.cast_trigger_target_choice >= 0 && !CttIsPostReveal(p)) { tok("ctt", p.cast_trigger_target_choice); }
    if (p.etbcounter_choice >= 0) { tok("etbc", p.etbcounter_choice); }
    if (p.sweep_choice >= 0) { tok("sweep", p.sweep_choice); }
    if (p.le_fire_choice >= 0) { tok("lef", p.le_fire_choice); }
    // Chapter I's DECLINE (kSagaCh1Decline, -2) is its own root decision (set8 review, S8__Stompy__EE__00 seq 48): keyed
    // only when >= 0, the decline and the heuristic pick (-1) were ONE candidate "World War Hulk", each world scored
    // whichever its search preferred and the vote played world 0's variant (there: the decline). -1 stays unkeyed (the
    // base plan); -2 keys as "#sch1-2". Decided from the own hand at the root (no reveal before chapter I).
    // s8fix-hulk2 item 1: a freed Ghalta's hold-back (kSagaCh1GhaltaHold + mask) keys as "#sch1gh<mask>" -- each mask a
    // root decision of its own, distinct from the plain rank that frees Ghalta and puts every creature.
    if (SagaCh1IsGhaltaHold(p.saga_ch1_choice)) { tok("sch1gh", p.saga_ch1_choice - kSagaCh1GhaltaHold); }
    else if (p.saga_ch1_choice != -1) { tok("sch1", p.saga_ch1_choice); }
    if (p.searched_order) { s += " #so"; }
    if (p.soulbond_decline) { s += " #nosb"; }
    AppendPinList(s, "champ", p.champion_pins);
    AppendPinList(s, "tera", p.call_tera_choices);
    AppendPinList(s, "dredge", p.dredge_pins, root, /*numbers=*/true);
    AppendPinList(s, "refl", p.reflect_targets, root, /*numbers=*/true);
    AppendPinList(s, "inc", p.incinerator_targets, root, /*numbers=*/true);
    if (!p.exchange_entry_pins.empty())
    {
        std::vector<int> v(p.exchange_entry_pins.begin(), p.exchange_entry_pins.end());
        AppendPinList(s, "xe", v, root, /*numbers=*/true);
    }
}
// The dig axis token (MTG_DIG_SEARCHED_CHOICE's Plan::dig_choice): 2 = the base (the provider's dig gate runs), 1 = dig
// while affordable, 0 / -1 = no searched dig (0: the twin, the loop suppressed; -1: no sibling exists at this root).
inline const char* DigToken(int dig_choice)
{
    return dig_choice == 2 ? " dig" : dig_choice == 1 ? " digaff" : "";
}
// A LOYALTY ABILITY WHOSE PIN IS DECIDED AFTER A REVEAL (s7fix-ee item 1; S7__MBurn__EE__01 seq 97-101). Chandra, Torch of
// Defiance's +1 ("exile the top card of your library; you may cast that card; if you don't, 2 damage to each opponent",
// effect `exile_top_cast_or_damage`) is enumerated per sample with Action::tutor_target naming THAT sample's top card's
// cast option -- on the decline variant too (TurnSolver CollectActions). The top card is hidden at the root and the
// cast-or-decline is chosen after the exile (ResolveChandraExileCast), so the pin is a post-reveal choice exactly like
// Ponder's keep. Keyed by the pin, "+1" was a different candidate on every sample whose top card differed: absent on the
// others and dropped by the vote (Pick: absent somewhere = never in the aggregate), so the +1 could almost never be
// played by a K-sample decision. Keyed as one decision (">@top"), each sample's restricted search takes its own best
// variant (cast what it exiled, or the 2 damage), which IS the post-reveal choice. Sound: it merges only what the root
// cannot see; the variants all stay searched inside each sample.
inline bool PostRevealLoyaltyPin(const Action& a)
{
    if (a.kind != Action::Kind::ActivateLoyalty || a.loyalty_ability < 0) { return false; }
    const CardDefinition* d = CardDatabase::Instance().Lookup(a.card_name);
    if (d == nullptr || a.loyalty_ability >= static_cast<int>(d->params.loyalty_abilities.size())) { return false; }
    return d->params.loyalty_abilities[static_cast<std::size_t>(a.loyalty_ability)].effect == "exile_top_cast_or_damage";
}
inline std::string RootKey(const TurnSolver::Plan& p, const GameState* root = nullptr)
{
    const bool axes = KeyAxesOn();
    if (p.actions.empty() && (!p.land_decided || p.land_to_play.empty()))
    {
        if (!axes) { return std::string("<pass>"); }
        // THE PASS'S ATTACK HOLDS ARE A ROOT DECISION (s8fix-burn2 item 3c; MTG_NCK_PASS_HOLD_KEY, DEFAULT ON, =0 the old
        // single key). A duel side's attack-hold fan (MTG_DUEL_ATTACK_HOLD) gives the idle pass variants that keep a
        // creature home (hold codes in Plan::reflect_targets, read by AttackWith at the REAL declaration), and a
        // non-empty plan already keys them (AppendPlanAxes' #refl). The pass key dropped them, so "pass and attack" and
        // "pass and hold the Incinerator" were one candidate: every world proposed "<pass> dig", the agreement shortcut
        // played world 0's variant, and an unsick 6/6 trample stayed home with no vote ever seeing the choice (set8
        // S8__Merfolk__MBurn__00 r4 seq 39-42). Keyed apart, each is its own candidate and is scored on every world. The
        // pure pass (no pin) keeps the key "<pass>"; an identity split, nothing removed.
        static const bool s_hold_key = EnvOn("MTG_NCK_PASS_HOLD_KEY", true);
        std::string s = "<pass>";
        if (s_hold_key) { AppendPinList(s, "refl", p.reflect_targets, root, /*numbers=*/true); }
        return s + DigToken(p.dig_choice);
    }
    std::string s = p.land_decided ? "land=" + p.land_to_play : "land=(heuristic)";
    if (!p.fetch_target.empty()) { s += ">" + p.fetch_target; }
    if (!p.land_face.empty()) { s += "/" + p.land_face; }
    if (axes && p.land_from_top) { s += " #ltop"; }
    if (axes && p.land_from_gy) { s += " #lgy"; }
    if (axes && p.early_ondemand_crack >= 0) { s += " #crack" + std::to_string(static_cast<int>(p.early_ondemand_crack)); }
    for (const Action& a : p.actions)
    {
        s += " + " + std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str();
        if (a.chosen_x > 0) { s += "(x" + std::to_string(a.chosen_x) + ")"; }
        if (a.enchant_target != 0) { s += "@" + TargetKey(a.enchant_target, root); }
        // DUEL HIDDEN HAND H4 (logs/duel/duel-hiddenhand.md; MTG_DUEL_HIDDEN_HAND): a reveal-and-choose discard's pick at
        // the OPPONENT is made after the reveal, so it is not part of the root decision: "cast it at them" is one key,
        // and inside each sample the search branches over that sample's picks. (Keyed by the pick, the candidate named a
        // card only some samples hold and was dropped as absent on the others.)
        // The unpinned WHIFF cast (a sample with nothing eligible, OpponentDiscard.h) is the SAME decision: one key.
        const bool opp_pick = a.player_target != 0 && oppdiscard::DuelHiddenHandOn()
                           && (oppdiscard::IsPickPin(a.tutor_target.str())
                               || (a.tutor_target.empty() && ActionCastDef(a) != nullptr && oppdiscard::IsRevealPick(ActionCastDef(a)->params)));
        const bool top_pick = !opp_pick && PostRevealLoyaltyPin(a);   // the +1's pin: decided after the exile
        if (!a.tutor_target.empty() && !opp_pick && !top_pick) { s += ">" + a.tutor_target; }
        else if (opp_pick) { s += ">@hand"; }
        else if (top_pick) { s += ">@top"; }
        if (axes) { AppendActionAxes(s, a, root); }
    }
    if (p.legend_keep_turn != 0) { s += " lkeep" + std::to_string(static_cast<int>(p.legend_keep_turn)); }
    if (p.upkeep_legend_keep_choice >= 0) { s += " ulkeep" + std::to_string(static_cast<int>(p.upkeep_legend_keep_choice)); }
    if (p.upkeep_may_draw_choice >= 0) { s += " maydraw" + std::to_string(static_cast<int>(p.upkeep_may_draw_choice)); }   // P25
    if (axes)
    {
        if (p.tapmode_choice != 0) { s += " #tap" + std::to_string(p.tapmode_choice); }
        if (p.freshmode_choice != 0) { s += " #fresh" + std::to_string(p.freshmode_choice); }
        AppendPlanAxes(s, p, root);
        s += DigToken(p.dig_choice);   // LAST (see KeyAxesOn)
    }
    return s;
}
// The no-dig twin's key of a dig base's key ("" when `key` is not a base's). Used where a twin was FOLDED on a sample
// (the dig fold, DigFoldMemo: the base's apply did not dig, so the twin's line IS the base's) to give it the base's value.
inline std::string NoDigTwinKey(const std::string& key)
{
    static const std::string t = " dig";
    if (key.size() < t.size() || key.compare(key.size() - t.size(), t.size(), t) != 0) { return std::string(); }
    return key.substr(0, key.size() - t.size());
}
inline std::string RootKey(const TurnSolver::SearchLine& l, const GameState* root = nullptr)
{ return l.phases.empty() ? std::string("<none>") : RootKey(l.phases.front().plan, root); }

// THE ROOT FILTER: read at the root of the side's main-phase search only (FSLineWin's outermost node: its plan loop and
// its breakpoint / tranche / Revelation wave loops). `include` = only plans whose key is in `keys`; otherwise every plan
// whose key is NOT in `keys` (the exclusion rounds). Inactive = every plan, byte-identical.
struct RootFilter
{
    bool active = false;
    bool include = true;
    std::vector<std::string> keys;
    const GameState* root = nullptr;   // the root state the keys were made for (RootKey's `root`)
    // Root plans this filter admitted since it was installed (FilterScope resets it). An include filter that admitted
    // a plan proves the candidate is PLAYABLE on the sample, whatever the search then returned (see SampleValue).
    mutable int admitted = 0;
    // THE DIG CENSUS (MTG_NCK_DIG_TWIN_FOLD / _VERIFY; logs only what the root saw, changes nothing it scores). Armed by
    // the NC-K vote on a restricted cell whose one key is a dig BASE's ("... dig"): `dig_twin` is that base's no-dig
    // twin key (NoDigTwinKey). Admit records the dig_group of every root plan carrying the twin key (not admitted here);
    // NoteDigApply (FSLineWin's root plan loop, beside DigFoldMemo::Record) records each admitted base plan's apply.
    // `dig_bad` counts anything that breaks the fold's premise (an admitted plan that is not a dig base, a base that dug
    // or whose apply did not run to the end, a twin-key plan without a dig group). DigCensusClean reads the verdict.
    mutable bool dig_census = false;
    std::string dig_twin;
    mutable std::vector<int> dig_bases, dig_twins;
    mutable int dig_bad = 0;
    // THE EXCLUSION FOLD's record (idea N4; MTG_NCK_EXCL_FOLD / _VERIFY; FSLineWin writes it, the vote reads it). Under an
    // EXCLUDE filter the root applies each excluded plan on a scratch copy (no score, budget restored) and keeps its
    // post-apply key; an admitted plan the post-apply dedup may skip (PlanDupSkippable) that lands on one of those keys is
    // the excluded plan's line on this world. `excl_recorded` / `excl_unrecorded`: excluded plans whose scratch apply ran
    // to the end with no unit spent (recorded) or not (pended at a node, or spent a unit: no record, no fold).
    // `excl_pairs`: (twin key, excluded key) per hit, deduplicated; `excl_folds`: hits skipped (fold on, verify off).
    mutable int excl_recorded = 0, excl_unrecorded = 0, excl_folds = 0;
    mutable std::vector<std::pair<std::string, std::string>> excl_pairs;
    // Membership only (no `admitted` count, no census): is this plan one an exclude filter drops?
    bool Excluded(const TurnSolver::Plan& p) const
    {
        if (!active || include) { return false; }
        return HasKey(RootKey(p, root));
    }
    void NoteExclPair(const std::string& twin, const std::string& excluded) const
    {
        for (const auto& e : excl_pairs) { if (e.first == twin && e.second == excluded) { return; } }
        excl_pairs.emplace_back(twin, excluded);
    }
    bool HasKey(const std::string& k) const
    { return std::find(keys.begin(), keys.end(), k) != keys.end(); }
    bool Admit(const TurnSolver::Plan& p) const
    {
        if (!active) { return true; }
        const std::string k = RootKey(p, root);
        bool in = false;
        for (const std::string& x : keys) { if (x == k) { in = true; break; } }
        const bool r = include ? in : !in;
        if (r) { ++admitted; }
        if (dig_census)
        {
            if (r) { if (p.dig_choice != 2 || p.dig_group == 0) { ++dig_bad; } }
            else if (k == dig_twin)
            {
                if (p.dig_choice == 0 && p.dig_group != 0) { dig_twins.push_back(p.dig_group); }
                else { ++dig_bad; }
            }
        }
        return r;
    }
    // After an ADMITTED root plan's apply (the DigFoldMemo::Record site): `complete` = the apply ran to the end (no
    // pending breakpoint), `dug` = it dug (g_apd_last_dug). A base that ran to the end without digging reached exactly
    // its no-dig twin's state (the dig fold's premise).
    void NoteDigApply(const TurnSolver::Plan& p, bool complete, bool dug) const
    {
        if (!active || !dig_census) { return; }
        if (p.dig_choice == 2 && p.dig_group != 0 && complete && !dug) { dig_bases.push_back(p.dig_group); }
        else { ++dig_bad; }
    }
};
// The dig census's verdict for one restricted cell: every root plan it admitted (over every pass of the search, as
// `admitted` counts them) was a dig base whose apply ran to the end without digging, and the root offered exactly one
// no-dig twin per such base (the same dig groups, as a multiset). Then the twin key's restricted search on this world
// starts from the same post-apply states, in the same enumeration slots, as this one: its value is this cell's value.
// Pure; unit-tested (test_idea_nck.cpp).
inline bool DigCensusClean(int admitted, std::vector<int> bases, std::vector<int> twins, int bad)
{
    if (bad != 0 || admitted <= 0 || static_cast<int>(bases.size()) != admitted || bases.size() != twins.size())
    { return false; }
    std::sort(bases.begin(), bases.end());
    std::sort(twins.begin(), twins.end());
    return bases == twins;
}
inline thread_local RootFilter t_filter;
struct FilterScope
{
    RootFilter saved;
    FilterScope(bool include, std::vector<std::string> keys, const GameState* root = nullptr) : saved(t_filter)
    {
        t_filter.active = true; t_filter.include = include; t_filter.keys = std::move(keys); t_filter.root = root;
        t_filter.admitted = 0;
        t_filter.dig_census = false; t_filter.dig_twin.clear();
        t_filter.dig_bases.clear(); t_filter.dig_twins.clear(); t_filter.dig_bad = 0;
        t_filter.excl_recorded = 0; t_filter.excl_unrecorded = 0; t_filter.excl_folds = 0; t_filter.excl_pairs.clear();
    }
    // Arm the dig census on this scope's filter (an include filter on one dig base's key). Off / not a base: no-op.
    void ArmDigCensus(const std::string& twin_key)
    {
        if (twin_key.empty()) { return; }
        t_filter.dig_census = true;
        t_filter.dig_twin = twin_key;
    }
    ~FilterScope() { t_filter = saved; }
    FilterScope(const FilterScope&) = delete;
    FilterScope& operator=(const FilterScope&) = delete;
};
// THE LOOKAHEAD ROOT FILTER (the death-turn tie-break's measurement, Agg::surv): an include filter read by
// TurnSolver::SolveWithLookahead at its OUTERMOST root only (outside any rollout). That solve TAKES it -- every solve it
// nests sees it inactive -- drops every root candidate whose key is not in it (counting the admitted ones back into
// `admitted`), and scores the admitted ones as usual, the idle pass included when "<pass>" is a key (it is scored, not
// returned unscored, so its death turn is measured too). Inactive = every candidate, byte-identical. Never read by
// FSLineWin (that is t_filter).
inline thread_local RootFilter t_swl_filter;
struct SwlFilterScope
{
    RootFilter saved;
    SwlFilterScope(std::vector<std::string> keys, const GameState* root = nullptr) : saved(t_swl_filter)
    {
        t_swl_filter.active = true; t_swl_filter.include = true; t_swl_filter.keys = std::move(keys);
        t_swl_filter.root = root; t_swl_filter.admitted = 0;
    }
    ~SwlFilterScope() { t_swl_filter = saved; }
    SwlFilterScope(const SwlFilterScope&) = delete;
    SwlFilterScope& operator=(const SwlFilterScope&) = delete;
};

// COMMON FIDELITY PER SAMPLE (MTG_NCK_COMMON_FIDELITY, heurarm NCK_COMMON_FIDELITY; DEFAULT OFF, a PROPOSAL --
// docs/design/duel-death-rank.md "Robustness proposal"). Under the FIT hybrid shape a search's win turn comes from ONE
// rollout pass whose depth is whatever the leafless probe LEFT budget for, so one sample's candidates can be valued at
// different rollout depths (CEN__MBurn__Merfolk__09 T1, sample 5: Swiftspear d1 no win, idle pass d3 T5).
//  * t_fsh_nest: FullSearchLineHybrid nesting on this thread (FshNestScope, TurnSolver.cpp). Only the OUTERMOST call
//    records or obeys the two values below, so a search nested inside one (an opponent model, a rollout) never does.
//  * t_fit_depth: the depth of the last outermost FIT rollout pass that completed (climb included); 0 = none ran (a
//    verified probe win, a skipped pass, a non-FIT shape). Written always (a plain thread-local store, play unchanged).
//  * t_fit_floor: > 0 raises the outermost FIT pass depth to at least this, clamped to the probe's depth
//    (FloorFitDepth). The pass keeps its overrun ceiling and its step-shallower retry, so it always terminates.
inline thread_local int t_fsh_nest = 0;
inline thread_local int t_fit_depth = 0;
inline thread_local int t_fit_floor = 0;
struct FshNestScope
{
    FshNestScope() { ++t_fsh_nest; }
    ~FshNestScope() { --t_fsh_nest; }
    FshNestScope(const FshNestScope&) = delete;
    FshNestScope& operator=(const FshNestScope&) = delete;
};
// Sets the floor for one search and clears the recorded depth, restoring the floor on exit.
struct FitFloorScope
{
    int saved;
    explicit FitFloorScope(int floor) : saved(t_fit_floor) { t_fit_floor = floor; t_fit_depth = 0; }
    ~FitFloorScope() { t_fit_floor = saved; }
    FitFloorScope(const FitFloorScope&) = delete;
    FitFloorScope& operator=(const FitFloorScope&) = delete;
};
// The FIT pass depth under a floor: never shallower than `floor`, never deeper than the probe's depth `dtop`, never
// shallower than the affordable depth `dpass` the walk chose. floor <= 0 = dpass unchanged.
inline int FloorFitDepth(int dpass, int dtop, int floor)
{
    if (floor <= 0) { return dpass; }
    return std::max(dpass, std::min(floor, dtop));
}
// THE DECIDING-CELL RE-SCORE'S FIDELITY FLOOR (MTG_NCK_RESCORE_FIDELITY; logs/duel/s8fix-vote.md item a).
// FloorFitDepth clamps the floor to the probe's depth, so a candidate whose leafless probe stopped shallower than its
// rival's could never be valued at the rival's rollout depth however much budget it was given: S8__Cyclone__Stompy__01
// seq 25 world 6, the idle pass won T7 at its d3 rollout pass, the land-only twin read "no win" at d2 and stayed at d2
// when re-scored at 4x (its probe stopped at d2 both times). While `t_fit_floor_past_probe` is set (the re-score of a
// deciding cell only, one search at MTG_NCK_RESCORE_MULT x the budget), the floor is clamped to the search's own depth
// instead. The pass keeps its overrun ceiling and its step-shallower retry, so it terminates; at an unlimited budget the
// re-score never runs.
inline thread_local bool t_fit_floor_past_probe = false;
inline int FloorFitDepthPast(int dpass, int dtop, int depth, int floor)
{
    if (floor <= 0) { return dpass; }
    if (!t_fit_floor_past_probe) { return FloorFitDepth(dpass, dtop, floor); }
    return std::max(dpass, std::min(floor, std::max(dtop, std::min(depth, 15))));
}
// One search with the floor allowed past the probe (restored on exit).
struct FitFloorPastScope
{
    bool saved;
    explicit FitFloorPastScope(bool on) : saved(t_fit_floor_past_probe) { t_fit_floor_past_probe = on; }
    ~FitFloorPastScope() { t_fit_floor_past_probe = saved; }
    FitFloorPastScope(const FitFloorPastScope&) = delete;
    FitFloorPastScope& operator=(const FitFloorPastScope&) = delete;
};
// THE DECIDING-CELL RE-SCORE'S DEPTH (MTG_NCK_RESCORE_DEEPEN, DEFAULT ON, =0 off; logs/duel/s8fix-vote.md item f).
// Every restricted cell on world k is searched to depths[k], the depth that world's OWN unrestricted search reached under
// one decision budget, and the 4x re-score called the same search, so it could only add budget, never depth. A cell
// that was already complete at that depth then re-ran as the identical search (S8__MBurn__EE__02 seq 6, world 2: White's
// Utopia Sprawl read no-win at d1 in 275 units, and at 4x read no-win at d1 in the same 275 units; it decided the game).
// The re-score now asks for the deepest depth any world of this decision reached, and at least one more than this
// world's own, capped at the play depth `cap` (and 15). It never asks for less than depths[k]. The search is anytime
// (iterative deepening under the same 4x budget), so asking deeper re-prices the cell: it spends the budget the
// shallow request left unused and can only add depth. Pure; unit-tested.
inline int RescoreDepth(const std::vector<int>& depths, int k, int cap)
{
    if (k < 0 || static_cast<std::size_t>(k) >= depths.size()) { return 0; }
    const int own = depths[static_cast<std::size_t>(k)];
    int dmax = own;
    for (const int d : depths) { dmax = std::max(dmax, d); }
    const int want = std::min(std::max(dmax, own + 1), std::min(cap, 15));
    return std::max(want, own);
}
// A re-run that cannot change the result (the same lever). Holds when the cell's search had nothing left to spend more
// budget on:
//   - its leafless probe committed every depth it was asked for (reached >= want);
//   - its one FIT rollout pass ran at that full depth (fit_depth >= want; a FIT pass is never deeper than its search,
//     and once chosen it runs to completion);
//   - it never exhausted its budget (used < limit, a finite limit).
// Another budget changes none of those choices: same depth, same pass, same leaf. Any path that did not record a FIT
// depth (fit_depth 0: the ladder, a failed single pass) is NOT treated as identical and re-runs as before.
inline bool RescoreSameSearch(int want, int reached, int fit_depth, long long used, long long limit)
{
    return want > 0 && reached >= want && fit_depth >= want && limit > 0 && used < limit;
}

// ============== STAGE-2 REUSE (docs/design/duel-idea-nck-stage2.md; both DEFAULT OFF until their verify / A/B) ==============
// THE DIG-TWIN CELL FOLD (MTG_NCK_DIG_TWIN_FOLD, DEFAULT OFF; idea N1). A vote whose candidates hold both a dig base
// "X dig" and its no-dig twin "X" (different worlds proposed each, or a land twin / round found the other) scores BOTH
// on every world with two separate restricted searches. Where the base's cell on world k was clean (DigCensusClean: every
// admitted base ran to the end without digging, one twin per base), the twin's cell on world k is the same search from
// the same states -- the dig fold's premise (DigFoldMemo), one level up -- so the twin takes the base's value, FIT depth
// and completeness bit, and the vote books the base's units for it (the fold removes CPU, not accounting: the pool,
// the completeness price and every later test read the same numbers). Only where that world gives the twin no line
// the vote would keep: the value is a no-win, or the twin already holds a line from a lower-or-equal world (take_line
// keeps the lowest). Sequential route only (a lane's commit order is timing-dependent). MTG_NCK_DIG_TWIN_FOLD_VERIFY=1
// runs the twin's cell anyway and prints "[nc-k]   digfold verify ... same=0|1" per foldable cell (the identity check
// owed before the default moves to ON).
inline bool DigTwinFoldOn()
{
    static const bool on = EnvOn("MTG_NCK_DIG_TWIN_FOLD");   // DEFAULT OFF
    return on;
}
inline bool DigTwinFoldVerifyOn()
{
    static const bool on = EnvOn("MTG_NCK_DIG_TWIN_FOLD_VERIFY");   // DEFAULT OFF (diagnostic)
    return on;
}
// May the twin's cell on world k take the base's result? `base_value` is the base's value there (>= 0: playable).
// Pure; unit-tested.
inline bool DigTwinFoldCell(bool base_known, bool base_clean, int base_value, int max_turns, int twin_line_k, int k)
{
    return base_known && base_clean && base_value >= 0 && (base_value > max_turns || twin_line_k <= k);
}
// The twin of candidate key `key` among `cand`: the index of "key dig" (key = the twin) or -1. Pure; unit-tested.
inline int DigBaseOf(const std::vector<std::string>& cand, const std::string& key)
{
    if (key.empty() || key == "<none>") { return -1; }
    const std::string b = key + " dig";
    for (std::size_t i = 0; i < cand.size(); ++i) { if (cand[i] == b) { return static_cast<int>(i); } }
    return -1;
}
// THE ROUND PROPOSER'S OWN VALUE (MTG_NCK_ROUND_OWN, DEFAULT OFF; idea N2). A completeness round's world-k search (every
// scored plan excluded) returns its best plan X with X's value on world k. Stage 2 already takes a world's own proposal
// at its own search's value (no cell; MTG_NCK_RESCORE_OWN off); the round instead re-searched X on world k with the root
// restricted to it. On: when that round search was COMPLETE (RescoreSameSearch at the world's depth: every depth, the
// FIT pass at full depth, budget left), X's cell on its proposing world takes the round search's value and line. A
// complete search's best child is exact, and X's restricted search is that child's subtree at the same depth and pass.
// Not accounting-identical (the skipped cell's units are not spent, so a later pool test sees more room): a budget
// re-price of the USER's "not redoing playouts we have already done" kind; default OFF until its A/B.
inline bool RoundOwnOn()
{
    static const bool on = EnvOn("MTG_NCK_ROUND_OWN");   // DEFAULT OFF
    return on;
}
// THE EXCLUSION FOLD (MTG_NCK_EXCL_FOLD, DEFAULT OFF; _VERIFY diagnostic; idea N4 = ledger P5 = slow-merfolk-nck.md a2).
// A completeness round searches each world with every scored candidate EXCLUDED (RootFilter include=false). In an
// ordinary search an axis twin (a no-dig twin, a #sweep / #rad / land-slot variant: PlanDupSkippable) is free: its base is
// applied first, the post-apply dedup holds the base's state, and the twin is skipped. Under the exclude filter the base
// is dropped BEFORE its apply, so the twin is admitted, is the best line (it IS the base's line), and comes back as a
// "new" candidate: 47% of round candidates in 140 traced votes (84 dig + 83 axis twins of 356), each then scored on all K
// worlds and keeping the rounds going.
// On: FSLineWin's pass root applies every excluded plan on a scratch copy before its plan loop (ExclStateSet), restoring
// the budget afterwards, and an admitted PlanDupSkippable plan whose post-apply key equals an excluded plan's is skipped
// with the post-apply dedup's bookkeeping (no-win probe value, beam refund). The round search then returns the next
// genuinely different plan. SOUND by the dedup's own state-identity premise: the excluded plan was scored on every world,
// and on THIS world the twin's state is its state (BuildDedupKey, exact), so the twin's value here is the excluded plan's.
// A twin that differs from its base on another world j is not skipped by world j's search. Conservative everywhere else:
// a scratch apply that pends at a breakpoint node or spends a unit is not recorded, a twin whose own apply spent a unit is
// not skipped, and the wave / tranche / package sites (walker variants, group tranches, Revelation packages) and a node's
// breakpoint children are not folded.
// BOOKING (the vote, AIEngine.cpp): a folded twin never becomes a candidate, so its K cells are not run. To keep the
// vote's budget tests reading what they would have read, the vote books, per round search, the K cells of the twin that
// search would have returned (ExclFoldBookTarget: the best-valued excluded candidate a twin of which was folded, when it
// is at least as good as what the search returned), at its base's 1x cell units, once per candidate per vote.
// Verify (MTG_NCK_EXCL_FOLD_VERIFY=1, wins over the fold): nothing is skipped (play is exactly today's); the hits are
// recorded and the vote prints "[nc-k]   exclfold verify ..." when a round search RETURNED a plan the fold would have
// skipped, with the excluded candidate's value on that world beside the returned value.
inline bool ExclFoldOn()
{
    static const bool on = EnvOn("MTG_NCK_EXCL_FOLD");   // DEFAULT OFF
    return on;
}
inline bool ExclFoldVerifyOn()
{
    static const bool on = EnvOn("MTG_NCK_EXCL_FOLD_VERIFY");   // DEFAULT OFF (diagnostic)
    return on;
}
// The pass root's record of excluded plans' post-apply states. Tiny (one entry per excluded root plan), so a linear
// scan; the first excluded plan to reach a state names it. Pure; unit-tested with int keys.
template <class Key>
struct ExclStateSet
{
    std::vector<std::pair<Key, std::string>> st;
    bool empty() const { return st.empty(); }
    void Record(const Key& k, const std::string& excluded_key)
    {
        for (const auto& e : st) { if (e.first == k) { return; } }
        st.emplace_back(k, excluded_key);
    }
    const std::string* Find(const Key& k) const
    {
        for (const auto& e : st) { if (e.first == k) { return &e.second; } }
        return nullptr;
    }
};
// What the pass root does with an admitted plan after its apply. kNone: score it as today. kFold: skip it (the
// excluded plan's line). kVerify: score it as today, but record the hit. Every premise is required: the fold armed
// (root of a decision under an exclude filter, flag or verify on), the plan one the post-apply dedup may skip, its
// apply ran to the end (not a pending node) and spent no unit, and its post-apply key is an excluded plan's. Pure.
enum class ExclAct { kNone, kFold, kVerify };
inline ExclAct ExclFoldAct(bool armed, bool verify, bool dup_skippable, bool complete, bool unit_clean, bool hit)
{
    if (!armed || !dup_skippable || !complete || !unit_clean || !hit) { return ExclAct::kNone; }
    return verify ? ExclAct::kVerify : ExclAct::kFold;
}
// THE COMPLETE-WORLD BOUND CHECK (MTG_NCK_COMPLETE_BOUND_CHECK, LOG ONLY; idea N3's instrument, docs/design/
// duel-idea-nck-stage2.md section 4). N3 would fold every candidate's cell on a world whose OWN stage-1 search was
// complete (no candidate can beat the world's best there: a cell searches ONE root plan of the same root at the same
// depth). In 140 traced votes 94 cells did beat their world's own result, so before any lever this check prints, for
// every world whose own search reads complete, each candidate cell that beats it, with both searches' evidence.
// Play is unchanged; arming it keeps the vote on the sequential path (as MTG_NCK_TRACE does), which DuelParWorlds.h
// proves plays the same.
inline bool CompleteBoundCheckOn()
{
    static const bool on = EnvOn("MTG_NCK_COMPLETE_BOUND_CHECK");   // DEFAULT OFF (diagnostic)
    return on;
}
// One stage-1 world search's completeness evidence. `want` = the depth asked, `reached` = the depth of the line it
// returned, `fit` = its last FIT rollout pass depth (t_fit_depth; 0 = none), `used` / `limit` = its budget, `trunc` /
// `binds` = the truncation events (TurnSolver::TruncEvents) and binding budget tests (budgetbind::t_binds) it booked.
inline thread_local long long t_run_used = 0, t_run_limit = 0;   // the last NC-K stage-1 `run` search's budget (log only)
struct SearchRec
{
    bool known = false;
    int want = 0, reached = 0, fit = 0;
    long long used = 0, limit = 0;
    unsigned long long trunc = 0, binds = 0;
    // The vote's own completeness notion (RescoreSameSearch) at the depth ASKED and at the depth REACHED (the cells run
    // at the reached depth), and the strict reading: that, plus no truncation event and no binding budget test at all.
    bool CompleteAsked() const { return known && RescoreSameSearch(want, reached, fit, used, limit); }
    bool CompleteReached() const { return known && RescoreSameSearch(reached, reached, fit, used, limit); }
    bool Strict() const { return CompleteReached() && trunc == 0 && binds == 0; }
};
// Does a cell valued `cell` beat the world's own best `own` (both win turns; < 0 or > max_turns = no win)? A no-win
// beats nothing; a win beats a no-win or a later win. Pure; unit-tested.
inline bool BeatsWorld(int cell, int own, int max_turns)
{
    if (cell < 0 || cell > max_turns) { return false; }
    const bool own_wins = own >= 0 && own <= max_turns;
    return !own_wins || cell < own;
}
// The booking target for one round search on world k. `hit_vals[i]` is the value on world k of the i-th excluded
// candidate a twin of which the search folded (-1 unknown / absent, > max_turns no win), `ret_win` what the search
// returned (> max_turns or < 0: no win). Today's search would have returned the best such twin (its value there IS its
// base's) when it is a win no worse than the returned line: returns that index (the lowest on a tie), else -1. Pure.
inline int ExclFoldBookTarget(const std::vector<int>& hit_vals, int ret_win, int max_turns)
{
    int best = -1;
    for (std::size_t i = 0; i < hit_vals.size(); ++i)
    {
        const int v = hit_vals[i];
        if (v < 0 || v > max_turns) { continue; }
        if (best < 0 || v < hit_vals[static_cast<std::size_t>(best)]) { best = static_cast<int>(i); }
    }
    if (best < 0) { return -1; }
    const bool ret_wins = ret_win >= 0 && ret_win <= max_turns;
    if (ret_wins && hit_vals[static_cast<std::size_t>(best)] > ret_win) { return -1; }
    return best;
}
// Which (candidate, sample) values to re-score: `fdepth[c][k]` is the FIT rollout depth behind `values[c][k]` (0 =
// unknown or no pass). On each sample, every present candidate (values >= 0) with a known depth below the deepest known
// depth among that sample's present candidates gets one target, floored at that deepest depth. Unknown depths neither
// set the bar nor get a target. Sample-major order (k, then c), so a caller installs each sample once.
struct FidelityTarget { std::size_t c; std::size_t k; int floor; };
inline std::vector<FidelityTarget> FidelityTargets(const std::vector<std::vector<int>>& fdepth,
                                                   const std::vector<std::vector<int>>& values)
{
    std::vector<FidelityTarget> out;
    std::size_t K = 0;
    for (const std::vector<int>& v : values) { K = std::max(K, v.size()); }
    for (std::size_t k = 0; k < K; ++k)
    {
        auto depth_of = [&](std::size_t c) -> int
        {
            if (c >= values.size() || k >= values[c].size() || values[c][k] < 0) { return 0; }
            if (c >= fdepth.size() || k >= fdepth[c].size()) { return 0; }
            return std::max(0, fdepth[c][k]);
        };
        int top = 0;
        for (std::size_t c = 0; c < values.size(); ++c) { top = std::max(top, depth_of(c)); }
        if (top <= 0) { continue; }
        for (std::size_t c = 0; c < values.size(); ++c)
        {
            const int d = depth_of(c);
            if (d > 0 && d < top) { out.push_back({ c, k, top }); }
        }
    }
    return out;
}

// ONE CANDIDATE'S VALUE ON ONE SAMPLE, from the search with its root restricted to that candidate (`want`): `got` is
// the root key of the line the search returned, `admitted` the plans the root filter admitted.
//  * got == want: the line's win turn.
//  * got == "<none>" and the root admitted the plan: NO WIN on this sample (max_turns + 1). FSLineWin keeps a line only
//    for a plan that wins inside the horizon (its best starts at max_turns + 1, empty), so a playable plan that wins
//    nowhere on this sample comes back as no line at all. It is a sample on which the plan LOSES or stalls -- the
//    sweeper-shaped failure the K aggregate exists to count -- not a plan "not playable on this sample". (Defect found
//    in the fixed-key K = 4 runs, 2026-12-12: these were scored -1 = absent and the candidate dropped; in a decision
//    where one sample loses whatever it does, EVERY candidate was dropped and sample 0's answer played by default.)
//  * otherwise -1, ABSENT: the root never admitted the plan (it names a card only another sample drew, e.g. a card a
//    cantrip in the plan draws), or the search returned a different root (a filter leak; traced under MTG_NCK_TRACE).
inline int SampleValue(const std::string& want, const std::string& got, int win_turn, int admitted, int max_turns)
{
    if (got == want) { return win_turn; }
    if (got == "<none>" && admitted > 0) { return max_turns + 1; }
    return -1;
}

// A WORLD THAT DID NOT OFFER A LINE THE SIDE'S OWN VIEW OFFERS (logs/duel/rootkey-unpayable.md section 3). `v` is
// candidate c's value on world k (SampleValue: -1 = absent), `v0` its value on world 0, the side's own view of the real
// state. A root plan is built from the side's own hand and board, which every world shares; when world 0 offers it and
// world k does not, what differs is something only that world holds (its forecast of the opponent, its sampled library
// order feeding a provider rule or an axis width). That is that world's OUTCOME, not proof the line is illegal: it was
// scored -1 and the candidate DROPPED, so one world's enumeration quirk removed a line legal in the real game
// (S7__Cyclone__MBurn__02 seq 63, three Seething Song + Cyclone lines). Now it scores no-win there (the pessimistic
// value, so it can only lose the vote on that world). A plan world 0 does not offer stays absent: it names something
// the real view does not have.
inline int AbsentAsNoWin(int v, int k, bool v0_known, int v0, int max_turns)
{
    return (v < 0 && k > 0 && v0_known && v0 >= 0) ? max_turns + 1 : v;
}
// THE IDLE PASS AS A LINE (same section). The vote keeps a candidate only with a line to play, and a candidate's line is
// taken only from a search whose root returned it -- which a no-win search never does (FSLineWin returns no line). The
// idle pass is rarely a world's own proposal, so a pass that won nowhere had no line and was DROPPED as "not playable
// on every world" (S7__MBurn__Cyclone__00 seq 72, __02 seq 51), against the USER hard rule that "do nothing more" is
// always an option at every search root. Its line is this: no land, no cast, this phase only.
inline TurnSolver::SearchLine PassLine(bool is_pre_combat, int max_turns)
{
    TurnSolver::SearchLine l;
    l.win_turn = max_turns + 1;
    TurnSolver::PhasePlan pp;
    pp.is_pre_combat = is_pre_combat;
    pp.plan.land_decided = true;   // "do nothing more": the drop deliberately not made
    l.phases.push_back(std::move(pp));
    return l;
}

// THE LAND-ONLY TWIN (MTG_NCK_LAND_TWIN, DEFAULT ON, =0 off; logs/duel/s7fix-ce.md item 1). The vote's candidates are the
// worlds' own proposals, the idle pass and the budget-staged completeness rounds. "Play the land, do nothing more" is a
// root plan of every world whose land drop is open (EnumeratePlansWithLand's per-land idle baseline), but it reaches the
// vote only when some world PROPOSES it, and a world proposes only its single best line. So the idle pass was always
// scored and its land-drop twin often never was: S7__Cyclone__EE__01 r4 seq 48 (Cyclone held a Scalding Tarn) had the
// candidates {Tarn + crack + Curator cycle}, {Tarn + crack + Brainsurge + Curator}, and <pass>; "play the Tarn, hold it"
// was never scored, and <pass> won 8/8 against the crack line's 7/8 -- the free land drop went with it. The twin of a
// proposal is that proposal's land decision with nothing after it: the land and every land sub-decision the idle
// baseline carries (fetch target, face, library top / graveyard source, the entry pin, a land-drop exchange pin, the
// float-the-old-City keep) and none of the plan's actions or plan-level axes. Each distinct twin of a proposal is ADDED
// as a candidate and scored on every world like any other. COMPLETENESS (budget re-pricing): it adds a candidate the
// completeness rounds would reach at an unlimited budget, removes nothing, and the idle pass stays.
inline bool LandTwinOn()
{
    static const bool on = EnvOn("MTG_NCK_LAND_TWIN", true);
    return on;
}
// The land-only twin of `p` (true), or false when `p` plays no land up front or is itself land-only (the twin would be
// `p`'s own key). `kFloatCity` = kLegendKeepNewFloatCity (SpellEffects.h), the one legend_keep_turn value the idle
// baseline carries (add_for_land_x's float_old_city).
inline bool LandOnlyTwin(const TurnSolver::Plan& p, TurnSolver::Plan& out)
{
    constexpr std::int8_t kFloatCity = 0x03;
    if (!p.land_decided || p.land_to_play.empty()) { return false; }
    TurnSolver::Plan t;
    t.value = 0;
    t.land_decided = true;
    t.land_to_play = p.land_to_play;
    t.fetch_target = p.fetch_target;
    t.land_face = p.land_face;
    t.land_from_top = p.land_from_top;
    t.land_from_gy = p.land_from_gy;
    t.rad_mode = p.rad_mode;
    t.land_exchange_pin = p.land_exchange_pin;
    if (p.legend_keep_turn == kFloatCity) { t.legend_keep_turn = kFloatCity; }
    if (RootKey(t) == RootKey(p)) { return false; }
    out = std::move(t);
    return true;
}
// The twin as a line to play when it is picked with no scored line of its own (it won on no world): the land, nothing
// more, this phase only (PassLine's shape).
inline TurnSolver::SearchLine LandTwinLine(const TurnSolver::Plan& twin, bool is_pre_combat, int max_turns)
{
    TurnSolver::SearchLine l;
    l.win_turn = max_turns + 1;
    TurnSolver::PhasePlan pp;
    pp.is_pre_combat = is_pre_combat;
    pp.plan = twin;
    l.phases.push_back(std::move(pp));
    return l;
}

// THE LAND-SWAP TWIN's pieces (s11fix-vote2 item A; AIEngine NC-K, MTG_NCK_LAND_SWAP). Pure; unit-tested.
// The mana-base decision of a plan: which land, which fetch target, which face / entry mode (a shock paid or tapped), and
// how its fetch is cracked inside the plan (the crack activations' count and the land-search pins). Two plans in the same
// group are the same land choice; the swap offers one plan per OTHER group.
inline std::string LandSwapGroup(const TurnSolver::Plan& p)
{
    std::string g = p.land_to_play;
    g += ">" + p.fetch_target;
    g += "/" + p.land_face;
    g += " rad" + std::to_string(p.rad_mode);
    int cracks = 0;
    for (const Action& a : p.actions) { if (TurnSolver::IsLandSearchActivation(a)) { ++cracks; } }
    g += " cr" + std::to_string(cracks);
    for (int x : p.land_search_pins) { g += "," + std::to_string(x); }
    return g;
}
struct LandSwapCand
{
    TurnSolver::Plan plan;
    std::string group;   // LandSwapGroup(plan)
    int rank = 1;        // 0 a basic land, 1 another land, 2 a fetch (another fetch, target or crack)
};
// One candidate per group (the first in enumeration order), basics first, then other lands, then fetches; the order
// within a rank is the root enumeration's (the provider's own land order).
inline std::vector<LandSwapCand> LandSwapOrder(std::vector<LandSwapCand> in)
{
    std::vector<LandSwapCand> out;
    for (LandSwapCand& c : in)
    {
        bool dup = false;
        for (const LandSwapCand& o : out) { if (o.group == c.group) { dup = true; break; } }
        if (!dup) { out.push_back(std::move(c)); }
    }
    std::stable_sort(out.begin(), out.end(), [](const LandSwapCand& a, const LandSwapCand& b) { return a.rank < b.rank; });
    return out;
}

// THE AGGREGATE (one candidate's values on the K samples; win turn, max_turns + 1 = no win in that sample).
// Order: (1) more samples with a win -- the duel's outcome is win / loss, and a sample with no win is the sweeper-shaped
// failure (the plan dies or stalls in that world); (2) then the lower mean win turn, no-win counted as max_turns + 1 (the
// search's own scale: sooner is better, and it is the K = 1 objective when K = 1); then the exact-tie order (Pick): the
// later death in the samples not won (below; the caller measures it only for candidates tied on (1) and (2)), the land
// key, the root plan's realised cost, then the candidate order (sample 0's answer first, i.e. the K = 1
// choice wins exact ties). Weights (likelihood of each sample, default 1) multiply each sample's contribution to every sum.
// (3a) THE DEATH-TURN TIE-BREAK (MTG_DUEL_DEATH_RANK, part of the D-7 valuation; USER ruled ON 2026-12-26: "We should
// try to survive as long as possible"): among candidates EXACTLY tied on (1) and (2), the one that SURVIVES LONGER in
// the samples it does not win ranks first -- the weighted sum, over each candidate's no-win samples, of the turn it
// dies on there (SurvivalTurn). Without it every no-win sample counted the same whatever the death turn, so the
// K = 1 root's DR ordering never reached the K-sample choice. A RANKING only: it never outranks a difference in samples
// won or mean win turn, and it removes no candidate (the idle pass stays scored on every sample). `surv` empty (or a
// sample missing) = alive at the horizon (max_turns + 1), so a candidate without survival data is never ranked down.
// (3a') THE ALIVE COUNT (s10fix-nowin item 1; MTG_NCK_NOWIN_SURVIVAL, DEFAULT ON; USER 2026-12-31: "Even if none find the
// win the longer you can survive the better chance you have of turning things around."). Inside (3a), before the summed
// survival turn: the weighted count of no-win samples in which the candidate is still ALIVE after the opponent's forecast
// turn -- its survival turn is later than `now` (the turn being decided; SurvivalTurn(d) = d means "dies on the opponent's
// turn after our turn d", so d == now is death on the very next forecast turn, and own death is 0). A summed death turn
// alone would trade a world lost NOW for a later death elsewhere (one world dead next turn + one alive to the cap beat two
// worlds alive one more turn). Counted only when the caller passes `now` >= 0; a sample without survival data reads alive
// (max_turns + 1), exactly as the summed key reads it.
struct Agg
{
    double wins = 0.0;   // weighted count of samples with a win
    double sum = 0.0;    // weighted sum of win turns (no win = max_turns + 1)
    double surv = 0.0;   // weighted sum, over the no-win samples, of the survival turn (higher = survives longer)
    double alive = 0.0;  // weighted count of no-win samples alive after the forecast turn (survival turn > now; `now` >= 0)
};
inline Agg Aggregate(const std::vector<int>& wt, int max_turns, const std::vector<double>& w = {},
                     const std::vector<int>& surv = {}, int now = -1)
{
    Agg a;
    for (std::size_t k = 0; k < wt.size(); ++k)
    {
        const double wk = k < w.size() ? w[k] : 1.0;
        const int v = wt[k] > max_turns ? max_turns + 1 : wt[k];
        if (v <= max_turns) { a.wins += wk; }
        else
        {
            const int st = k < surv.size() ? std::min(surv[k], max_turns + 1) : max_turns + 1;
            a.surv += wk * st;
            if (now >= 0 && st > now) { a.alive += wk; }
        }
        a.sum += wk * v;
    }
    return a;
}
inline bool Better(const Agg& a, const Agg& b)
{
    constexpr double eps = 1e-9;
    if (a.wins > b.wins + eps) { return true; }
    if (a.wins < b.wins - eps) { return false; }
    if (a.sum < b.sum - eps) { return true; }
    if (a.sum > b.sum + eps) { return false; }
    if (std::abs(a.alive - b.alive) > eps) { return a.alive > b.alive; }
    return a.surv > b.surv + eps;
}
// (1) and (2) alone: the candidates the death-turn tie-break can separate (the caller computes survival only for these).
inline bool TiedOnWinTurns(const Agg& a, const Agg& b)
{
    constexpr double eps = 1e-9;
    return std::abs(a.wins - b.wins) <= eps && std::abs(a.sum - b.sum) <= eps;
}
// THE SURVIVAL TURN of one no-win sample, from the graded no-win leaf key (TurnSolver::LastCommittedTieBreak, lower =
// better) of the line the side's own lookahead commits on that sample with its root restricted to the candidate:
//   * kTbOwnDeath (the line kills us in our own turn): 0, the worst -- the root's OWN DEATH RANKS LAST;
//   * kTbOppDeathBase - d (DR: the line dies on the opponent's notional turn after our turn d): d;
//   * anything else -- a graded live leaf (alive at the horizon), a win the lookahead found, or no measurement
//     (kTbInvalid: an aborted / ungraded line, or no plan admitted): max_turns + 1, i.e. no evidence of a death.
// The constants mirror leafeval's (static_assert in TurnSolver.cpp).
inline constexpr long long kTbInvalid = 9223372036854775807LL;          // == leafeval::kInvalid
inline constexpr long long kTbOwnDeath = kTbInvalid - 1;                 // == leafeval::kOwnDeath
inline constexpr long long kTbOppDeathBase = kTbInvalid - (1LL << 20);   // == leafeval::kOppDeathBase
inline int SurvivalTurn(long long tb, int max_turns)
{
    if (tb == kTbOwnDeath) { return 0; }
    if (tb <= kTbOppDeathBase && tb >= kTbOppDeathBase - 1000) { return std::min(static_cast<int>(kTbOppDeathBase - tb), max_turns + 1); }
    return max_turns + 1;
}
// DECKED IS A DEATH (MTG_DECKED_IS_DEATH, heurarm DECKED_IS_DEATH; DEFAULT ON, =0 restores the old reading;
// logs/duel/dr-horizon.md). The leaf key a rollout publishes at its loop head when the line handed to it has already lost
// us the game by a draw from an empty library (GameState::player_lost_on_draw, CR 704.5b). That check ran BEFORE the
// loop head's own-death check and published kInvalid, which SurvivalTurn above reads as max_turns + 1 -- "alive at the
// cap", the BEST survival -- so a line that decked itself outranked every line that dies later. It is our own loss in
// our own turn, so it now reads as the own-death check beside it reads every other self-loss: kOwnDeath (survival 0).
// Only where own death is live (every duel side; own_death_live goldfish decks) and the loss stands (`self_lost`:
// SelfHasLost, which honours a can't-lose lock) and the opponent has not lost too. Every other case keeps kInvalid.
// A deck-out at a turn CROSSING (the draw step, an upkeep draw) never reaches this: SimulateEndAndStartNextTurn returns
// false there and the DR exit publishes its death-turn key.
inline long long DeckedLeafKey(bool lever, bool own_death_live, bool self_lost, bool opp_lost)
{
    return (lever && own_death_live && self_lost && !opp_lost) ? kTbOwnDeath : kTbInvalid;
}
inline bool DeckedIsDeathOn()
{
    static const bool env = EnvOn("MTG_DECKED_IS_DEATH", true);   // DEFAULT ON (dr-horizon); =0 disables
    return heurarm::Flag(heurarm::DECKED_IS_DEATH, env);
}
// 8 RACK STAGE 2 A1 (AIEngine::BlindChooseOutcome, MTG_DUEL_PICK_K): the K-sample no-win tie-break of the duel
// hidden-hand pick. `tb[c][k]` = candidate c's graded tie-break on sample k (lower = better; won / dead samples carry
// the sentinels min / max). Returns, per candidate, the sum over samples of its rank there (how many candidates had a
// strictly lower tie-break on that sample): Pick's `cost` key (3c). With one sample it is exactly the sample-0 rank the
// single-sample rule used. Ranks, never raw sums, so a sentinel cannot overflow and no sample outweighs another.
inline std::vector<int> RankSumCost(const std::vector<std::vector<long long>>& tb)
{
    const std::size_t n = tb.size();
    std::vector<int> cost(n, 0);
    for (std::size_t i = 0; i < n; ++i)
    {
        for (std::size_t k = 0; k < tb[i].size(); ++k)
        {
            for (std::size_t j = 0; j < n; ++j)
            { if (k < tb[j].size() && tb[j][k] < tb[i][k]) { ++cost[i]; } }
        }
    }
    return cost;
}
// Index of the best candidate (values[c][k]). THE EXACT-TIE ORDER (int12 integration, the parent's ruling 2026-12-28:
// a death turn is a valuation difference, not an order among equals), after (1) samples won and (2) summed win turn:
//   (3a) the later death in the samples not won -- the DR DEATH-TURN key (`surv`, Agg::surv; MTG_DUEL_DEATH_RANK);
//   (3b) the lower `tie[c]` -- the LAND KEY (the root's own land-drop ORDER among equal plans, LandTieKey);
//   (3c) the lower `cost[c]` -- the ROOT PLAN'S REALISED COST (CostTieKey(0, ...): a dropped cast, then life spent
//        for nothing);
//   (3d) the lower index (the candidate order: sample 0's answer first).
// -1 when there is none. `tie` / `cost` empty (or shorter than `values`) = every key 0. `surv[c][k]` = candidate c's
// survival turn on sample k (read on its no-win samples only); empty / short = alive everywhere (no effect). A tie
// vector built as CostTieKey(land, ...) with no `cost` still orders land first, then the cost bits, as before.
//   (3a') inside (3a), before the summed survival turn: the count of no-win samples ALIVE after the forecast turn
//        (Agg::alive; only when `now` >= 0 -- the NC-K vote passes it under MTG_NCK_NOWIN_SURVIVAL);
//   (3c') after (3c), before the candidate order: the higher `dmg[c]` -- the root plan's COMMITTED FUTURE DAMAGE to the
//        opponent (CommittedFutureDamage: a suspended burn spell; MTG_NCK_FUTURE_DMG_TIE); empty = every key 0.
inline int Pick(const std::vector<std::vector<int>>& values, int max_turns, const std::vector<double>& w = {},
                const std::vector<int>& tie = {}, const std::vector<std::vector<int>>& surv = {},
                const std::vector<int>& cost = {}, const std::vector<int>& dmg = {}, int now = -1)
{
    constexpr double eps = 1e-9;
    int best = -1;
    Agg ba;
    auto key = [&](std::size_t c) { return c < tie.size() ? tie[c] : 0; };
    auto ckey = [&](std::size_t c) { return c < cost.size() ? cost[c] : 0; };
    auto dkey = [&](std::size_t c) { return c < dmg.size() ? dmg[c] : 0; };
    static const std::vector<int> kNone;
    for (std::size_t c = 0; c < values.size(); ++c)
    {
        const Agg a = Aggregate(values[c], max_turns, w, c < surv.size() ? surv[c] : kNone, now);
        bool take = best < 0;
        if (!take)
        {
            const std::size_t b = static_cast<std::size_t>(best);
            if (!TiedOnWinTurns(a, ba))
            {
                take = a.wins > ba.wins + eps || (std::abs(a.wins - ba.wins) <= eps && a.sum < ba.sum - eps);   // (1), (2)
            }
            else if (std::abs(a.alive - ba.alive) > eps) { take = a.alive > ba.alive; }                          // (3a')
            else if (std::abs(a.surv - ba.surv) > eps) { take = a.surv > ba.surv; }                              // (3a)
            else if (key(c) != key(b)) { take = key(c) < key(b); }                                               // (3b)
            else if (ckey(c) != ckey(b)) { take = ckey(c) < ckey(b); }                                           // (3c)
            else { take = dkey(c) > dkey(b); }                                                                   // (3c')
        }
        if (take) { best = static_cast<int>(c); ba = a; }
    }
    return best;
}

// THE SOUND BOUND OF THE CROSS-EVALUATION (MTG_NCK_BOUND, DEFAULT ON, =0 scores every candidate on every sample as
// before; logs/duel/slow-cases.md). Stage 2 scores each candidate on every sample with a full decision budget, and
// those restricted searches are 55-67% of a duel side's real-turn search units (set6, census, int10). Pick is
// lexicographic -- samples won, then the sum of win turns (no win = max_turns + 1), then tie keys -- so a candidate
// whose BEST POSSIBLE aggregate is still strictly worse than a fully scored candidate's can never be played, whatever
// its unscored samples hold. Its best case: every unscored sample a win on the current turn `now` (no line wins earlier
// than the turn being decided). Such a candidate is dropped without its remaining searches. An exact tie with the
// leader is NOT strictly worse, so it is kept (the land-drop / value tie keys still see it). A candidate already absent
// on a sample (-1) is dropped by the aggregate anyway, so its remaining searches are skipped too. Pure; unit-tested
// (test/unit/test_duel_nck.cpp). `known[k]` != 0: values[k] is final (the sample's own proposal, or scored).
inline Agg BestCase(const std::vector<int>& vals, const std::vector<char>& known, int now, int max_turns)
{
    Agg a;
    for (std::size_t k = 0; k < vals.size(); ++k)
    {
        const bool kn = k < known.size() && known[k] != 0;
        const int v = kn ? (vals[k] > max_turns ? max_turns + 1 : vals[k]) : now;
        if (v <= max_turns) { a.wins += 1.0; }
        a.sum += v;
    }
    return a;
}
// Strictly better on (1) samples won and (2) summed win turn ONLY. The bound must not read Agg::surv (the DR death-turn
// key, (3a)): BestCase cannot know an unscored sample's survival, and a candidate tied with the leader on (1) and (2)
// still reaches the exact-tie keys (3a)-(3d). Using Better here (which reads surv) dropped every exact (1)(2) tie
// whenever the leader had a no-win sample (int12c unit test, 2026-12-28).
inline bool BetterOnWinTurns(const Agg& a, const Agg& b)
{
    constexpr double eps = 1e-9;
    if (a.wins > b.wins + eps) { return true; }
    if (a.wins < b.wins - eps) { return false; }
    return a.sum < b.sum - eps;
}
inline bool CannotBeat(const Agg& lead, const std::vector<int>& vals, const std::vector<char>& known, int now, int max_turns)
{
    for (std::size_t k = 0; k < vals.size() && k < known.size(); ++k)
    {
        if (known[k] != 0 && vals[k] < 0) { return true; }   // absent somewhere: never in the aggregate
    }
    return BetterOnWinTurns(lead, BestCase(vals, known, now, max_turns));
}

// THE K-SAMPLE RESOLUTION PICK (s7fix-cyc item 2; AIEngine::BlindChooseDrawSpell under MTG_DUEL_CHOOSER_K). A choice the
// real resolution makes after its reveal -- Brainstorm's put-back, Ponder's disposition -- was valued on ONE blind sample
// by its win turn, ties to candidate 0 (the provider's order). On a sample where nothing wins, or where every candidate
// wins in the same round, that rule has no power: S7__MBurn__Cyclone__00 seq 44 put Street Wraith on top of a same-turn
// Unpredictable Cyclone walk (a guaranteed miss), because putting back the non-creatures instead (the walk then hits the
// sampled next creature, an Eldrazi about 5 times in 8) tied it on the one sample. Here every candidate is scored on the
// SAME K samples (common random numbers) and the pick is Pick's order: samples won (the win probability, USER
// 2026-12-26), then the sum of win turns; an exact tie to the lower index, so candidate 0 keeps a tie. `value(r, k)` =
// candidate r's win turn on sample k (> max_turns = no win). `v00` = value(0, 0) when the caller already has it (-1 =
// not). The sound bound (CannotBeat, MTG_NCK_BOUND's argument) stops a candidate's remaining samples once even a win on
// the current turn on each of them cannot beat the leader -- it never changes the pick. `vals` (optional) receives every
// scored value (-1 = not scored: bounded). K = 1 is the single-sample rule exactly (minimum win turn, ties to the first).
// duel-speed7 (MTG_DUEL_CHOOSER_STOP, DEFAULT ON: a SOUND early stop, the pick never changes). THE LAST CANDIDATE ALREADY
// WON, ROBUSTLY. `v` / `known`: the last candidate's values so far; `lead_v`: the fully scored leader's. Each unscored sample
// is filled with the last candidate's WORST case (no win, max_turns + 1). True when that worst case is strictly better than
// the leader on (1) samples won and (2) summed win turn, AND stays strictly better with any single sample left out of both
// (common random numbers). (1)(2) are sample-wise monotone, so the real values -- at least as good on every sample -- are
// better too, on all K and on every K - 1 subset: the pick is the last candidate whatever its unscored samples hold, and no
// one-sample reading (s10fix-cyc2's nck::RestsOnOneSample, the Ponder hint) could call the preference fragile either. Pure.
inline bool LastCandidateDecided(const std::vector<int>& v, const std::vector<char>& known, const std::vector<int>& lead_v,
                                 int max_turns)
{
    if (v.size() != lead_v.size() || v.size() < 2 || known.size() != v.size()) { return false; }
    std::vector<int> worst(v.size(), max_turns + 1);
    for (std::size_t k = 0; k < v.size(); ++k)
    {
        if (lead_v[k] < 0) { return false; }
        if (known[k] != 0) { if (v[k] < 0) { return false; } worst[k] = v[k]; }
    }
    if (!BetterOnWinTurns(Aggregate(worst, max_turns), Aggregate(lead_v, max_turns))) { return false; }
    std::vector<int> wk, lk;
    for (std::size_t j = 0; j < v.size(); ++j)
    {
        wk.clear();
        lk.clear();
        for (std::size_t i = 0; i < v.size(); ++i) { if (i != j) { wk.push_back(worst[i]); lk.push_back(lead_v[i]); } }
        if (!BetterOnWinTurns(Aggregate(wk, max_turns), Aggregate(lk, max_turns))) { return false; }
    }
    return true;
}
// `stop_last` (MTG_DUEL_CHOOSER_STOP; the caller reads the flag, false = the old loop exactly): the LAST candidate's
// remaining samples are skipped once LastCandidateDecided holds (it is the pick). Its unscored entries stay -1 in `vals`.
template <class F>
inline int PickOverSamples(int count, int K, int now, int max_turns, F&& value, int v00 = -1,
                           std::vector<std::vector<int>>* vals = nullptr, bool stop_last = false)
{
    int lead_c = -1;
    Agg lead;
    std::vector<int> lead_v;
    if (vals != nullptr) { vals->assign(static_cast<std::size_t>(std::max(0, count)), std::vector<int>(static_cast<std::size_t>(std::max(1, K)), -1)); }
    for (int r = 0; r < count; ++r)
    {
        std::vector<int> v(static_cast<std::size_t>(std::max(1, K)), max_turns + 1);
        std::vector<char> known(v.size(), 0);
        bool cut = false;
        for (int k = 0; k < K; ++k)
        {
            const int x = (r == 0 && k == 0 && v00 >= 0) ? v00 : value(r, k);
            v[static_cast<std::size_t>(k)] = x;
            known[static_cast<std::size_t>(k)] = 1;
            if (vals != nullptr) { (*vals)[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] = x; }
            if (lead_c >= 0 && k + 1 < K && CannotBeat(lead, v, known, now, max_turns)) { cut = true; break; }
            if (stop_last && lead_c >= 0 && r + 1 == count && k + 1 < K && LastCandidateDecided(v, known, lead_v, max_turns))
            { return r; }
        }
        if (cut) { continue; }
        const Agg a = Aggregate(v, max_turns);
        if (lead_c < 0 || Better(a, lead)) { lead = a; lead_c = r; lead_v = v; }
    }
    return lead_c;
}

// A PREFERENCE THAT RESTS ON ONE SAMPLE (s10fix-cyc2 item 2; the Ponder hint, MTG_DUEL_PONDER_HINT). `p` and `o` are two
// candidates' values on the SAME K samples (PickOverSamples' `vals` rows; > max_turns = no win). The preference of `p`
// over `o` rests on one sample when it is not strictly Better on all K (an exact tie), or when leaving out SOME single
// sample k (from both: common random numbers) leaves `p` no longer strictly Better than `o` by PickOverSamples' order
// (samples won, then summed win turns, Aggregate / Better). That is the USER's "one bad future case": one sampled
// library or opposing hand carries the whole difference. False when K < 2, the rows differ in length, or any value was
// not scored (-1: PickOverSamples' sound bound cut the loser, which already proves it cannot catch up -- decisive).
inline bool RestsOnOneSample(const std::vector<int>& p, const std::vector<int>& o, int max_turns)
{
    if (p.size() != o.size() || p.size() < 2) { return false; }
    for (std::size_t k = 0; k < p.size(); ++k) { if (p[k] < 0 || o[k] < 0) { return false; } }
    if (!Better(Aggregate(p, max_turns), Aggregate(o, max_turns))) { return true; }
    std::vector<int> pk, ok;
    for (std::size_t k = 0; k < p.size(); ++k)
    {
        pk.clear();
        ok.clear();
        for (std::size_t j = 0; j < p.size(); ++j) { if (j != k) { pk.push_back(p[j]); ok.push_back(o[j]); } }
        if (!Better(Aggregate(pk, max_turns), Aggregate(ok, max_turns))) { return true; }
    }
    return false;
}

// ===================================================================================================================
// WIN PROBABILITY (MTG_DUEL_WINPROB, heurarm DUEL_WINPROB; DEFAULT OFF until its A/B; docs/design/duel-winprob.md).
// USER 2026-12-26: "Yes, what we are optimizing for here is not the same as goldfishing. We should be optimizing for win%
// not win turn." Per sample a root plan's value is its estimated win probability: a win inside the search (the line or
// its horizon rollout) = 1; otherwise the graded survival leaf the rollout published (TurnSolver.cpp leafeval: a death on
// the opponent's notional turn ranks by the turn it happens, later better; surviving to the game's turn cap ranks above
// every death). The aggregate is the MEAN over the samples; win turn is only a tie-break among equal win probability.
//
// THE PLATEAU SINK. When no sample's full-line search finds a win, AIEngine's fallback ranks the turn with
// SolveWithLookahead. Under the lever it runs that fallback on EVERY joint sample with this sink installed: the
// OUTERMOST SolveWithLookahead on the thread copies its committed pass's scored root candidates here (the plan, the win
// turn its rollout reached, the leaf key it published; a candidate that dies on the very next notional opponent turn is
// recorded as a death now). Nothing in the search reads the sink; it copies values the search computed anyway.
struct WpCand
{
    TurnSolver::Plan plan;
    int win = 0;                 // the rollout's win turn (> max_turns = no win)
    long long tb = 0;            // the leaf key (lower = better; roottrace::kInvalidTb = unmeasured)
};
inline thread_local std::vector<WpCand>* t_wp_sink = nullptr;

// The leaf key's encoding (mirrors TurnSolver.cpp leafeval; static_asserts there). Lower = better.
inline constexpr long long kWpInvalid    = 9223372036854775807LL;              // leafeval::kInvalid
inline constexpr long long kWpOwnDeath   = kWpInvalid - 1;                     // leafeval::kOwnDeath
inline constexpr long long kWpDeathBase  = kWpInvalid - (1LL << 20);           // leafeval::kOppDeathBase (- death turn)
inline constexpr long long kWpSurviveTop = kWpDeathBase - (1LL << 16);         // survived to the cap (- 1024 * own life + opp life)
// THE NO-WIN SCALE: the win probability a sample with no win in the horizon is worth at most (a line that survives to
// the game's turn cap in that sample). A death at turn t of the remaining (max_turns - now + 1) scales linearly from 0.
// Calibrated (docs/design/duel-winprob.md): P(win | no sample's search saw a win) = 3 of 102 such main-phase decisions
// (set6 probe_ctlint5 + the m2alap / dr duel A/Bs, 2026-12-26; 2 of 64 games). Kept below 1/K at K = 8, so one more
// sample won always outranks any survival difference.
inline constexpr double kWpNoWinScale = 0.05;
// One sample's estimated win probability from a scored line: `win` its win turn, `tb` its leaf key; -1 = unmeasured.
inline double WpValue(int win, long long tb, int now, int max_turns)
{
    if (win <= max_turns) { return 1.0; }
    if (tb == kWpInvalid) { return -1.0; }
    if (tb == kWpOwnDeath) { return 0.0; }
    const double span = static_cast<double>(std::max(1, max_turns - now + 2));
    if (tb > kWpSurviveTop + 2000)   // a death: tb = kWpDeathBase - turn
    {
        const long long t = kWpDeathBase - tb;
        if (t < 0 || t > 1000) { return 0.0; }
        return kWpNoWinScale * std::clamp(static_cast<double>(t - now + 1) / span, 0.0, 1.0) * 0.999;
    }
    return kWpNoWinScale;   // survived to the cap without a win
}
// Per-candidate aggregate: mean win probability over the measured samples, then (equal mean) the mean win turn of its
// winning samples (lower better), then the mean leaf key order is left to the candidate order (sample 0's own ranking
// first). `vals[c][k]` = {value, win}; value < 0 = unmeasured on sample k. A candidate measured on fewer than half the
// samples, or not on sample 0, is not a root decision (returns -1 for it). Pure; unit-tested (test_duel_winprob.cpp).
struct WpVal { double v = -1.0; int win = 0; int surv = -1; };   // surv: SurvivalTurn of the best record (-1 = none)
inline int WpPick(const std::vector<std::vector<WpVal>>& vals, int max_turns, std::vector<double>* means = nullptr)
{
    int best = -1;
    double bm = 0.0, bw = 0.0;
    if (means != nullptr) { means->assign(vals.size(), -1.0); }
    for (std::size_t c = 0; c < vals.size(); ++c)
    {
        const std::vector<WpVal>& row = vals[c];
        if (row.empty() || row[0].v < 0.0) { continue; }
        double sum = 0.0, wsum = 0.0;
        int n = 0, nw = 0;
        for (const WpVal& x : row)
        {
            if (x.v < 0.0) { continue; }
            sum += x.v; ++n;
            if (x.win <= max_turns) { wsum += x.win; ++nw; }
        }
        if (2 * n < static_cast<int>(row.size())) { continue; }
        const double m = sum / n;
        const double mw = nw > 0 ? wsum / nw : static_cast<double>(max_turns + 1);
        if (means != nullptr) { (*means)[c] = m; }
        constexpr double eps = 1e-9;
        if (best < 0 || m > bm + eps || (std::fabs(m - bm) <= eps && mw < bw - eps))
        { best = static_cast<int>(c); bm = m; bw = mw; }
    }
    return best;
}

// ===================================================================================================================
// THE NO-WIN SURVIVAL ORDER (s10fix-nowin item 1; MTG_NCK_NOWIN_SURVIVAL, heurarm NCK_NOWIN_SURVIVAL, DEFAULT ON, =0 the old
// order). USER 2026-12-31, on "when every world reads no win, should survival rank above the progress tie-break?":
// "Yes, certainly. Even if none find the win the longer you can survive the better chance you have of turning things
// around. We should try to stabilize by clearing their board, removing their combo etc. even if we are unlikely the win
// in the long term."
// When no world's own full-line search finds a win on a duel side's main 1, the NC-K vote has no proposal and the turn
// falls to the no-win fallback, which ranked it on sample 0 ALONE (one SolveWithLookahead): one world's death turn, and
// where that tied (every line dies on the same turn in that one world), plan.value -- the busier plan, e.g. a Presence
// draw (S10__Merfolk__EE__01 seq 62: Presence + Sterling Grove v=200 over Opalescence, a 4/4 blocker, v=100, at 3 life).
// Under the lever the fallback runs that search on EVERY joint sample (the plateau loop MTG_DUEL_WINPROB uses; its sink
// records each sample's scored root candidates) and SvPick orders sample 0's candidates by, over the samples each is
// measured on: (1) the share of samples with a win (a rollout win the full-line search did not prove); (2) the share of
// samples ALIVE after the opponent's forecast turn (a win counts alive); (3) the mean survival turn (SurvivalTurn of the
// published leaf: a death on the opponent's turn after our turn d = d, own death 0, alive at the horizon / ungraded =
// max_turns + 1; a win = max_turns + 1); (4) the winning samples' mean win turn (lower first). An exact tie on all four
// keeps sample 0's own answer (`prefer`: its ranking is the K = 1 order -- the graded leaf, the life twin, the dropped
// cast, the spare instant, then plan.value, i.e. the progress tie now ranks AFTER survival), then the lower index. A
// candidate not measured on sample 0 or on fewer than half the samples is not a root decision (WpPick's rule). ORDER only:
// every sample-0 candidate is scored on every sample; nothing is removed; the idle pass stays a candidate. Pure;
// unit-tested (test_s10fix_nowin.cpp).
inline bool NowinSurvivalOn()
{
    static const bool env = EnvOn("MTG_NCK_NOWIN_SURVIVAL", true);   // DEFAULT ON (USER-ruled 2026-12-31)
    return heurarm::Flag(heurarm::NCK_NOWIN_SURVIVAL, env);
}
struct SvAgg { int n = 0; double wins = 0.0, alive = 0.0, surv = 0.0, mwin = 0.0; };
inline SvAgg SvAggregate(const std::vector<WpVal>& row, int now, int max_turns)
{
    SvAgg a;
    double wsum = 0.0;
    int nw = 0;
    for (const WpVal& x : row)
    {
        if (x.v < 0.0) { continue; }
        ++a.n;
        if (x.win <= max_turns)
        {
            a.wins += 1.0; a.alive += 1.0; a.surv += max_turns + 1;
            wsum += x.win; ++nw;
            continue;
        }
        const int st = x.surv < 0 ? max_turns + 1 : std::min(x.surv, max_turns + 1);
        if (st > now) { a.alive += 1.0; }
        a.surv += st;
    }
    if (a.n > 0) { a.wins /= a.n; a.alive /= a.n; a.surv /= a.n; }
    a.mwin = nw > 0 ? wsum / nw : static_cast<double>(max_turns + 1);
    return a;
}
// < 0 = `a` ranks first, > 0 = `b` does, 0 = an exact tie on every survival key.
inline int SvCompare(const SvAgg& a, const SvAgg& b)
{
    constexpr double eps = 1e-9;
    if (std::fabs(a.wins - b.wins) > eps) { return a.wins > b.wins ? -1 : 1; }
    if (std::fabs(a.alive - b.alive) > eps) { return a.alive > b.alive ? -1 : 1; }
    if (std::fabs(a.surv - b.surv) > eps) { return a.surv > b.surv ? -1 : 1; }
    if (std::fabs(a.mwin - b.mwin) > eps) { return a.mwin < b.mwin ? -1 : 1; }
    return 0;
}
inline int SvPick(const std::vector<std::vector<WpVal>>& vals, int now, int max_turns, int prefer = -1,
                  std::vector<SvAgg>* aggs = nullptr)
{
    std::vector<SvAgg> ag(vals.size());
    std::vector<char> ok(vals.size(), 0);
    int best = -1;
    for (std::size_t c = 0; c < vals.size(); ++c)
    {
        const std::vector<WpVal>& row = vals[c];
        if (row.empty() || row[0].v < 0.0) { continue; }
        ag[c] = SvAggregate(row, now, max_turns);
        if (2 * ag[c].n < static_cast<int>(row.size())) { continue; }
        ok[c] = 1;
        if (best < 0 || SvCompare(ag[c], ag[static_cast<std::size_t>(best)]) < 0) { best = static_cast<int>(c); }
    }
    if (best >= 0 && prefer >= 0 && static_cast<std::size_t>(prefer) < vals.size() && ok[static_cast<std::size_t>(prefer)] != 0
        && SvCompare(ag[static_cast<std::size_t>(prefer)], ag[static_cast<std::size_t>(best)]) == 0)
    { best = prefer; }
    if (aggs != nullptr) { *aggs = std::move(ag); }
    return best;
}

// THE COMMITTED-FUTURE-DAMAGE TIE (s10fix-nowin item 2c; MTG_NCK_FUTURE_DMG_TIE, heurarm NCK_FUTURE_DMG_TIE, DEFAULT ON, =0
// the old order). USER 2026-12-31, on a suspended Rift Bolt tying the land-only plan and losing on list order: "Why does
// that happen? Don't we look ahead enough to see the damage? But yeah, if there is anything considering the damage we
// should be considering it for next turn." A suspend action is valued 0 (CollectActions: Action::eval = 0), so on a win
// turn / survival tie nothing separated "suspend the Rift Bolt" from "hold it": S10__MBurn__EE__00 seq 95 (r8: cand 3
// {Mountain + suspend Rift} identical to cand 1 {Mountain} on every world; cand 1 played; EE's Grove -> Opalescence then
// destroyed the Mountain and the held burn never resolved). Between candidates EXACTLY tied on every scored key, the root
// plan that commits more damage to the opponent's face for a later turn ranks first: the printed damage of each
// fixed-damage burn spell the plan SUSPENDS (it arrives at our next upkeep for free, beyond a land loss or a tapped-out
// turn; its target is decided at the arrival, the opponent's face by default). ORDER among exact ties only: it never
// outranks a measured difference, removes nothing, and picks nothing unscored.
inline bool FutureDamageTieOn()
{
    static const bool env = EnvOn("MTG_NCK_FUTURE_DMG_TIE", true);   // DEFAULT ON
    return heurarm::Flag(heurarm::NCK_FUTURE_DMG_TIE, env);
}
inline int CommittedFutureDamage(const TurnSolver::Plan& p)
{
    int dmg = 0;
    for (const Action& a : p.actions)
    {
        if (a.kind != Action::Kind::Suspend) { continue; }
        const CardDefinition* d = CardDatabase::Instance().Lookup(a.card_name);
        if (d == nullptr || d->tmpl != CardTemplate::DirectDamage || d->params.damage <= 0) { continue; }
        // Only a burn that can hit the opponent's face is a commitment of damage TO THE OPPONENT (Rift Bolt: any target).
        if (d->params.targeting != Targeting::Any && d->params.targeting != Targeting::Player) { continue; }
        dmg += d->params.damage;
    }
    return dmg;
}

// THE NO-WIN LAND-KEEP ORDER (idea-mburn item B, docs/design/duel-idea-mburn.md; MTG_SWL_NOWIN_LAND_KEEP, DEFAULT OFF: it
// moves play, so the parent's A/B decides). When main 1 plays land-only and main 2 is a one-world SolveWithLookahead, a
// plateau where every root row reads "no win" with the same graded leaf (DEATH_RANK's death turn included), the same own
// life (LIFE_TIE / the life twin) and the same later keys fell to plan.value, whose top for Midrange Burn was "tap both
// Mountains, sacrifice them to Fireblast, cast Incinerator" (v=2200): S11__MBurn__Stompy__01 seq 24-25 and
// S11__Stompy__MBurn__01 seq 40-41, Burn left on 0 lands with Chandra, Lavamancer and Price of Progress stranded, both
// games lost. Among candidates EXACTLY tied on every measured key with no win inside the horizon, the root plan that puts
// fewer of our battlefield LANDS into the graveyard or exile ranks first (Fireblast's alternative cost, a Fiery Islet or
// Wasteland sacrifice); plan.value breaks what is left. The same premise as the USER-accepted tie orders: keep what the
// search measured as worth nothing to spend. ORDER among exact no-win ties only: every candidate is still scored, a win
// row or any measured difference outranks it, nothing is removed.
// What counts: a land permanent we own that was on the battlefield at the root and is, after the candidate's root apply,
// in our graveyard or the exile (by the per-copy m_number). A fetchland cracked for a land is NOT a loss (the land it
// fetched replaces it); a land returned to hand (a Karoo's bounce) is not either; a land played this turn was not on the
// battlefield at the root, so it never counts.
inline bool SwlNoWinLandKeepOn()
{
    static const bool on = EnvOn("MTG_SWL_NOWIN_LAND_KEEP");   // DEFAULT OFF (a play change; A/B first)
    return on;
}
inline int RootLandsLost(const GameState& before, const GameState& after, int me)
{
    if (me < 0 || static_cast<std::size_t>(me) >= after.players.size()) { return 0; }
    const std::vector<Card>& gy = after.players[static_cast<std::size_t>(me)].graveyard;
    int lost = 0;
    for (const Permanent& p : before.battlefield)
    {
        if (p.owner_index != me || p.controller_index != me || !p.card.IsLand()) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && (!d->params.fetch_land_types.empty() || d->params.land_search_activation_sacrifice_self))
        { continue; }   // a fetch crack trades the fetch for a land: not a land lost
        const int num = p.card.m_number;
        bool on_bf = false;
        for (const Permanent& q : after.battlefield)
        { if (q.owner_index == me && q.card.m_number == num) { on_bf = true; break; } }
        if (on_bf) { continue; }
        bool gone = false;
        for (const Card& c : gy) { if (c.m_number == num) { gone = true; break; } }
        if (!gone) { for (const Card& c : after.exile) { if (c.m_number == num && c.IsLand()) { gone = true; break; } } }
        if (gone) { ++lost; }
    }
    return lost;
}
// The comparison, pure: < 0 = the candidate ranks first (it lost fewer lands), > 0 = the best does, 0 = no order (the flag
// off, a win inside the horizon on either side, or equal losses). `no_win` = both candidates' win turn is past the horizon
// (the caller compares only equal win turns).
inline int NoWinLandKeepOrder(bool on, bool no_win, int cand_lost, int best_lost)
{
    if (!on || !no_win || cand_lost == best_lost) { return 0; }
    return cand_lost < best_lost ? -1 : 1;
}

// THE PLATEAU TABLE: the K fallback's candidates by root key, filled sample by sample from each sample's sink.
//  * A key enters only from sample 0 (a root decision must be playable there); a later sample's other keys are dropped.
//  * A key's value on a sample is its best record there (WpValue). Under MTG_NCK_KEY_AXES the key's PLAYED plan is the
//    sample-0 record that set that value (the plan sample 0 actually scored for the key); the old route kept the FIRST
//    sample-0 record under the key, which with several plans per key need not be the one scored.
//  * FillFoldedTwins: a no-dig twin FOLDED on a sample (DigFoldMemo: its base's apply did not dig there, so the twin's
//    line IS the base's and was never applied or recorded) takes the base's value on that sample, so a fold that removed
//    only a duplicate does not leave the twin unmeasured (WpPick drops a key measured on fewer than half the samples).
// Pure; unit-tested (test_duel_nck.cpp).
struct WpTable
{
    std::vector<std::string> keys;
    std::vector<TurnSolver::Plan> kplan;
    std::vector<std::vector<WpVal>> vals;
    // The candidate index the record landed in, or -1 (a key sample 0 did not have).
    int Add(int k, int K, const std::string& key, const TurnSolver::Plan& plan, double v, int win, bool axes,
            int surv = -1)
    {
        std::size_t c = 0;
        while (c < keys.size() && keys[c] != key) { ++c; }
        if (c == keys.size())
        {
            if (k != 0) { return -1; }
            keys.push_back(key);
            kplan.push_back(plan);
            vals.emplace_back(static_cast<std::size_t>(K));
        }
        WpVal& cell = vals[c][static_cast<std::size_t>(k)];
        if (v > cell.v)
        {
            cell.v = v; cell.win = win; cell.surv = surv;
            if (k == 0 && axes) { kplan[c] = plan; }
        }
        return static_cast<int>(c);
    }
    void FillFoldedTwins(int K)
    {
        for (std::size_t b = 0; b < keys.size(); ++b)
        {
            const std::string twin = NoDigTwinKey(keys[b]);
            if (twin.empty()) { continue; }
            for (std::size_t c = 0; c < keys.size(); ++c)
            {
                if (keys[c] != twin) { continue; }
                for (int k = 0; k < K; ++k)
                {
                    WpVal& tc = vals[c][static_cast<std::size_t>(k)];
                    const WpVal& bc = vals[b][static_cast<std::size_t>(k)];
                    if (tc.v < 0.0 && bc.v >= 0.0) { tc = bc; }
                }
            }
        }
    }
};

// THE EXACT-TIE ORDER (land drop). Inside ONE sample's search, plans of equal value are ordered by the root
// enumeration's land rule (EnumeratePlansWithLand's final sort): the deck's DecisionProvider::LandPlanTieKey when it
// answers, else develop first (a plan that makes the land drop before one that does not) unless the provider banks the
// drop (PreferHoldLandDrop). The K aggregate compares candidates found on DIFFERENT samples, so that order was lost and
// an exact tie went to the candidate order (sample 0's answer first) -- an idle pass or a no-land plan that sample 0
// happened to return kept the tie over an equal plan that makes the drop (docs/design/duel-nc.md 6.10). This restores
// the root's own ORDER for exact ties only: it never outranks a difference in samples won or mean win turn, and it
// removes no candidate (the idle pass stays scored on every sample). `provider_key` = LandPlanTieKey's answer (-1 = no
// opinion); `plays_land` = the candidate plays the drop up front (land decided and named). Lower sorts first.
inline int LandTieKey(int provider_key, bool plays_land, bool provider_hold, bool develop_rule)
{
    if (provider_key >= 0) { return provider_key; }
    if (!develop_rule) { return 0; }
    if (provider_hold) { return plays_land ? 1 : 0; }
    return plays_land ? 0 : 1;
}

// THE EXACT-TIE ORDER, CONTINUED: THE ROOT PLAN'S REALISED COST (logs/duel/s7fix-vote.md item 1). Within an equal land key
// (`land_key`, LandTieKey or 0), a candidate whose root apply DROPPED a declared cast sorts after one that made every cast
// (`drop_on`), then one that spent our life for nothing (`wasted`, WastedLife) after one that did not (`waste_on`). The
// value is a single sortable key for Pick's `tie`: the land key still decides first. ORDER only, never a removal.
// ...and last, a plan holding a NET-NEGATIVE cast (`negative`, NegativeCastInPlan; MTG_NCK_NEG_CAST_TIE, s8fix-burn2
// item 4) after one that does not: the vote's twin of the single-sample pass loop's plan.value key for exactly the casts
// valued below zero ON PURPOSE (a Price of Progress dealing us more than them, an own-side burn pin, an exile of our own
// permanent), which since s8fix-burn lose that loop's exact tie to the idle pass. A zero-value cast is not negative.
inline int CostTieKey(int land_key, bool dropped, bool wasted, bool drop_on, bool waste_on,
                      bool negative = false, bool neg_on = false)
{
    return land_key * 8 + ((drop_on && dropped) ? 4 : 0) + ((waste_on && wasted) ? 2 : 0)
         + ((neg_on && negative) ? 1 : 0);
}
// THE DROPPING CANDIDATE IS NOT PLAYED (s10fix-cyclone item 2; set10 R14__Cyclone__Merfolk__00 seq 22-25,
// S10__Stompy__Cyclone__00 seq 13; s9fix-vote2 item 3's recorded residual; MTG_NCK_DROPPING_NOT_PLAYED, DEFAULT ON, =0 =
// the exact-tie order only, CostTieKey). `drops[i]` != 0: aggregated candidate i's ROOT plan dropped a declared cast
// in its own apply (SearchLine::root_drops > 0; the root board is our own, the same on every world, so a cast its
// mana cannot pay is unpayable on the real board too). Returns the positions to keep: every CLEAN candidate when at
// least one exists (the idle pass always is), else all of them (nothing to prefer; the executor's drop re-solve stays
// the backstop). Pure; unit-tested.
inline std::vector<std::size_t> DroppingFilter(const std::vector<char>& drops)
{
    std::vector<std::size_t> keep;
    for (std::size_t i = 0; i < drops.size(); ++i) { if (drops[i] == 0) { keep.push_back(i); } }
    if (keep.empty())
    {
        for (std::size_t i = 0; i < drops.size(); ++i) { keep.push_back(i); }
    }
    return keep;
}
// THE HONEST TWIN OF A DROPPING CANDIDATE (s11fix-cyc item 3; MTG_NCK_HONEST_TWIN, DEFAULT ON, =0 off; a completeness
// addition). `p` with one declared action removed per name in `dropped` (the casts its own apply dropped, TurnSolver::
// DroppedCastNames), each the LAST not-yet-removed action of that name (a drop happens at the cast's turn in the order,
// and a later copy is the one the mana ran out for). Only hand / graveyard casts are removed. Pure; unit-tested.
inline TurnSolver::Plan HonestReduction(const TurnSolver::Plan& p, const std::vector<std::string>& dropped)
{
    TurnSolver::Plan q = p;
    for (const std::string& nm : dropped)
    {
        for (std::size_t i = q.actions.size(); i-- > 0;)
        {
            const Action& a = q.actions[i];
            if ((a.kind == Action::Kind::CastFromHand || a.kind == Action::Kind::CastFromGraveyard) && a.card_name.str() == nm)
            {
                q.actions.erase(q.actions.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        }
    }
    return q;
}
inline bool HonestTwinOn()
{
    static const bool on = EnvOn("MTG_NCK_HONEST_TWIN", true);
    return on;
}
// THE SOUND BOUND'S LEADER IS A PLAYABLE CANDIDATE (s12fix-cyc item 1, FIX-QUEUE #19; MTG_NCK_BOUND_CLEAN_LEAD, DEFAULT
// ON, =0 = the most-proposed candidate leads whatever its line). The bound (CannotBeat) drops a candidate whose best case
// cannot beat the LEADER; DroppingFilter then removes every candidate whose root plan dropped a declared cast. When the
// leader itself dropped one, the bound cut candidates against a plan that is never played: S10r__Cyclone__EE__00 seq 19,
// the two leaders (Myriad / Blood Crypt + Seething Song + Ponder, Song declared on two lands) cut the land-only
// candidates, the filter then removed both leaders, and only the idle pass was left. So while the filter is armed
// (`armed`: MTG_NCK_DROPPING_NOT_PLAYED on a real duel turn), a candidate whose line is known (`has_line`) to drop
// (`root_drops` > 0) neither leads the bound nor is its first-scored candidate. Every cut is then made against a clean
// candidate the filter keeps, so the bound is sound again with respect to what is played. Nothing is added or removed;
// with no clean leader the bound simply cuts nothing. Pure; unit-tested.
inline bool BoundCleanLeadOn()
{
    static const bool on = EnvOn("MTG_NCK_BOUND_CLEAN_LEAD", true);
    return on;
}
inline bool LeadEligible(bool armed, bool has_line, int root_drops)
{
    return !(armed && has_line && root_drops > 0);
}
// The first-scored candidate (the bound's leader) among [from, n): the most-known one (`known_n[c]`: cells already final,
// i.e. worlds that proposed it) that is LeadEligible (`eligible[c]` != 0), the lowest index on a tie; when none is
// eligible, the most-known one overall (the old choice). Returns n when from >= n. Pure; unit-tested.
inline std::size_t BoundLeader(const std::vector<int>& known_n, const std::vector<char>& eligible, std::size_t from,
                               std::size_t n)
{
    std::size_t L = n, any = n;
    int most = -1, most_any = -1;
    for (std::size_t c = from; c < n && c < known_n.size(); ++c)
    {
        if (known_n[c] > most_any) { most_any = known_n[c]; any = c; }
        if (c < eligible.size() && eligible[c] != 0 && known_n[c] > most) { most = known_n[c]; L = c; }
    }
    return L != n ? L : any;
}
// The re-score's kept set under the same rule (MTG_NCK_BOUND_CLEAN_LEAD): every dropping candidate (`drops[i]` != 0) is
// taken out of `keep` when at least one kept candidate is clean (DroppingFilter's condition), else `keep` is unchanged.
inline void KeepClean(std::vector<char>& keep, const std::vector<char>& drops)
{
    bool clean = false;
    for (std::size_t i = 0; i < keep.size(); ++i)
    { clean = clean || (keep[i] != 0 && (i >= drops.size() || drops[i] == 0)); }
    if (!clean) { return; }
    for (std::size_t i = 0; i < keep.size() && i < drops.size(); ++i) { if (drops[i] != 0) { keep[i] = 0; } }
}
// THE SOUND BOUND AGAINST THE STEPS AFTER IT (s12fix-vote3, set11 FIX-QUEUE #37; logs/duel/s12fix-vote3.md). The bound
// (CannotBeat) drops a candidate whose best case is strictly worse than the leader on (1) samples won and (2) summed win
// turn. That is sound only if nothing after the bound can (a) remove the leader -- DroppingFilter did, the dropping-leader
// half is s12fix-cyc's LeadEligible above (#19 / #37 are the same shape) -- or (b) play a candidate that is worse than the
// leader on (1)(2). Two later steps do (b):
//   * THE IDLE YIELD (IdleRival, MTG_NCK_IDLE_YIELDS, DEFAULT ON): when Pick chose the idle pass or a land-only plan, a
//     rival that wins EXACTLY as many worlds is played instead, whatever its summed win turn, and the land-first key
//     (MTG_NCK_IDLE_LAND_FIRST) ranks a rival that makes the drop before a better-summed one that does not. A candidate the
//     bound cut on the summed key ALONE (SumOnlyCut: its best case ties the leader on worlds won) can be exactly that
//     rival -- e.g. `land=Mountain + Curator` cut against the land-only `land=Mountain`, the yield's own extension.
//     Fix (MTG_NCK_BOUND_YIELD_READMIT, DEFAULT ON): after every score and re-score, when a candidate the aggregate keeps
//     with the TOP worlds-won count can lead the yield (IdleLeadAtTop), each sum-only-cut candidate whose leader had that
//     count and that may be a rival (YieldReadmitSet) is re-admitted: its remaining cells are scored and it joins the
//     aggregate like any candidate. It cannot become Pick's choice (the cut-time leader, still in the aggregate, beats it
//     on (1)(2)); it can only be the yield's rival, which is what it was denied. Cost: only when an idle candidate ties
//     the top on worlds won AND such a cut happened.
//   * A FIRST KEY OTHER THAN (1)(2) under a DEFAULT-OFF lever: MTG_NCK_ALIVE_LAMBDA (wins + lambda x alive) and
//     MTG_NCK_LIFE_TWIN_POOL (a cheaper twin takes its pricier twin's better values). Under either the bound's value cuts
//     are unsound; MTG_NCK_BOUND_LEVER_GUARD (DEFAULT ON) keeps only the absent cut there (BoundValueCutsAllowed). Inert at
//     the defaults (both levers OFF).
// NOT covered, and not the same shape (a re-pricing, not a filter): MTG_NCK_RESCORE_NW re-scores a kept candidate's
// deciding no-win cells at a larger budget; a bound-cut candidate's known no-wins are never re-priced. See the record.
inline bool BoundYieldReadmitOn()
{
    static const bool on = EnvOn("MTG_NCK_BOUND_YIELD_READMIT", true);
    return on;
}
inline bool BoundLeverGuardOn()
{
    static const bool on = EnvOn("MTG_NCK_BOUND_LEVER_GUARD", true);
    return on;
}
// May the bound cut on values (not only on absence)? `guard_on` = BoundLeverGuardOn(); the two levers' own flags.
inline bool BoundValueCutsAllowed(bool guard_on, bool alive_lambda_on, bool twin_pool_on)
{
    return !guard_on || (!alive_lambda_on && !twin_pool_on);
}
// The bound cut `vals` against `lead` on the summed win turn ALONE: playable on every known sample, and its best case
// (BestCase) ties the leader on samples won. False for an absent cut and for a cut on samples won. Pure.
inline bool SumOnlyCut(const Agg& lead, const std::vector<int>& vals, const std::vector<char>& known, int now, int max_turns)
{
    constexpr double eps = 1e-9;
    for (std::size_t k = 0; k < vals.size() && k < known.size(); ++k)
    {
        if (known[k] != 0 && vals[k] < 0) { return false; }
    }
    const Agg b = BestCase(vals, known, now, max_turns);
    return std::abs(lead.wins - b.wins) <= eps && lead.sum < b.sum - eps;
}
// The top worlds-won count among the candidates the aggregate keeps (`keep[c]` != 0) -- Pick's choice has it -- in
// `*wmax_out` (0 when none), and whether a kept candidate that can LEAD the idle yield (`idle[c]` != 0: the idle pass, or
// a land-only plan under MTG_NCK_IDLE_LANDONLY) has it. Only then can the yield run at all. Pure.
inline bool IdleLeadAtTop(const std::vector<std::vector<int>>& values, const std::vector<char>& keep,
                          const std::vector<char>& idle, int max_turns, double* wmax_out)
{
    constexpr double eps = 1e-9;
    double wmax = -1.0;
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] != 0) { wmax = std::max(wmax, Aggregate(values[c], max_turns).wins); }
    }
    if (wmax_out != nullptr) { *wmax_out = std::max(0.0, wmax); }
    if (wmax < 0.0) { return false; }
    for (std::size_t c = 0; c < values.size() && c < keep.size() && c < idle.size(); ++c)
    {
        if (keep[c] != 0 && idle[c] != 0 && std::abs(Aggregate(values[c], max_turns).wins - wmax) <= eps) { return true; }
    }
    return false;
}
// The candidates to re-admit (ascending): still bounded (`bounded[c]` != 0), cut on the summed key alone (`sum_cut[c]`)
// against a leader with `cut_wins[c]` == `wmax` worlds won (a candidate cut against a leader below the top can never tie
// the top), and possibly a yield rival (`may_rival[c]`: not the idle pass; in a first main with a searched main 2 only a
// land-only plan, the yield's `excl`). Empty unless `idle_lead_possible` (IdleLeadAtTop). Pure.
inline std::vector<std::size_t> YieldReadmitSet(const std::vector<char>& bounded, const std::vector<char>& sum_cut,
                                                const std::vector<double>& cut_wins, double wmax, bool idle_lead_possible,
                                                const std::vector<char>& may_rival)
{
    constexpr double eps = 1e-9;
    std::vector<std::size_t> out;
    if (!idle_lead_possible) { return out; }
    for (std::size_t c = 0; c < bounded.size(); ++c)
    {
        if (bounded[c] == 0 || c >= sum_cut.size() || sum_cut[c] == 0 || c >= cut_wins.size()) { continue; }
        if (std::abs(cut_wins[c] - wmax) > eps) { continue; }
        if (c >= may_rival.size() || may_rival[c] == 0) { continue; }
        out.push_back(c);
    }
    return out;
}
// Life spent for nothing by a root plan: its apply cost our life (`life_lost` > 0: a fetch, a paid shock, Street Wraith)
// and did nothing with it -- no spell cast (`casts_made` == 0) and no declared action besides casts, the land and fetch
// cracks (`other_actions` == 0). `casts_made` < 0 = not measured: never wasted (the old order).
// LIFE THAT BUYS THE WALK IS NOT SAVEABLE LIFE (s11fix-cyc item 1b; MTG_NCK_OWN_LIFE_WALK, DEFAULT ON, =0 counts it as
// before). The vote's own-life key (MTG_NCK_OWN_LIFE_TIE) applies the USER's ruling "Any life you can save without costing
// something else can potentially be the life that keeps you alive" to exactly tied candidates whose plays may DIFFER. Life
// paid as the cost of cycling a card INTO A LIVE CYCLE-DRAW REPLACEMENT (Unpredictable Cyclone on our battlefield, or cast
// by the same plan: the cycle walks to a free-cast creature) is the price of the deck's win attempt, not life that a
// cheaper line saves "without costing something else": the cheaper line gives up the walk. S11__Cyclone__Merfolk__00 seq
// 62: `Unpredictable Cyclone + Street Wraith` (2 life, the walk) tied `Brainstorm` on every world; under the key the
// Wraith's 2 life ranked the walk below the cantrip. A plain cycle with no replacer live (a blind Street Wraith cycle for
// one card) keeps its life counted: holding the Wraith there does save the life (USER item 6 / the blind-cycle finding).
// Returns the cycling life the plan's cycles pay into a live replacer; 0 when none (or the lever is off).
inline bool OwnLifeWalkOn()
{
    static const bool on = EnvOn("MTG_NCK_OWN_LIFE_WALK", true);
    return on;
}
inline int WalkCycleLife(const TurnSolver::Plan& p, const GameState& s)
{
    if (!OwnLifeWalkOn() || !s.deck_has_cycle_draw_replacement) { return 0; }
    const int me = s.active_player_index;
    auto replacer = [](const CardDefinition* d) { return d != nullptr && d->params.cycle_draw_exile_shared_type_freecast; };
    bool live = false;
    for (const Permanent& pm : s.battlefield)
    {
        if (pm.controller_index == me && replacer(CardDatabase::Instance().LookupCached(pm.card))) { live = true; break; }
    }
    int life = 0;
    for (const Action& a : p.actions)
    {
        const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name);
        if (a.kind == Action::Kind::CastFromHand && replacer(d)) { live = true; continue; }   // cast before its seed
        if (a.kind != Action::Kind::DigDraw || a.dig_sacrifice || d == nullptr) { continue; }
        if (live && d->params.cycling_cost.has_value()) { life += std::max(0, d->params.cycling_life_cost); }
    }
    return life;
}
inline bool WastedLife(int life_lost, int casts_made, int other_actions)
{
    return life_lost > 0 && casts_made == 0 && other_actions == 0;
}
// A root plan holding a cast its enumeration valued below zero (Action::eval < 0; EvalCard's net swing). `evals` = the
// plan's hand-cast evals. Pure; unit-tested.
inline bool NegativeCastInPlan(const std::vector<int>& evals)
{
    for (int e : evals) { if (e < 0) { return true; } }
    return false;
}

// THE SPARE-INSTANT TIE (s9fix-vote2 item 6; MTG_NCK_SPARE_INSTANT_TIE, DEFAULT ON, =0 off). The keys above order a plan
// that spent LIFE for nothing (WastedLife, the life twin) after one that did not; a plan that spent a CARD for nothing
// kept its candidate-order place. S9__Stompy__MBurn__01 seq 47-50: `{Elves + Natural Order + Worldly Tutor + Worldly
// Tutor}` and `{Elves + Natural Order + Worldly Tutor}` read T6 on all 8 worlds, and the two-Tutor plan, listed first,
// was played: the second Tutor found the Craterhoof the first had just put on top (a card cast for nothing). Here a
// candidate whose root plan is ANOTHER candidate's plan plus one or more INSTANT casts, with exactly the same value on
// every world, takes the bit: the extra instants changed nothing the search measured, and an instant held keeps every
// option casting it now had (it can still be cast later this turn, or on the opponent's, with more information).
// ORDER among exact ties only: nothing is removed, a difference on any world still decides, and only an instant counts
// (a sorcery-speed permanent cast now develops the board, which a later window cannot replay). Pure; unit-tested.
// `vals[i]` = candidate i's per-world values; `keys[i]` = its root key; `fewer[i]` = the root keys of candidate i's plan
// with one or more of its instant casts removed (SpareInstantReducedKeys).
inline std::vector<int> SpareInstantBits(const std::vector<std::vector<int>>& vals, const std::vector<std::string>& keys,
                                         const std::vector<std::vector<std::string>>& fewer)
{
    std::vector<int> out(keys.size(), 0);
    for (std::size_t i = 0; i < keys.size() && i < fewer.size() && i < vals.size(); ++i)
    {
        for (std::size_t j = 0; j < keys.size() && j < vals.size() && out[i] == 0; ++j)
        {
            if (j == i || vals[j] != vals[i]) { continue; }
            if (std::find(fewer[i].begin(), fewer[i].end(), keys[j]) != fewer[i].end()) { out[i] = 1; }
        }
    }
    return out;
}
// The root keys of `p` with each non-empty subset of its instant casts removed (`instant[a]`: action a is a hand cast of
// an instant). At most 4 instants are considered (15 subsets); a plan with none returns nothing.
inline std::vector<std::string> SpareInstantReducedKeys(const TurnSolver::Plan& p, const std::vector<char>& instant,
                                                        const GameState* root = nullptr)
{
    std::vector<std::size_t> at;
    for (std::size_t a = 0; a < p.actions.size() && a < instant.size(); ++a) { if (instant[a] != 0) { at.push_back(a); } }
    if (at.size() > 4) { at.resize(4); }
    std::vector<std::string> out;
    for (unsigned m = 1; m < (1u << at.size()); ++m)
    {
        TurnSolver::Plan q = p;
        for (std::size_t b = at.size(); b-- > 0;)
        {
            if ((m >> b) & 1u) { q.actions.erase(q.actions.begin() + static_cast<std::ptrdiff_t>(at[b])); }
        }
        std::string k = RootKey(q, root);
        if (std::find(out.begin(), out.end(), k) == out.end()) { out.push_back(std::move(k)); }
    }
    return out;
}
// A HELD INSTANT DOES NOT KEEP A MODE THAT EXISTS ONLY NOW (s11fix-burn item 1; MTG_SPARE_INSTANT_NOWMODE, DEFAULT ON, =0
// the old mask). The spare-instant order's premise is "an instant held keeps every option casting it now had". That is
// false for an instant whose resolution reads the LAND-ENTRY condition (params.landfall_damage -- Searing Blaze 3+3
// instead of 1+1; params.cast_lifegain_landfall -- Rest for the Weary): the condition is a this-turn bit on the CASTER
// (EffectHandler ResolveDirectDamage / SpellEffects LandEnteredUnderControlThisTurn), set only by a land entering under
// our control, i.e. on our own turn after a land drop (a fetch crack on the opponent's turn is the one other route, and
// a held card still loses this turn's bit at our untap). S11__MBurn__Merfolk__00 seq 31-32 (r3 main 2): `spells[Searing
// Blaze, Skewer]` (landfall Blaze 3 face + Silvergill, then spectacle Skewer for {R}) and `spells[Skewer]` (full cost)
// read the same phantom "win T5", and the SWL spare order played Skewer alone; seq 47-48 (r4): the vote's cost bit and
// main 2's spare order both preferred land-only / <pass> over a landfall Blaze on a Mistbinder lord. Such a cast is not
// spare when the landfall mode is live at it: the root already has a land entered for the caster, or the plan itself
// plays a land (its decided drop, an undecided heuristic drop, or a PlayLand action before the cast). The cast then
// simply takes no spare bit: the tie falls to the next key exactly as before the tiefix, nothing is removed. A
// landfall reader cast with no land in view (`land=(defer)`, or a window on the opponent's turn) stays spare: held, it
// really does keep its options (it can wait for the land). Per-card fact from card params, no card names. Pure on the
// plan and root; unit-tested (test_s11fix_burn.cpp).
inline bool SpareInstantNowModeOn()
{
    static const bool on = EnvOn("MTG_SPARE_INSTANT_NOWMODE", true);   // DEFAULT ON; =0 restores the plain instant mask
    return on;
}
// The card's resolution reads "a land entered under your control this turn" (the shared params the KarooEntryObserver
// and HandReadsLandEnteredThisTurn read).
inline bool ReadsLandEntryThisTurn(const CardDefinition& d)
{
    return d.params.landfall_damage > 0 || d.params.cast_lifegain_landfall > 0;
}
// The caster's land-entry bit at `s` (SpellEffects LandEnteredUnderControlThisTurn's body, kept here so NcK.h stays off
// SpellEffects.h; keep the two in lockstep).
inline bool LandEnteredForThisTurn(const GameState& s, int who)
{
    if (who < 0 || static_cast<std::size_t>(who) >= s.players.size()) { return false; }
    const Player& pl = s.players[static_cast<std::size_t>(who)];
    if (pl.lands_played_this_turn > 0 || pl.land_entered_this_turn) { return true; }
    for (const Permanent& perm : s.battlefield)
    {
        if (perm.controller_index == who && perm.entered_this_turn && perm.card.IsLand()) { return true; }
    }
    return false;
}
// Is a landfall-reading cast at plan position `a` made with its land-entry mode live? `root` = the root state (the
// active player is the plan's caster: every root these keys are made at is the side's own main phase); null = the plan
// alone decides.
inline bool LandfallModeLiveAt(const TurnSolver::Plan& p, std::size_t a, const GameState* root)
{
    if (root != nullptr && LandEnteredForThisTurn(*root, root->active_player_index)) { return true; }
    if (!p.land_decided) { return true; }                    // the heuristic drop: a land may enter first (conservative)
    if (!p.land_to_play.empty()) { return true; }            // the plan's own drop, made before its casts
    for (std::size_t b = 0; b < a && b < p.actions.size(); ++b)
    {
        if (p.actions[b].kind == Action::Kind::PlayLand) { return true; }
    }
    return false;
}
// A HELD INSTANT THAT EXPIRES IS LOST, NOT SPARE (s11fix-sb item A; MTG_EXPIRING_SPELL_TIE, DEFAULT ON, =0 the old mask).
// The spell twin of s11fix-burn item 4's expiring LAND. A card staged by Light Up the Stage (or any "until the end of
// your next turn you may play" exile: Card::m_is_staged) whose window closes at the end of THIS turn
// (m_staged_expiry <= TurnSeq) goes to exile at cleanup if it is not cast: holding it keeps no option at all. S11__MBurn__
// Cyclone__01 seq 43/46 (r4, Burn on one Mountain): `{Lightning Bolt face}` and `{<pass>}` read identically on every
// world, the spare-instant order ranked the Bolt plan second (vote cost bit, then main 2's SWL order), and both staged
// Bolts expired uncast. Same at S11__Cyclone__MBurn__01 seq 48-49. Read by NAME against the root hand (a plan action's
// hand index is the enumeration's; the executor and PlayLand/cast-by-name take a staged copy as the hand copy's
// equal), so a cast of a name the root holds an expiring staged copy of takes no spare bit. ORDER among exact ties only:
// nothing is removed, a difference on any world still decides. Pure on the plan and root; unit-tested.
inline bool ExpiringSpellTieOn()
{
    static const bool on = EnvOn("MTG_EXPIRING_SPELL_TIE", true);   // DEFAULT ON; =0 off
    return on;
}
// Does `root`'s active player hold a staged (non-land) copy of `name` that expires at the end of this turn?
inline bool HoldsExpiringStagedSpell(const GameState& root, const InternedName& name)
{
    const int me = root.active_player_index;
    if (me < 0 || static_cast<std::size_t>(me) >= root.players.size()) { return false; }
    for (const Card& c : root.players[static_cast<std::size_t>(me)].hand)
    {
        if (!c.m_is_staged || c.m_staged_expiry > root.TurnSeq() || c.m_name != name) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr ? !d->card.IsLand() : !c.IsLand()) { return true; }
    }
    return false;
}
// The `instant` mask SpareInstantReducedKeys reads: action a is a hand cast of an INSTANT (its definition's type line)
// that a later window could replay with the same options (see the now-only rule above, and the expiring-spell rule).
// The vote's own reading (AIEngine NC-K cost block), shared so every site counts the same casts.
inline std::vector<char> InstantCastMask(const TurnSolver::Plan& p, const GameState* root = nullptr)
{
    std::vector<char> inst(p.actions.size(), 0);
    for (std::size_t a = 0; a < p.actions.size(); ++a)
    {
        const Action& act = p.actions[a];
        const CardDefinition* cd = act.kind == Action::Kind::CastFromHand ? ActionCastDef(act) : nullptr;
        inst[a] = (cd != nullptr && cd->card.IsInstant()) ? 1 : 0;
        if (inst[a] != 0 && SpareInstantNowModeOn() && ReadsLandEntryThisTurn(*cd) && LandfallModeLiveAt(p, a, root))
        { inst[a] = 0; }
        if (inst[a] != 0 && root != nullptr && ExpiringSpellTieOn() && HoldsExpiringStagedSpell(*root, act.card_name))
        { inst[a] = 0; }
    }
    return inst;
}
// ---- TWO MORE "THE OTHER PLAN KEEPS MORE" RELATIONS ON THE SAME KEYS (s11fix-burn items 3 and 4) -------------------------
// The spare-instant order says: between two plans the search scored EXACTLY equal, the one that keeps a card the other
// spent for nothing measured ranks first. Its reduced keys (above) are "the plan without one of its instant casts". Two
// more plan pairs have the same shape, and SpareInstantKeysOf below appends their keys, so the three sites that read it
// (the vote's cost bit, FSLineWin's pass-root hold and tie, SolveWithLookahead's root order) order them with no new
// machinery. ORDER among exact ties only: nothing is removed, the idle pass and every plan are still scored, and a
// difference on any measured key still decides. Each needs the root state (no key without it).
//
// (3) AN UNNEEDED MDFC LAND FACE (MTG_SPARE_MDFC_LAND_TIE, DEFAULT ON, =0 off). A plan that plays a modal double-faced
// card's LAND face (Sink into Stupor as Soporific Springs) yields to the same plan with the drop deferred, when the land
// is not needed: we already control at least max(2, the highest mana value among the nonland cards in hand) lands (the
// rule opresp::SacDrawLandSurplus uses for a Horizon land's draw). Held, the card keeps its spell face AND its land face
// (it can still be played as a land on a later turn); played, the spell is gone. S11__Merfolk__MBurn__01 seq 110 (r9):
// on 4 lands with Sink (3) and Phantasmal Image (2) in hand, every world's FSLineWin found "Springs + Image" win T10
// first and ended the pass ("2 opts"), so "keep Sink + Image" was never scored: the only answer to a Chandra became a
// 4th nonbasic land in front of two Price of Progress.
//
// (4) AN EXPIRING LAND LEFT TO EXPIRE (MTG_EXPIRING_LAND_TIE, DEFAULT ON, =0 off). A plan that drops a land from HAND
// while a staged land that expires at the end of this turn (Light Up the Stage's exile, m_staged_expiry <= TurnSeq) is
// playable yields to the same plan dropping the expiring land instead. The two drops make the same mana this turn (that
// is what the exact tie measured); played, the expiring card leaves the hand card for a later turn, while the hand drop
// loses the staged card for good. S11__MBurn__EE__01 seq 52 (r5): {Mountain} and {Fiery Islet} (LUtS-exiled, last turn)
// read T6 on the same 7 worlds and the Mountain won on candidate order; the Islet expired. (LifeTwin's SpellsKeyText
// marks an expiring drop for the same reason, so the Islet line is not "the Mountain line with life spent".)
inline bool SpareMdfcLandOn()
{
    static const bool on = EnvOn("MTG_SPARE_MDFC_LAND_TIE", true);   // DEFAULT ON; =0 off
    return on;
}
inline bool ExpiringLandTieOn()
{
    static const bool on = EnvOn("MTG_EXPIRING_LAND_TIE", true);   // DEFAULT ON; =0 off (here and in LifeTwin's key)
    return on;
}
// A hand card that is a staged land expiring at the end of this turn (a land it may play: not an impulse no-land copy).
inline bool ExpiringStagedLand(const Card& c, const GameState& root)
{
    if (!c.m_is_staged || c.m_impulse_no_land || c.m_staged_expiry > root.TurnSeq()) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.IsLand() : c.IsLand();
}
// The plan's drop plays an expiring staged land (PlayLandByName takes the staged copy of a name first).
inline bool ExpiringLandDrop(const TurnSolver::Plan& p, const GameState& root)
{
    if (!p.land_decided || p.land_to_play.empty() || p.land_from_top || p.land_from_gy) { return false; }
    const Player& pl = root.players[static_cast<std::size_t>(root.active_player_index)];
    for (const Card& c : pl.hand)
    {
        if (c.m_name.str() == p.land_to_play && ExpiringStagedLand(c, root)) { return true; }
    }
    return false;
}
// `p` with its land drop replaced: `land` empty = the drop deferred. Every land sub-decision is cleared (a key with a
// leftover axis simply matches nothing: no order, the old behaviour).
inline TurnSolver::Plan WithLandDrop(const TurnSolver::Plan& p, const std::string& land)
{
    TurnSolver::Plan q = p;
    q.land_decided = true;
    q.land_to_play = land;
    q.land_face.clear();
    q.fetch_target.clear();
    q.rad_mode = -1;
    q.land_from_top = false;
    q.land_from_gy = false;
    q.early_ondemand_crack = -1;
    if (land.empty()) { q.land_slot = 0; q.landfall_target_choice = -1; }
    return q;
}
// (3)'s land need: lands we control at `root` >= max(2, highest MV among nonland hand cards).
inline bool MdfcLandSurplus(const GameState& root)
{
    const int me = root.active_player_index;
    int lands = 0, mv = 0;
    for (const Permanent& q : root.battlefield) { if (q.controller_index == me && q.card.IsLand()) { ++lands; } }
    for (const Card& c : root.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        mv = std::max(mv, d->card.m_mana_cost.ManaValue());
    }
    return lands >= std::max(2, mv);
}
// The keys of the plans `p` yields to under (3) and (4). Pure on the plan and root; unit-tested.
inline std::vector<std::string> LandYieldKeys(const TurnSolver::Plan& p, const GameState* root)
{
    std::vector<std::string> out;
    if (root == nullptr || !p.land_decided || p.land_to_play.empty() || p.land_from_top || p.land_from_gy) { return out; }
    if (SpareMdfcLandOn() && !p.land_face.empty())
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(p.land_to_play);
        if (d != nullptr && !d->card.IsLand() && !d->params.mdfc_back_name.empty() && MdfcLandSurplus(*root))
        { out.push_back(RootKey(WithLandDrop(p, std::string()), root)); }
    }
    if (ExpiringLandTieOn() && !ExpiringLandDrop(p, *root))
    {
        const Player& pl = root->players[static_cast<std::size_t>(root->active_player_index)];
        for (const Card& c : pl.hand)
        {
            if (!ExpiringStagedLand(c, *root) || c.m_name.str() == p.land_to_play) { continue; }
            std::string k = RootKey(WithLandDrop(p, c.m_name.str()), root);
            if (std::find(out.begin(), out.end(), k) == out.end()) { out.push_back(std::move(k)); }
        }
    }
    return out;
}
// `p`'s spare-instant reduced keys (SpareInstantReducedKeys over InstantCastMask), plus the land-yield keys (3) and (4);
// empty when none applies.
inline std::vector<std::string> SpareInstantKeysOf(const TurnSolver::Plan& p, const GameState* root = nullptr)
{
    const std::vector<char> inst = InstantCastMask(p, root);
    std::vector<std::string> out;
    if (std::find(inst.begin(), inst.end(), char{ 1 }) != inst.end()) { out = SpareInstantReducedKeys(p, inst, root); }
    for (std::string& k : LandYieldKeys(p, root))
    {
        if (std::find(out.begin(), out.end(), k) == out.end()) { out.push_back(std::move(k)); }
    }
    return out;
}

// THE SPARE-INSTANT ORDER AT A SINGLE SEARCH'S ROOT (logs/duel/tiefix.md). The vote's spare-instant bit above runs only
// when the K worlds DISAGREE; when they agree there is no vote, and each world's own root search had already taken its
// exact tie by move order, which lists the busier plan first (more casts, a higher Plan::value). S9__Stompy__MBurn__01 r4
// A (int13e): every world's FSLineWin found `Worldly Tutor + Llanowar Elves + Worldly Tutor` (T6) first and its
// in-horizon win ended the node, so the one-Tutor plan was never scored and the second Tutor found the Craterhoof the
// first had just put on top; S9__EE__MBurn__01 r2 B main 2: SolveWithLookahead's four rows tied on the win turn and the
// graded leaf, and plan.value (400 vs 0) cast Fireblast for its two Mountains on turn 2. The same rule as the vote's bit,
// at the two single-search roots: between two plans equal on every scored key, the one whose plan is the OTHER plus one
// or more instant casts ranks second. ORDER among exact ties only (nothing removed, no plan picked unscored; the idle
// pass stays a candidate). Duel sides, decision roots only (no rollout reads it), so the goldfish and the playout
// policy are unchanged. DEFAULT ON (the already-ruled vote key's twin); =0 restores the old order at that site.
// FSLineWin's pass root: the in-horizon win of a plan that casts an instant is HELD while the later plans that are its
// plan minus instants are scored (the life-twin hold's shape), and such a plan takes an equal win turn.
inline bool SpareInstantRootOn()
{
    static const bool env = EnvOn("MTG_FS_SPARE_INSTANT_TIE", true);
    return heurarm::Flag(heurarm::FS_SPARE_INSTANT_TIE, env);
}
// SolveWithLookahead's root ranking (a main-2 decision, the K = 1 fallback): after every measured key and the
// dropped-cast key, before plan.value.
inline bool SpareInstantSwlOn()
{
    static const bool env = EnvOn("MTG_SWL_SPARE_INSTANT_TIE", true);
    return heurarm::Flag(heurarm::SWL_SPARE_INSTANT_TIE, env);
}
// The pairwise order on keys: < 0 = `a` ranks first (`b` is a's plan plus instants: a's key is one of b's reduced keys),
// > 0 = `b` does, 0 = no order from this rule. Pure; unit-tested.
inline int SpareInstantOrder(const std::string& key_a, const std::vector<std::string>& fewer_a,
                             const std::string& key_b, const std::vector<std::string>& fewer_b)
{
    if (key_a == key_b) { return 0; }
    if (std::find(fewer_b.begin(), fewer_b.end(), key_a) != fewer_b.end()) { return -1; }
    if (std::find(fewer_a.begin(), fewer_a.end(), key_b) != fewer_a.end()) { return 1; }
    return 0;
}
// The same order on two plans (keys made on `root`). Cheap when neither casts an instant (no key is built).
inline int SpareInstantPlanOrder(const TurnSolver::Plan& a, const TurnSolver::Plan& b, const GameState* root = nullptr)
{
    const std::vector<std::string> fa = SpareInstantKeysOf(a, root);
    const std::vector<std::string> fb = SpareInstantKeysOf(b, root);
    if (fa.empty() && fb.empty()) { return 0; }
    return SpareInstantOrder(RootKey(a, root), fa, RootKey(b, root), fb);
}

// THE DECIDING NO-WIN CELLS (MTG_NCK_RESCORE_NW; logs/duel/s7fix-vote.md item 3). Under a budget a restricted score's "no
// win" is not a refutation, and one such world can outvote seven wins. The cells worth one re-score at a larger budget:
// for each kept candidate (`keep[c]`: fully scored, playable everywhere) other than the current pick (Pick without tie
// keys), with between 1 and `max_cells` no-win worlds WHERE THE PICK WINS (a world no-win for both decides nothing
// between them; s7fix-ee item 6), those worlds not yet re-scored (`redone[c][k]` == 0), when
// its best case -- those worlds a win on the current turn `now` -- would beat or tie the pick. At most `max_cands`
// candidates, the best best-cases first (then the lower index). Pure; unit-tested.
// Cell::pick is the current pick (the caller floors the re-score's fidelity at the pick's on that world,
// MTG_NCK_RESCORE_FIDELITY; logs/duel/s8fix-vote.md item a).
struct Cell
{
    std::size_t c = 0;
    int k = 0;
    std::size_t pick = 0;
};
inline std::vector<Cell> RescoreTargets(const std::vector<std::vector<int>>& values, const std::vector<char>& keep,
                                        const std::vector<std::vector<char>>& redone, int now, int max_turns,
                                        int max_cells, int max_cands)
{
    std::vector<Cell> out;
    int best = -1;
    Agg ba;
    for (std::size_t c = 0; c < values.size(); ++c)
    {
        if (c >= keep.size() || keep[c] == 0) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (best < 0 || Better(a, ba)) { best = static_cast<int>(c); ba = a; }
    }
    if (best < 0) { return out; }
    struct Hit { std::size_t c; Agg opt; std::vector<int> open; };
    std::vector<Hit> hits;
    for (std::size_t c = 0; c < values.size(); ++c)
    {
        if (c >= keep.size() || keep[c] == 0 || static_cast<int>(c) == best) { continue; }
        int nw = 0;
        std::vector<int> open;
        std::vector<int> opt = values[c];
        for (std::size_t k = 0; k < values[c].size(); ++k)
        {
            if (values[c][k] <= max_turns) { continue; }
            // A world where the PICK has no win either decides nothing between them (s7fix-ee item 6; S7__MBurn__EE__00
            // seq 6: world 3 was no-win for every candidate, so the T1 crack + Wild Growth candidate counted 3 no-win
            // worlds, one over MTG_NCK_RESCORE_CELLS, and its two deciding worlds 0 and 5 were never re-scored). Such a
            // world is neither counted nor re-scored; the cap still bounds the deciding cells.
            if (k < values[static_cast<std::size_t>(best)].size()
                && values[static_cast<std::size_t>(best)][k] > max_turns) { continue; }
            ++nw;
            const bool done = c < redone.size() && k < redone[c].size() && redone[c][k] != 0;
            if (!done) { open.push_back(static_cast<int>(k)); opt[k] = now; }
        }
        if (nw == 0 || nw > max_cells || open.empty()) { continue; }
        const Agg oa = Aggregate(opt, max_turns);
        if (Better(ba, oa)) { continue; }   // even every open world won now cannot beat or tie the pick
        hits.push_back(Hit{ c, oa, std::move(open) });
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& x, const Hit& y) { return Better(x.opt, y.opt); });
    for (std::size_t h = 0; h < hits.size() && static_cast<int>(h) < max_cands; ++h)
    {
        for (int k : hits[h].open) { out.push_back(Cell{ hits[h].c, k, static_cast<std::size_t>(best) }); }
    }
    return out;
}

// ============================== THE ADAPTIVE VOTE (logs/duel/vote-adaptive.md) ==============================
// Three levers on the vote's STRUCTURE, all DEFAULT OFF until their A/B and the USER's call (they change play):
//  * MTG_NCK_SUPERMAJ (USER item 13, 2026-12-31: "Okay, that seems to make sense."): K-1 of K worlds agree and the rest found
//    no win -> play the agreed plan without the vote.
//  * MTG_NCK_COMPLETE_GATE (item 14, "completeness rounds only when the vote is close"): a completeness round runs only while
//    no fully scored candidate wins every world.
//  * MTG_NCK_ADAPT_K (item 14: "Even if we want to do 16 futures some of the time we could only do that when we can't come
//    to a reliable consensus"): more worlds only while a rival is within a margin of the leader.
// Per job (heurarm) so one pooled batch carries both arms; read on the deciding side's thread.
inline bool SuperMajOn()
{
    static const bool env = EnvOn("MTG_NCK_SUPERMAJ");   // DEFAULT OFF
    return heurarm::Flag(heurarm::NCK_SUPERMAJ, env);
}
inline bool CompleteGateOn()
{
    static const bool env = EnvOn("MTG_NCK_COMPLETE_GATE");   // DEFAULT OFF
    return heurarm::Flag(heurarm::NCK_COMPLETE_GATE, env);
}
inline bool AdaptKOn()
{
    static const bool env = EnvOn("MTG_NCK_ADAPT_K");   // DEFAULT OFF
    return heurarm::Flag(heurarm::NCK_ADAPT_K, env);
}
// The adaptive vote's ceiling (value-carrying, default 16; the engine's K is capped at 16 everywhere), its step (default 4:
// 8 -> 12 -> 16) and the contender margin in worlds won (default 1).
inline int AdaptKMax() { static const int v = std::max(1, std::min(EnvInt("MTG_NCK_ADAPT_KMAX", 16), 16)); return v; }
inline int AdaptStep() { static const int v = std::max(1, EnvInt("MTG_NCK_ADAPT_STEP", 4)); return v; }
inline int AdaptMargin() { static const int v = std::max(0, EnvInt("MTG_NCK_ADAPT_MARGIN", 1)); return v; }
// The joint samples whose forecasts the duel runner made for this real turn (0 = t_k). Set beside t_sample; an escalation
// never reads a world past it (InstallSample would fall back to forecast 0 there).
inline thread_local int t_k_avail = 0;
// How many joint-sample forecasts the duel runner prepares for a side whose K is `k`: the adaptive ceiling while
// MTG_NCK_ADAPT_K is on (read on the duel driver's thread), else k. Forecast k depends on k alone (MakeForecast's sample,
// DeterminiseSample's k-th segment), so forecasts 0..k-1 are the same either way, and a forecast nobody reads is never
// played (S8FIX LAZYFC): with the lever on and no escalation, play is unchanged.
inline int ForecastCount(int k) { return (k > 1 && AdaptKOn()) ? std::max(k, AdaptKMax()) : k; }
// The worlds an escalation may reach from a base of k: the ceiling, the forecasts made, and 16. Never fewer than k.
inline int AdaptCap(int k)
{
    const int avail = t_k_avail > 0 ? t_k_avail : k;
    return std::max(k, std::min(std::min(AdaptKMax(), avail), 16));
}

// THE SUPER-MAJORITY (MTG_NCK_SUPERMAJ). `own[k]` is world k's own root key ("<none>" = its search returned no line),
// `win_turn[k]` that line's win turn. Returns the LOWEST world proposing a key that at least `need` worlds proposed, when
// every other world FOUND NO WIN -- its own search, which had every root plan and the idle pass at its root, returned no
// line or a line past max_turns -- and -1 otherwise. Why that is the vote's answer at an unlimited budget: on a no-win
// world no root plan wins (that world's search saw them all), and on each agreeing world the agreed plan is that world's
// best, so it wins the most worlds and has the earliest win on each; only an exact tie's ORDER (death turn, land / cost
// keys) can differ, exactly as for the all-agree shortcut. Under a budget the restricted scores could differ (the lever's
// A/B). `need` = K - 1 (USER: "7 of 8").
inline int SuperMajorityWorld(const std::vector<std::string>& own, const std::vector<int>& win_turn, int max_turns,
                              int need)
{
    const std::size_t K = own.size();
    for (std::size_t a = 0; a < K; ++a)
    {
        if (own[a] == "<none>" || (a < win_turn.size() && win_turn[a] > max_turns)) { continue; }
        bool first = true;   // the lowest world with this key
        for (std::size_t b = 0; b < a && first; ++b) { first = own[b] != own[a]; }
        if (!first) { continue; }
        int agree = 0;
        bool rest_nowin = true;
        for (std::size_t k = 0; k < K; ++k)
        {
            if (own[k] == own[a]) { ++agree; continue; }
            const bool nowin = own[k] == "<none>" || (k < win_turn.size() && win_turn[k] > max_turns);
            rest_nowin = rest_nowin && nowin;
        }
        if (agree >= need && rest_nowin) { return static_cast<int>(a); }
    }
    return -1;
}

// The candidates the closeness tests read: keep[c] != 0 = scored on every world, playable on every one (no -1).
// THE COMPLETENESS GATE (MTG_NCK_COMPLETE_GATE): true when some kept candidate wins every world. A completeness round can
// then add no world won to the vote (the most any plan can win is every world), only an earlier win on some, which the
// win-probability objective (USER 2026-12-26) does not value. Measured on set7-10 (vote-adaptive.md): skips the rounds in
// 555 of 1,143 votes with rounds and none of the 17 votes whose played round candidate won one more world.
inline bool BestWinsEveryWorld(const std::vector<std::vector<int>>& values, const std::vector<char>& keep, int max_turns)
{
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0 || values[c].empty()) { continue; }
        bool all = true;
        for (int v : values[c]) { all = all && v >= 0 && v <= max_turns; }
        if (all) { return true; }
    }
    return false;
}
// THE CONTENDER TEST (MTG_NCK_ADAPT_K): the leader is the best kept candidate by Aggregate / Better (worlds won, then the
// summed win turn); a CONTENDER is another kept candidate that wins at most `margin` fewer worlds and does not win the very
// same set of worlds. True = no reliable consensus: more worlds could change which plan wins the most of them. A rival
// that wins the same worlds differs only in win turns, which more worlds would not turn into a win-probability difference;
// one that wins more than `margin` fewer worlds is clearly behind.
inline bool HasContender(const std::vector<std::vector<int>>& values, const std::vector<char>& keep, int max_turns, int margin)
{
    int lead = -1;
    Agg la;
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (lead < 0 || Better(a, la)) { lead = static_cast<int>(c); la = a; }
    }
    if (lead < 0) { return false; }
    const std::vector<int>& lv = values[static_cast<std::size_t>(lead)];
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0 || static_cast<int>(c) == lead) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (a.wins + static_cast<double>(margin) + 1e-9 < la.wins) { continue; }
        bool same = values[c].size() == lv.size();
        for (std::size_t k = 0; same && k < lv.size(); ++k) { same = (values[c][k] <= max_turns) == (lv[k] <= max_turns); }
        if (!same) { return true; }
    }
    return false;
}

// ==== idea-worlds (docs/design/duel-idea-worlds.md, idea B): THE PAIRED CLOSENESS TEST and THE ESCALATION COST BOUND ====
// USER (2026-12-31, item 14): "Even if we want to do 16 futures some of the time we could only do that when we can't come
// to a reliable consensus." / (12-31 night) "when we are not entirely sure but relatively confident, try additional
// futures to corroborate or refute what the futures are saying."
//
// THE PAIRED TEST (MTG_NCK_ADAPT_PAIRED, heurarm NCK_ADAPT_PAIRED, DEFAULT OFF until its A/B; replaces HasContender's
// fixed "within MTG_NCK_ADAPT_MARGIN worlds" while on). The worlds are PAIRED (every candidate is scored on the same
// worlds: common random numbers), so the evidence that the leader L beats a rival R lives only in the DISCORDANT worlds:
// b = worlds L wins and R does not, c = worlds R wins and L does not. With a uniform prior on theta = P(a discordant world
// favours R), the posterior is Beta(c + 1, b + 1) and P(theta >= 1/2) = P(Binom(b + c + 1, 1/2) <= c) (the Beta-binomial
// identity; exact, integer arithmetic, deterministic). No reliable consensus = some kept rival has that probability
// >= alpha (MTG_NCK_ADAPT_ALPHA_PCT, default 20 %). At K = 8 it fires on as many votes as the margin-1 test (set10 +
// set11: 364 of 852 votes either way, closeness.py; it adds a 4-2 split, P = 0.23); it differs AFTER an escalation, where a fixed margin of
// one world stops too early at K = 12 / 16 (a 6-4 split of 10 discordant worlds is a lead of 2 and still P = 0.27).
// Values: b = 1, c = 0 -> 0.25 (escalate); 2-0 -> 0.125 (stop); 2-1 -> 0.31; 3-1 -> 0.19 (stop at 20 %); 4-2 -> 0.23;
// 5-2 -> 0.145; 6-4 -> 0.27; 1-1 -> 0.5. A rival that wins the very same worlds (b = c = 0) differs only in win turns:
// never a contender (as HasContender).
inline bool AdaptPairedOn()
{
    static const bool env = EnvOn("MTG_NCK_ADAPT_PAIRED");   // DEFAULT OFF until its A/B
    return heurarm::Flag(heurarm::NCK_ADAPT_PAIRED, env);
}
inline int AdaptAlphaPct() { static const int v = std::max(1, std::min(EnvInt("MTG_NCK_ADAPT_ALPHA_PCT", 20), 50)); return v; }
// P(Binom(b + c + 1, 1/2) <= c): the posterior probability that the rival's win rate is at least the leader's. b, c >= 0.
// Exact for n = b + c + 1 <= 62 (a K <= 16 vote has n <= 17); larger n saturates through the normal approximation.
inline double RivalPosterior(int b, int c)
{
    b = std::max(0, b);
    c = std::max(0, c);
    const int n = b + c + 1;
    if (n > 62)
    {
        const double mu = n * 0.5, sd = std::sqrt(n * 0.25);
        return 0.5 * std::erfc(-((c + 0.5) - mu) / (sd * std::sqrt(2.0)));
    }
    unsigned long long binom = 1, acc = 0;   // C(n, i), running sum for i = 0..c
    for (int i = 0; i <= c; ++i)
    {
        acc += binom;
        binom = binom * static_cast<unsigned long long>(n - i) / static_cast<unsigned long long>(i + 1);
    }
    return static_cast<double>(acc) / std::ldexp(1.0, n);
}
// The discordant counts of rival `r` against leader `l` over the worlds both were scored on (a cell < 0 = absent skips the
// world; keep[] already requires every world known, so this is defensive).
inline void Discordant(const std::vector<int>& l, const std::vector<int>& r, int max_turns, int& b, int& c)
{
    b = 0;
    c = 0;
    for (std::size_t k = 0; k < l.size() && k < r.size(); ++k)
    {
        if (l[k] < 0 || r[k] < 0) { continue; }
        const bool lw = l[k] <= max_turns, rw = r[k] <= max_turns;
        b += (lw && !rw) ? 1 : 0;
        c += (rw && !lw) ? 1 : 0;
    }
}
// The paired test (leader = the best kept candidate by Aggregate / Better, as HasContender). `alpha` in (0, 1).
inline bool HasContenderPaired(const std::vector<std::vector<int>>& values, const std::vector<char>& keep, int max_turns,
                               double alpha)
{
    int lead = -1;
    Agg la;
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (lead < 0 || Better(a, la)) { lead = static_cast<int>(c); la = a; }
    }
    if (lead < 0) { return false; }
    const std::vector<int>& lv = values[static_cast<std::size_t>(lead)];
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0 || static_cast<int>(c) == lead) { continue; }
        int b = 0, d = 0;
        Discordant(lv, values[c], max_turns, b, d);
        if (b == 0 && d == 0) { continue; }
        if (RivalPosterior(b, d) + 1e-12 >= alpha) { return true; }
    }
    return false;
}
// The escalation trigger the vote reads: the paired test when MTG_NCK_ADAPT_PAIRED is on, else the built margin test.
inline bool NoReliableConsensus(const std::vector<std::vector<int>>& values, const std::vector<char>& keep, int max_turns)
{
    if (AdaptPairedOn()) { return HasContenderPaired(values, keep, max_turns, AdaptAlphaPct() / 100.0); }
    return HasContender(values, keep, max_turns, AdaptMargin());
}
// THE ESCALATION COST BOUND (MTG_NCK_ADAPT_COST_PCT, value-carrying, default 0 = no bound: today's behaviour). A budget
// RE-PRICE: with a finite decision budget, a step of `step` more worlds is admitted only while the escalation's units so far
// plus the step's projected units stay within cost_pct % of the vote's BASE cost, measured in search units when the
// escalation began (K0 own searches at one decision budget each + the stage-2 units `base_extra`). A world's projected
// cost is base / K0 (the same candidates scored on one more world). The escalation's spend so far is its own searches
// ((k_now - K0) decision budgets) plus the stage-2 units it added (extra_now - base_extra). Unlimited budget (limit < 0):
// always admitted, so every world up to the ceiling stays reachable there and a larger budget reaches proportionally more.
// Deterministic (units, never a clock: USER 12-31). cost_pct = 100 admits 8 -> 16 on a vote whose new worlds cost what the
// old ones did; 50 admits 8 -> 12. Forecast games are charged to no budget: their CPU scales with the worlds read (lazy
// forecasts), so the same percentage bounds them only approximately (doc, "cost bounds").
inline int AdaptCostPct() { static const int v = std::max(0, std::min(EnvInt("MTG_NCK_ADAPT_COST_PCT", 0), 10000)); return v; }
inline bool AdaptStepAffordable(long long limit, int k0, long long base_extra, long long extra_now, int k_now, int step,
                                int cost_pct)
{
    if (cost_pct <= 0 || limit < 0 || k0 <= 0) { return true; }
    const long long base = static_cast<long long>(k0) * limit + std::max(0LL, base_extra);
    const long long spent = static_cast<long long>(std::max(0, k_now - k0)) * limit + std::max(0LL, extra_now - base_extra);
    const long long step_cost = static_cast<long long>(std::max(0, step)) * (base / k0);
    return (spent + step_cost) * 100 <= base * static_cast<long long>(cost_pct);
}

// ==== spd-adaptk (docs/design/duel-spd-adaptk.md): SCALING FUTURES -- the EARLY STOP below the side's K ==================
// USER (2027-01-02): "So if we test some number of futures (4? 6?) and they generally agree maybe we don't need to do more
// futures. But if they disagree then we scale it up to ensure that we aren't led astray by an outlier." This relaxes the
// K >= 8 floor (USER 12-30) ONLY for the agreeing case: a disagreement restores the floor (the side's K), and the adaptive
// futures above (MTG_NCK_ADAPT_K, 12-31 "16 only without reliable consensus") take a close vote on from there.
//
// MTG_NCK_EARLY (heurarm NCK_EARLY, DEFAULT OFF until its A/B and the USER's call): stage 1 runs on worlds 0..K0-1 first
// (MTG_NCK_EARLY_K0, default 4). World k depends on k alone (its blind view key Mix(Key, 0x4B53414D50 + k), the opponent's
// determinisation k, forecast k), so these ARE the first K0 of today's K worlds (the prefix property). When every one of
// them found a win inside max_turns and all propose the same root plan (EarlyAgree), that plan is played exactly as
// today's all-agree shortcut plays it, with K = K0; the forecasts of worlds K0..K-1 are never played (S8FIX LAZYFC). Else
// stage 1 goes on over worlds K0..K-1 (their own searches only: nothing already searched is redone) and the decision is
// today's. Measured on set9-11 (2,973 decisions, the doc section 2): K0 = 4 stops 38% of decisions, the early pick is the
// K = 8 pick in 94%, and the split-sample check puts the cost at -0.04 % world-win rate per stopped decision.
// THE IDLE GUARD (MTG_NCK_EARLY_IDLE_GUARD, DEFAULT ON with the lever): an agreement on the idle pass or a land-only plan
// (IdleShape != 0) never stops early -- USER 12-31 night: "do nothing should usually lose out ... If the 8 futures are
// telling us something that seems bad we need to ... try additional futures to corroborate or refute".
// MTG_NCK_EARLY_VOTE (heurarm NCK_EARLY_VOTE, DEFAULT OFF; needs MTG_NCK_EARLY): when the first K0 worlds propose two or
// more plans, the vote runs on those K0 worlds and stops there only when its lead is reliable (EarlyVoteReliable); else
// the adaptive futures' loop adds worlds K0..K-1 in ONE step (EarlyNextK: stage 1 on each, every candidate scored on them,
// every value already scored kept) and goes on from K exactly as with the lever off.
// Both are inert on the parallel-worlds route (its lanes are sized to K when the vote starts): the caller gates them.
inline bool EarlyOn()
{
    static const bool env = EnvOn("MTG_NCK_EARLY");   // DEFAULT OFF until its A/B and the USER's call
    return heurarm::Flag(heurarm::NCK_EARLY, env);
}
inline bool EarlyVoteOn()
{
    static const bool env = EnvOn("MTG_NCK_EARLY_VOTE");   // DEFAULT OFF until its A/B (needs MTG_NCK_EARLY)
    return heurarm::Flag(heurarm::NCK_EARLY_VOTE, env);
}
inline bool EarlyIdleGuardOn() { static const bool v = EnvOn("MTG_NCK_EARLY_IDLE_GUARD", true); return v; }
// K0: MTG_NCK_EARLY_K0 (value-carrying, default 4); the per-job slot NCK_EARLY_K6 (MTG_NCK_EARLY_K6, DEFAULT OFF) makes it 6,
// so one pooled batch can carry a K0 = 4 arm and a K0 = 6 arm (the manifest's per-job flags are booleans).
inline int EarlyK0()
{
    static const int v = EnvInt("MTG_NCK_EARLY_K0", 4);
    static const bool k6 = EnvOn("MTG_NCK_EARLY_K6");
    return heurarm::Flag(heurarm::NCK_EARLY_K6, k6) ? 6 : v;
}
// The worlds stage 1 starts with for a side whose K is `k`: `k0` clamped to [2, k]. k itself (no early stop) for k <= 2.
inline int EarlyStart(int k, int k0)
{
    if (k <= 2) { return k; }
    return std::max(2, std::min(k0, k));
}
// THE STAGE-1 AGREEMENT: each of the first `k0` worlds' own searches found a win (a key other than "<none>", win turn
// within max_turns) and all propose the same root plan. A world that found no win does NOT abstain here (today's K = 8
// shortcut lets it abstain when its top adds no new key): with so few worlds a no-win world is evidence of disagreement.
inline bool EarlyAgree(const std::vector<std::string>& own, const std::vector<int>& win_turn, int max_turns, int k0)
{
    if (k0 <= 0 || own.size() < static_cast<std::size_t>(k0) || win_turn.size() < static_cast<std::size_t>(k0)) { return false; }
    for (int k = 0; k < k0; ++k)
    {
        const std::size_t kk = static_cast<std::size_t>(k);
        if (own[kk] == "<none>" || win_turn[kk] > max_turns || win_turn[kk] < 0) { return false; }
        if (own[kk] != own[0]) { return false; }
    }
    return true;
}
// The number of distinct proposals (keys other than "<none>") among the first `k0` worlds.
inline int EarlyDistinct(const std::vector<std::string>& own, int k0)
{
    std::vector<std::string> seen;
    for (int k = 0; k < k0 && static_cast<std::size_t>(k) < own.size(); ++k)
    {
        const std::string& o = own[static_cast<std::size_t>(k)];
        if (o == "<none>" || std::find(seen.begin(), seen.end(), o) != seen.end()) { continue; }
        seen.push_back(o);
    }
    return static_cast<int>(seen.size());
}
// THE PREFIX VOTE'S RELIABILITY (MTG_NCK_EARLY_VOTE): the leader (Aggregate / Better over the kept candidates, as
// HasContenderPaired) is reliable when NO other kept candidate (a) has a paired posterior P(its win rate >= the leader's)
// >= alpha (RivalPosterior on the discordant worlds), or (b) wins exactly the same worlds as the leader. (b) is the
// difference from the K >= 8 escalation test, which ignores such a rival (only win turns differ, and more worlds would not
// make that a win-probability difference): on 4 worlds two plans that win the same worlds (often NONE of them) carry no
// evidence either way, and the split-sample check found that ignoring them played a worse plan (doc section 2.4). At
// K0 = 4 this needs every rival to lose at least 2 of the leader's worlds and win none of its own (2-0: P = 0.125).
inline bool EarlyVoteReliable(const std::vector<std::vector<int>>& values, const std::vector<char>& keep, int max_turns,
                              double alpha)
{
    int lead = -1;
    Agg la;
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (lead < 0 || Better(a, la)) { lead = static_cast<int>(c); la = a; }
    }
    if (lead < 0) { return false; }
    const std::vector<int>& lv = values[static_cast<std::size_t>(lead)];
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0 || static_cast<int>(c) == lead) { continue; }
        int b = 0, d = 0;
        Discordant(lv, values[c], max_turns, b, d);
        if (b == 0 && d == 0) { return false; }
        if (RivalPosterior(b, d) + 1e-12 >= alpha) { return false; }
    }
    return true;
}
// THE WORLD SCHEDULE: the world count one escalation step reaches from `k`. Below the floor (the side's K), the floor at
// once (a disagreement restores today's worlds in one step, so the completeness rounds and the pick see exactly today's
// world set); at or above it, the adaptive futures' step up to the cap. Never below k, never above max(cap, floor).
inline int EarlyNextK(int k, int floor, int cap, int step)
{
    if (k < floor) { return floor; }
    return std::max(k, std::min(cap, k + std::max(1, step)));
}

// ==== s11fix-vote (logs/duel/s11fix-vote.md) ===========================================================================
// ITEM 1 -- THE NO-WIN WORLDS' TOP PROPOSALS (MTG_NCK_NOWIN_TOPS, heurarm NCK_NOWIN_TOPS, DEFAULT ON: completeness, it
// adds candidates and removes none). When at least one world's own search wins, the vote's candidates were only the
// winning proposals, the idle pass and their land-only twins: a world whose search found no win contributed nothing, so
// one noisy winning world decided alone (S11__Cyclone__Stompy__00 seq 12: world 0 won T6 with `land=(defer)` on a d1
// rollout, worlds 1-7 found no win and ranked the land first; no vote ran and the pass was played) or the stabilising
// line was never scored (S11__MBurn__EE__01 seq 47: 7 of 8 worlds' first option was Foothills + Parallax Wave on
// Lavamancer; only the one winning world's Opalescence was scored). Now each no-win world's TOP root option -- the first
// option its last pass scored, i.e. FSLineWin's own order, which an equal (no-)win never displaces -- joins the
// candidates with its land-only twin and is scored on every world like any proposal (deduped: on set11, at most ONE new
// key per decision). The capture is a thread-local the vote arms around each world's own search (RootTopScope); the
// full-line search offers the first 'p' option of every outermost pass root (RootTopOffer), the last pass's wins.
inline bool NowinTopsOn()
{
    static const bool env = EnvOn("MTG_NCK_NOWIN_TOPS", true);   // DEFAULT ON (completeness)
    return heurarm::Flag(heurarm::NCK_NOWIN_TOPS, env);
}
struct RootTopCapture
{
    TurnSolver::Plan plan;     // the last pass root's first scored option
    int n = 0;                 // passes that offered one (0 = none captured)
    bool pass_taken = false;   // this pass already offered its first option
};
inline thread_local RootTopCapture* t_root_top = nullptr;
struct RootTopScope
{
    RootTopCapture* prev;
    explicit RootTopScope(RootTopCapture* c) : prev(t_root_top)
    {
        if (c != nullptr) { c->n = 0; c->pass_taken = false; }
        t_root_top = c;
    }
    ~RootTopScope() { t_root_top = prev; }
    RootTopScope(const RootTopScope&) = delete;
    RootTopScope& operator=(const RootTopScope&) = delete;
};
inline void RootTopPassStart() { if (t_root_top != nullptr) { t_root_top->pass_taken = false; } }
inline void RootTopOffer(const TurnSolver::Plan& p)
{
    if (t_root_top == nullptr || t_root_top->pass_taken) { return; }
    t_root_top->plan = p;
    t_root_top->pass_taken = true;
    ++t_root_top->n;
}

// ITEM 3a -- THE IDLE PASS YIELDS TO AN EQUAL PLAY (MTG_NCK_IDLE_YIELDS, heurarm NCK_IDLE_YIELDS, DEFAULT ON, USER-ruled
// 2026-12-31: "do nothing should usually lose out. The only cases where that is not the case is if we are holding things
// up to block the opponent, (i.e. counters) the cards played are genuinely useless or worse or we have consistent
// direction from futures that this is the right play."). Applied after Pick, when Pick chose the idle pass: a play that
// wins EXACTLY as many worlds is played instead unless (i) a hold hint holds for it (duel/HoldHints.h), (ii) it is
// useless or worse (its exact-tie cost key is non-zero: a dropped cast, life spent for nothing, a net-negative cast, a
// spare instant), or (iii) the worlds consistently favour the pass (IdleConsistent). Among several such plays the best by
// the vote's own aggregate (Better) wins, the lower index on an exact tie. ORDER among equal-wins candidates only: every
// candidate is scored, the pass stays scored on every world and is still played whenever a reason holds.
inline bool IdleYieldsOn()
{
    static const bool env = EnvOn("MTG_NCK_IDLE_YIELDS", true);   // DEFAULT ON (USER-ruled 2026-12-31)
    return heurarm::Flag(heurarm::NCK_IDLE_YIELDS, env);
}
// ...and its escalation (MTG_NCK_ADAPT_SUSPECT, DEFAULT OFF): while such a rival exists, the adaptive futures add worlds.
inline bool AdaptSuspectOn()
{
    static const bool env = EnvOn("MTG_NCK_ADAPT_SUSPECT");   // DEFAULT OFF until its A/B
    return heurarm::Flag(heurarm::NCK_ADAPT_SUSPECT, env);
}
// CONSISTENT DIRECTION FROM THE FUTURES for the idle pass over a play: per world, the pass is BETTER when it wins and the
// play does not or wins later, or -- both no-win, survival measured for both (`isurv`/`psurv`, `now` >= 0) -- the pass is
// alive after the forecast turn and the play is not; the play is better symmetrically. Consistent = the pass better in at
// least 2 worlds and the play better in none. A summed-win-turn edge built from far cells (S11__Cyclone__Stompy__01 seq 4:
// land T4/T14/T9 against pass T7/T5/T8 -- the land better in world 3) is NOT consistent.
inline bool IdleConsistent(const std::vector<int>& idle, const std::vector<int>& play, int max_turns,
                           const std::vector<int>& isurv = {}, const std::vector<int>& psurv = {}, int now = -1)
{
    int ib = 0, pb = 0;
    for (std::size_t k = 0; k < idle.size() && k < play.size(); ++k)
    {
        const int iv = idle[k], pv = play[k];
        if (iv < 0 || pv < 0) { continue; }
        const bool iw = iv <= max_turns, pw = pv <= max_turns;
        if (iw || pw)
        {
            if (iw && (!pw || iv < pv)) { ++ib; }
            else if (pw && (!iw || pv < iv)) { ++pb; }
            continue;
        }
        if (now < 0 || k >= isurv.size() || k >= psurv.size()) { continue; }
        const bool ia = isurv[k] > now, pa = psurv[k] > now;
        if (ia && !pa) { ++ib; }
        else if (pa && !ia) { ++pb; }
    }
    return ib >= 2 && pb == 0;
}
// The play the idle pass at `lead` yields to, or -1. `is_pass[c]`: candidate c is the idle pass; `hold[c]`: a hold hint
// holds for c; `useless[c]`: c's cost key is non-zero. `surv` (per candidate, may be empty) / `now` feed IdleConsistent.
// s12fix-vote (set11 item 2): `extends` (may be null) makes the lead any "do nothing more" candidate -- the caller has
// established that it is one (the idle pass, or a LAND-ONLY plan: IdleShape == 1) -- and admits only the candidates c with
// (*extends)[c] != 0 as its rivals (for a land-only lead: the same land decision and something more, ExtendsLandOnly).
// Null: the lead must be the idle pass and every other candidate may be its rival, as before. `prefer` (may be null): a
// rival with (*prefer)[c] != 0 is chosen over one without, before the aggregate (MTG_NCK_IDLE_LAND_FIRST: a rival that
// makes the land drop over one that does not).
inline int IdleRival(const std::vector<std::vector<int>>& values, int lead, const std::vector<char>& keep,
                     const std::vector<char>& is_pass, const std::vector<unsigned>& hold, const std::vector<char>& useless,
                     int max_turns, const std::vector<std::vector<int>>& surv = {}, int now = -1,
                     const std::vector<char>* extends = nullptr, const std::vector<char>* prefer = nullptr)
{
    constexpr double eps = 1e-9;
    if (lead < 0 || static_cast<std::size_t>(lead) >= values.size()) { return -1; }
    const std::size_t L = static_cast<std::size_t>(lead);
    if (extends == nullptr && (L >= is_pass.size() || is_pass[L] == 0)) { return -1; }
    static const std::vector<int> kNone;
    const Agg la = Aggregate(values[L], max_turns);
    int best = -1;
    bool bpref = false;
    Agg ba;
    for (std::size_t c = 0; c < values.size(); ++c)
    {
        if (c == L || (c < keep.size() && keep[c] == 0) || (c < is_pass.size() && is_pass[c] != 0)) { continue; }
        if ((c < hold.size() && hold[c] != 0) || (c < useless.size() && useless[c] != 0)) { continue; }
        if (extends != nullptr && (c >= extends->size() || (*extends)[c] == 0)) { continue; }
        bool absent = false;
        for (int v : values[c]) { absent = absent || v < 0; }
        if (absent) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (std::abs(a.wins - la.wins) > eps) { continue; }
        if (IdleConsistent(values[L], values[c], max_turns, L < surv.size() ? surv[L] : kNone, c < surv.size() ? surv[c] : kNone,
                           now))
        { continue; }
        const bool pf = prefer != nullptr && c < prefer->size() && (*prefer)[c] != 0;
        if (best < 0 || (pf && !bpref) || (pf == bpref && Better(a, ba))) { best = static_cast<int>(c); ba = a; bpref = pf; }
    }
    return best;
}

// s12fix-vote (set11 item 2: S10r__Stompy__EE__01 seq 32 / seq 15). THREE EXTENSIONS OF THE IDLE YIELD, all under the
// same USER ruling (2026-12-31 night, verbatim: "Actually yeah, do nothing should usually lose out. The only cases where
// that is not the case is if we are holding things up to block the opponent, (i.e. counters) the cards played are
// genuinely useless or worse or we have consistent direction from futures that this is the right play."), each an ORDER
// among candidates that win exactly as many worlds; nothing is removed, the idle pass stays scored on every world.
// (1) MTG_NCK_IDLE_NOM2 (DEFAULT ON): a side that plays NO searched second main (AIEngine::SetSearchPostCombat false:
//     GoldFishRunner::DeckUsesSecondMain, e.g. Stompy) has ONE main phase a turn; main 1's pass defers a cast to NEXT turn,
//     not to main 2, and the search models exactly that (its lines carry no post-combat main). So the 1v1 timing rule
//     (USER X-1: main 1 only when it affects combat), which kept main-1 CAST rivals out of the yield, does not apply: a
//     cast rival qualifies like a land-only one. Seq 32: `<pass>` T7 T11 T9 T8 T9 T7 T9 T9 over `land=Forest + Elvish
//     Archdruid` T7 T11 T12 T11 T11 T6 T10 T14 (8/8 each; the land-only twin was bound-dropped at 7/8); the Archdruid is
//     better in world 5, so the pass is not consistent, and Stompy played nothing all turn (it has no main 2).
// (2) MTG_NCK_IDLE_LANDONLY (DEFAULT ON): a LAND-ONLY pick is "do nothing more" after its land, so it yields the same way to
//     an equal-wins rival that makes the SAME land decision and plays more (ExtendsLandOnly). Seq 15: `land=Forest` T6 T7
//     T10 T6 T4 T8 T5 T5 over `land=Forest + Elvish Mystic + Worldly Tutor` T6 T7 T10 T6 T4 T9 T5 T5 (one world-turn).
// (3) MTG_NCK_IDLE_LAND_FIRST (DEFAULT ON): among the pass's rivals, one that makes the land drop is preferred over one
//     that defers it (seq 32: `land=Forest + Archdruid` over `land=(defer) + Archdruid`, 8/8 each): the land drop spends no
//     mana and keeps every card, the same "do nothing should usually lose out" applied to the drop.
inline bool IdleNoMain2On() { static const bool v = EnvOn("MTG_NCK_IDLE_NOM2", true); return v; }
inline bool IdleLandOnlyOn() { static const bool v = EnvOn("MTG_NCK_IDLE_LANDONLY", true); return v; }
inline bool IdleLandFirstOn() { static const bool v = EnvOn("MTG_NCK_IDLE_LAND_FIRST", true); return v; }
// A plan's shape for the idle yield: 2 = nothing at all (the idle pass / an empty plan), 1 = LAND-ONLY (a decided land drop,
// its fetch cracks, nothing else), 0 = plays something more (a cast, a non-land activation).
inline int IdleShape(const TurnSolver::Plan& p)
{
    bool other = false;
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::PlayLand || TurnSolver::IsLandSearchActivation(a)) { continue; }
        other = true;
    }
    if (other) { return 0; }
    return (p.land_decided && !p.land_to_play.empty()) ? 1 : 2;
}
// The plan makes a land drop (a decided, named land).
inline bool MakesLandDrop(const TurnSolver::Plan& p) { return p.land_decided && !p.land_to_play.empty(); }
// `rival` extends the LAND-ONLY `lead`: the same land decision, and something more played.
inline bool ExtendsLandOnly(const TurnSolver::Plan& lead, const TurnSolver::Plan& rival)
{
    return MakesLandDrop(lead) && MakesLandDrop(rival) && rival.land_to_play == lead.land_to_play && IdleShape(rival) == 0;
}

// s12fix-vote (set11 item 4: S11__Stompy__EE__01 seq 33). THE COMPLETENESS ROUND'S NO-WIN TOPS (MTG_NCK_COMP_NOWIN_TOPS,
// DEFAULT ON; a completeness addition: candidates are added, none removed). A completeness round's world search (every
// scored plan excluded) that finds NO win returned no line, so its RootKey was "<none>" and it proposed nothing; a round in
// which every world found no win admitted nothing and ENDED the rounds. So a plan found first in all 8 worlds was never
// scored when no world won with it (seq 33: round 2 ranked `land=Forest: Enchantress's Presence` first in every world; the
// vote kept 4 candidates). Now such a world proposes its TOP root option -- the first option its last pass scored
// (RootTopCapture, the stage-1 no-win tops' mechanism, NowinTopsOn) -- which joins the candidates like any proposal (its
// line the plan alone, LandTwinLine's shape) and is scored on every world. Rounds still stop when the pool is spent or a
// round adds nothing; at an unlimited budget they now run until every root plan is scored, as the rounds' contract says.
inline bool CompNowinTopsOn() { static const bool v = EnvOn("MTG_NCK_COMP_NOWIN_TOPS", true); return v; }
// The vote's current leader by Aggregate / Better among the kept candidates (HasContender's leader).
inline int Leader(const std::vector<std::vector<int>>& values, const std::vector<char>& keep, int max_turns)
{
    int lead = -1;
    Agg la;
    for (std::size_t c = 0; c < values.size() && c < keep.size(); ++c)
    {
        if (keep[c] == 0) { continue; }
        const Agg a = Aggregate(values[c], max_turns);
        if (lead < 0 || Better(a, la)) { lead = static_cast<int>(c); la = a; }
    }
    return lead;
}

// ITEM 2 -- SURVIVAL AGAINST A LONE WIN (MTG_NCK_ALIVE_LAMBDA, heurarm NCK_ALIVE_LAMBDA, DEFAULT OFF: a USER design
// decision). USER 2026-12-31: "Even if none find the win the longer you can survive the better chance you have of turning
// things around. We should try to stabilize by clearing their board, removing their combo etc." The first key becomes
// wins + lambda x alive, alive = no-win worlds in which the candidate is alive after the opponent's forecast turn
// (Agg::alive, measured by the DR survival search). lambda = MTG_NCK_ALIVE_LAMBDA_PM / 1000 (default 500: two worlds
// alive where the rival dies outweigh one world won). Everything after the first key is Pick's order.
inline bool AliveLambdaOn()
{
    static const bool env = EnvOn("MTG_NCK_ALIVE_LAMBDA");   // DEFAULT OFF
    return heurarm::Flag(heurarm::NCK_ALIVE_LAMBDA, env);
}
inline double AliveLambda() { static const double v = std::max(0, EnvInt("MTG_NCK_ALIVE_LAMBDA_PM", 500)) / 1000.0; return v; }
// The candidates that could overtake (or be overtaken by) the leader under the lambda score: wins + lambda x (no-win
// worlds) >= the leader's wins. Survival is measured only for these (its cost: one decision budget per no-win cell).
inline bool AliveLambdaReach(const Agg& a, const Agg& lead, int k, double lambda)
{
    return a.wins + lambda * (static_cast<double>(k) - a.wins) + 1e-9 >= lead.wins;
}
// The index with the best wins + lambda x alive; equal scores fall to Pick's order over those candidates (`order`: Pick's
// ranking, best first). -1 when values is empty.
inline int PickAliveLambda(const std::vector<std::vector<int>>& values, int max_turns, const std::vector<std::vector<int>>& surv,
                           int now, double lambda, const std::vector<int>& order)
{
    constexpr double eps = 1e-9;
    static const std::vector<int> kNone;
    int best = -1;
    double bs = 0.0;
    for (int c : order)
    {
        const std::size_t cc = static_cast<std::size_t>(c);
        if (cc >= values.size()) { continue; }
        const Agg a = Aggregate(values[cc], max_turns, {}, cc < surv.size() ? surv[cc] : kNone, now);
        const double sc = a.wins + lambda * a.alive;
        if (best < 0 || sc > bs + eps) { best = c; bs = sc; }
    }
    return best;
}

}   // namespace nck
