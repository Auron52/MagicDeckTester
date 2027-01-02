#pragma once
// MidrangeBurn: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// MidrangeBurnProvider and overrides only what a real opponent changes (logs/duel/midburn/audit.md).
// The goldfish provider already searches the opposing fixed-burn targets (SearchesFixedBurnTargets true) and prunes
// only OUR OWN single-target burn targets, so BurnDuel's R2-40 overrides are inherited as they are.
#include "DuelBase.h"

class MidrangeBurnDuel final : public DuelBase<MidrangeBurnProvider>
{
public:
    using DuelBase<MidrangeBurnProvider>::DuelBase;
    const char* DuelName() const override;
    // s11fix-vote item 3b / s12fix-manaland: the early land-drop prune's thresholds, in MANA (DuelBase.h duelland::StandingMana).
    // PLACEHOLDER values (s12fix-manaland, 2027-01-02) AWAITING THE USER'S NUMBERS:
    // always make the drop below 3 mana, below 4 unless a land-drop punisher, hold freely from 4.
    // Lands only; 1-2 mana burn, Chandra at 4. Fireblast wants two MOUNTAINS on the battlefield whatever the mana (not
    // captured by a mana count; see logs/duel/s12fix-manaland.md).
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 3, 4 }; }
    // MTG_MIDBURN_DUEL_GENERIC_DISCARD (ai/HeuristicArm.h, DEFAULT OFF, USER-owned): the goldfish cleanup bucket assumes
    // burn is only face damage, our creatures are never blocked and our life never matters. Lever on: the duel uses the
    // generic searched discard ranking instead (every candidate kept: the shed order is not collapsed to one).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // prunes-deck item 10 (USER 2026-12-31; duel/DeckPrunes.h BurnMustKillName; MTG_DUEL_MBURN_MUSTKILL, DEFAULT OFF):
    // face first -- an opposing creature is a target of our own-turn fixed burn only on the must-kill list (Searing
    // Blaze keeps every creature: it needs one).
    bool RestrictsFixedBurnCreatureTargets() const override;
    bool FixedBurnCreatureTargetAdmitted(const GameState& s, int caster, const CardDefinition& d,
                                         const Permanent& target) const override;
    // prunes-deck item 11 (USER 2026-12-31; deckprune::FirstLandOffered; MTG_DUEL_MBURN_T1_MOUNTAIN, DEFAULT ON, the
    // USER's own play rule): the first land drop is a basic Mountain over Fiery Islet unless the hand needs the other
    // colour. The searched land menu and the beyond-horizon greedy drop both honour it (GreedyLandHonoursOffer).
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    bool GreedyLandHonoursOffer() const override;
};
