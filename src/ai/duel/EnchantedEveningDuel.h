#pragma once
// Enchanted Evening: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// EnchantedEveningProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in EnchantedEveningDuel.cpp. Planned: WP14 (DefenderPermanentValue, lock-piece valuation), WP10b (response menu), duel-provider.md B.2 items 2/4/5 (tutor list, answer-first order, bottoming).
#include "DuelBase.h"

class EnchantedEveningDuel final : public DuelBase<EnchantedEveningProvider>
{
public:
    using DuelBase<EnchantedEveningProvider>::DuelBase;
    const char* DuelName() const override;
    // COLOUR NEED (MTG_DUEL_COLOUR_NEED, default off; ColourNeed.h): EE's fetch targets stay as the ruled prune leaves
    // them (they are searched); NEED only ORDERS them (the parent brief, 2026-12-22: "EE already searches its fetch
    // targets; for EE, NEED/DANGER may only order them").
    bool ColourNeedOrderOnly() const override { return true; }
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    int DefenderPermanentValue(const GameState& s, int owner, int perm_index) const override;
    // E1 (docs/design/duel-threat-tiers-draft.md section 1, with the USER's Q-B amendment: the lone Sterling Grove is a
    // T0 target): this deck's OWN threat tiers, read by the opponent (DuelBase, MTG_DUEL_THREAT_ORDER).
    // USER Q4 (2026-12-22) amendments behind MTG_DUEL_THREAT_E1A (default ON): the combo rule (Opalescence always first
    // while the Wave + Opalescence combo is live), the Parallax Wave VALUE against the remover, and the temporary-answer
    // order. Definitions: EnchantedEveningDuel.cpp "THE USER's Q4 AMENDMENTS".
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const override;
    // The Parallax Wave at `perm_index`'s value to the remover, in T1 points [0, kThreatTierStep) (Q4 (a)).
    static int WaveThreatValue(const GameState& s, int perm_index, const ThreatCtx& ctx);
    // E1 consumer: Force of Vigor's target SETS in the opponent's declared tier order (MTG_DUEL_THREAT_ORDER; ORDER only,
    // after the goldfish provider's own-target restriction). Off: the provider's answer unchanged.
    void DestroyUpToArtEnchTargetOptions(const GameState& s, int controller,
                                         std::vector<std::vector<int>>& options) const override;
    // USER 2026-12-11 Q2 ("Always sweep makes sense for any opponent creatures."): the loop sweep is never held while
    // the opponent controls a creature our Wave can target (DecisionProvider.h; the creature check is at each site).
    bool DuelAlwaysSweepsCreatures() const override { return true; }

    // WP10b (duel-audit-round2.md R2-13; WP10 sub-package b): EE's instant-speed RESPONSE MENU on the opponent's turn
    // (the generalised windows of WP10a, ai/duel/DuelResponse.h). The menu only RESTRICTS and ORDERS; the driver
    // searches {pass} + the menu (GenericWindow's exchange; pass always offered and wins every tie). Definitions and the
    // rule each option follows: EnchantedEveningDuel.cpp, "WP10b".
    unsigned DuelResponseWindows(const GameState& own) const override;
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override;

    // THE BUCKET HAND POLICY (ai/duel/EeHandEval.h; USER 2026-12-26: "To start I would fix the discard heuristic for EE
    // and have it take over from the default keep and bottoming"; curves and quotas PENDING USER REVIEW). One
    // opponent-aware bucket assignment drives the cleanup shed order and the London bottom; the keep (a STOPGAP until the
    // learned duel keep model, BucketKeep.h) compares how well the hand fills the buckets with a mulligan's expectation. MTG_DUEL_EE_HANDEVAL (heurarm
    // DUEL_EE_HANDEVAL), DEFAULT ON (the USER's decision); =0 -> the goldfish provider's answers (the A/B control arm).
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
                                              const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(const GameState& s,
                                             const std::vector<std::string>* required_pieces) const override;
    KeepGuard KeepFloorState(const GameState& s, const std::vector<Card>& hand, int mulligan_count,
                             bool on_the_play) const override;
    bool BottomByProvider(const GameState& s, int count, std::vector<int>& bottom) const override;
    // The keep depends on the opponent (its answers' targets): the opponent terms join the shared-mulligan key.
    std::string DuelMulliganKey() const override;

    // THE LAND-DROP PRUNE (USER suggestion 2026-12-19; measurement arms P1 / P2, both DEFAULT OFF; EnchantedEveningDuel.cpp).
    bool NoLandPlanDominated(const GameState& s) const override;
    bool LandDropBeforeIdlePass(const GameState& s) const override;
    int LandDropPruneReason(const GameState& s) const override;
};
