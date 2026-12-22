#pragma once
// THE SHARED DUEL BASE (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). USER ruling 1 (2026-12-06):
// "We will have to work on removing and editing prunes for the purposes of 1v1 play, likely in a separate provider, but
// with some code in common."
//
// Shape (B.1 option 5): `template <class Base> class DuelBase : public Base` holds the deck-INDEPENDENT duel hooks, and
// every deck gets an explicit `class <Deck>Duel final : public DuelBase<<Deck>Provider>` (ai/duel/<Deck>Duel.h) for its
// own duel overrides. Inheritance keeps every goldfish hook the duel class does not override exactly as the deck's
// goldfish provider has it -- no copies, no forwarding gap, and the provider dynamic_casts keep working.
//
// WP11 is the SCAFFOLD: DuelBase overrides only identity / selection hooks and the moved-in switches (which answer from
// the same thread-locals the engine reads today), and every <Deck>Duel is empty. A duel therefore plays byte-for-byte
// as before; the later packages fill the classes. Each instance is constructed with its side's OpponentProfile at duel
// setup and is immutable, process-lifetime and shared between threads (duelprov::SelectDuelProvider interns them).
#include "../DecisionProviders.h"
#include "../DuelDefenderModel.h"
#include "../../core/DuelHooks.h"
#include "DuelProviders.h"
#include "ColourNeed.h"
#include "LifeDanger.h"
#include "DuelResponse.h"
#include "OpponentResponses.h"
#include "OpponentProfile.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace duelprov
{
// A permanent's printed name as its OWNER knows it: a projection in the other side's state carries "<name> (opp)".
inline std::string BaseName(const Permanent& p)
{
    std::string n = p.card.m_name.str();
    if (n.size() > 6 && n.compare(n.size() - 6, 6, " (opp)") == 0) { n.resize(n.size() - 6); }
    return n;
}
// The duel threat-tier levers (docs/design/duel-threat-tiers-draft.md; ai/HeuristicArm.h, per job). All default OFF:
// the E1 ORDER and the Merfolk rules are measured before the USER rules on them (Q3; "approve deck by deck").
inline bool ThreatOrderOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_THREAT_ORDER");
    return heurarm::Flag(heurarm::DUEL_THREAT_ORDER, s_env);
}
inline bool Mer2On()
{
    static const bool s_env = EnvOn("MTG_DUEL_MER2");
    return heurarm::Flag(heurarm::DUEL_MER2, s_env);
}
inline bool Mer3On()
{
    static const bool s_env = EnvOn("MTG_DUEL_MER3");
    return heurarm::Flag(heurarm::DUEL_MER3, s_env);
}
inline bool Mer4On()
{
    static const bool s_env = EnvOn("MTG_DUEL_MER4");
    return heurarm::Flag(heurarm::DUEL_MER4, s_env);
}
// Fire census (MTG_DUEL_THREAT_CENSUS=1): a hook call whose ORDER or option SET the threat rules changed (search nodes
// included). One stderr line at the first such call per (job, rule, site) on this thread and at every power of two
// after it, so the last line's n bounds the count. Diagnostic only; never read by play.
inline void ThreatCensus(const char* rule, const char* site)
{
    static const bool s_on = EnvOn("MTG_DUEL_THREAT_CENSUS");
    if (!s_on) { return; }
    thread_local std::map<std::string, long long> t_n;
    const char* job = heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-";
    const long long n = ++t_n[std::string(job) + "|" + rule + "|" + site];
    if ((n & (n - 1)) != 0) { return; }
    std::fprintf(stderr, "[threat-census] job=%s rule=%s site=%s n=%lld\n", job, rule, site, n);
}
}  // namespace duelprov

// duelresp::Responder (DuelResponse.h, WP10a): the response menus of the generalised windows, empty here; a deck's
// <Deck>Duel class overrides them (10b Enchanted Evening, 10c the opponents). The driver reaches them by dynamic_cast.
template <class Base>
class DuelBase : public Base, public duelresp::Responder, public duelprov::NeedHooks
{
public:
    explicit DuelBase(const duelprov::OpponentProfile& opp) : m_opp(opp) {}

    bool IsDuelProvider() const override { return true; }
    const duelprov::OpponentProfile* DuelOpponent() const override { return &m_opp; }
    std::string DuelMulliganKey() const override
    {
        const char* n = this->DuelName();
        return std::string("duel:") + (n != nullptr ? n : "?");
    }

    // The moved-in switches (DecisionProvider.h): the duel side's per-side config, today carried by the thread-locals
    // DuelRunner sets after the mulligan (so the mulligan keeps the goldfish answers, as now).
    bool DuelVexingDefender(const GameState&) const override { return duelhook::t_vexing_defender; }
    int DuelFetchMode(const GameState&) const override { return duelhook::t_land_life ? duelhook::t_fetch_mode : -1; }
    // WP-L item 3 (DecisionProvider::OwnLifeTieBreak): rank equal lines by our life spent this turn while the opponent
    // pressures our life total early (WP21's profile bit). A lever, DEFAULT OFF: the order is the USER's call.
    bool OwnLifeTieBreak(const GameState&) const override
    {
        static const bool env = EnvOn("MTG_DUEL_LIFE_TIE", false);
        return m_opp.pressures_life && heurarm::Flag(heurarm::DUEL_LIFE_TIE, env);
    }
    // WP21: the USER's fetch ruling (DuelProviders.h RuledFetchPrune), both sides, every deck.
    // DUEL-FETCH (MTG_DUEL_FETCH_DEFER, default off) rides inside it (DuelProviders.h DuelFetchDeferBasic).
    // COLOUR NEED (MTG_DUEL_COLOUR_NEED, default off; ColourNeed.h) replaces it when on: ORDER + RESTRICT by need vs
    // the opponent's life danger; a deck whose targets stay searched (ColourNeedOrderOnly: Enchanted Evening) keeps
    // the ruled prune and NEED only orders what it leaves. Off: byte-identical (the branch is never entered).
    void DuelFetchTargets(const GameState& s, int controller, std::vector<std::string>& cands, bool off_turn,
                          const CardDefinition* fetch) const override
    {
        if (duelprov::ColourNeedOn())
        {
            const std::vector<std::string>* ft = fetch != nullptr ? &fetch->params.fetch_land_types : nullptr;
            const bool oo = this->ColourNeedOrderOnly();
            if (oo) { duelprov::RuledFetchPrune(s, controller, cands, off_turn, m_opp.pressures_life, fetch); }
            duelprov::ColourNeedFetch(s, controller, cands, off_turn, duelprov::DangerFor(m_opp), this, ft, oo);
            return;
        }
        duelprov::RuledFetchPrune(s, controller, cands, off_turn, m_opp.pressures_life, fetch);
    }
    // ...and NEED sees EVERY target: with the lever live (a duel side's real decisions, ruled fetch mode) a goldfish
    // doctrine's narrowing (FetchSearchCandidates' top pick, a battlefield fetch's pick width) is not applied before
    // it; NEED's own restriction replaces it. The battlefield fetch's ONE list (its activation and its on-play drop,
    // core/LandSearch.h) gets the same NEED order and width; its memo is declined while live (the order reads the
    // whole state). Order-only decks keep their doctrine's width. Lever off: every hook answers as before.
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override
    {
        if (duelprov::ColourNeedLive() && !this->ColourNeedOrderOnly()) { return ranked; }
        return Base::FetchSearchCandidates(s, controller, fetch_pp, ranked);
    }
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override
    {
        if (duelprov::ColourNeedLive()) { return false; }
        return Base::LandSearchPickOrderKey(s, controller, key);
    }
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override
    {
        Base::LandSearchFetchPickOrder(s, controller, count, to_hand, basic_only, share_land_type, subtype, subtype_alt,
                                       picks);
        if (!duelprov::ColourNeedLive() || count != 1) { return; }
        std::vector<int> order;
        if (NeedOnPicks(s, controller, subtype, subtype_alt, picks, order, nullptr))
        {
            std::vector<std::vector<std::string>> out;
            for (int i : order) { out.push_back(picks[static_cast<std::size_t>(i)]); }
            picks = std::move(out);
        }
    }
    int LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                 bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                 const std::vector<std::vector<std::string>>& picks) const override
    {
        if (duelprov::ColourNeedLive() && count == 1 && !this->ColourNeedOrderOnly())
        {
            std::vector<int> order;
            int keep = 0;
            if (NeedOnPicks(s, controller, subtype, subtype_alt, picks, order, &keep)) { return keep; }
            return static_cast<int>(picks.size());
        }
        return Base::LandSearchFetchPickWidth(s, controller, count, to_hand, basic_only, share_land_type, subtype,
                                              subtype_alt, picks);
    }
    int FetchLandSearchPickWidth(const GameState& s, int controller,
                                 const std::vector<std::vector<std::string>>& picks) const override
    {
        if (duelprov::ColourNeedLive() && !this->ColourNeedOrderOnly()) { return static_cast<int>(picks.size()); }
        return Base::FetchLandSearchPickWidth(s, controller, picks);
    }
    // Q3: the own-life term (MTG_DUEL_LIFE_LEAF, default off; DecisionProvider::OwnLifeDangerLeaf). A duel side's
    // real decisions only (land life is set after the mulligan, so the mulligan's goldfish answers are unchanged).
    bool OwnLifeDangerLeaf(const GameState&, double* threshold) const override
    {
        if (!duelhook::t_land_life || !duelprov::LifeLeafOn()) { return false; }
        if (threshold != nullptr) { *threshold = duelprov::kLifeLeafThreshold; }
        return true;
    }
    double OwnLifeDangerCost(const GameState&, int life_before, int life_after) const override
    { return duelprov::DangerFor(m_opp).Cost(life_before, life_after); }

    // ---- WP18a: deck-independent soundness / completeness restorations (duel-audit-round2.md) ----------------------
    //
    // R2-65: Dominance.h's soundness premise is "the opponent never attacks or blocks". A duel breaks it, so the EOT
    // dominance PRUNE (MTG_DOM_PRUNE, default off) never drops a sibling on a duel side, even when the flag is set.
    bool DominancePruneSound() const override { return false; }
    //
    // WP-B item 6: an islandize effect's land targets list the opponent's lands first (DecisionProvider.h; an ORDER).
    bool LandHateOpposingFirst(const GameState&) const override { return true; }
    //
    // R2-49: WHICH opposing permanent a targeted ETB removal takes (Shriekmaw, Acidic Slime, Foundation Breaker, Skyclave
    // Apparition) is a real decision against a real opponent, so it is SEARCHED: each opposing legal target is a cast
    // variant (TurnSolver's opposing-ETB-target post-pass, in OpponentTargetOrder's order). The unpinned resolution pick
    // (a put path, a rollout leaf beyond the horizon, a pin whose permanent is gone) takes the FRONT of the same value
    // order instead of the goldfish key (which ranked a tapped land before Opalescence). Own permanents keep the deck's
    // goldfish ladder (only reached with no opposing target).
    bool SearchesOpposingEtbTargets() const override { return true; }
    void OpponentTargetOrder(const GameState& s, int controller, const CardDefinition& /*src*/,
                             std::vector<int>& targets) const override
    { OrderByThreat(s, controller, targets, "OpponentTargetOrder", /*generic_when_off=*/true); }
    int EtbDestroyTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        const int k = BestOpposingThreat(s, controller, legal, false);
        return k >= 0 ? k : Base::EtbDestroyTargetPick(s, controller, legal);
    }
    int EtbOptionalDestroyTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        const int k = BestOpposingThreat(s, controller, legal, false);
        return k >= 0 ? k : Base::EtbOptionalDestroyTargetPick(s, controller, legal);
    }
    int EtbOptionalExileTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        const int k = BestOpposingThreat(s, controller, legal, false);
        return k >= 0 ? k : Base::EtbOptionalExileTargetPick(s, controller, legal);
    }
    // Oblivion Ring's unpinned pick defaults to EtbDestroyTargetPick; it is Enchanted Evening's (WP14's) to change, so it
    // keeps exactly the deck's goldfish ladder here (the qualified call skips the override above). With the E1 lever on
    // (beyond the horizon only: the in-window choice is the searched OR<n> pin) it takes the front of the threat order,
    // restricted to the owner's answer-first class under MER3.
    int EtbExileNonlandTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        if (duelprov::ThreatOrderOn() || duelprov::Mer3On())
        {
            const int k = BestOpposingThreat(s, controller, legal, duelprov::Mer3On());
            if (k >= 0) { return k; }
        }
        return Base::EtbDestroyTargetPick(s, controller, legal);
    }

    // ---- THREAT TIERS (docs/design/duel-threat-tiers-draft.md E1, MER3) -------------------------------------------
    // E1 ORDER: Oblivion Ring's searched targets (the OR<n> post-pass) and Parallax Wave's activation targets come in
    // the opponent's declared tier order, opposing first. MER3 PRUNE: while the opponent declares an answer-first
    // permanent (Merfolk's lords ...), the OPPOSING targets outside that class are dropped. Our own targets (the Wave's
    // self-exile / blink, an O-Ring on our own permanent) and the whole-loop sweep are untouched, and "do nothing more"
    // stays offered by the phase. Both levers default OFF; off, both hooks return the base's answer unchanged.
    std::vector<int> EtbExileNonlandTargets(const GameState& s, int controller,
                                            const std::vector<int>& legal) const override
    {
        std::vector<int> out = Base::EtbExileNonlandTargets(s, controller, legal);
        Mer3Restrict(s, controller, out, "oring");
        OrderByThreat(s, controller, out, "oring", /*generic_when_off=*/false);
        return out;
    }
    std::vector<int> FadeExileCreatureTargets(const GameState& s, int controller, const Permanent& src,
                                              const std::vector<int>& legal) const override
    {
        std::vector<int> out = Base::FadeExileCreatureTargets(s, controller, src, legal);
        Mer3Restrict(s, controller, out, "wave");
        OrderByThreat(s, controller, out, "wave", /*generic_when_off=*/false);
        return out;
    }
    void ThreatOrderTargets(const GameState& s, int controller, std::vector<int>& idx) const override
    { OrderByThreat(s, controller, idx, "targets", /*generic_when_off=*/false); }

    // The opponent's declared tier of `q` (battlefield index), 0 when the lever is off or it declares none.
    int OppThreatTier(const GameState& s, int perm_index) const
    {
        if (!duelprov::ThreatOrderOn() || m_opp.threat_owner == nullptr) { return 0; }
        return m_opp.threat_owner->ThreatTier(s, perm_index);
    }
    // The removal key: the declared tier above the generic RemovalValue (which stays the tie-break). With no
    // declaration (or the lever off) the key IS RemovalValue: today's order.
    long long ThreatKey(const GameState& s, int perm_index) const
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(perm_index)];
        return (static_cast<long long>(OppThreatTier(s, perm_index)) << 42) + RemovalValue(q);
    }
    // Stable sort of battlefield indices: opposing permanents first, by ThreatKey (own ones keep their order after).
    // Lever off (or no declaration): `generic_when_off` -> today's RemovalValue order (the OpponentTargetOrder site),
    // else no reorder at all (the sites that never ordered before keep their engine order exactly).
    void OrderByThreat(const GameState& s, int controller, std::vector<int>& idx, const char* site,
                       bool generic_when_off) const
    {
        if (!duelprov::ThreatOrderOn() || m_opp.threat_owner == nullptr)
        {
            if (generic_when_off) { OrderByRemovalValue(s, controller, idx); }
            return;
        }
        std::vector<int> generic = idx;   // the order the lever-off hook returns (the census's reference)
        if (generic_when_off) { OrderByRemovalValue(s, controller, generic); }
        std::stable_sort(idx.begin(), idx.end(), [&](int a, int b)
        {
            const Permanent& pa = s.battlefield[static_cast<std::size_t>(a)];
            const Permanent& pb = s.battlefield[static_cast<std::size_t>(b)];
            const bool oa = pa.controller_index != controller, ob = pb.controller_index != controller;
            if (oa != ob) { return oa; }
            if (!oa) { return false; }
            return ThreatKey(s, a) > ThreatKey(s, b);
        });
        if (idx != generic) { duelprov::ThreatCensus("E1", site); }
    }
    // The index INTO `legal` of the opposing permanent first in the threat order (MER3 `restrict`: only the owner's
    // answer-first class while one is on the battlefield), or -1 when none is opposing.
    int BestOpposingThreat(const GameState& s, int controller, const std::vector<int>& legal, bool restrict) const
    {
        const bool klass = restrict && AnswerFirstPresent(s, controller);
        int best = -1;
        long long best_v = 0;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const int bi = legal[static_cast<std::size_t>(k)];
            const Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
            if (q.controller_index == controller) { continue; }
            if (klass && !m_opp.threat_owner->ThreatAnswerFirst(s, bi)) { continue; }
            const long long v = ThreatKey(s, bi);
            if (best < 0 || v > best_v) { best = k; best_v = v; }
        }
        return best;
    }
    // MER3: is any permanent of the opponent's answer-first class on the battlefield (lever on)?
    bool AnswerFirstPresent(const GameState& s, int controller) const
    {
        if (!duelprov::Mer3On() || m_opp.threat_owner == nullptr) { return false; }
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            if (s.battlefield[static_cast<std::size_t>(i)].controller_index == controller) { continue; }
            if (m_opp.threat_owner->ThreatAnswerFirst(s, i)) { return true; }
        }
        return false;
    }
    // MER3: drop the OPPOSING battlefield indices outside the answer-first class while one is present. Never empties
    // the list of its class members (they are legal targets in it); own indices kept.
    void Mer3Restrict(const GameState& s, int controller, std::vector<int>& idx, const char* site) const
    {
        if (!AnswerFirstPresent(s, controller)) { return; }
        const std::size_t n0 = idx.size();
        idx.erase(std::remove_if(idx.begin(), idx.end(), [&](int i)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
            return q.controller_index != controller && !m_opp.threat_owner->ThreatAnswerFirst(s, i);
        }), idx.end());
        if (idx.size() != n0) { duelprov::ThreatCensus("MER3", site); }
    }
    // Bilbo, Birthday Celebrant's put list: the goldfish rule leaves Acidic Slime out ALWAYS (its mandatory ETB can only
    // destroy one of OUR permanents against the goldfish). In a duel that holds only while the opponent controls no
    // artifact, enchantment or land; otherwise the Slime's ETB has an opposing target and it is put like every other
    // creature (R2-49, "Bilbo's Slime exclusion lifted").
    std::vector<std::string> PutCreaturesFromLibraryPicks(const GameState& s, int controller) const override
    {
        std::vector<std::string> out = Base::PutCreaturesFromLibraryPicks(s, controller);
        bool slime_target = false;
        for (const Permanent& q : s.battlefield)
        {
            if (q.controller_index == controller) { continue; }
            if (q.card.HasType(CardType::Artifact) || q.card.IsEnchantment() || q.card.IsLand()) { slime_target = true; break; }
        }
        if (!slime_target) { return out; }
        for (const Card& lc : s.players[static_cast<std::size_t>(controller)].library)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(lc);
            if (d == nullptr || !d->card.IsCreature() || !d->params.etb_destroy_artifact_enchantment_land) { continue; }
            if (d->card.HasSupertype(Supertype::Legendary)) { continue; }   // the base's legend rule owns those
            out.push_back(lc.m_name.str());
        }
        return out;
    }

    // What removing opposing permanent `q` is worth to us, larger = remove first: a nonland permanent before a land, then
    // the higher mana value (an Opalescence body's P/T is its mana value, so a bigger body ranks higher too), then an
    // untapped one (it can still block, or make mana) before a tapped one. Ties keep the caller's (engine) order.
    static long long RemovalValue(const Permanent& q)
    {
        const int mv = std::max(0, q.card.m_mana_cost.ManaValue());
        return (q.card.IsLand() ? 0LL : 1LL << 40) + (static_cast<long long>(mv) << 8) + (q.tapped ? 0 : 1);
    }
    // Stable sort of battlefield indices by RemovalValue, opposing permanents first (own ones keep their order after).
    static void OrderByRemovalValue(const GameState& s, int controller, std::vector<int>& idx)
    {
        std::stable_sort(idx.begin(), idx.end(), [&](int a, int b)
        {
            const Permanent& pa = s.battlefield[static_cast<std::size_t>(a)];
            const Permanent& pb = s.battlefield[static_cast<std::size_t>(b)];
            const bool oa = pa.controller_index != controller, ob = pb.controller_index != controller;
            if (oa != ob) { return oa; }
            if (!oa) { return false; }
            return RemovalValue(pa) > RemovalValue(pb);
        });
    }
    // The index INTO `legal` of the opposing permanent first in the removal-value order, or -1 when none is opposing.
    static int BestOpposing(const GameState& s, int controller, const std::vector<int>& legal)
    {
        int best = -1;
        long long best_v = 0;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(k)])];
            if (q.controller_index == controller) { continue; }
            const long long v = RemovalValue(q);
            if (best < 0 || v > best_v) { best = k; best_v = v; }
        }
        return best;
    }

    // R2-40 / R2-51 -- the fixed-burn target axis. The goldfish burn providers point every Any/Player fixed burn spell
    // at the opponent's face (SearchesFixedBurnTargets false: "no creatures worth killing"). Against a real opponent the
    // creatures (Opalescence bodies, blockers, attackers) are targets, so the burn decks' duel classes (Burn, 1 Drop
    // Burn, Modern RW Burn, Dragons, Giants) answer SearchesFixedBurnTargets true -- every opposing creature / walker is
    // a searched target -- and PrunesOwnFixedBurnTargets true, so the newly opened axis is the OPPOSING one only (our own
    // face / permanents as a single-target burn's target buy nothing: the MidrangeBurn proof). A widening of today's
    // face-only set. Searing Blaze (Multi) keeps its full pair axis. Burn's Shard Volley hold (HoldsSacLandBurn,
    // "3 damage now = 3 later") reads only FACE-targeted Volleys (a creature pin zeroes Action::direct_damage), so a
    // Volley used as removal is never held: R2-51's exception (d) holds by construction (test_duel_wp18a pins it).
    // Searing Blood (Targeting::Creature) is not on this axis (WP12b).

    // NO BOARD-LETHAL SHORT-CIRCUIT IN A DUEL (duel-deck-onboarding.md X11; the R2-61 class, WP22). The opt-in cut
    // (Goblins, Bruna, Mirrorwing, Equipment / Martyr Lifegain, Stompy, Shadowborn) collapses a search frame to its
    // attack-only plan when PendingAttackDamage >= life, verified by LethalCutKillIsReal's simulated combat. Against
    // the goldfish that kill is real; against a real opponent it rests on PREDICTED blocks and responses (searched
    // blocks, a Parallax Wave answer, a flash blocker), which can differ from the defender's real ones, and the cut
    // then has deleted every plan that deploys an extra attacker, removes a blocker first, or keeps a post-combat
    // board. A cut that can be wrong against blockers must not run, so the duel takes the full cast-subset walk (the
    // same plans the cut-off goldfish search enumerates). Turning it off is sound by construction: the cut is a pure
    // skip, the walk it skips contains its plan. The GREEDY policy beyond the horizon keeps its own verified stop
    // (MTG_GREEDY_LETHAL_STOP, TurnSolver Solve host), which does not read this hook. This supersedes the per-deck
    // copy in wip/duel-wp18b's StompyDuel.h (same override), which integration may drop.
    bool UseLethalShortCircuit() const override { return false; }

    // DUEL REVIEW SET 1 WP-A (merfolk audit F2b / G6; MTG_DUEL_HEX_TAX_ORDER, DEFAULT OFF until its A/B): a plan that taps
    // out into the other side's public Vodalian Hexcatcher -- a counterable noncreature spell with no {1} left for the
    // tax -- is tried AFTER its peers. The own-turn search already PREDICTS the counter (GameState::duel_hex_search), but
    // among lines tied on the win turn the first scanned wins, and the static move order put the tap-out first (e173 r4:
    // Wild Growth + Opalescence, Opalescence countered, over Wild Growth alone). ORDER only: nothing is removed, a
    // strictly better line still wins its pass. The deck's own back tier keeps priority.
    bool PlanMoveOrderBack(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel,
                           bool projected_lethal) const override
    {
        if (Base::PlanMoveOrderBack(s, cands, sel, projected_lethal)) { return true; }
        return !projected_lethal && dueldef::TapsOutIntoHexTax(s, cands, sel);
    }

    // WP10c (R2-14): THE OPPONENTS' RESPONSE MENUS, card-driven (OpponentResponses.h: Aether Vial / Soulstoke puts,
    // instant burn, Pyrohemia and Grim Lavamancer). Deck-independent, so every duel deck holding one of those cards uses
    // it on the other side's turn; Enchanted Evening's class overrides both with its own menu (WP10b).
    unsigned DuelResponseWindows(const GameState& own) const override { return opresp::Windows(own); }
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override
    { opresp::Menu(c, out); }
    // WP10d: as the ACTIVE side, the counters to the other side's spell (Remand / Counterspell / Hexcatcher ... vs a
    // Force of Vigor cast on our turn). Card-driven; empty for a deck holding none.
    void DuelCounterMenu(const duelresp::CounterCtx& c, std::vector<duelresp::Option>& out) const override
    { opresp::Answers(c, out); }

    // APEX ALTISAUR (USER 2026-12-22, duel Q11 S2: "Yes, we need to implement this. Typically we try to kill enough that
    // our creature doesn't die (and potentially even try to mitigate the possibility of finishing it with burn where
    // that can happen."). An ORDER of the engine's complete chain list (nothing removed; the decline is the engine's):
    //   1. chains the Altisaur SURVIVES with more toughness left than the opponent's biggest burn (AltisaurBurnReach:
    //      the largest fixed damage among the opponent profile's direct-damage cards; 0 for a deck with none);
    //   2. chains it survives, but within burn reach;
    //   3. chains it dies in;
    // each tier by the threat value killed (mana value + power, summed), then more kills, then less damage taken, then
    // the shorter chain. The thresholds are the AGENT's reading of the USER's words (reported with the measurement).
    // An unpinned entry (a put, a rollout leaf beyond the horizon) fights the FRONT (AltisaurFightsUnpinned).
    bool AltisaurFightsUnpinned() const override { return true; }
    void AltisaurFightChainOrder(const GameState& s, int controller, int self_index,
                                 std::vector<AltisaurChain>& chains) const override
    {
        (void)s; (void)controller; (void)self_index;
        const int burn = AltisaurBurnReach();
        auto tier = [&](const AltisaurChain& c) { return c.self_dies ? 2 : (c.self_left > burn ? 0 : 1); };
        std::stable_sort(chains.begin(), chains.end(), [&](const AltisaurChain& a, const AltisaurChain& b)
        {
            if (tier(a) != tier(b)) { return tier(a) < tier(b); }
            if (a.killed_value != b.killed_value) { return a.killed_value > b.killed_value; }
            if (a.killed != b.killed) { return a.killed > b.killed; }
            if (a.self_damage != b.self_damage) { return a.self_damage < b.self_damage; }
            return a.targets.size() < b.targets.size();
        });
    }
    // The opponent's biggest single burn to a creature: the largest `damage` among its printed direct-damage cards.
    int AltisaurBurnReach() const
    {
        int best = 0;
        for (const auto& e : m_opp.decklist)
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(e.first);
            if (d == nullptr || d->tmpl != CardTemplate::DirectDamage) { continue; }
            best = std::max(best, d->params.damage);
        }
        return best;
    }

protected:
    const duelprov::OpponentProfile& Opp() const { return m_opp; }
    // NEED over a battlefield fetch's pick list (single-land picks): `order` = NEED's order of `picks`, `keep` its kept
    // count. False when a pick is not a single land (left alone).
    bool NeedOnPicks(const GameState& s, int controller, std::uint16_t subtype, std::uint16_t subtype_alt,
                     const std::vector<std::vector<std::string>>& picks, std::vector<int>& order, int* keep) const
    {
        if (picks.size() <= 1) { return false; }
        std::vector<std::string> cands;
        for (const std::vector<std::string>& p : picks)
        {
            if (p.size() != 1) { return false; }
            cands.push_back(p.front());
        }
        std::vector<std::string> types;
        for (std::uint16_t id : { subtype, subtype_alt })
        { if (id != SubtypeRegistry::kNone) { types.push_back(SubtypeRegistry::Instance().Name(id)); } }
        const duelprov::NeedResult r = duelprov::ColourNeedRank(s, controller, cands, duelhook::t_fetch_off_turn,
                                                                duelprov::DangerFor(m_opp), this, &types,
                                                                this->ColourNeedOrderOnly());
        if (!r.ok) { return false; }
        order = r.order;
        if (keep != nullptr) { *keep = r.keep; }
        return true;
    }

private:
    duelprov::OpponentProfile m_opp;
};
