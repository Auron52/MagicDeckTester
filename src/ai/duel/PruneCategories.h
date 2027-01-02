#pragma once
// SHARED DUEL PRUNE CATEGORIES (spd-prunefw, 2027-01-02; docs/design/duel-spd-prunefw.md section 5). Deck-agnostic prune
// definitions that a deck OPTS INTO with data (src/cards/data/duel_prune_optin.json, keyed by the provider's DuelName()).
// Each one reads the shared confounder context (Confounders.h) and goes through the prune gate (PruneGate.h), so it only
// restricts or orders, never removes "do nothing more", keeps every option in human play / the unpruned audit, and is
// recorded by the census. Every category is DEFAULT OFF until its held-out A/B, a large-budget (DPE) check and the USER's
// agreement (2026-12-22 rule); the census works with the lever off.
//
//  LAND_CANON  (MTG_DUEL_PC_LAND_CANON)      ORDER CANONICALISATION of the land drop choice (USER 2027-01-02: "with land
//              drops where we aren't missing any colours there are a number of ways of ordering them and most of the time
//              a human will either just do so arbitrarily or based on a simple rule. For example, playing fast lands
//              first, playing shocks or preferably triomes when we can play them tapped. Humans do not spend long on these
//              decisions and its rare that there is a punish for doing so."). Ordered land CLASSES with a within-class
//              rule; confounders act on a CLASS BOUNDARY (promote / demote) and only rarely reopen the whole order
//              (USER 2027-01-02: "even if effects like these impact some of the land order they rarely impact the whole
//              order").
//  TARGET_TWIN (MTG_DUEL_PC_TARGET_TWIN)     SOUND FOLD candidate: among a target list, permanents that are field-identical
//              apart from their card number (the engine's own LegendCopiesInterchangeable test) are one option.
//  EARLY_LAND_TAGS (MTG_DUEL_PC_EARLY_LAND_TAGS) the early land-drop prune's punisher test (DuelBase OpponentPunishesLandDrop)
//              read from the confounder table's TAGS (land-drop / hand-size / discard / search punishers, the counter +
//              empty-hand case) instead of a three-name list (USER 2026-12-30: "doing it based on certain cards may be
//              even better").
#include "Confounders.h"
#include <cstdint>
#include <string>
#include <vector>

struct GameState;
struct CardDefinition;

namespace duelprov { struct OpponentProfile; }

namespace duelprune
{
// ---- LAND_CANON ----------------------------------------------------------------------------------------------------------
struct LandCanonVerdict
{
    bool applies = false;              // our main phase, drop open, >= 2 distinct land names in hand
    std::vector<std::string> all;      // distinct land names in hand order (the land menu's names)
    std::vector<std::string> keep;     // the canonical keep set (== all when reopened)
    std::vector<std::string> order;    // all, in canonical order (refill source)
    std::uint32_t reopen = 0;          // Reason bits (PruneGate.h); kOppPromote / kOppDemote are information only
    std::string note;                  // census detail: slot picks and the rules that fired
};
struct LandCanonParams
{
    bool keep_fetch = true;            // a fetch land is its own slot (kept beside the untapped / tapped picks)
};
// The verdict for player `me`'s land drop in `s` against the confounder context. Pure; no lever read.
LandCanonVerdict LandCanon(const GameState& s, int me, const duelconf::Ctx& ctx, const LandCanonParams& prm);
// The DecisionProvider::LandPlayOffered hook body (DuelBase): true = offer this land. Reads the lever, the deck opt-in and
// the gate (census included). A land not in the verdict (an MDFC back face, an unclassified name) is always offered.
bool LandCanonOffered(const GameState& s, int me, const CardDefinition& land, const duelprov::OpponentProfile& opp,
                      const char* deck);

// ---- TARGET_TWIN ---------------------------------------------------------------------------------------------------------
// Representatives of `targets` (battlefield indices): one per group of same printed name + same controller whose members
// are field-identical apart from the card number (LegendCopiesInterchangeable). Input order kept; first member represents.
std::vector<int> TwinTargetReps(const GameState& s, const std::vector<int>& targets);
// Through the gate (lever + opt-in + census): the target list to search.
std::vector<int> TargetTwinFilter(const GameState& s, const std::vector<int>& targets, const char* deck);

// ---- EARLY_LAND_TAGS ----------------------------------------------------------------------------------------------------
// Does a TAGGED punisher make the land drop a searched decision (the premise's punisher branch)? `why` gets Reason bits.
// Fail safe: an incomplete opponent list counts as a punisher (search).
bool EarlyLandPunisherByTags(const GameState& s, int me, const duelconf::Ctx& ctx, std::uint32_t* why);
bool EarlyLandPunisherByTags(const GameState& s, int me, const duelprov::OpponentProfile& opp, std::uint32_t* why);
// Census only (no effect): record the early land-drop premise at a root-equivalent decision. `premise` = duelland::Premise
// (0 n/a, 1 forced, 2 searched for a punisher).
void NoteEarlyLand(const GameState& s, int premise, std::uint32_t why);
}  // namespace duelprune
