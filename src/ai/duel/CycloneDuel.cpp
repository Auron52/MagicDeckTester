#include "CycloneDuel.h"
// Unpredictable Cyclone duel overrides (see CycloneDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

#include "../BudgetBindLog.h"   // spd-prunecyc P1: bindlog::t_in_forecast (MTG_DUEL_CYC_ULAMOG_TOPK_FCAST)
#include "../HeuristicArm.h"
#include "InstantWindows.h"   // prunes-cyc item 4
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameLogger.h"
#include "../../core/SpellEffects.h"

#include <algorithm>

const char* CycloneDuel::DuelName() const { return "CycloneDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool CycloneDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Unpredictable Cyclone";
}

// ---- WP13: TOXIC DELUGE (USER ruling 2, 2026-12-06, verbatim in duel-audit-round2.md) --------------------------------
// "Toxic Deluge should indeed be unpruned with a real opponent." / "If they have no creatures, though, it can remain
// pruned." / "I wouldn't search X most of the time. Usually you just want to wipe everything on their end. The only
// counterexamples are cases where the life cost is heavy for less benefit, say if we need to pay a lot extra to kill
// one less-threatening creature or if our own creatures are at risk."
//
// The card's sweep is modelled (CardParams::pay_x_life_all_creatures_minus_x), so the duel casts it. A CAPABILITY; the
// goldfish CycloneProvider keeps the 2026-10-27 ruling (never cast), so goldfish Cyclone is byte-identical.
bool CycloneDuel::CastsModelledInertCard(const CardDefinition& def) const
{
    return def.params.pay_x_life_all_creatures_minus_x;
}

namespace
{
// Does anyone but `controller` control a creature (Opalescence-animated enchantments count: the type static makes them
// creatures; a man-land animated this turn counts too)?
bool OpposingCreature(const GameState& s, int controller)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller && (p.card.IsCreature() || p.is_animated)) { return true; }
    }
    return false;
}
}   // namespace

// Ruling 2's prune: the Deluge is not offered while the opponent controls no creature. Every other card keeps the
// goldfish provider's answer. A human Cyclone keeps the cast (the viewer is never narrowed).
bool CycloneDuel::OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const
{
    if (def.params.pay_x_life_all_creatures_minus_x)
    {
        if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::XSpell)) { return true; }
        return OpposingCreature(s, controller);
    }
    // prunes-cyc item 4: the shared instant-window category (DEFAULT OFF; never in human play).
    if (InstantWindowsLive() && !HumanPlayActive() && instwin::InScope(def, instwin::Use::InstantCast))
    {
        const CycloneWindowFacts cf = CycloneInstantWindowFacts(s, controller, def, false);
        instwin::Facts f;
        f.win_now = cf.win_now;
        f.end_step_offers = cf.end_step_offers;
        if (!instwin::AdmitOwnTurnUse(s, controller, def, instwin::Use::InstantCast, f)) { return false; }
    }
    return DuelBase<CycloneProvider>::OffersCastNow(s, controller, def);
}

bool CycloneDuel::InstantWindowsLive() const
{
    static const bool on = EnvOn("MTG_DUEL_INSTANT_WINDOWS");   // DEFAULT OFF (prunes-cyc item 4; a lossy prune)
    return heurarm::Flag(heurarm::DUEL_INSTANT_WINDOWS, on);
}

// Ruling 2's X set, a RESTRICTION of the engine's menu `xs` (AllCreaturesMinusXCandidates: the smallest X per distinct
// death set, up to the X that kills every creature; payable X only reach the action list). The search branches over
// what is left; nothing here picks one.
//   * X_all: the smallest engine X that kills EVERY opposing creature ("usually you just want to wipe everything on
//     their end"; the max opposing lethal toughness, read off the predicted death sets so lords, life-dependent
//     toughness and damage already marked are counted).
//   * X_spare: only when X_all also kills creatures of ours -- the LARGEST lower opposing breakpoint (an engine X at
//     which some opposing creature first dies) that kills strictly fewer of ours than X_all and at least one of
//     theirs ("or if our own creatures are at risk"). One such X, per the ruling's "a lower breakpoint".
//   * X_all not payable (X <= life - 1): the largest payable opposing breakpoint instead (agent default: the
//     ruling does not cover an unaffordable wipe; the most of their board the life allows).
// Every other X (X = 0, own-only breakpoints, a partial wipe that spares nothing of ours) is dropped. If the engine
// menu holds no opposing breakpoint at all, it is left unchanged.
// MTG_UNPRUNE=xspell (or MTG_UNPRUNED) restores the engine's menu. Never called in human play (every X is offered).
void CycloneDuel::SweepXCandidates(const GameState& s, int controller, const CardDefinition& def,
                                   std::vector<int>& xs) const
{
    if (!def.params.pay_x_life_all_creatures_minus_x || xs.empty()) { return; }
    if (DecisionUnpruned(UnprunedGate::XSpell)) { return; }
    int opp_total = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller && p.card.IsCreature()) { ++opp_total; }
    }
    if (opp_total == 0) { return; }
    const int life = s.players[static_cast<std::size_t>(controller)].life;
    auto controller_of = [&](int num) -> int
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p.controller_index; } }
        return -1;
    };
    struct Row { int x; int opp; int own; bool opp_break; };
    std::vector<Row> rows;
    GameState scratch = s;
    std::vector<int> dead;
    int prev_opp = 0;
    std::vector<int> sorted = xs;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    for (int x : sorted)
    {
        if (x <= 0) { continue; }
        (void)AllCreaturesMinusXDeaths(s, controller, x, scratch, dead);
        Row r{ x, 0, 0, false };
        for (int n : dead)
        {
            const int c = controller_of(n);
            if (c == controller) { ++r.own; }
            else if (c >= 0)     { ++r.opp; }
        }
        r.opp_break = r.opp > prev_opp;
        prev_opp = std::max(prev_opp, r.opp);
        rows.push_back(r);
    }
    const Row* all = nullptr;
    for (const Row& r : rows) { if (r.opp >= opp_total) { all = &r; break; } }
    std::vector<int> keep;
    if (all != nullptr && all->x <= life - 1)
    {
        keep.push_back(all->x);
        if (all->own > 0)
        {
            const Row* spare = nullptr;
            for (const Row& r : rows)
            {
                if (r.x >= all->x) { break; }
                if (r.opp_break && r.opp > 0 && r.own < all->own) { spare = &r; }
            }
            if (spare != nullptr) { keep.push_back(spare->x); }
        }
    }
    else
    {
        const Row* best = nullptr;
        for (const Row& r : rows)
        {
            if (r.x > life - 1) { break; }
            if (r.opp_break && r.opp > 0) { best = &r; }
        }
        if (best != nullptr) { keep.push_back(best->x); }
    }
    if (keep.empty()) { return; }
    std::sort(keep.begin(), keep.end());
    xs = std::move(keep);
}

// ---- review set 1 WP-C1: THE DELUGE POWER READ (see CycloneDuel.h for the USER's words and the calibration) ---------
CycloneDuel::DelugeRead CycloneDuel::ReadDelugePower(const GameState& s, int me, const duelprov::OpponentProfile& opp)
{
    DelugeRead r;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == me) { continue; }
        if (p.card.IsLand()) { ++r.opp_mana; }
        if (!p.card.IsCreature() && !p.is_animated) { continue; }
        const int mv = std::max(1, p.card.m_mana_cost.ManaValue());
        r.board += mv;
        if (p.card.HasSupertype(Supertype::Legendary)) { r.board += mv + 2; }   // the lynchpin weight
    }
    r.opp_mana = std::max(1, r.opp_mana);
    r.turns10 = 10 * r.board / r.opp_mana;
    r.creature_cards = opp.creature_cards;
    const bool creature_deck = r.creature_cards >= kCreatureDeckCards;
    if (r.turns10 >= 20 || (creature_deck && r.turns10 >= 10)) { r.level = 2; }
    else if (r.turns10 >= 10 || creature_deck)                { r.level = 1; }
    // prunes-cyc item 2: MTG_DUEL_DELUGE_PRESSURE (DEFAULT OFF; CycloneDuel.h). Only RAISES the level.
    if (opp.pressures_life && DelugePressureOn())
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index == me || (!p.card.IsCreature() && !p.is_animated)) { continue; }
            r.pressure_power += std::max(0, CombatPowerOf(p, s));
        }
        if (r.pressure_power >= kDelugePressureTop) { r.level = 2; }
        else if (r.pressure_power >= 1)             { r.level = std::max(r.level, 1); }
    }
    return r;
}

// THE DUEL REMAND KEEP RANK (MTG_DUEL_CYC_REMAND_RANK, DEFAULT OFF; DecisionProviders.h DuelRemandKeep). A Remand
// target = a nonland card of printed MV >= 4 (the same bar as opresp::PlayoutCounterWorthy's rule 3, so the rank and the
// leaf's counter policy agree on what is worth holding for) or a card the opponent's duel class names as a lock / combo
// piece (Parallax Wave at MV 3). Copies are summed.
int CycloneDuel::RemandTargetsInList(const duelprov::OpponentProfile& opp)
{
    int n = 0;
    for (const auto& [name, copies] : opp.decklist)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        if (def == nullptr || def->card.IsLand()) { continue; }
        const bool lock = std::find(opp.lock_piece_names.begin(), opp.lock_piece_names.end(), name)
                       != opp.lock_piece_names.end();
        if (lock || PrintedSpellManaValue(*def) >= 4) { n += copies; }
    }
    return n;
}
bool CycloneDuel::DuelRemandKeep(const GameState& s, int me) const
{
    (void)s; (void)me;
    static const bool on = EnvOn("MTG_DUEL_CYC_REMAND_RANK");   // DEFAULT OFF (USER-owned order); =1 -> duel rank
    if (!heurarm::Flag(heurarm::DUEL_CYC_REMAND_RANK, on)) { return false; }
    return RemandTargetsInList(Opp()) >= kRemandTargetCopies;
}
// s12fix-cyc item 3: see CycloneDuel.h.
bool CycloneDuel::SurplusRemandPruneOn()
{
    static const bool on = EnvOn("MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE");   // DEFAULT OFF (a lossy prune, USER-owned)
    return on;
}
bool CycloneDuel::SurplusCycloneHit(const GameState& s, int controller, const CardDefinition& hit)
{
    if (!hit.params.cycle_draw_exile_shared_type_freecast) { return false; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.cycle_draw_exile_shared_type_freecast) { return true; }
    }
    return false;
}
bool CycloneDuel::AdmitRemandOnFreeCast(const GameState& s, int controller, const CardDefinition& hit) const
{
    if (SurplusRemandPruneOn() && !DecisionUnpruned() && SurplusCycloneHit(s, controller, hit))
    { return false; }
    if (!CycloneProvider::AdmitRemandOnFreeCast(s, controller, hit)) { return false; }
    // spd-remand P4 (MTG_DUEL_CYC_SELF_REMAND, DEFAULT OFF): only exception (a) keeps the take-and-Remand.
    if (!SelfRemandOn() && !spdprune::CensusOn()) { return true; }
    return !SelfRemandCut(kSrFreeCast, spdprune::SelfRemandKeepFreeCast(SelfRemandHitOf(s, controller, hit)));
}

// ============================================================================================================================
// spd-remand P4 (docs/design/duel-spd-remand.md): the self-Remand prune. Rules and census in SpdPrunes.h.
// ============================================================================================================================
bool CycloneDuel::SelfRemandOn()
{
    static const bool env = EnvOn("MTG_DUEL_CYC_SELF_REMAND");   // DEFAULT OFF (spd-remand P4; a lossy prune, USER-owned)
    return heurarm::Flag(heurarm::DUEL_CYC_SELF_REMAND, env);
}

// A DRAW cycler: the card has cycling (cycling_cost), and that cycling draws -- so Cyclone's draw replacement walks again
// when it is cycled. Channel (Reinforced Ronin) is not cycling; a typecycle draws nothing (no walk).
bool CycloneDuel::DrawCycler(const CardDefinition& d)
{
    return d.params.cycling_cost.has_value() && !d.params.cycling_is_channel && d.params.cycling_search_subtype.empty();
}

spdprune::SelfRemandHit CycloneDuel::SelfRemandHitOf(const GameState& s, int controller, const CardDefinition& hit)
{
    spdprune::SelfRemandHit h;
    h.draw_cycler = DrawCycler(hit);
    h.surplus_replacer = SurplusCycloneHit(s, controller, hit);
    return h;
}

spdprune::CounterFacts CycloneDuel::CounterFactsOf(const GameState& opp_view, int opp, const CardDefinition& counter,
                                                   const ModalPlan& plan, bool targets_our_spell)
{
    spdprune::CounterFacts f;
    f.targets_our_spell = targets_our_spell;
    // (b) the HARD cast only (USER 01-02: "having mana to recast it is more what I was thinking of"): a printed mana cost
    // and enough untapped mana. Colour-agnostic total (SpareUntappedMana): optimistic, so it reopens in doubt.
    f.has_mana_cost = !counter.card.IsLand() && (counter.card.m_mana_cost.ManaValue() > 0 || counter.card.m_mana_cost.has_x);
    f.hard_cost_mv = counter.card.m_mana_cost.ManaValue();
    f.opp_spare_mana = SpareUntappedMana(opp_view, opp);
    // (c) extras and targets, read off the counter's own data and the cast's chosen modes.
    const CardParams& p = counter.params;
    if (p.modal_modes.empty())
    {
        // "Counter target spell." plus its resolution extras (the same list as OpponentResponses' C3 rule): one target.
        f.extras = p.draw > 0 || p.delayed_draw_next_upkeep > 0 || p.delayed_target_controller_may_draw_next_upkeep > 0
                || p.untap_lands_on_resolve > 0;
        f.only_target_ours = true;
        return f;
    }
    if (plan.Empty())
    {
        // An unpinned modal cast: its modes are unknown here. Reopen in doubt (a lossy prune keeps what it cannot rule out).
        f.extras = true;
        f.only_target_ours = true;
        return f;
    }
    f.only_target_ours = true;
    for (std::size_t i = 0; i < p.modal_modes.size(); ++i)
    {
        if (!plan.Has(static_cast<int>(i))) { continue; }
        switch (p.modal_modes[i])
        {
            case ModalMode::CounterSpell:
            case ModalMode::CounterSpellThatTargetsYou: break;   // the counter mode: its target is our spell
            // Targeted modes: another target, so the counter still resolves for this mode when our spell leaves (608.2b).
            case ModalMode::CounterAbility:
            case ModalMode::BouncePermanent:
            case ModalMode::BounceNonland:
            case ModalMode::TargetPlayerDraws:
            case ModalMode::TokenCopyOwnCreature:
            case ModalMode::GainControlNonlandMvLe:
            case ModalMode::RegenerateTargetCreature:
            case ModalMode::TargetPlayerDrawsX:
            case ModalMode::TargetPlayerMillsX:
                f.extras = true;
                f.only_target_ours = false;
                break;
            default: f.extras = true; break;   // untargeted (YouDraw, TapAllOppCreatures, ...): lost if the spell fizzles
        }
    }
    return f;
}

bool CycloneDuel::SelfRemandCut(SelfRemandSite site, bool keep)
{
    const bool on = SelfRemandOn();
    if (!on && !spdprune::CensusOn()) { return false; }
    if (HumanPlayActive() || DecisionUnpruned()) { return false; }
    const spdprune::Verdict v = spdprune::Gate(on, keep);
    if (v.count)
    {
        spdprune::Counters& st = spdprune::Stats();
        switch (site)
        {
            case kSrRider:
                st.sr_rider_calls.fetch_add(1, std::memory_order_relaxed);
                if (!keep) { st.sr_rider_cut.fetch_add(1, std::memory_order_relaxed); }
                break;
            case kSrFreeCast:
                st.sr_fc_calls.fetch_add(1, std::memory_order_relaxed);
                if (keep) { st.sr_fc_kept.fetch_add(1, std::memory_order_relaxed); }
                else      { st.sr_fc_cut.fetch_add(1, std::memory_order_relaxed); }
                break;
            case kSrChain:
                st.sr_chain_calls.fetch_add(1, std::memory_order_relaxed);
                if (!keep) { st.sr_chain_cut.fetch_add(1, std::memory_order_relaxed); }
                break;
        }
        duelprune::NoteCount("cyc_self_remand", 1, keep ? 0 : 1, keep ? 1 : 0);   // int13k-g: one census report
    }
    return v.apply;
}

// A hand cast is never Cyclone's free cast, so no exception applies: the rider is refused (the plain cast stays offered).
// CycloneProvider::AdmitRemandOnlyCast asks this hook too, so the Remand-only cast is refused with it.
bool CycloneDuel::AdmitRemandRider(const GameState& s, int controller, const CardDefinition& target) const
{
    if (!CycloneProvider::AdmitRemandRider(s, controller, target)) { return false; }
    return !SelfRemandCut(kSrRider, /*keep=*/false);
}

// Remand B on our own Remand A: A is a Remand, never a cycler, so no exception applies. The goldfish gate is
// CycloneProvider::AdmitRemandOnRemand's own rule (the ceiling on A), restated qualified so this site counts as the chain.
bool CycloneDuel::AdmitRemandOnRemand(const GameState& s, int controller, const CardDefinition& remand) const
{
    if (!CycloneProvider::AdmitRemandRider(s, controller, remand)) { return false; }
    return !SelfRemandCut(kSrChain, /*keep=*/false);
}
bool CycloneDuel::DelugePressureOn()
{
    static const bool on = EnvOn("MTG_DUEL_DELUGE_PRESSURE");   // DEFAULT OFF (prunes-cyc item 2; USER-owned order)
    return heurarm::Flag(heurarm::DUEL_DELUGE_PRESSURE, on);
}
bool CycloneDuel::DuelPutBackBuckets(const GameState& s, int me) const
{
    (void)s; (void)me;
    static const bool on = EnvOn("MTG_DUEL_CYC_PB_BUCKETS");   // DEFAULT OFF (prunes-cyc item 2; USER-owned order)
    return heurarm::Flag(heurarm::DUEL_CYC_PB_BUCKETS, on);
}

namespace
{
// MTG_DUEL_DELUGE_FETCH (DEFAULT ON, USER Q13 2026-12-22; HeuristicArm.h): the Tarn doctrine's black target for a live Deluge.
bool DelugeFetchOn()
{
    static const bool on = EnvOn("MTG_DUEL_DELUGE_FETCH", true);   // DEFAULT ON (USER Q13); =0 -> not admitted
    return heurarm::Flag(heurarm::DUEL_DELUGE_FETCH, on);
}
bool DefMakesBlack(const CardDefinition& d)
{
    return std::find(d.params.produces.begin(), d.params.produces.end(), Color::Black) != d.params.produces.end();
}
// MTG_DUEL_DELUGE_FETCH_KNOWN (DEFAULT ON; an AMENDMENT of MTG_DUEL_DELUGE_FETCH, inert while that is off). USER
// 2026-12-22 (Q13): "For Fetch I don't think that rule is quite enough. Having a known Deluge in the top few cards should
// be enough."
bool DelugeFetchKnownOn()
{
    static const bool on = EnvOn("MTG_DUEL_DELUGE_FETCH_KNOWN", true);   // DEFAULT ON (amends FETCH); =0 -> hand only
    return heurarm::Flag(heurarm::DUEL_DELUGE_FETCH_KNOWN, on);
}
}   // namespace

// "A known Deluge in the top few cards" (Q13). KNOWN = Library::KnownAt: a card WE put there or looked at (a Brainstorm
// put-back, a Ponder keep, a Long-Term Plans tutor), never the engine's hidden order, so the blind search reads nothing
// it should not. "The top few" = the cards we can reach BEFORE the Deluge would want to be cast anyway, i.e. the next
// draw step plus the draws we hold: each Brainstorm / Brainsurge its draw, each Ponder its look (it draws any one of
// the cards it sees), each creature cycler one. A deeper known Deluge is not "coming", so the fetch keeps its goldfish
// doctrine. (The agent's definition of "few"; the USER's words name no number.)
int CycloneDuel::DelugeReachDepth(const GameState& s, int controller)
{
    int reach = 1;   // the next draw step
    for (const Card& c : s.players[static_cast<std::size_t>(controller)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        const CardParams& pp = d->params;
        if (pp.draw > 0 && pp.put_back_from_hand > 0)  { reach += pp.draw; }
        else if (pp.draw > 0 && pp.cast_reorder > 0)   { reach += std::max(pp.draw, pp.cast_reorder); }
        else if (d->card.IsCreature() && pp.cycling_cost.has_value()) { reach += 1; }
    }
    return reach;
}
bool CycloneDuel::KnownDelugeInReach(const GameState& s, int controller)
{
    const Library& lib = s.players[static_cast<std::size_t>(controller)].library;
    const std::size_t reach = std::min<std::size_t>(lib.size(), static_cast<std::size_t>(DelugeReachDepth(s, controller)));
    for (std::size_t i = 0; i < reach; ++i)
    {
        if (!lib.KnownAt(i)) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(lib.RawAt(i));
        if (d != nullptr && d->params.pay_x_life_all_creatures_minus_x) { return true; }
    }
    return false;
}

// THE DUEL TARN DOCTRINE (MTG_DUEL_DELUGE_FETCH). The goldfish doctrine (CycloneProvider::FetchSearchCandidates: the
// rule's pick, plus Xander's Lounge when the mana is idle) never looks at black, because the goldfish never casts Toxic
// Deluge. e017 (review set 1, EE vs Cyclone, set-4 deal g19n): the T2 Tarn took Steam Vents over Watery Grave, no black
// source ever followed, and Deluge sat uncastable in hand on T6-T7 against an Opalescence board until EE won on T9. The
// duel variant ADMITS the first black-producing target of the doctrine's own ranking beside its answer when a Toxic
// Deluge is in hand, no land we control or hold makes black, and the power read rates the Deluge live (level >= 1). A
// restriction widened by one option; the search branches over the result (and WP21's ruled duel prune applies after it,
// as for every duel fetch). The fetch-defer work (wip/duel-fetch-defer) does not reach this deck: its own doctrine
// narrows first.
std::vector<std::string> CycloneDuel::FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                            const std::vector<std::string>& ranked) const
{
    std::vector<std::string> out = DuelBase<CycloneProvider>::FetchSearchCandidates(s, controller, fetch_pp, ranked);
    if (!DelugeFetchOn() || ranked.size() <= out.size()) { return out; }
    bool deluge = false;
    for (const Card& c : s.players[static_cast<std::size_t>(controller)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        if (d->params.pay_x_life_all_creatures_minus_x) { deluge = true; }
        if (d->card.IsLand() && d->params.fetch_land_types.empty() && DefMakesBlack(*d)) { return out; }
    }
    if (!deluge && DelugeFetchKnownOn()) { deluge = KnownDelugeInReach(s, controller); }
    // HOOK (USER 2026-12-22, Q13, second half -- owned by the life-danger work, wip/duel-lifedanger, NOT built here):
    // "Arguably we could be even more aggressive when life is unimportant and just get black when we aren't starved for
    // other colours and can afford to do so." That clause widens THIS admission: with no Deluge in hand or known in
    // reach, admit the black target when the life-danger read rates our life unimportant and the doctrine's own pick
    // is not the only source of a colour we are short of. It belongs here, after the Deluge test and before the
    // black-source test below (a black source already in hand or play still makes the black target redundant).
    if (!deluge) { return out; }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != controller || !q.card.IsLand()) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
        if (d != nullptr && d->params.fetch_land_types.empty() && DefMakesBlack(*d)) { return out; }
    }
    if (ReadDelugePower(s, controller, Opp()).level < 1) { return out; }
    for (const std::string& nm : ranked)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
        if (d == nullptr || !DefMakesBlack(*d)) { continue; }
        if (std::find(out.begin(), out.end(), nm) == out.end()) { out.push_back(nm); }
        break;
    }
    return out;
}

// ---- WP-C1 follow-up: THE DUEL CYCLER RULE (MTG_DUEL_DELUGE_CYCLE) ----------------------------------------------------
// The goldfish CYCLER RULE (CycloneCyclerRuleApply, USER 2026-10-28: "I like to keep Street Wraith for Cyclone when that is
// an option") drops the FREE creature cycler from a plan's cycle seed while a Cyclone is in hand or known on top and none
// is out. Against a real board that prune can remove the only route to a sweeper: C1ALL__006 (review set 1 WP-C1 A/B,
// logs/duel/review-set1/wpc1-deluge-rootcause.md) R5 -- a Ponder kept Street Wraith over Toxic Deluge, Enchanted Evening
// had 11 power (two Opalescences, Exploration, Sterling Grove; no Parallax Wave), Cyclone sat at 14 life with {2}{B} open
// and two Cyclones in hand. Cycling the Wraith draws the Deluge and X = 4 wipes the board; the rule left only "pass" and
// a Cyclone cycle that strands the Deluge without mana, and EE dealt 11 that turn. USER 2026-12-20 on the Deluge
// heuristics: "we cannot leave those heuristics as-is for 1v1. Instead we should be looking at the board and deck profile
// of our opponent and deciding the power level of Deluge in that context."
// Re-admitted only on the no-Cyclone-out side (`if_not`): the rule's Cyclone-out choice between Curator and Wraith is
// about mana and stays as it is. KNOWN top only (Library::KnownAt(0)), so a blind search never reads a hidden order.
namespace
{
bool DelugeCycleOn()
{
    static const bool on = EnvOn("MTG_DUEL_DELUGE_CYCLE", true);   // DEFAULT ON (USER Q13); =0 -> the goldfish rule
    return heurarm::Flag(heurarm::DUEL_DELUGE_CYCLE, on);
}
}   // namespace

bool CycloneDuel::CycleSeedAdmissionSets(const GameState& s, std::vector<std::string>& if_replacer_out,
                                         std::vector<std::string>& if_not) const
{
    const bool on = DuelBase<CycloneProvider>::CycleSeedAdmissionSets(s, if_replacer_out, if_not);
    if (!on || !DelugeCycleOn()) { return on; }
    const int me = s.active_player_index;
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    if (pl.library.size() == 0 || !pl.library.KnownAt(0)) { return on; }
    const CardDefinition* top = CardDatabase::Instance().LookupCached(pl.library.RawAt(0));
    if (top == nullptr || !top->params.pay_x_life_all_creatures_minus_x) { return on; }
    if (!OpposingCreature(s, me) || ReadDelugePower(s, me, Opp()).level < 1) { return on; }
    for (const Card& c : pl.hand)
    {
        if (c.m_is_staged) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || !d->card.IsCreature() || !d->params.cycling_cost.has_value()
            || d->params.cycling_cost->ManaValue() != 0 || !CyclingLifePayable(s, me, *d))
        { continue; }
        const std::string nm = c.m_name.str();
        if (std::find(if_not.begin(), if_not.end(), nm) == if_not.end()) { if_not.push_back(nm); }
    }
    return on;
}

// ============================================================================================================================
// spd-prunecyc (docs/design/duel-spd-prunecyc.md): P1 Ulamog's cast-trigger targets, P2 the free cast's decline pin. Both
// DEFAULT OFF (lossy provider prunes); the rules, confounders and census are in SpdPrunes.h. Never in human play or under
// the unpruned gate. Reading bindlog::t_in_forecast (a diagnostic thread-local until now) makes the forecast scope a PLAY
// input for MTG_DUEL_CYC_ULAMOG_TOPK_FCAST only; it is set by PlayForecast's own scope on the thread that plays the game.
// ============================================================================================================================
bool CycloneDuel::UlamogOppOn()
{
    static const bool env = EnvOn("MTG_DUEL_CYC_ULAMOG_OPP");   // DEFAULT OFF (spd-prunecyc P1; a lossy prune)
    return heurarm::Flag(heurarm::DUEL_CYC_ULAMOG_OPP, env);
}

int CycloneDuel::UlamogTopK()
{
    static const int all = EnvInt("MTG_DUEL_CYC_ULAMOG_TOPK", 0);          // DEFAULT 0 = off
    static const int fcast = EnvInt("MTG_DUEL_CYC_ULAMOG_TOPK_FCAST", 0);  // DEFAULT 0 = off; forecast games only
    if (fcast > 0 && bindlog::t_in_forecast > 0) { return fcast; }
    return all > 0 ? all : 0;
}

spdprune::UlamogFacts CycloneDuel::UlamogFactsOf(const GameState& s, int controller)
{
    spdprune::UlamogFacts f;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == controller)
        {
            const CardDefinition* d = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
            if (d != nullptr && d->params.put_into_graveyard_shuffles_graveyard) { f.own_shuffle_eldrazi = true; }
            continue;
        }
        // CastTriggerTargetClasses' own legality filters, so the count matches the classes the trigger can take.
        if ((q.card.IsCreature() || q.is_animated) && CreatureHasShroud(q, s)) { continue; }
        if (OpposingUntargetable(s, q, controller)) { continue; }
        ++f.opp_targetable;
    }
    return f;
}

bool CycloneDuel::UlamogRestrict(const GameState& s, int controller, std::vector<std::vector<int>>& classes, bool opp_on,
                                 int top_k, bool count)
{
    if (classes.size() < 2) { return false; }
    spdprune::Counters& st = spdprune::Stats();
    if (count) { st.ula_calls.fetch_add(1, std::memory_order_relaxed); }
    // K1 from the classes themselves (exactly what the trigger can take); K2 off the battlefield.
    spdprune::UlamogFacts f = UlamogFactsOf(s, controller);
    int opp = 0;
    std::vector<char> opp_class(classes.size(), 0);
    for (std::size_t i = 0; i < classes.size(); ++i)
    {
        const int bi = classes[i].empty() ? -1 : classes[i].front();
        if (bi < 0 || bi >= static_cast<int>(s.battlefield.size())) { continue; }
        if (s.battlefield[static_cast<std::size_t>(bi)].controller_index != controller)
        {
            opp_class[i] = 1;
            opp += static_cast<int>(classes[i].size());
        }
    }
    f.opp_targetable = opp;
    const bool k1 = spdprune::UlamogReopenK1(f), k2 = spdprune::UlamogReopenK2(f);
    const spdprune::Verdict v = spdprune::Gate(opp_on || top_k > 0, k1 || k2);
    if (count)
    {
        if (k1) { st.ula_reopen_k1.fetch_add(1, std::memory_order_relaxed); }
        else if (k2) { st.ula_reopen_k2.fetch_add(1, std::memory_order_relaxed); }
    }
    if (count && (k1 || k2)) { duelprune::NoteCount("cyc_ulamog_opp", 1, 0, 1); }   // int13k-g: one census report
    if (k1 || k2) { return false; }
    const std::vector<char> keep = spdprune::UlamogKeepMask(opp_class, top_k);
    std::vector<std::vector<int>> out;
    std::vector<int> in_counts, out_counts;
    for (std::size_t i = 0; i < classes.size(); ++i)
    {
        in_counts.push_back(static_cast<int>(classes[i].size()));
        if (keep[i]) { out.push_back(classes[i]); out_counts.push_back(static_cast<int>(classes[i].size())); }
    }
    if (count)
    {
        st.ula_classes_in.fetch_add(static_cast<long long>(classes.size()), std::memory_order_relaxed);
        st.ula_classes_out.fetch_add(static_cast<long long>(out.size()), std::memory_order_relaxed);
        st.ula_width_in.fetch_add(spdprune::OptionCount(in_counts, spdprune::kUlamogMaxTargets), std::memory_order_relaxed);
        st.ula_width_out.fetch_add(spdprune::OptionCount(out_counts, spdprune::kUlamogMaxTargets), std::memory_order_relaxed);
        duelprune::NoteCount("cyc_ulamog_opp", 1, (!out.empty() && out.size() < classes.size()) ? 1 : 0, 0);   // int13k-g
    }
    if (!v.apply || out.empty() || out.size() == classes.size()) { return false; }
    classes.swap(out);
    return true;
}

bool CycloneDuel::CastTriggerTargetRestrict(const GameState& s, int controller, std::vector<std::vector<int>>& classes) const
{
    const bool opp_on = UlamogOppOn();
    const int top_k = UlamogTopK();
    const bool census = spdprune::CensusOn();
    if (!opp_on && top_k <= 0 && !census) { return false; }
    if (HumanPlayActive() || DecisionUnpruned()) { return false; }
    return UlamogRestrict(s, controller, classes, opp_on, top_k, /*count=*/true);
}

bool CycloneDuel::CastTriggerOwnTargetsPruned(const GameState& s, int controller) const
{
    if (!UlamogOppOn() && UlamogTopK() <= 0) { return false; }
    if (HumanPlayActive() || DecisionUnpruned()) { return false; }
    return !spdprune::UlamogReopen(UlamogFactsOf(s, controller));
}

bool CycloneDuel::TakeFreeOn()
{
    static const bool env = EnvOn("MTG_DUEL_CYC_TAKE_FREE");   // DEFAULT OFF (spd-prunecyc P2; a lossy prune)
    return heurarm::Flag(heurarm::DUEL_CYC_TAKE_FREE, env);
}

spdprune::TakeFacts CycloneDuel::TakeFactsOf(const GameState& s, int controller, const CardDefinition& hit)
{
    spdprune::TakeFacts f;
    f.creature_or_replacer = hit.card.IsCreature() || hit.params.cycle_draw_exile_shared_type_freecast;
    f.trigger_targets = std::max(hit.params.cast_trigger_exile_target_permanents,
                                 hit.params.cast_trigger_destroy_target_permanents);
    f.opp_targetable = UlamogFactsOf(s, controller).opp_targetable;
    if (hit.card.HasSupertype(Supertype::Legendary))
    {
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == controller && p.card.m_name == hit.card.m_name) { f.legend_dup = true; break; } }
    }
    // C3 (USER 2027-01-02, Confusion in the Ranks): a control-exchange watcher on the battlefield, either side.
    for (const Permanent& p : s.battlefield)
    {
        const CardDefinition* d = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.enters_exchange_control_shared_type) { f.exchange_watcher = true; break; }
    }
    return f;
}

bool CycloneDuel::FreeCastTakeDominated(const GameState& s, int controller, const CardDefinition& hit) const
{
    if (DuelBase<CycloneProvider>::FreeCastTakeDominated(s, controller, hit)) { return true; }
    const bool on = TakeFreeOn();
    if (!on && !spdprune::CensusOn()) { return false; }
    if (HumanPlayActive() || DecisionUnpruned()) { return false; }
    const spdprune::TakeFacts f = TakeFactsOf(s, controller, hit);
    if (!spdprune::TakeCandidate(f)) { return false; }
    const bool reopen = spdprune::TakeReopen(f);
    const spdprune::Verdict v = spdprune::Gate(on, reopen);
    if (v.count)
    {
        spdprune::Counters& st = spdprune::Stats();
        st.fc_calls.fetch_add(1, std::memory_order_relaxed);
        if (reopen) { st.fc_reopen.fetch_add(1, std::memory_order_relaxed); }
        if (reopen && f.exchange_watcher) { st.fc_reopen_exchange.fetch_add(1, std::memory_order_relaxed); }
        if (!reopen) { st.fc_new_dominated.fetch_add(1, std::memory_order_relaxed); }   // int13k-g: was `else` (counted C1/C2 reopens)
        duelprune::NoteCount("cyc_take_free", 1, reopen ? 0 : 1, reopen ? 1 : 0);   // int13k-g: one census report
    }
    return v.apply;
}
