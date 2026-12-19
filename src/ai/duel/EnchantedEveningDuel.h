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
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    int DefenderPermanentValue(const GameState& s, int owner, int perm_index) const override;
    // USER 2026-12-11 Q2 ("Always sweep makes sense for any opponent creatures."): the loop sweep is never held while
    // the opponent controls a creature our Wave can target (DecisionProvider.h; the creature check is at each site).
    bool DuelAlwaysSweepsCreatures() const override { return true; }

    // WP10b (duel-audit-round2.md R2-13; WP10 sub-package b): EE's instant-speed RESPONSE MENU on the opponent's turn
    // (the generalised windows of WP10a, ai/duel/DuelResponse.h). The menu only RESTRICTS and ORDERS; the driver
    // searches {pass} + the menu (duel::SearchResponse; pass always offered and wins every tie). Definitions and the
    // rule each option follows: EnchantedEveningDuel.cpp, "WP10b".
    unsigned DuelResponseWindows(const GameState& own) const override;
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override;

    // THE LAND-DROP PRUNE (USER suggestion 2026-12-19; measurement arms P1 / P2, both DEFAULT OFF; EnchantedEveningDuel.cpp).
    bool NoLandPlanDominated(const GameState& s) const override;
    bool LandDropBeforeIdlePass(const GameState& s) const override;
    int LandDropPruneReason(const GameState& s) const override;
};
