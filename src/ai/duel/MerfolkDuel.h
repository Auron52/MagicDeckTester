#pragma once
// Merfolk: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits MerfolkProvider
// and overrides only what assumes a passive opponent (WP18, widen-only):
//   * R2-59  kicked Tide Shaper's land target: every land again (identity-folded), not "one opposing land, none once an
//            opposing Island exists" -- a real opponent uses its mana, so WHICH land becomes an Island matters.
#include "DuelBase.h"

class MerfolkDuel final : public DuelBase<MerfolkProvider>
{
public:
    using DuelBase<MerfolkProvider>::DuelBase;
    const char* DuelName() const override;
    // s11fix-vote item 3b / s12fix-manaland: the early land-drop prune's thresholds, in MANA (DuelBase.h duelland::StandingMana).
    // USER 2027-01-02 (~13:20Z): {3, 4} confirmed ("The rest seem fine.") -- always make the drop below 3 mana, below 4
    // unless a land-drop punisher, hold freely from 4.
    // No mana creatures: mana = lands (Aether Vial counters are not mana); the curve is 1-3 (Sink into Stupor 3).
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 3, 4 }; }
    std::vector<int> KickedIslandizeTargets(const GameState& s, int controller) const override;
    // E1 / MER1 + MER2 (docs/design/duel-threat-tiers-draft.md section 3): this deck's OWN threat tiers, read by the
    // opponent (DuelBase, MTG_DUEL_THREAT_ORDER; MER2's islandwalk lift behind MTG_DUEL_MER2).
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const override;
    // MER3's answer-first class (read by the opponent behind MTG_DUEL_MER3): a +1/+1 Merfolk lord, an Image copying
    // one, and the Island-maker while one of our lords is on the battlefield.
    bool ThreatAnswerFirst(const GameState& s, int perm_index) const override;
    // MER4 (Merfolk's own side; MTG_DUEL_MER4, DEFAULT ON since USER Q5 2026-12-22): the islandize-target ORDER; with
    // the land-hate NEED lever (MTG_DUEL_LANDHATE_NEED, default OFF) the victim's public colour-NEED drop leads and
    // MER4's rank is the tie-break.
    void IslandizeHostOrder(const GameState& s, int controller, std::vector<int>& land_numbers) const override;
    // The MER4 / land-hate ORDER itself (IslandizeHostOrder = this, then spd-pruneaggro's shortlist).
    void IslandizeHostOrderImpl(const GameState& s, int controller, std::vector<int>& land_numbers) const;
    // MER4's rank of one land (card number): 2 an opposing Utopia Sprawl host, 1 an opposing W-producing nonbasic, 0 else.
    int Mer4Rank(const GameState& s, int controller, int land_number) const;
    // prunes-deck item 7 (USER 2026-12-31; duel/DeckPrunes.h, MTG_DUEL_VIAL_WINDOWS, DEFAULT OFF): Aether Vial puts by
    // purpose. The own-turn main-phase put (TurnSolver's ActivateVial) keeps only an ETB creature (and a hasty or live
    // landwalk lord pre-combat); the opponent's end-step put drops an ETB creature. Search enumerations only
    // (g_search_candidate_enum): the beyond-horizon playout still puts in main, its stand-in for the instant windows it
    // does not model. Human play keeps everything (TurnSolver / MenuCtx::human).
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override;
    // spd-pruneaggro (duel/AggroPrunes.h; docs/design/duel-spd-pruneaggro.md), each DEFAULT OFF:
    //   MTG_DUEL_MDFC_LAND_LAST            Sink into Stupor's land face (Soporific Springs) last;
    //   MTG_DUEL_MERFOLK_ISLAND_SHORTLIST  Spreading Seas / kicked Tide Shaper: two opposing lands of the order + Aura hosts
    //                                      (applied at the end of IslandizeHostOrder, which both sites call);
    //   MTG_DUEL_MERFOLK_IMAGE_SHORTLIST   Phantasmal Image: best lord / best ETB creature / best opposing body;
    //   MTG_DUEL_MERFOLK_HEX_VICTIM        Hexcatcher's response: the two least valuable victims per counter target
    //                                      (in DuelResponseMenu; combat windows untouched).
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    void CopyCreatureCandidates(const GameState& s, const CardDefinition& def, std::vector<int>& targets) const override;
};
