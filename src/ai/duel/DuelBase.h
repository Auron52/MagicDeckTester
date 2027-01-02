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
#include "../ManaPayment.h"            // W3-HOLD: EffectiveSpellCostFor (PaymentHoldUp)
#include "../../cards/CardDatabase.h"  // W3-HOLD
#include "../../core/DuelHooks.h"
#include "../../core/GameLogger.h"     // s11fix-vote: HumanPlayActive (duelland::EarlyLandForced)
#include "DuelProviders.h"
#include "ColourNeed.h"
#include "LifeDanger.h"
#include "DuelResponse.h"
#include "OpponentResponses.h"
#include "OpponentProfile.h"
#include "PruneCategories.h"   // spd-prunefw: shared prune categories (LAND_CANON, EARLY_LAND_TAGS) + the gate
#include "PruneGate.h"
#include <algorithm>
#include <cstdlib>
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
// A REAL duel state: the side OPPOSING the active player holds projections (numbered from kDuelProjectionBase). A duel
// class also plays its side's goldfish mulligan rollouts, where the goldfish rules hold (CritterLifegainDuel's RealDuel,
// shared here for WK-D2). A board with no opposing permanent at all reads false: nothing to answer there anyway.
inline bool RealDuelState(const GameState& s)
{
    const int opp = 1 - s.active_player_index;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == opp && p.card.m_number >= GameState::kDuelProjectionBase) { return true; } }
    return false;
}
// WK-D2 (docs/design/duel-idea-wk-engine.md): Swords to Plowshares is a plain creature removal in a real duel (no goldfish
// Remedy gate, the target searched). A completeness fix: DEFAULT ON; MTG_DUEL_SWORDS_CAST=0 restores the goldfish gate.
inline bool DuelSwordsCastOn()
{
    static const bool s_on = EnvOn("MTG_DUEL_SWORDS_CAST", true);
    return s_on;
}
// The duel threat-tier levers (docs/design/duel-threat-tiers-draft.md; ai/HeuristicArm.h, per job). The Merfolk rules
// MER2 / MER3 are measured before the USER rules on them (Q3; "approve deck by deck") and default OFF. E1 and MER4 were
// ADOPTED by the USER on 2026-12-22 (duel-open-questions-2026-12-22.md "Answered" Q4 / Q5) and default ON:
//   Q4: "That seems somewhat reasonable though there would be a number of games where I would target Parallax Wave over
//   Enchanted Evening. It partially depends on how big a threat Parallax Wave is to our deck and what it has already
//   exiled. Note that Opalescence is always the top target if the Combo is active and the effect can hit it. The reason
//   being that it is the only enchantment that the combo cannot protect. This applies to the Sink into Stupor case as
//   well."
//   Q5: "That sounds good to me. Beyond that, you should aim to mess up their colours. Taking away a single source for
//   example or removing an extra colour they need for a key spell. Colour needs is another thing that should be a
//   defined rule visible to the opponent."
// E1 is an ORDER (nothing removed), so its adoption needs no line-removal evidence.
inline bool ThreatOrderOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_THREAT_ORDER", true);   // DEFAULT ON (USER Q4); =0 disables
    return heurarm::Flag(heurarm::DUEL_THREAT_ORDER, s_env);
}
// The Q4 amendments (HeuristicArm DUEL_THREAT_E1A). DEFAULT ON with E1; =0 is the pre-amendment E1 (the A/B control).
inline bool ThreatE1aOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_THREAT_E1A", true);
    return heurarm::Flag(heurarm::DUEL_THREAT_E1A, s_env);
}
// The Q5 extension: land-hate ordered by the victim's public colour NEED (HeuristicArm DUEL_LANDHATE_NEED). DEFAULT OFF
// until measured (then part of MER4's adoption, the USER's call).
inline bool LandHateNeedOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_LANDHATE_NEED");
    return heurarm::Flag(heurarm::DUEL_LANDHATE_NEED, s_env);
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
    static const bool s_env = EnvOn("MTG_DUEL_MER4", true);   // DEFAULT ON (USER Q5 2026-12-22); =0 disables
    return heurarm::Flag(heurarm::DUEL_MER4, s_env);
}
// s9fix-rules item 6: an islandize host on which "is an Island" changes nothing goes after the opposing hosts it would
// change (IslandizeNoOpLast). DEFAULT ON; =0 restores the previous order. An ORDER only (every host stays a variant).
inline bool IslandizeNoOpLastOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_ISLANDIZE_NOOP_LAST", true);
    return s_env;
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

// s11fix-vote item 3b -- THE EARLY LAND-DROP PRUNE (USER 2026-12-31: "I think we probably want two answers for the
// no-land-drop. Both a way that would fix it with the search and a heuristic prune that forces it to play a land early.";
// "Essentially, we want the search to be better first and then to prune even the possibility that this could happen.";
// "there should be three thresholds. Something like a number of lands you should always play up to, a number of lands you
// would ideally like to play but would search if they have something that can punish you and finally the point at which
// it is probably unnecessary to play so we can hold more freely."). The search side is the vote's no-win tops + the
// idle-yields rule (NcK.h); this is the guard.
// THE RULE, with M = the STANDING MANA our permanents make at our next main phase (duelland::StandingMana, below; s12fix-
// manaland, USER 2027-01-02: "I guess rather than lands we should probably make the thresholds mana if that isn't what you
// are doing already."), the deck's thresholds {always, ideal} in MANA (DuelBase::EarlyLandThresholds; the third threshold,
// "hold freely", is M >= ideal), on our own main phase with no land played this turn and a land card in hand:
//   M <  always          -> the plans that END THE PHASE WITHOUT THE LAND DROP are pruned (forced);
//   always <= M < ideal  -> forced, unless the opponent's decklist holds a LAND-DROP PUNISHER (LandDropPunisher: a card
//                           my land drop now would feed or trigger) -> searched as before;
//   M >= ideal           -> searched as before (holding is free).
// M is the mana WITHOUT the drop under consideration: the land in hand is what the rule decides, so it never counts toward
// the thresholds it is compared with ("a number you should always play UP TO": below `always` the drop is what gets there).
// Pruned = the no-land cast plans (DecisionProvider::NoLandPlanDominated) and the no-land idle pass (LandDropBeforeIdlePass;
// a host keeps the pass when its list has no land-drop plan). "Play the land, do nothing more" (the land-only plan) is still
// offered, so the phase can end with nothing further; WHICH land (fetch / shock / basic, target, pay) stays searched.
// EXCEPTIONS (encoded): human play and the unpruned audit; the LANDFALL HOLD -- the hand holds a landfall-boosted burn spell
// (Searing Blaze) and this is its only land (holdhint::kLandfallHold). Considered and NOT encoded (a strong player still
// makes the drop below the thresholds): a fetch held for landfall (played uncracked it keeps the landfall; the 12-31 crack
// rule is unchanged), a land kept as Brainstorm / Ponder put-back fodder, Cyclone's Long-Term Plans land counts (LTP puts a
// land on top; a drop made now does not change that).
// DEFAULT OFF (it removes lines): MTG_DUEL_EARLY_LAND (heurarm DUEL_EARLY_LAND). Generic thresholds in mana (a deck without
// its own): MTG_DUEL_LAND_ALWAYS (2), MTG_DUEL_LAND_IDEAL (3).
namespace duelland
{
struct Thresholds
{
    int always = 2;   // MANA. below: always make the drop
    int ideal = 3;    // MANA. below (and >= always): make it unless a punisher; at/above: hold freely
};
inline Thresholds DefaultThresholds()
{
    static const Thresholds t{ std::max(0, EnvInt("MTG_DUEL_LAND_ALWAYS", 2)), std::max(0, EnvInt("MTG_DUEL_LAND_IDEAL", 3)) };
    return t;
}
inline bool EarlyLandOn()
{
    static const bool env = EnvOn("MTG_DUEL_EARLY_LAND");   // DEFAULT OFF until its A/B and the USER's call
    return heurarm::Flag(heurarm::DUEL_EARLY_LAND, env);
}
// The punisher verdict of one opposing card for "my land drop now".
enum class Punish : int { None = 0, Unknown = 1, Punishes = 2 };
// The default hook: the cards known to read the OTHER player's land drops / land count, with no specific logic yet ->
// Unknown (= search). USER: "For really complex cases we might put in our own heuristic logic" (Land Tax: could the drop
// bring it online; Burgeoning: did they use their drop / add cards; Archive Trap: are we fetching, have we fetched before).
// None of these is in the small set (EE, Stompy, Merfolk, Cyclone, Midrange Burn). Spreading Seas and Price of Progress
// punish WHICH land, not playing one: not punishers here.
inline Punish DefaultPunisher(std::string_view opp_card)
{
    if (opp_card == "Land Tax" || opp_card == "Burgeoning" || opp_card == "Archive Trap") { return Punish::Unknown; }
    return Punish::None;
}
// THE STANDING MANA (s12fix-manaland; defined in DuelProviders.cpp, which sees SpellEffects.h): the mana `controller`'s
// permanents make at its NEXT main phase, read with the engine's own per-source yield (ManaDefOf + PermanentManaYield, the
// accounting AvailableManaPool credits per source), so a land Aura (Utopia Sprawl, Wild Growth), a depletion / storage land, an
// Islandized land, a scaled dork (Priest of Titania, Elvish Archdruid: the live Elf count), Arbor Elf's Forest gate and an
// opposing Karn's lock all count exactly as the payer counts them. Differences from AvailableManaPool, each because the
// question is "next main", not "now": a TAPPED source counts (it untaps) and a SUMMONING-SICK mana creature counts (it will
// have been under our control since the turn began); an uncracked FETCH land counts 1 (it becomes the land it fetches); and
// the ONE-SHOT sources do not count: a sacrifice-for-mana permanent (Lotus Petal, Treasure, Lotus Bloom; sac_for_mana_amount),
// the sac-outlet fodder and on-demand cracks AvailableManaPool adds, floating mana, and everything still in hand (rituals such
// as Seething Song, Simian / Elvish Spirit Guide) -- none is a permanent source.
int StandingMana(const GameState& s, int controller);

// STAGE-2 MILL M-C5 (docs/design/duel-stage2-mill.md; MTG_DUEL_TRAP_PUNISH_FETCH, DEFAULT ON, read only inside the
// default-OFF early-land prune): the USER's own logic for Archive Trap, "are we fetching". Archive Trap is free only after
// a library SEARCH, and a land drop searches only through a fetch (a land whose play or activation searches the library:
// fetch_land_types / land_search_count). So with no such land in hand, the drop cannot feed it (None: the drop is forced as
// against any other deck); with one, the verdict stays Unknown (search). Which land to play and whether to crack it stay
// searched in every case. Not encoded: "have we fetched before" (our own searches this turn are not tracked on our state).
inline bool TrapPunishFetchOn() { return EnvOn("MTG_DUEL_TRAP_PUNISH_FETCH", true); }
inline Punish ArchiveTrapPunish(const GameState& s)
{
    const Player& ap = s.players[static_cast<std::size_t>(s.active_player_index)];
    const CardDatabase& db = CardDatabase::Instance();
    for (const Card& c : ap.hand)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d == nullptr || !d->card.IsLand()) { continue; }
        if (!d->params.fetch_land_types.empty() || d->params.land_search_count > 0) { return Punish::Unknown; }
    }
    return Punish::None;
}
// THE PREMISE (no flag): 0 = not applicable (drop made, no land in hand, the landfall hold, M >= ideal), 1 = forced (M <
// always, or below ideal with no punisher), 2 = searched because of a punisher (always <= M < ideal). M = StandingMana.
inline int Premise(const GameState& s, const Thresholds& t, bool punisher)
{
    const int me = s.active_player_index;
    const Player& ap = s.players[static_cast<std::size_t>(me)];
    if (ap.lands_played_this_turn > 0) { return 0; }
    const CardDatabase& db = CardDatabase::Instance();
    int lands = 0;
    bool landfall_burn = false;
    for (const Card& c : ap.hand)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d == nullptr) { continue; }
        lands += d->card.IsLand() ? 1 : 0;
        landfall_burn = landfall_burn || d->card.m_name == "Searing Blaze";   // holdhint::LandfallBoosted
    }
    if (lands == 0 || (landfall_burn && lands == 1)) { return 0; }
    const int M = StandingMana(s, me);
    if (M < t.always) { return 1; }
    if (M < t.ideal) { return punisher ? 2 : 1; }
    return 0;
}
}  // namespace duelland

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
    // pressures our life total early (WP21's profile bit). DEFAULT ON (USER-ruled 2026-12-31); =0 -> no life tie key.
    bool OwnLifeTieBreak(const GameState&) const override
    {
        static const bool env = EnvOn("MTG_DUEL_LIFE_TIE", true);
        return m_opp.pressures_life && heurarm::Flag(heurarm::DUEL_LIFE_TIE, env);
    }
    // WK-D2: the controller-lifegain removal (Swords to Plowshares) is a plain, target-searched creature removal on a REAL
    // duel state (DecisionProvider::OffersLifegainRemovalCast). Human play never asks (its own escape in TurnSolver).
    bool OffersLifegainRemovalCast(const GameState& s) const override
    { return duelprov::DuelSwordsCastOn() && duelprov::RealDuelState(s); }
    // s10fix-cyc2 item 1: the USER's end-of-opponent's-turn fetch rule (DuelProviders.h EotFetchHoldOf), every deck.
    int DuelEotFetchHold(const GameState& s, int controller) const override
    { return duelprov::EotFetchHoldOf(s, controller, m_opp, *this); }
    // s11fix-vote item 3b: THE EARLY LAND-DROP PRUNE (duelland, above; MTG_DUEL_EARLY_LAND, DEFAULT OFF until its A/B and the
    // USER's call), every duel deck, composed with the deck's own land-drop prune arms (the goldfish provider's and, for
    // Enchanted Evening, EnchantedEveningDuel's P1 / P2, which call EarlyLandForced first).
    bool NoLandPlanDominated(const GameState& s) const override { return EarlyLandForced(s) || Base::NoLandPlanDominated(s); }
    bool LandDropBeforeIdlePass(const GameState& s) const override { return EarlyLandForced(s) || Base::LandDropBeforeIdlePass(s); }
    bool EarlyLandForced(const GameState& s) const
    {
        // spd-prunefw CENSUS (MTG_DUEL_PRUNE_CENSUS, log only): the premise at a root-equivalent decision, lever on or off.
        if (duelprune::CensusOn() && !HumanPlayActive())
        {
            std::uint32_t why = 0;
            const bool pun = OpponentPunishesLandDrop(s, &why);
            duelprune::NoteEarlyLand(s, duelland::Premise(s, EarlyLandThresholds(s), pun), why);
        }
        if (!duelland::EarlyLandOn() || HumanPlayActive() || DecisionUnpruned()) { return false; }
        return duelland::Premise(s, EarlyLandThresholds(s), OpponentPunishesLandDrop(s)) == 1;
    }
    // THE PER-DECK THRESHOLDS HOOK, in MANA (duelland::StandingMana): per deck in its <Deck>Duel class; generic default
    // MTG_DUEL_LAND_ALWAYS / _IDEAL (2 / 3).
    virtual duelland::Thresholds EarlyLandThresholds(const GameState&) const { return duelland::DefaultThresholds(); }
    // THE PUNISHER HOOK, per opposing card: does my land drop now feed or trigger it? Default duelland::DefaultPunisher
    // (unknown punisher -> search). A deck class may answer with real logic for a card it knows.
    virtual duelland::Punish LandDropPunisher(const GameState& s, std::string_view opp_card) const
    {
        if (opp_card == "Archive Trap" && duelland::TrapPunishFetchOn()) { return duelland::ArchiveTrapPunish(s); }   // M-C5
        return duelland::DefaultPunisher(opp_card);
    }
    bool OpponentPunishesLandDrop(const GameState& s, std::uint32_t* why = nullptr) const
    {
        // spd-prunefw EARLY_LAND_TAGS (MTG_DUEL_PC_EARLY_LAND_TAGS, DEFAULT OFF; the deck opts in): the punisher test
        // from the confounder table's TAGS (duelprune::EarlyLandPunisherByTags), fail safe on an unclassified card.
        if (duelprune::EarlyLandTagsOn() && duelprune::OptedIn(this->DuelName(), "early_land_tags"))
        { return duelprune::EarlyLandPunisherByTags(s, s.active_player_index, m_opp, why); }
        if (why != nullptr) { *why = 0; }
        for (const auto& e : m_opp.decklist)
        { if (e.second > 0 && LandDropPunisher(s, e.first) != duelland::Punish::None) { return true; } }
        return false;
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
            // THE BASICS RULE (DuelProviders.h; an ORDER since USER 2026-12-28: "not a hard prune as we need to fill in
            // our colours"): the basic paying the best pips is chosen on the whole list, NEED then decides the rest,
            // and the basic goes back to the front (re-added if NEED cut it) -- never the one target.
            std::string basic;
            if (duelprov::BasicsRuleLive(m_opp) && duelprov::BestBasicFirst(s, controller, cands, off_turn))
            { basic = cands.front(); }
            if (oo) { duelprov::RuledFetchPrune(s, controller, cands, off_turn, m_opp.pressures_life, fetch); }
            duelprov::ColourNeedFetch(s, controller, cands, off_turn, duelprov::DangerFor(m_opp), this, ft, oo);
            if (!basic.empty()) { duelprov::PutFirst(cands, basic); }
            return;
        }
        duelprov::RuledFetchPrune(s, controller, cands, off_turn, m_opp.pressures_life, fetch,
                                  duelprov::BasicsRuleLive(m_opp));
    }
    // NO BASICS RULE ON THE LAND DROP (USER 2026-12-28, verbatim: "For regular non-basics you play them whenever it
    // is convenient, taking advantage of cases where we don't need the mana in particular."). The 2026-12-26 land-drop
    // prune (a nonbasic non-fetch land not offered while a basic in hand paid as many pips; LandPlayOffered +
    // GreedyLandHonoursOffer overrides here) was deleted 2026-12-28: the deck's LandPlayOffered / greedy stand, and
    // the search decides which land to drop.
    // ...and NEED sees EVERY target: with the lever live (a duel side's real decisions, ruled fetch mode) a goldfish
    // doctrine's narrowing (FetchSearchCandidates' top pick, a battlefield fetch's pick width) is not applied before
    // it; NEED's own restriction replaces it. The battlefield fetch's ONE list (its activation and its on-play drop,
    // core/LandSearch.h) gets the same NEED order and width; its memo is declined while live (the order reads the
    // whole state). Order-only decks keep their doctrine's width. Lever off: every hook answers as before.
    // spd-prunefw LAND_CANON (MTG_DUEL_PC_LAND_CANON, DEFAULT OFF; the deck opts in; census with MTG_DUEL_PRUNE_CENSUS):
    // the USER's order canonicalisation of WHICH land to drop (2027-01-02), composed AFTER the deck's own restriction
    // (MidrangeBurnDuel's turn-1 rule calls this through DuelBase). The TurnSolver call site already skips it in human
    // play and the unpruned audit; the gate checks both again.
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override
    {
        if (!Base::LandPlayOffered(s, controller, def)) { return false; }
        return duelprune::LandCanonOffered(s, controller, def, m_opp, this->DuelName());
    }
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override
    {
        if (duelprov::ColourNeedLive() && !this->ColourNeedOrderOnly()) { return ranked; }
        std::vector<std::string> out = Base::FetchSearchCandidates(s, controller, fetch_pp, ranked);
        // THE BASICS RULE: the basics a goldfish doctrine's narrowing cut come back (a widening), so the ruled prune
        // can order the best one first.
        if (duelprov::BasicsRuleLive(m_opp))
        {
            for (const std::string& n : ranked)
            {
                const CardDefinition* d = CardDatabase::Instance().Lookup(n);
                if (d != nullptr && duelprov::IsBasicLandDef(*d) && std::find(out.begin(), out.end(), n) == out.end())
                { out.push_back(n); }
            }
        }
        return out;
    }
    // The land-search ORDER reads the whole hand while NEED or the basics rule is live: decline the memo then.
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override
    {
        if (duelprov::ColourNeedLive() || duelprov::DuelLandOrderLive() || duelprov::BasicsRuleLive(m_opp))
        { return false; }
        return Base::LandSearchPickOrderKey(s, controller, key);
    }
    // ---- LAND NEED + THE BASICS RULE on a land search's picks (set6 fix A; DuelProviders.h DuelLandPickOrder) ---------
    // ORDER: the deck's order, then (LAND NEED, MTG_DUEL_LAND_NEED) a stable sort by pip-level need, and (the basics rule)
    // a basic pick paying the best pips first. WIDTH: the deck's narrowing is judged on the DECK'S order (kept from the
    // order call, LandSearch.h calls the width right after it): every pick it kept stays, plus everything NEED ranked
    // above them -- a widening of the doctrine, never a different single pick. The basics rule is an ORDER only (USER
    // 2026-12-28: "not a hard prune as we need to fill in our colours"): its front basic never narrows the width.
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                             bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override
    {
        Base::LandSearchPickOrder(s, controller, count, to_hand, basic_only, share_land_type, subtype, picks);
        NeedReorder(s, controller, picks, duelprov::DuelLandOrderLive());
    }
    int LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                            bool share_land_type, std::uint16_t subtype,
                            const std::vector<std::vector<std::string>>& picks) const override
    {
        if (!duelprov::t_land_reordered)
        { return Base::LandSearchPickWidth(s, controller, count, to_hand, basic_only, share_land_type, subtype, picks); }
        duelprov::t_land_reordered = false;
        const std::vector<std::vector<std::string>> doc = std::move(duelprov::t_land_doctrine);
        int wd = Base::LandSearchPickWidth(s, controller, count, to_hand, basic_only, share_land_type, subtype, doc);
        return NeedWidth(s, controller, picks, doc, wd);
    }
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override
    {
        Base::LandSearchFetchPickOrder(s, controller, count, to_hand, basic_only, share_land_type, subtype, subtype_alt,
                                       picks);
        duelprov::t_land_reordered = false;
        duelprov::t_land_fetch_width = -1;
        if (!duelprov::ColourNeedLive())
        {
            if (count == 1) { NeedReorder(s, controller, picks, duelprov::DuelLandOrderLive()); }
            return;
        }
        if (count != 1) { return; }
        std::vector<int> order;
        if (NeedOnPicks(s, controller, subtype, subtype_alt, picks, order, nullptr))
        {
            std::vector<std::vector<std::string>> out;
            for (int i : order) { out.push_back(picks[static_cast<std::size_t>(i)]); }
            picks = std::move(out);
        }
        if (duelprov::BasicsRuleLive(m_opp)) { duelprov::DuelLandPickOrder(s, controller, true, false, picks); }
    }
    int LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                 bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                 const std::vector<std::vector<std::string>>& picks) const override
    {
        if (duelprov::ColourNeedLive() && count == 1)
        {
            if (!this->ColourNeedOrderOnly())
            {
                std::vector<int> order;
                int keep = 0;
                if (NeedOnPicks(s, controller, subtype, subtype_alt, picks, order, &keep))
                {
                    // THE BASICS RULE (an ORDER, USER 2026-12-28) fronted a basic pick that NEED's restriction would
                    // cut: keep it too, ahead of NEED's kept picks, rather than cut the front of its own order.
                    const auto kept_end =
                        order.begin() + std::min<std::ptrdiff_t>(keep, static_cast<std::ptrdiff_t>(order.size()));
                    if (duelprov::BasicsRuleLive(m_opp) && keep >= 1 && keep < static_cast<int>(picks.size())
                        && AllBasicPick(picks[0]) && std::find(order.begin(), kept_end, 0) == kept_end)
                    { return keep + 1; }
                    return keep;
                }
                return static_cast<int>(picks.size());
            }
        }
        if (duelprov::t_land_reordered)
        {
            duelprov::t_land_reordered = false;
            const std::vector<std::vector<std::string>> doc = std::move(duelprov::t_land_doctrine);
            // The deck's two fetch narrowings in LandSearch.h's sequence, on the deck's order.
            int wd = Base::LandSearchFetchPickWidth(s, controller, count, to_hand, basic_only, share_land_type, subtype,
                                                    subtype_alt, doc);
            if (wd < 1 || wd > static_cast<int>(doc.size())) { wd = static_cast<int>(doc.size()); }
            const std::vector<std::vector<std::string>> cut(doc.begin(), doc.begin() + wd);
            const int wf = Base::FetchLandSearchPickWidth(s, controller, cut);
            if (wf >= 1 && wf < wd) { wd = wf; }
            const int w = NeedWidth(s, controller, picks, doc, wd);
            duelprov::t_land_fetch_width = w;
            return w;
        }
        return Base::LandSearchFetchPickWidth(s, controller, count, to_hand, basic_only, share_land_type, subtype,
                                              subtype_alt, picks);
    }
    int FetchLandSearchPickWidth(const GameState& s, int controller,
                                 const std::vector<std::vector<std::string>>& picks) const override
    {
        if (duelprov::ColourNeedLive() && !this->ColourNeedOrderOnly()) { return static_cast<int>(picks.size()); }
        if (duelprov::t_land_fetch_width >= 0)   // already applied by LandSearchFetchPickWidth above
        { duelprov::t_land_fetch_width = -1; return static_cast<int>(picks.size()); }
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
    // TERASTODON'S OPPOSING TARGETS (2026-12-20): TurnSolver enumerates legal (opposing set, own count) choices.
    // This provider orders the opposing classes and, behind the default-on MTG_DUEL_TERA_PRUNE lever, selects a
    // small searched menu using the USER-suggested "worth more or less than an Elephant" verdict and relative rank.
    // Beyond the search window, the unpinned pick takes clearly valuable opposing targets from that same verdict.
    void EtbDestroyOpposingOrder(const GameState& s, int controller, std::vector<int>& reps) const override
    { duelprov::TeraOpposingOrder(s, controller, m_opp, reps); }
    int EtbDestroyVictimClass(const GameState& s, int controller, const Permanent& q) const override
    { return duelprov::TeraOwnVictimClass(s, controller, q); }
    void EtbDestroyOpposingPick(const GameState& s, int controller, const CardDefinition& def,
                                std::vector<int>& out) const override
    {
        static const bool s_prune = EnvOn("MTG_DUEL_TERA_PRUNE", true);
        if (s_prune) { duelprov::TeraDefaultOpposingPick(s, controller, def, m_opp, out); }
    }
    bool EtbDestroyMenuPrune(const GameState& s, int controller, const CardDefinition& def,
                             const std::vector<int>& opp_reps, std::vector<int>& verdict, int& own_kmin,
                             int& own_kmax) const override
    {
        static const bool s_prune = EnvOn("MTG_DUEL_TERA_PRUNE", true);   // DEFAULT ON; =0 restores the full menu
        if (!s_prune) { return false; }
        return duelprov::TeraMenuPrune(s, controller, def, m_opp, opp_reps, verdict, own_kmin, own_kmax);
    }
    std::size_t EtbDestroyMenuLimit() const override
    {
        static const bool s_prune = EnvOn("MTG_DUEL_TERA_PRUNE", true);
        // Numeric A/B lever for the USER's width trial; the state-dependent
        // useful-width rule below can return far fewer than this ceiling.
        static const int s_ceiling = std::clamp(EnvInt("MTG_DUEL_TERA_MENU_CAP", 8), 1, 16);
        return s_prune ? static_cast<std::size_t>(s_ceiling) : 0;
    }
    std::vector<std::size_t> EtbDestroyMenuSelect(
        const GameState&, int, const CardDefinition& def,
        const std::vector<std::vector<int>>& classes, const std::vector<int>& verdict,
        int own_kmin, int own_kmax, int own_cap,
        const std::vector<typename Base::EtbDestroyMenuOption>& options) const override
    {
        const std::size_t ceiling = EtbDestroyMenuLimit();
        if (ceiling == 0 || options.size() <= 1 || verdict.size() != classes.size()) { return {}; }
        const int kmax = def.params.etb_destroy_own_noncreature_max;
        std::vector<std::size_t> admitted;
        admitted.reserve(options.size());
        for (std::size_t i = 0; i < options.size(); ++i)
        {
            const auto& option = options[i];
            const auto& set = option.opposing_classes;
            const int k = option.own_k;
            const bool room = static_cast<int>(set.size()) + k < kmax;
            bool rejected = false;
            for (int c : set) { if (verdict[static_cast<std::size_t>(c)] < 0) { rejected = true; break; } }
            if (rejected) { continue; }
            bool missing_high = false;
            for (std::size_t c = 0; c < verdict.size(); ++c)
            {
                if (verdict[c] > 0 && std::find(set.begin(), set.end(), static_cast<int>(c)) == set.end())
                { missing_high = true; break; }
            }
            // A middling target cannot displace a clearly valuable one. Keep
            // competing full sets when the valuable targets alone fill the slots.
            if (missing_high && !set.empty() && (room || std::any_of(set.begin(), set.end(),
                [&](int c) { return verdict[static_cast<std::size_t>(c)] == 0; }))) { continue; }
            if (room && k < std::min(own_kmin, own_cap)) { continue; }
            if (k > std::max(own_kmax, 0)) { continue; }
            admitted.push_back(i);
        }
        if (admitted.empty())
        {
            // The own-only projected choice is always legal. Preserve the cast
            // without expanding back to the entire combinatorial menu.
            for (std::size_t i = 0; i < options.size(); ++i)
            { if (options[i].opposing_classes.empty()) { return { i }; } }
            return { 0 };
        }
        std::size_t own_choices = 0, high_targets = 0, margin_targets = 0;
        for (std::size_t i : admitted)
        { if (options[i].opposing_classes.empty()) { ++own_choices; } }
        for (std::size_t c = 0; c < verdict.size(); ++c)
        {
            if (verdict[c] > 0) { high_targets += classes[c].size(); }
            else if (verdict[c] == 0) { margin_targets += classes[c].size(); }
        }
        // Uncertain targets get one slot per opposing COUNT they can fill (1, 2, 3), not one in all (set7 tera-1,
        // S7__MBurn__Stompy__01 seq 56): the take order below fills opposing count 1 first, so a single margin slot
        // never reached "destroy BOTH of Burn's lands", the only out at 2 life.
        const std::size_t useful_width = own_choices + 2 * std::min<std::size_t>(3, high_targets)
                                       + std::min<std::size_t>(3, margin_targets);
        const std::size_t limit = std::min(ceiling, std::max<std::size_t>(1, useful_width));
        struct Ranked { std::size_t index; int opposing, total; long long score; };
        std::vector<Ranked> ranked;
        ranked.reserve(admitted.size());
        for (std::size_t i : admitted)
        {
            const auto& option = options[i];
            long long score = -20LL * std::abs(option.own_k - own_kmin);
            for (int c : option.opposing_classes)
            {
                score += verdict[static_cast<std::size_t>(c)] > 0 ? 10000 : 2000;
                score += std::max(0, 100 - 5 * c);
            }
            const int opposing = static_cast<int>(option.opposing_classes.size());
            ranked.push_back({ i, opposing, opposing + option.own_k, score });
        }
        std::stable_sort(ranked.begin(), ranked.end(), [](const Ranked& a, const Ranked& b)
        { return a.score > b.score; });
        if (admitted.size() <= limit)
        {
            std::vector<std::size_t> ordered;
            ordered.reserve(ranked.size());
            for (const Ranked& e : ranked) { ordered.push_back(e.index); }
            return ordered;
        }
        std::vector<bool> chosen(options.size(), false);
        std::size_t count = 0;
        auto take = [&](auto predicate)
        {
            if (count >= limit) { return; }
            for (const Ranked& e : ranked)
            {
                if (chosen[e.index] || !predicate(e)) { continue; }
                chosen[e.index] = true; ++count; return;
            }
        };
        take([](const Ranked& e) { return e.opposing == 0; });
        for (int n = 1; n <= 3; ++n)
        { take([&](const Ranked& e) { return e.opposing == n; }); }
        for (int n = 0; n <= 3; ++n)
        { take([&](const Ranked& e) { return e.total == n; }); }
        for (const Ranked& e : ranked)
        {
            if (count >= limit) { break; }
            if (!chosen[e.index]) { chosen[e.index] = true; ++count; }
        }
        std::vector<std::size_t> selected;
        selected.reserve(count);
        for (const Ranked& e : ranked) { if (chosen[e.index]) { selected.push_back(e.index); } }
        return selected;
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
    // Sink into Stupor's searched targets (TurnSolver's bounce post-pass): `temporary` = a bounce (ThreatCtx).
    void ThreatOrderTargets(const GameState& s, int controller, std::vector<int>& idx, bool temporary) const override
    { OrderByThreat(s, controller, idx, temporary ? "bounce" : "targets", /*generic_when_off=*/false, temporary); }

    // The opponent's declared tier of `q` (battlefield index), 0 when the lever is off or it declares none. The read
    // context names the answer kind and US (the remover): the owner's declaration may weigh what its permanent threatens
    // of ours (the Parallax Wave value, USER Q4).
    int OppThreatTier(const GameState& s, int perm_index, bool temporary = false) const
    {
        if (!duelprov::ThreatOrderOn() || m_opp.threat_owner == nullptr) { return 0; }
        ThreatCtx ctx;
        ctx.temporary = temporary;
        ctx.remover = this;
        return m_opp.threat_owner->ThreatTier(s, perm_index, ctx);
    }
    // The removal key: the declared tier above the generic RemovalValue (which stays the tie-break). With no
    // declaration (or the lever off) the key IS RemovalValue: today's order.
    // LAND-HATE NEED (USER Q5; MTG_DUEL_LANDHATE_NEED, default OFF): an OPPOSING LAND's key is T3 with, inside it, how
    // much its loss cuts the owner's colour NEED as we see it (LandNeedLosses), above RemovalValue. So among lands the
    // removal takes the one whose loss most damages the owner's colours; lands against nonlands keep the declared
    // tiers. `losses`: the owner's per-land losses when the caller computed them once (else computed here).
    long long ThreatKey(const GameState& s, int perm_index, bool temporary = false,
                        const std::vector<duelprov::LandLoss>* losses = nullptr) const
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(perm_index)];
        if (duelprov::LandHateNeedOn() && q.card.IsLand() && !q.card.IsCreature())
        {
            std::vector<duelprov::LandLoss> own;
            if (losses == nullptr)
            {
                own = LandNeedLosses(s, q.controller_index, duelprov::LandHate::Remove);
                losses = &own;
            }
            return (static_cast<long long>(DecisionProvider::kThreatTierStep) << 42)
                 + (LandNeedKey(*losses, q.card.m_number) << 16) + RemovalValue(q);
        }
        return (static_cast<long long>(OppThreatTier(s, perm_index, temporary)) << 42) + RemovalValue(q);
    }
    // The colour NEED of the OWNER (`victim`) of the lands as WE see it: the NEED agent's side-agnostic
    // duelprov::ColourNeedView (ColourNeed.h, design 2c), viewer = us, so public information only (the victim's board,
    // graveyard, publicly known hand cards, hand size, and its printed decklist -- our profile of it -- as the prior);
    // the victim's own duel class weighs its demand (NeedHooks, "a defined rule visible to the opponent"). One entry per
    // land the victim controls: the weighted demand that land's loss / islandizing strands.
    std::vector<duelprov::LandLoss> LandNeedLosses(const GameState& s, int victim, duelprov::LandHate kind) const
    {
        const auto* hooks = dynamic_cast<const duelprov::NeedHooks*>(m_opp.threat_owner);
        return duelprov::ColourNeedView(s, victim, 1 - victim, &m_opp.decklist, hooks, kind).lands;
    }
    // A land's loss as a non-negative integer key (x1000, offset so a loss that HELPS the victim -- an islandize adding
    // the {U} a hybrid pip wants -- orders below one that costs nothing). An unlisted land keys as a zero loss.
    static long long LandNeedKey(const std::vector<duelprov::LandLoss>& losses, int number)
    {
        double d = 0.0;
        for (const duelprov::LandLoss& l : losses) { if (l.number == number) { d = l.loss; break; } }
        const long long k = static_cast<long long>(d * 1000.0 + (d >= 0 ? 0.5 : -0.5)) + (1LL << 20);
        return std::clamp<long long>(k, 0, (1LL << 25) - 1);
    }
    // Stable sort of battlefield indices: opposing permanents first, by ThreatKey (own ones keep their order after).
    // Lever off (or no declaration): `generic_when_off` -> today's RemovalValue order (the OpponentTargetOrder site),
    // else no reorder at all (the sites that never ordered before keep their engine order exactly). The keys are
    // computed once per index (a key may evaluate the land NEED), never inside the comparator.
    void OrderByThreat(const GameState& s, int controller, std::vector<int>& idx, const char* site,
                       bool generic_when_off, bool temporary = false) const
    {
        if (!duelprov::ThreatOrderOn() || m_opp.threat_owner == nullptr)
        {
            if (generic_when_off) { OrderByRemovalValue(s, controller, idx); }
            return;
        }
        std::vector<int> generic = idx;   // the order the lever-off hook returns (the census's reference)
        if (generic_when_off) { OrderByRemovalValue(s, controller, generic); }
        std::vector<std::pair<int, long long>> keyed;   // (index, key); own permanents carry no key
        keyed.reserve(idx.size());
        std::vector<duelprov::LandLoss> losses;         // the victim's land losses, computed once (NEED lever)
        bool have_losses = false;
        for (int i : idx)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
            const bool opp = q.controller_index != controller;
            if (opp && !have_losses && duelprov::LandHateNeedOn() && q.card.IsLand())
            {
                losses = LandNeedLosses(s, q.controller_index, duelprov::LandHate::Remove);
                have_losses = true;
            }
            keyed.emplace_back(i, opp ? ThreatKey(s, i, temporary, have_losses ? &losses : nullptr) : 0);
        }
        std::stable_sort(keyed.begin(), keyed.end(), [&](const auto& a, const auto& b)
        {
            const bool oa = s.battlefield[static_cast<std::size_t>(a.first)].controller_index != controller;
            const bool ob = s.battlefield[static_cast<std::size_t>(b.first)].controller_index != controller;
            if (oa != ob) { return oa; }
            if (!oa) { return false; }
            return a.second > b.second;
        });
        for (std::size_t k = 0; k < keyed.size(); ++k) { idx[k] = keyed[k].first; }
        if (idx != generic) { duelprov::ThreatCensus("E1", site); }
    }
    // E1 consumer added with the Q4 amendments (Q4 (b): "every removal / bounce / exile effect"): Ulamog's cast triggers
    // (exile two / destroy one, Unpredictable Cyclone). The base order puts the opponent's permanents first, smallest
    // power first, which put an Utopia Sprawl before Opalescence; the opposing class representatives now come in the
    // owner's declared order. ORDER only (the engine's options are the multisets of classes in this order, searched as
    // Plan::cast_trigger_target_choice); own permanents keep the base's order after them. Off (E1 or E1A): the base.
    void CastTriggerTargetOrder(const GameState& s, int controller, bool destroy,
                                std::vector<int>& class_reps) const override
    {
        Base::CastTriggerTargetOrder(s, controller, destroy, class_reps);
        if (class_reps.size() < 2 || !duelprov::ThreatE1aOn()) { return; }
        OrderByThreat(s, controller, class_reps, "ulamog", /*generic_when_off=*/false);
    }
    // LAND-HATE NEED for an islandize effect we control (Spreading Seas' host, kicked Tide Shaper): the opposing lands in
    // the order of how much islandizing each cuts the owner's public colour NEED, ties by `tiebreak` (larger first; MER4
    // for Merfolk), then the incoming order. ORDER only; every host stays a searched variant. Lever off: no reorder.
    template <class Tiebreak>
    void LandHateNeedOrder(const GameState& s, int controller, std::vector<int>& land_numbers, Tiebreak tiebreak) const
    {
        if (!duelprov::LandHateNeedOn() || land_numbers.size() < 2) { return; }
        std::vector<std::pair<int, std::pair<long long, int>>> keyed;
        keyed.reserve(land_numbers.size());
        const std::vector<duelprov::LandLoss> losses = LandNeedLosses(s, 1 - controller, duelprov::LandHate::Islandize);
        for (int num : land_numbers)
        {
            int li = -1;
            for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
            { if (num != 0 && s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { li = i; break; } }
            long long need = -1;   // own lands, the "no land" entry and anything unread: after every opposing land
            if (li >= 0 && s.battlefield[static_cast<std::size_t>(li)].controller_index != controller)
            { need = LandNeedKey(losses, num); }
            keyed.emplace_back(num, std::make_pair(need, need >= 0 ? tiebreak(num) : 0));
        }
        const std::vector<int> before = land_numbers;
        std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        for (std::size_t k = 0; k < keyed.size(); ++k) { land_numbers[k] = keyed[k].first; }
        if (land_numbers != before) { duelprov::ThreatCensus("NEED", "islandize"); }
    }
    void IslandizeHostOrder(const GameState& s, int controller, std::vector<int>& land_numbers) const override
    {
        LandHateNeedOrder(s, controller, land_numbers, [](int) { return 0; });
        IslandizeNoOpLast(s, controller, land_numbers);
    }
    // s9fix-rules item 6 (S9__Stompy__Merfolk__01 seq 46; S9__Cyclone__Merfolk__00 seq 125): an OPPOSING land that is
    // already an Island, by an islandize effect on it (the first Spreading Seas, a kicked Tide Shaper, Harbinger) or as a
    // basic whose only land type is Island, is unchanged by "Enchanted land is an Island": a second Seas there only
    // cantrips. Nothing in this side's model of the opponent's next turns prices an islandized land, so the hosts tie
    // and the first in order was taken -- battlefield order, which put Seas #2 on the land Seas #1 already held (Stompy
    // kept its last Forest and later cast World War Hulk off it). Such hosts go after the opposing lands the effect would
    // change, keeping the incoming order inside each group (a stable partition). ORDER only: every host stays a searched
    // variant (a redundant Seas can still be right, e.g. against a Seas being removed), so nothing is unfindable. It
    // supersedes the land-hate NEED order (MTG_DUEL_LANDHATE_NEED, USER-owned, OFF) for this case only: with NEED on, a
    // no-op host already scores zero need; NEED's ranking among the lands that DO change is untouched. Run last, after
    // MER4 / NEED, so their order survives inside each group. Own lands and the "no land" entry keep their place.
    void IslandizeNoOpLast(const GameState& s, int controller, std::vector<int>& land_numbers) const
    {
        if (land_numbers.size() < 2 || !duelprov::IslandizeNoOpLastOn()) { return; }
        auto group = [&](int num) -> int   // 0: an opposing land it changes, 1: an opposing no-op, 2: anything else
        {
            for (const Permanent& q : s.battlefield)
            {
                if (num == 0 || q.card.m_number != num) { continue; }
                if (q.controller_index == controller || !q.card.IsLand()) { return 2; }
                return duelprov::IslandizeIsNoOp(s, q) ? 1 : 0;
            }
            return 2;
        };
        std::vector<std::pair<int, int>> keyed;
        keyed.reserve(land_numbers.size());
        for (int num : land_numbers) { keyed.emplace_back(group(num), num); }
        // Only the opposing groups move relative to each other; an own land / "no land" entry keeps its slot.
        std::vector<std::size_t> opp_slots;
        std::vector<int> opp_change, opp_noop;
        for (std::size_t k = 0; k < keyed.size(); ++k)
        {
            if (keyed[k].first == 2) { continue; }
            opp_slots.push_back(k);
            (keyed[k].first == 0 ? opp_change : opp_noop).push_back(keyed[k].second);
        }
        if (opp_change.empty() || opp_noop.empty()) { return; }
        std::size_t j = 0;
        for (int num : opp_change) { land_numbers[opp_slots[j++]] = num; }
        for (int num : opp_noop) { land_numbers[opp_slots[j++]] = num; }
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
    // ...and for the same reason SolveWithLookahead's unscored "first projected-lethal candidate" return does not run in a
    // duel (set6 review C1, Cyclone__EE__00 seq 77: a breakpoint re-solve returned the first candidate the projection
    // called lethal, unscored). The scored loop that replaces it applies each plan and simulates this turn's combat with
    // the defender's modelled blocks, and returns the first VERIFIED kill. Sound by construction (a pure skip).
    bool TrustProjectedLethal() const override { return false; }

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
    {
        opresp::Menu(c, out);
        OrderBounceOptions(c, out);
    }
    // s10fix-counterhold (DuelResponse.h PlayoutCounters): the held-counter playout rule, judged on the opponent's
    // declared threat tiers (m_opp.threat_owner) -- read directly, whatever MTG_DUEL_THREAT_ORDER says (that lever orders
    // our removal targets; this rule has its own levers at its call sites).
    bool PlayoutCounters(const GameState& active, const StackEntry& spell) const override
    { return opresp::PlayoutCounterWorthy(active, spell, m_opp.threat_owner, this); }
    // prunes-cyc item 1 (DuelResponse.h ReturnCounterThreat; MTG_DUEL_RETURN_COUNTER_TOP, DEFAULT OFF: a lossy prune,
    // adopted only on an A/B and the USER's word). Mana value first, the opponent's declared tier second, lethal burn
    // above both (opresp::ReturnCounterThreatScore). Read on the SEARCHING side's thread (the walk runs in its lookahead).
    int ReturnCounterThreat(const GameState& active, const StackEntry& spell) const override
    {
        static const bool s_env = EnvOn("MTG_DUEL_RETURN_COUNTER_TOP");   // DEFAULT OFF
        if (!heurarm::Flag(heurarm::DUEL_RETURN_COUNTER_TOP, s_env)) { return -1; }
        return opresp::ReturnCounterThreatScore(active, spell, m_opp.threat_owner, this);
    }
    // W3-HOLD H4 (docs/design/duel-hold-vs-deploy.md 4.8 "Payment"). LEVER MTG_DUEL_HOLD_PAY, DEFAULT OFF: which costs to
    // keep payable is a judgement (USER question). The deck's own hold-ups first (Base), then the costs of our
    // instant-speed cards in hand (instants and flash creatures; one per name), cheapest first: the shared payer then
    // PREFERS a payment of the same bill that keeps one payable (Cyclone pays a 2-drop with the Mountain and keeps the
    // Island for Remand), so a hold line the search scores (the reaction axis, duel/DuelHold.h) is one the payer can
    // actually leave on the board. An ORDERING of payments under the standing mana-payment exemption, never a refusal;
    // whether to hold stays the search's. Executor and rollout share the payer, so both pay alike.
    std::vector<ManaCost> PaymentHoldUp(const GameState& s, int controller) const override
    {
        std::vector<ManaCost> v = Base::PaymentHoldUp(s, controller);
        static const bool s_on = EnvOn("MTG_DUEL_HOLD_PAY");
        if (!s_on || controller < 0 || controller > 1) { return v; }
        std::vector<std::pair<int, ManaCost>> held;
        std::vector<std::string> seen;
        for (const Card& c : s.players[static_cast<std::size_t>(controller)].hand)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || d->card.IsLand()) { continue; }
            if (!d->card.IsInstant() && !(d->card.IsCreature() && d->card.HasKeyword(Keyword::Flash))) { continue; }
            const std::string n = c.m_name.str();
            if (std::find(seen.begin(), seen.end(), n) != seen.end()) { continue; }
            seen.push_back(n);
            const ManaCost cost = EffectiveSpellCostFor(*d, s, controller);
            held.emplace_back(cost.ManaValue(), cost);
        }
        std::stable_sort(held.begin(), held.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& h : held) { v.push_back(std::move(h.second)); }
        return v;
    }
    // E1 consumer added with the Q4 amendments: our Sink into Stupor in the other side's turn (the end-step / after-
    // attackers window, OpponentResponses.cpp OwnActionOptions (c)) lists its targets in the owner's declared order for
    // a TEMPORARY answer ("This applies to the Sink into Stupor case as well."). The options that name a target
    // (Option::order_target, a card number in the active side's state, where we are player 1) are reordered among the
    // slots they occupy; every other option keeps its place. ORDER only: pass and every option stay searched.
    void OrderBounceOptions(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const
    {
        if (c.active == nullptr || out.size() < 2 || !duelprov::ThreatE1aOn() || !duelprov::ThreatOrderOn()
            || m_opp.threat_owner == nullptr) { return; }
        const GameState& X = *c.active;
        std::vector<std::size_t> slots;
        std::vector<std::pair<long long, std::size_t>> keyed;
        for (std::size_t i = 0; i < out.size(); ++i)
        {
            if (out[i].order_target == 0 || !out[i].order_temporary) { continue; }
            int bi = -1;
            for (int k = 0; k < static_cast<int>(X.battlefield.size()); ++k)
            { if (X.battlefield[static_cast<std::size_t>(k)].card.m_number == out[i].order_target) { bi = k; break; } }
            if (bi < 0 || X.battlefield[static_cast<std::size_t>(bi)].controller_index == 1) { continue; }
            slots.push_back(i);
            keyed.emplace_back(ThreatKey(X, bi, /*temporary=*/true), i);
        }
        if (slots.size() < 2) { return; }
        std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        std::vector<duelresp::Option> moved;
        moved.reserve(slots.size());
        for (const auto& kv : keyed) { moved.push_back(out[kv.second]); }
        bool changed = false;
        for (std::size_t k = 0; k < slots.size(); ++k)
        {
            changed = changed || keyed[k].second != slots[k];
            out[slots[k]] = std::move(moved[k]);
        }
        if (changed) { duelprov::ThreatCensus("E1", "sink-menu"); }
    }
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
    // P16 Pithing Needle: the matchup names (the opponent's printed list) join the state-derived menu, each one with a
    // non-mana activated ability (CardDefinition::nonmana_activation), after the names already there (the menu's own
    // order -- battlefield first -- stands). Appends only; the inert class stays where the engine put it.
    std::vector<std::string> NeedleNameCandidates(const GameState&, int, std::vector<std::string> menu) const override
    {
        for (const auto& e : m_opp.decklist)
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(e.first);
            if (d == nullptr || !d->nonmana_activation) { continue; }
            if (std::find(menu.begin(), menu.end(), d->card.m_name.str()) == menu.end()) { menu.push_back(d->card.m_name.str()); }
        }
        return menu;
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
    // set6 fix A helpers (the land-search overrides above). NeedReorder: LAND NEED's order (`by_need`) and the basics
    // rule over `picks`; when it moved anything, the deck's order is kept for the width hook.
    void NeedReorder(const GameState& s, int controller, std::vector<std::vector<std::string>>& picks, bool by_need) const
    {
        duelprov::t_land_reordered = false;
        duelprov::t_land_fetch_width = -1;
        const bool basics = duelprov::BasicsRuleLive(m_opp);
        if ((!by_need && !basics) || picks.size() < 2) { return; }
        std::vector<std::vector<std::string>> doc = picks;
        duelprov::DuelLandPickOrder(s, controller, basics, by_need, picks);
        if (picks == doc) { return; }
        duelprov::t_land_doctrine = std::move(doc);
        duelprov::t_land_reordered = true;
    }
    // A non-empty pick of basic lands only (the basics rule's front pick).
    static bool AllBasicPick(const std::vector<std::string>& pick)
    {
        if (pick.empty()) { return false; }
        for (const std::string& n : pick)
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(n);
            if (d == nullptr || !duelprov::IsBasicLandDef(*d)) { return false; }
        }
        return true;
    }
    // The width over NEED's order `picks` that keeps every pick the deck's width `wd` kept of its own order `doc`.
    int NeedWidth(const GameState& /*s*/, int /*controller*/, const std::vector<std::vector<std::string>>& picks,
                  const std::vector<std::vector<std::string>>& doc, int wd) const
    {
        const int n = static_cast<int>(picks.size());
        if (wd < 1 || wd >= static_cast<int>(doc.size())) { return n; }
        int w = 1;
        for (int i = 0; i < wd; ++i)
        {
            const auto it = std::find(picks.begin(), picks.end(), doc[static_cast<std::size_t>(i)]);
            if (it == picks.end()) { return n; }
            w = std::max(w, static_cast<int>(it - picks.begin()) + 1);
        }
        return w;
    }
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
