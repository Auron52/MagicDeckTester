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
#include "../../core/DuelHooks.h"
#include "../HeuristicArm.h"
#include "DuelProviders.h"
#include "DuelResponse.h"
#include "OpponentResponses.h"
#include "OpponentProfile.h"
#include <algorithm>
#include <string>
#include <vector>

// duelresp::Responder (DuelResponse.h, WP10a): the response menus of the generalised windows, empty here; a deck's
// <Deck>Duel class overrides them (10b Enchanted Evening, 10c the opponents). The driver reaches them by dynamic_cast.
template <class Base>
class DuelBase : public Base, public duelresp::Responder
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
    // WP21: the USER's fetch ruling (DuelProviders.h RuledFetchPrune), both sides, every deck.
    void DuelFetchTargets(const GameState& s, int controller, std::vector<std::string>& cands, bool off_turn) const override
    { duelprov::RuledFetchPrune(s, controller, cands, off_turn, m_opp.pressures_life); }

    // ---- WP18a: deck-independent soundness / completeness restorations (duel-audit-round2.md) ----------------------
    //
    // R2-65: Dominance.h's soundness premise is "the opponent never attacks or blocks". A duel breaks it, so the EOT
    // dominance PRUNE (MTG_DOM_PRUNE, default off) never drops a sibling on a duel side, even when the flag is set.
    bool DominancePruneSound() const override { return false; }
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
    { OrderByRemovalValue(s, controller, targets); }
    int EtbDestroyTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        const int k = BestOpposing(s, controller, legal);
        return k >= 0 ? k : Base::EtbDestroyTargetPick(s, controller, legal);
    }
    int EtbOptionalDestroyTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        const int k = BestOpposing(s, controller, legal);
        return k >= 0 ? k : Base::EtbOptionalDestroyTargetPick(s, controller, legal);
    }
    int EtbOptionalExileTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    {
        const int k = BestOpposing(s, controller, legal);
        return k >= 0 ? k : Base::EtbOptionalExileTargetPick(s, controller, legal);
    }
    // TERASTODON'S OPPOSING TARGETS (2026-12-20): the search fans every (opposing set, own count) itself (TurnSolver's
    // Terastodon post-pass, gated on SearchesOpposingEtbTargets above); the duel side only ORDERS the opposing classes,
    // and, behind the default-off A/B lever MTG_DUEL_TERA_PRUNE, applies the USER-suggested "worth more or less than an
    // Elephant" prune (DuelProviders.h TeraMenuPrune). The unpinned pick (EtbDestroyOpposingPick) stays the goldfish
    // rule's "none".
    void EtbDestroyOpposingOrder(const GameState& s, int controller, std::vector<int>& reps) const override
    { duelprov::TeraOpposingOrder(s, controller, m_opp, reps); }
    bool EtbDestroyMenuPrune(const GameState& s, int controller, const CardDefinition& def,
                             const std::vector<int>& opp_reps, std::vector<int>& verdict, int& own_kmin,
                             int& own_kmax) const override
    {
        static const bool s_prune = EnvOn("MTG_DUEL_TERA_PRUNE");   // A/B lever, DEFAULT OFF (USER rules on the A/B)
        if (!heurarm::Flag(heurarm::DUEL_TERA_PRUNE, s_prune)) { return false; }   // per job (HeuristicArm.h)
        return duelprov::TeraMenuPrune(s, controller, def, m_opp, opp_reps, verdict, own_kmin, own_kmax);
    }
    // Oblivion Ring's unpinned pick defaults to EtbDestroyTargetPick; it is Enchanted Evening's (WP14's) to change, so it
    // keeps exactly the deck's goldfish ladder here (the qualified call skips the override above).
    int EtbExileNonlandTargetPick(const GameState& s, int controller, const std::vector<int>& legal) const override
    { return Base::EtbDestroyTargetPick(s, controller, legal); }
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

protected:
    const duelprov::OpponentProfile& Opp() const { return m_opp; }

private:
    duelprov::OpponentProfile m_opp;
};
