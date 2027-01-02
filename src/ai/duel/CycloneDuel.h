#pragma once
// Unpredictable Cyclone: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CycloneProvider; its duel overrides land here and in CycloneDuel.cpp.
//   * WP13 (USER ruling 2, 2026-12-06): Toxic Deluge is CAST in the duel (CastsModelledInertCard; the goldfish provider
//     still never casts it, USER ruling 2026-10-27), pruned while the opponent controls no creature (OffersCastNow),
//     and its X menu restricted to {kill every opposing creature, plus a lower opposing breakpoint that spares our own
//     creatures that X kills} (SweepXCandidates). The search branches over what is left.
//   * review set 1 WP-C1 (USER 2026-12-20): THE DELUGE POWER READ (ReadDelugePower: the opponent's committed board and
//     deck profile) behind three duel levers, DEFAULT ON (USER 2026-12-22, Q13) -- the keep / put-back / discard ranks (MTG_DUEL_DELUGE_RANKS,
//     read through DuelDelugeLevel in DecisionProviders.cpp), Long-Term Plans' Deluge target (MTG_DUEL_DELUGE_LTP) and
//     the Tarn doctrine's black target (MTG_DUEL_DELUGE_FETCH, FetchSearchCandidates below).
// Planned: fetch width (duel-provider.md B.0).
#include "DuelBase.h"
#include "SpdPrunes.h"   // spd-prunecyc P1 / P2 rules + census

class CycloneDuel final : public DuelBase<CycloneProvider>
{
public:
    using DuelBase<CycloneProvider>::DuelBase;

    // THE DUEL TOXIC DELUGE POWER READ (review set 1 WP-C1). USER 2026-12-20: "we should be looking at the board and deck
    // profile of our opponent and deciding the power level of Deluge in that context"; "it often does buy 2-3 turns ...
    // Sometimes it could be even more if the opponent really committed everything to the board"; "this does not apply to
    // decks without creatures or only a few unimportant ones"; a lynchpin that is hard to replace (Hinata) raises it,
    // redundancy (several ways to get Tamanoa out) lowers it; "those with just a little help would be worth wiping".
    //   board          = the opponent's committed creatures (Opalescence bodies and animated lands count): each its mana
    //                    value (at least 1), a LEGENDARY creature (one copy on the battlefield at a time: the agent's
    //                    hard-to-replace proxy) counted again plus 2 -- the lynchpin weight;
    //   opp_mana       = the opponent's lands (at least 1): the mana a turn it has to redeploy;
    //   turns10        = 10 * board / opp_mana -- the turns the wipe buys, in tenths;
    //   creature_cards = the opponent profile's bodies (printed creatures + Opalescence-animated enchantments, copies);
    //   level          = 2 TOP  when turns10 >= 20 (2+ turns bought), or a creature deck (creature_cards >= 16) whose
    //                           board already buys a turn (turns10 >= 10);
    //                    1 LIVE when turns10 >= 10, or a creature deck (future targets);
    //                    0 DEAD otherwise (creatureless or a few unimportant creatures: the goldfish rank).
    // The thresholds are the AGENT's calibration of the USER's words (reported with the A/B; USER-owned).
    struct DelugeRead
    {
        int board = 0;
        int opp_mana = 0;
        int turns10 = 0;
        int creature_cards = 0;
        int level = 0;
        int pressure_power = 0;   // prunes-cyc item 2 (MTG_DUEL_DELUGE_PRESSURE): opposing creature power vs a life-pressure deck
    };
    static constexpr int kCreatureDeckCards = 16;
    static DelugeRead ReadDelugePower(const GameState& s, int me, const duelprov::OpponentProfile& opp);
    int DuelDelugeLevel(const GameState& s, int me) const override { return ReadDelugePower(s, me, Opp()).level; }
    // MTG_DUEL_CYC_REMAND_RANK (DEFAULT OFF; s10fix-counterhold, USER 2026-12-31 "Why do forecasts never cast it?"): the
    // first Remand keeps the duel rank when the opponent's printed list holds at least kRemandTargetCopies nonland copies
    // worth a Remand (RemandTargetsInList: printed MV >= 4, or a declared lock / combo piece). USER card knowledge:
    // Cyclone runs only 4 Remand, so the first copy is scarce. Decklist only (matchup knowledge), never hidden cards.
    static constexpr int kRemandTargetCopies = 4;
    static int RemandTargetsInList(const duelprov::OpponentProfile& opp);
    bool DuelRemandKeep(const GameState& s, int me) const override;
    // prunes-cyc item 2 (USER 2026-12-31 prune item 5: "We already should be using our discard bucketing, but modify it
    // to work in 1v1. For example, we should value Toxic Deluge if it is good against the opponent or board and build that
    // into our heuristic."). MTG_DUEL_CYC_PB_BUCKETS (DEFAULT OFF): the put-back / Ponder keep needs read the bucket model
    // (its duel tiers: the Deluge read above, the Remand duel rank). MTG_DUEL_DELUGE_PRESSURE (DEFAULT OFF): against an
    // opponent that pressures our life (OpponentProfile::pressures_life: Burn), the read also counts the opposing
    // creatures' POWER -- every point is damage taken each turn, so a cheap-X wipe of a small board is worth a card there
    // (Grim Lavamancer, 1 mana on 3 lands, read DEAD before: S10__MBurn__Cyclone__01 seq 41 / 47). LIVE from 1 power,
    // TOP from kDelugePressureTop. Both agent calibrations, USER-owned.
    static constexpr int kDelugePressureTop = 3;
    static bool DelugePressureOn();
    bool DuelPutBackBuckets(const GameState& s, int me) const override;
    // prunes-cyc item 4 (MTG_DUEL_INSTANT_WINDOWS, DEFAULT OFF): Cyclone opts into the shared instant-window category
    // (ai/duel/InstantWindows.h): SearchedCycleSources and OffersCastNow restrict own-turn main-phase cycles / instant
    // draws that the opponent's end step can take, unless an exception holds (CycloneInstantWindowFacts).
    bool InstantWindowsLive() const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override;
    // MTG_DUEL_DELUGE_FETCH_KNOWN (USER Q13 2026-12-22): a Toxic Deluge KNOWN to us within the reach of the next draw step
    // plus the draws / looks we hold (DelugeReachDepth) counts like one in hand for the Tarn's black target.
    static int  DelugeReachDepth(const GameState& s, int controller);
    static bool KnownDelugeInReach(const GameState& s, int controller);
    // THE DUEL CYCLER RULE (MTG_DUEL_DELUGE_CYCLE, DEFAULT ON): the goldfish rule's plan-level admission, plus the free
    // creature cycler (Street Wraith) re-admitted on the no-Cyclone-out side when the top of our library is a Toxic Deluge
    // we KNOW is there (Library::KnownAt(0): a Ponder / Brainstorm keep, never the engine's order), an opposing creature
    // exists and ReadDelugePower rates it live. Widens a restriction by one option; the search decides.
    bool CycleSeedAdmissionSets(const GameState& s, std::vector<std::string>& if_replacer_out,
                                std::vector<std::string>& if_not) const override;

    // s12fix-cyc item 3 (FIX-QUEUE #21; set11 S11__Cyclone__EE__00 seq 89-94): MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE (DEFAULT
    // OFF: a lossy prune, the USER's call -- USER Q10 2026-12-22 kept Remand's target, "our own spell to rebuy / the
    // opponent's spell", searched in the duel, and the 2026-12-28 self-target prunes name the new control decks' cards).
    // On: no take-and-Remand of a free-cast walk hit that is a SURPLUS Unpredictable Cyclone (a replacer is already on our
    // battlefield): 2 mana and a Remand, in a duel our only counter, for a card and a Cyclone back in hand. Every other
    // hit keeps the goldfish rule (CycloneProvider::AdmitRemandOnFreeCast). Restricts the take-and-Remand axis only; the
    // take and the decline stay searched.
    static bool SurplusRemandPruneOn();
    static bool SurplusCycloneHit(const GameState& s, int controller, const CardDefinition& hit);
    bool AdmitRemandOnFreeCast(const GameState& s, int controller, const CardDefinition& hit) const override;

    // ---- spd-prunecyc (docs/design/duel-spd-prunecyc.md; USER 2027-01-02: "as many prunes as we can to simplify our
    // choices and only open them up when there are confounding factors in library, hand or battlefield"). Every lever
    // DEFAULT OFF (lossy provider prunes); the rules and the census live in SpdPrunes.h. Never in human play or under
    // the unpruned gate. Each applies wherever this provider searches: Cyclone's own votes AND every forecast game in
    // which another deck plays Cyclone's turns with this provider (the ~206 CPU-h "forecasting Cyclone" share of set 11).
    // P1 MTG_DUEL_CYC_ULAMOG_OPP (heurarm DUEL_CYC_ULAMOG_OPP): Ulamog's searched cast-trigger targets keep only the
    //    opponent's classes; MTG_DUEL_CYC_ULAMOG_TOPK=<k> (0 = off) also caps them to the first max(k, 2) in the owner-declared
    //    threat order (and implies the opponent-only rule); MTG_DUEL_CYC_ULAMOG_TOPK_FCAST=<k> does the same inside
    //    forecast games only (the opponent model) and wins there. Confounders: spdprune::UlamogReopen.
    static bool UlamogOppOn();
    static int  UlamogTopK();
    static spdprune::UlamogFacts UlamogFactsOf(const GameState& s, int controller);
    // The pure restriction (exposed for the unit test): `opp_on` / `top_k` as the levers would give them; returns true
    // and rewrites `classes` when it restricts. `count` feeds the census.
    static bool UlamogRestrict(const GameState& s, int controller, std::vector<std::vector<int>>& classes, bool opp_on,
                               int top_k, bool count);
    bool CastTriggerTargetRestrict(const GameState& s, int controller,
                                   std::vector<std::vector<int>>& classes) const override;
    bool CastTriggerOwnTargetsPruned(const GameState& s, int controller) const override;
    // P2 MTG_DUEL_CYC_TAKE_FREE (heurarm DUEL_CYC_TAKE_FREE): the walk's free cast of a creature / replacer hit is TAKEN
    //    (the decline pin is dropped; TurnSolver's seed emission asks FreeCastTakeDominated per library hit). Confounders:
    //    spdprune::TakeReopen.
    static bool TakeFreeOn();
    static spdprune::TakeFacts TakeFactsOf(const GameState& s, int controller, const CardDefinition& hit);
    bool FreeCastTakeDominated(const GameState& s, int controller, const CardDefinition& hit) const override;

    // ---- spd-remand P4 (docs/design/duel-spd-remand.md; USER 2027-01-02 "I would probably prune unnecessary uses of remand
    // on your own cards ... The top one would be remanding cyclers when they are cast by Cyclone"). MTG_DUEL_CYC_SELF_REMAND
    // (heurarm DUEL_CYC_SELF_REMAND, DEFAULT OFF: a lossy provider prune). On, the provider refuses every Remand aimed at OUR
    // OWN spell -- the hand-cast rider (AdmitRemandRider; the Remand-only cast rides it too), Remand on our own Remand
    // (AdmitRemandOnRemand) and the take-and-Remand of a Cyclone walk hit (AdmitRemandOnFreeCast) -- except exception (a)
    // (spdprune::SelfRemandKeepFreeCast: a draw-cycler hit that is not a surplus Cyclone). It SUPERSEDES the surplus prune:
    // on, every surplus-Cyclone take-and-Remand is refused whatever MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE says. Never in human
    // play or under the unpruned gate; Cyclone's own votes AND every forecast game that plays Cyclone's turns with this
    // provider. Remand on an OPPONENT's spell never reads these hooks (the response menus, the leaf's held counter).
    // Exceptions (b)/(c) (a Remand on our own spell in response to an opposing counter) have no offering site yet;
    // CounterFactsOf + spdprune::SelfRemandReopenVsCounter are what that site must consult.
    static bool SelfRemandOn();
    static bool DrawCycler(const CardDefinition& d);
    static spdprune::SelfRemandHit SelfRemandHitOf(const GameState& s, int controller, const CardDefinition& hit);
    // `opp_view` holds the counter's controller `opp` with its untapped permanents; `plan` = the counter's chosen modes
    // (empty for a non-modal counter); `targets_our_spell` = the counter's counter target is the spell we would Remand.
    static spdprune::CounterFacts CounterFactsOf(const GameState& opp_view, int opp, const CardDefinition& counter,
                                                 const ModalPlan& plan, bool targets_our_spell);
    enum SelfRemandSite { kSrRider, kSrFreeCast, kSrChain };
    // True = the prune removes this offer (its census counted). `keep` = an exception holds.
    static bool SelfRemandCut(SelfRemandSite site, bool keep);
    bool AdmitRemandRider(const GameState& s, int controller, const CardDefinition& target) const override;
    bool AdmitRemandOnRemand(const GameState& s, int controller, const CardDefinition& remand) const override;

    const char* DuelName() const override;
    // s11fix-vote item 3b / s12fix-manaland: the early land-drop prune's thresholds, in MANA (DuelBase.h duelland::StandingMana).
    // USER 2027-01-02: confirmed ("The rest seem fine"; values unchanged):
    // always make the drop below 4 mana, below 6 unless a land-drop punisher, hold freely from 6.
    // Lands only (Seething Song is a one-shot ritual and never counts); Unpredictable Cyclone is 5 and the walk wants a spare
    // {U}/{2} to cycle into it (3 lands + Seething Song also reach the Cyclone).
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 4, 6 }; }
    // COLOUR NEED (MTG_DUEL_COLOUR_NEED, default off; ColourNeed.h): Unpredictable Cyclone is the deck's engine, so its
    // {R}{R} weighs 4 filler cards (USER Q2: "in Cyclone we might not have Unpredictable Cyclone in hand, but still want
    // to ensure we get 2 Red for Cyclone"). The 4 is an AGENT default, the USER's to set; every other card is 1.
    double ColourNeedImportance(const CardDefinition& d) const override
    { return d.card.m_name.str() == "Unpredictable Cyclone" ? 4.0 : 1.0; }
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    bool CastsModelledInertCard(const CardDefinition& def) const override;
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    void SweepXCandidates(const GameState& s, int controller, const CardDefinition& def,
                          std::vector<int>& xs) const override;
};
