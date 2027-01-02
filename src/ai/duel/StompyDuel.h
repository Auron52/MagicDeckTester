#pragma once
// Stompy Surprise: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// StompyProvider; every goldfish hook it does not override plays exactly as the goldfish provider.
//   WP16 (R2-63, USER duel ruling 7, 2026-12-06, on Natural Order's Vaultborn Tyrant: "That might make sense, but it is
//        less obvious to me. I suppose if our opponent is known for removal and especially the type that exiles (so
//        that Worldspine Wurm is not so great) it would be quite good because it refills our hand. Otherwise you
//        probably want the immediate threat."): TutorOffersRefillBody vs an exile_removal opponent profile.
#include "DuelBase.h"

class StompyDuel final : public DuelBase<StompyProvider>
{
public:
    using DuelBase<StompyProvider>::DuelBase;
    const char* DuelName() const override;
    // s11fix-vote item 3b / s12fix-manaland: the early land-drop prune's thresholds, in MANA (DuelBase.h duelland::StandingMana).
    // USER 2027-01-02 (~13:20Z, verbatim): "Stompy feels a little light on mana? Maybe its all right because of mana
    // creatures, though, but I think your idea of increasing it to 6 is best." -> always make the drop below 3 mana,
    // below 6 unless a land-drop punisher, hold freely from 6.
    // Stompy's mana is mostly elves (Priest of Titania / Elvish Archdruid count the live Elves), so 4 can come on T2-T3 from
    // two Forests and dorks; Natural Order / Call of the Wild cost 4, Craterhoof / Ghalta 8, Hornet Queen 7.
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 3, 6 }; }
    // The tutor contenders read the opponent profile, and a mulligan's bottoming plays them out.
    std::string DuelMulliganKey() const override;
    // prunes-deck item 8 (USER 2026-12-31; duel/DeckPrunes.h StompyTutorShortlist; MTG_DUEL_STOMPY_TUTOR_SHORTLIST,
    // DEFAULT OFF): the deck's contender list, then the situational shortlist (Craterhoof when lethal, Hornet Queen vs
    // flyers / on defence, Apex Altisaur vs significant creature value, Terastodon vs key noncreature permanents or a
    // combo within land reach); at least two targets kept; human play and the unpruned gate untouched.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    // ST1 (s12fix-tiefix item 17; docs/design/duel-threat-tiers-draft.md section 7; MTG_DUEL_STOMPY_THREAT, DEFAULT ON):
    // this deck's OWN threat tiers, read by the opponent's removal ORDER (DuelBase OrderByThreat / ThreatKey, behind
    // MTG_DUEL_THREAT_ORDER). An order only: every target stays searched; ties of the search keep going to the first.
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const override;
    // spd-pruneaggro (duel/AggroPrunes.h; docs/design/duel-spd-pruneaggro.md):
    //   MTG_DUEL_MDFC_LAND_LAST (DEFAULT OFF): Turntimber Symbiosis's land face is not offered while another land that can
    //     enter untapped is in hand (reopen: two copies, hand disruption);
    //   MTG_DUEL_STOMPY_NO_VICTIM_FOLD (DEFAULT ON, sound) / MTG_DUEL_STOMPY_NO_VICTIM (DEFAULT OFF): Natural Order's
    //     victims -- functionally identical one-drop elves in identical state fold; the cheapest class only.
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    void SacCostVictimShortlist(const GameState& s, const CardDefinition& spell, std::vector<int>& victims) const override;

protected:
    bool TutorOffersRefillBody() const override;
    bool OffersPutSubset(const GameState& s, int controller, const CardDefinition& def) const override;
    // ST3 (USER-approved 2026-12-20; docs/design/duel-threat-tiers-draft.md section 7):
    // the opponent can block, remove, counter or blank the swing (StompyDuel.cpp).
    bool TutorKillContested(const GameState& s, int controller, int kill_in_turns) const override;
};
