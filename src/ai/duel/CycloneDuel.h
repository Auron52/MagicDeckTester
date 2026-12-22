#pragma once
// Unpredictable Cyclone: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CycloneProvider; its duel overrides land here and in CycloneDuel.cpp.
//   * WP13 (USER ruling 2, 2026-12-06): Toxic Deluge is CAST in the duel (CastsModelledInertCard; the goldfish provider
//     still never casts it, USER ruling 2026-10-27), pruned while the opponent controls no creature (OffersCastNow),
//     and its X menu restricted to {kill every opposing creature, plus a lower opposing breakpoint that spares our own
//     creatures that X kills} (SweepXCandidates). The search branches over what is left.
//   * review set 1 WP-C1 (USER 2026-12-20): THE DELUGE POWER READ (ReadDelugePower: the opponent's committed board and
//     deck profile) behind three DEFAULT-OFF duel levers -- the keep / put-back / discard ranks (MTG_DUEL_DELUGE_RANKS,
//     read through DuelDelugeLevel in DecisionProviders.cpp), Long-Term Plans' Deluge target (MTG_DUEL_DELUGE_LTP) and
//     the Tarn doctrine's black target (MTG_DUEL_DELUGE_FETCH, FetchSearchCandidates below).
// Planned: fetch width (duel-provider.md B.0).
#include "DuelBase.h"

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
    };
    static constexpr int kCreatureDeckCards = 16;
    static DelugeRead ReadDelugePower(const GameState& s, int me, const duelprov::OpponentProfile& opp);
    int DuelDelugeLevel(const GameState& s, int me) const override { return ReadDelugePower(s, me, Opp()).level; }
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override;
    // THE DUEL CYCLER RULE (MTG_DUEL_DELUGE_CYCLE, DEFAULT OFF): the goldfish rule's plan-level admission, plus the free
    // creature cycler (Street Wraith) re-admitted on the no-Cyclone-out side when the top of our library is a Toxic Deluge
    // we KNOW is there (Library::KnownAt(0): a Ponder / Brainstorm keep, never the engine's order), an opposing creature
    // exists and ReadDelugePower rates it live. Widens a restriction by one option; the search decides.
    bool CycleSeedAdmissionSets(const GameState& s, std::vector<std::string>& if_replacer_out,
                                std::vector<std::string>& if_not) const override;

    const char* DuelName() const override;
    // COLOUR NEED (MTG_DUEL_COLOUR_NEED, default off; ColourNeed.h): Unpredictable Cyclone is the deck's engine, so its
    // {R}{R} weighs 4 filler cards (USER Q2: "in Cyclone we might not have Unpredictable Cyclone in hand, but still want
    // to ensure we get 2 Red for Cyclone"). The 4 is an AGENT default, the USER's to set; every other card is 1.
    double ColourNeedImportance(const CardDefinition& d) const override
    { return d.card.m_name.str() == "Unpredictable Cyclone" ? 4.0 : 1.0; }
    // The deck digs (Ponder, Brainstorm, Brainsurge): it sees about 3 more cards than it draws over the NEED horizon, so a
    // Toxic Deluge not yet seen weighs enough for a black source to lead when life does not matter and no other colour
    // is short (USER 2026-12-22, on the Deluge fetch: "Arguably we could be even more aggressive when life is
    // unimportant and just get black when we aren't starved for other colours and can afford to do so."). 3 is an AGENT
    // default, the USER's to set.
    int ColourNeedExtraDraws() const override { return 3; }
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    bool CastsModelledInertCard(const CardDefinition& def) const override;
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    void SweepXCandidates(const GameState& s, int controller, const CardDefinition& def,
                          std::vector<int>& xs) const override;
};
